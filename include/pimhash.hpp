#ifndef PIMHASH_HPP
#define PIMHASH_HPP

extern "C" {
#include "../dpu/cuckoo_types.h"
}

#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>
#include <cstring>
#include <iterator>
#include <iostream>
#include "../bundled/biolib/include/hash.hpp"
#include "../bundled/biolib/include/memory_mapped_file.hpp"
#include "../bundled/biolib/include/io.hpp"
#include "../bundled/biolib/include/cumulative_iterator.hpp"
#include "../bundled/biolib/include/elias_fano.hpp"

#include <cmath>

namespace pimhash {

// Backport to biolib
template <typename T>
static inline long double get_hash_collision_probability(uint64_t n);

template <typename PIMHash, typename IDXHash>
inline PIMHash hash2hash(IDXHash input);

class mphf
{
    public:
        using hash_t = uint64_t; // FIXME VERY VERY BAD for fitting WRAM

        class options_t
        {
            public:
                options_t() 
                    : number_of_keys(0), 
                      seed(0), 
                      max_memory(0), 
                      temporary_directory(""), 
                      bucket_size(0), 
                      pim(false), 
                      verbose(false) {}
                std::size_t number_of_keys;
                uint64_t seed;
                std::size_t max_memory;
                std::string temporary_directory;
                std::size_t bucket_size;
                bool pim;
                bool verbose;
        };

        template <class Iterator>
        mphf(Iterator start, Iterator stop, options_t const& opts);
        mphf(mphf const&) = default;
        mphf(mphf &&) = default;
        mphf& operator=(mphf const&) = default;
        mphf& operator=(mphf&&) = default;

        std::size_t get_key_count() const noexcept {return nkeys;}
        std::size_t get_bucket_count() const noexcept {return nbuckets;}
        std::size_t get_bucket_size() const noexcept {return expected_bucket_size;}

        template <typename KeyType> 
        std::size_t operator()(KeyType const& key) const noexcept;

        template <class Visitor> 
        void visit(Visitor& visitor);

        friend mphf load(std::string const& path);
    
    private:
        using buckets_t = std::vector<hash_t>;
        using buckets_md_t = std::vector<bucket_metadata_t>;
        uint64_t seed;
        std::size_t nkeys;
        std::size_t expected_bucket_size;
        std::size_t nbuckets;
        bool pim;
        bool verbose;

        template <class Iterator> 
        void bucket_keys(Iterator start, Iterator const& stop, buckets_t& buckets, buckets_md_t& metadata, std::size_t available_memory, std::string const& tmp_dir) const;
        void print_bucket(buckets_t const& buckets, std::size_t start_idx, std::size_t stop_idx) const;
        void check_buckets(buckets_t& buckets, buckets_md_t const& metadata) const;
        void cuckoo_hashing_cpu(buckets_t& buckets, buckets_md_t& metadata);
        void cuckoo_hashing_pim(buckets_t& buckets, buckets_md_t& metadata);
        // void collect_bucket_metadata_cpu();
        // void collect_bucket_metadata_pim();
        void build_bucket_type_index(buckets_md_t& metadata);

