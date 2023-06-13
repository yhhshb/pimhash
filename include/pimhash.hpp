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
#include "../bundled/biolib/include/hash.hpp"
#include "../bundled/biolib/include/memory_mapped_file.hpp"
#include "../bundled/biolib/include/io.hpp"
#include "../bundled/biolib/include/cumulative_iterator.hpp"
// #include "../bundled/biolib/include/elias_fano.hpp"

namespace pimhash {

class mphf
{
    public:
        class options_t
        {
            public:
                options_t() 
                    : number_of_keys(0), 
                      seed(42), 
                      max_memory(4000), 
                      temporary_directory("."), 
                      bucket_size(5000), 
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
        using hash_t = uint16_t;
        // using bucket_t = std::vector<hash_t>;

        template <class Iterator>
        mphf(Iterator start, Iterator stop, options_t const& opts);
        mphf(mphf const&) = default;
        mphf(mphf &&) = default;
        mphf& operator=(mphf const&) = default;
        mphf& operator=(mphf&&) = default;

        std::size_t get_key_count() const noexcept {return nkeys;}
        std::size_t get_bucket_count() const noexcept {return nbuckets;}
        std::size_t get_bucket_size() const noexcept {return bucket_size;}

        template <typename KeyType> 
        std::size_t operator()(KeyType const& key) const noexcept;

        template <class Visitor> 
        void visit(Visitor& visitor);

        friend mphf load(std::string const& path);
    
    private:
        using buckets_t = std::vector<hash_t>;
        using buckets_md_t = std::vector<bucket_metadata_t>;
        uint32_t seed;
        std::size_t nkeys;
        std::size_t bucket_size;
        std::size_t nbuckets;
        bool pim;

        template <typename PIMHash, typename IDXHash>
        inline PIMHash hash2hash(IDXHash) const;
        template <class Iterator> 
        void bucket_keys(Iterator start, Iterator const& stop, buckets_t& buckets, buckets_md_t& metadata, std::size_t available_memory, std::string const& tmp_dir) const;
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
    : seed(opts.seed), nkeys(opts.number_of_keys), bucket_size(opts.bucket_size), pim(opts.pim)
{
    nbuckets = nkeys / bucket_size + 1;
    buckets_md_t metadata; // buckets and their metadata are kept separate because they have different lifespans
    {
        buckets_t buckets;
        bucket_keys(start, stop, buckets, metadata, opts.max_memory, opts.temporary_directory); 
#ifndef NDEBUG
        // check_buckets(buckets, metadata);
#endif
        // if (_pim) { // normal or PIM implementation
        //     cuckoo_hashing_pim(buckets, metadata);
        //     // collect_bucket_metadata_pim();
        // } else {
        //     cuckoo_hashing_cpu(buckets, metadata);
        //     // collect_bucket_metadata_cpu();
        // }
    }
    // build_bucket_type_index(metadata);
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
    visitor.apply(bucket_size);
    visitor.apply(nkeys);
    visitor.apply(nbuckets);
    // TODO
}

template <typename PIMHash, typename IDXHash>
inline
PIMHash 
mphf::hash2hash(IDXHash input) const
{
    static_assert(sizeof(PIMHash) <= sizeof(IDXHash));
    PIMHash val;
    void* buf = reinterpret_cast<void*>(&input);
    memcpy(&val, buf, sizeof(val));
    return val;
}

template <class Iterator> 
void 
mphf::bucket_keys(Iterator start, Iterator const& stop, buckets_t& buckets, buckets_md_t& metadata, std::size_t available_memory, std::string const& tmp_dir) const
{
    metadata.resize(nbuckets, {0, 0});
    for (auto itr = start; itr != stop; ++itr) { // find buckets sizes
        auto hval = hash::hash64::hash(*itr, seed);
        std::size_t i = hval % nbuckets;
        if (metadata.at(i).bucket_size == std::numeric_limits<decltype(metadata.at(i).bucket_size)>::max()) throw std::runtime_error("Bucket size > than allowed limit");
        ++metadata[i].bucket_size;
    }
    std::vector<std::size_t> bucket_size_cumulative_sums;
    bucket_size_cumulative_sums.reserve(nbuckets);
    std::size_t cs = 0;
    for (std::size_t i = 0; i < bucket_size_cumulative_sums.size() - 1; ++i) { // prefix sums of sizes to quickly find buckets start positions
        bucket_size_cumulative_sums.push_back(cs);
        cs += metadata.at(i).bucket_size;
    }
    std::vector<std::size_t> bucket_local_displacements;
    bucket_local_displacements.resize(nbuckets, 0);

    assert(metadata.size() == bucket_local_displacements.size());
    assert(metadata.size() == bucket_size_cumulative_sums.size());

    for (; start != stop; ++start) { // actual construction
        auto hval = hash::hash64::hash(*start, seed);
        std::size_t i = hval % nbuckets;
        buckets[bucket_size_cumulative_sums.at(i) + bucket_local_displacements.at(i)] = hash2hash<hash_t, decltype(hval)>(hval);
        ++bucket_local_displacements[i];
    }
}

mphf load(std::string const& path);

} // namespace pimhash

#endif // PIMHAS_HPP