        uint32_t get_bucket_seed(std::size_t bucket_index) const;
        uint8_t get_key_class(uint64_t key) const;
        uint64_t get_local_offset(uint8_t key_class, uint32_t bucket_seed) const;
        uint64_t get_global_offset(uint64_t bucket_index) const;
};

template <class Iterator>
mphf::mphf(Iterator start, Iterator stop, options_t const& opts)
    : seed(opts.seed), nkeys(opts.number_of_keys), expected_bucket_size(opts.bucket_size), pim(opts.pim), verbose(opts.verbose)
{
    nbuckets = nkeys / expected_bucket_size + 1;
    buckets_md_t metadata; // buckets and their metadata are kept separate because they have different lifespans
    {
        buckets_t buckets;
        buckets.resize(nkeys);
        bucket_keys(start, stop, buckets, metadata, opts.max_memory, opts.temporary_directory); 
#ifndef NDEBUG
        check_buckets(buckets, metadata);
#endif
        if (pim) { // normal or PIM implementation
            cuckoo_hashing_pim(buckets, metadata);
            // collect_bucket_metadata_pim();
        } else {
            cuckoo_hashing_cpu(buckets, metadata);
            // collect_bucket_metadata_cpu();
        }
    }
    build_bucket_type_index(metadata);
}

template <typename KeyType> 
std::size_t
mphf::operator()(KeyType const& key) const noexcept
{
    uint64_t hval = hash::hash64::hash(key, seed);
    auto bucket_index = hval % nbuckets;
    auto bucket_seed = get_bucket_seed(bucket_index);
    auto key_class = get_key_class(hval);
    auto local_offset = get_local_offset(key_class, bucket_seed);
    auto global_offset = get_global_offset(bucket_index);
    return local_offset + global_offset;
}

template <class Visitor> 
void 
mphf::visit(Visitor& visitor)
{
    visitor.apply(expected_bucket_size);
    visitor.apply(nkeys);
    visitor.apply(nbuckets);
    // TODO
}

template <class Iterator> 
void 
mphf::bucket_keys(Iterator start, Iterator const& stop, buckets_t& buckets, buckets_md_t& metadata, std::size_t available_memory, std::string const& tmp_dir) const
{
    auto coll_prob_one_bucket = get_hash_collision_probability<hash_t>(expected_bucket_size);
    auto coll_prob_buckets = 1 - std::pow(1.0 - coll_prob_one_bucket, nbuckets);
    if (verbose) {
        std::cerr << "[mphf] Hash collision probability of " << 8*sizeof(hash_t) << "-bit keys for " << expected_bucket_size << " keys in buckets = " << coll_prob_one_bucket << "\n";
        std::cerr << "[mphf] Probability of having at least one collision among " << nbuckets << " buckets: " << coll_prob_buckets << "\n";
    }
    // if (coll_prob_buckets > 0.01) throw std::runtime_error("Collison probability too large to have a successful construction");
    metadata.resize(nbuckets, {0, 0});
    for (auto itr = start; itr != stop; ++itr) { // find buckets sizes
        auto hval = hash::hash64::hash(*itr, seed);
        std::size_t i = hval % nbuckets;
        if (metadata.at(i).bucket_size == std::numeric_limits<decltype(metadata.at(i).bucket_size)>::max()) throw std::runtime_error("Bucket size > than allowed limit");
        ++metadata[i].bucket_size;
    }
    if (verbose) std::cerr << "[mphf] bucket sizes counted\n";
    std::vector<std::size_t> bucket_size_cumulative_sums;
    bucket_size_cumulative_sums.reserve(nbuckets);
    std::size_t cs = 0;
    for (std::size_t i = 0; i < nbuckets; ++i) { // prefix sums of sizes to quickly find buckets start positions
        bucket_size_cumulative_sums.push_back(cs);
        cs += metadata.at(i).bucket_size;
    }
    // std::cerr << "[debug] number of buckets: " << nbuckets << "\nsize vector size: " << metadata.size() << "\ncumulative vector size: " << bucket_size_cumulative_sums.size() << "\n";
    assert(metadata.size() == bucket_size_cumulative_sums.size());
    if (verbose) std::cerr << "[mphf] cumulative sums computed\n";
    std::vector<std::size_t> bucket_local_displacements;
    bucket_local_displacements.resize(nbuckets, 0);
    assert(metadata.size() == bucket_local_displacements.size());
    for (; start != stop; ++start) { // actual construction
        auto hval = hash::hash64::hash(*start, seed);
        std::size_t i = hval % nbuckets;
        auto csum = bucket_size_cumulative_sums.at(i);
        auto ldip = bucket_local_displacements.at(i);
        // std::cerr << "cumulative sum = " << csum << "\n";
        // std::cerr << "local displacement = " << ldip << "\n";
        buckets[csum + ldip] = hval / nbuckets;//hash2hash<hash_t, decltype(hval)>(hash::hash64::hash(*start, seed));
        ++bucket_local_displacements[i];
    }
    if (verbose) std::cerr << "[mphf] bucketing done\n";
}

mphf load(std::string const& path);

// -------------------------------------------------------------------------

template <typename PIMHash, typename IDXHash>
inline
PIMHash 
hash2hash(IDXHash input)
{
    static_assert(sizeof(PIMHash) <= sizeof(IDXHash));
    PIMHash val;
    void* buf = reinterpret_cast<void*>(&input);
    memcpy(&val, buf, sizeof(val));
    return val;
}

template <typename T>
static inline long double get_hash_collision_probability(uint64_t n)
{
    /*
        Adapted from: https://preshing.com/20110504/hash-collision-probabilities.
        Given a universe of size U (total number of possible hash values),
        which is U = 2^b for b-bit hash codes,
        the collision probability for n keys is (approximately):
            1 - e^{-n(n-1)/(2U)}.
        For example, for U=2^32 (32-bit hash codes), 
        this probability gets to 50% already for n = 77,163 keys.
        We can approximate 1-e^{-X} with X when X is sufficiently small.
        Then our collision probability is
            n(n-1)/(2U) ~ n^2/(2U).
        So it can derived that for ~1.97B keys and 64-bit hash codes,
        the probability of collision is ~0.1 (10%), 
        which may not be so small for some applications.
        For n = 2^30, the probability of collision is ~0.031 (3.1%).
    */
    if (n < 2) return 0;
    std::size_t hash_universe = (8 * sizeof(T) != 64) ? ((static_cast<uint64_t>(1) << (8 * sizeof(T))) - 1) : std::numeric_limits<uint64_t>::max();
    std::size_t num = n * (n-1);
    std::size_t den = 2 * hash_universe; 
    long double exponent = - static_cast<long double>(num) / static_cast<long double>(den);
    long double collision_prob = 1 - std::exp(exponent);
    return collision_prob;
}

} // namespace pimhash

#endif // PIMHAS_HPP