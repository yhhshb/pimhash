#ifndef PIMHASH_HPP
#define PIMHASH_HPP

extern "C" {
#include "../dpu/include/cuckoo_common.h"
#include "../dpu/include/pengyhash32.h"
}

#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>
#include <iostream>
#include <cassert>

#include <elias_fano.hpp>
#include <hash.hpp>
#include <io.hpp>
#include <logtools.hpp>

#include "../bundled/fastrange.hpp"

#include "ribbon_wrapper.hpp"

namespace pimhash {

// Backport to biolib
template <typename T>
static inline long double get_hash_collision_probability(uint64_t n);

// template <typename PIMHash, typename IDXHash>
// inline PIMHash hash2hash(IDXHash input);

class mphf
{
    public:
        class options_t
        {
            public:
                options_t() 
                    : dpu_binary(""), // FIXME: find a way to hide the executable name and use pim attribute to switch CPU/DPU
                      number_of_keys(0), 
                      seed(0), 
                      bucket_size(0), 
                      load_factor(0),
                      p1(0),
                      p2(0),
                      pim(false), 
                      verbose(0)
                    {}
                std::string dpu_binary;
                std::size_t number_of_keys;
                uint64_t seed;
                bucket_size_t bucket_size;
                double load_factor;
                double p1;
                double p2;
                bool pim;
                unsigned char verbose;

                template <class Visitor>
                void visit(Visitor& visitor) const;

                template <class Visitor>
                void visit(Visitor& visitor);

                friend std::ostream& operator<<(std::ostream& ostrm, options_t const& opts);
                friend bool operator==(options_t const& a, options_t const& b) {
                    return 
                        a.number_of_keys == b.number_of_keys and
                        a.seed == b.seed and
                        a.bucket_size == b.bucket_size and
                        a.load_factor == b.load_factor and
                        a.p1 == b.p1 and
                        a.p2 == b.p2;
                }
                friend bool operator!=(options_t const& a, options_t const& b) {return not (a==b);}
        };

        template <class Iterator>
        mphf(options_t const& opts, Iterator start, Iterator const& stop, const std::size_t nthreads, const std::size_t ndpus, const std::size_t max_memory, std::string const& temporary_directory);

        mphf(mphf const&) = default;
        mphf(mphf &&) = default;
        mphf& operator=(mphf const&) = default;
        mphf& operator=(mphf&&) = default;

        options_t get_build_parameters() const noexcept {return options;}
        std::size_t get_bucket_count() const noexcept {return nbuckets;}
        void space_breakdown(std::ostream& os) const noexcept;
        void time_breakdown(std::ostream& os) const noexcept;

        template <typename KeyType>
        std::size_t phf_output(KeyType const& key) const noexcept;

        template <typename KeyType>
        std::size_t mphf_output(KeyType const& key) const noexcept;

        template <typename KeyType> 
        std::size_t operator()(KeyType const& key) const noexcept; // same as mphf_output

        // template <class Visitor> 
        // void visit(Visitor& visitor) const; not available since BuRR's code is not visitor-based

        void save(std::string const& path); // BuRR's save function is not const-qualified
        friend mphf load(std::string const& path);
    
    private:
        using buckets_t = std::vector<host_hash_t>;
        using squeezed_buckets_t = std::vector<dpu_hash_t>;
        using buckets_md_t = std::vector<bucket_metadata_t>;
        using sizes_vector_t = bit::ef::array;
        using squeeze_seeds_vector_t = bit::ef::array;
        using placement_seeds_vector_t = std::vector<bucket_seed_t>;
        using hash_assignment_pair_t = std::pair<host_hash_t, assignment_t>;
        using retrieval_input_t = std::vector<hash_assignment_pair_t>;
        
        options_t options;
        std::size_t nbuckets;
        sizes_vector_t sizes;
        squeeze_seeds_vector_t squeeze_seeds;
        placement_seeds_vector_t placement_seeds;
        sizes_vector_t remap_free;
        ribbon_wrapper::ribbon_wrapper<1, uint64_t, retrieval_input_t::iterator> rs1;
        ribbon_wrapper::ribbon_wrapper<2, uint64_t, retrieval_input_t::iterator> rs2;
        ribbon_wrapper::ribbon_wrapper<3, uint64_t, retrieval_input_t::iterator> rs3;

        std::vector<std::size_t> build_times;

        mphf();
        template <class Iterator> 
        std::size_t bucket_keys(Iterator start, Iterator const& stop, buckets_t& buckets, buckets_md_t& metadata, const std::size_t available_memory, std::string const& tmp_dir) const;
        cuckoo_opt_t get_light_cuckoo_options() const noexcept;
        cuckoo_opt_t get_bucket_cuckoo_options(const bucket_size_t bucket_size) const;
        squeezed_buckets_t squeeze_buckets(buckets_t const& buckets, buckets_md_t& metadata, std::size_t nthreads);
        void cuckoo_hashing_cpu(squeezed_buckets_t const& buckets, buckets_md_t& metadata, const std::size_t nthreads);
        void cuckoo_hashing_pim(squeezed_buckets_t const& buckets, buckets_md_t& metadata, const std::size_t max_bucket_size, const std::size_t ndpus);
        void build_bucket_type_index(buckets_t const&& buckets, buckets_md_t&& metadata, std::string const& tmp_dir);

        bucket_seed_t get_bucket_seed(const std::size_t bucket_index) const;
        bucket_seed_t get_bucket_squeeze_seed(const std::size_t bucket_index) const;
        std::size_t get_local_offset(const std::size_t, const host_hash_t host_hash) const;
        std::size_t get_global_offset(const std::size_t bucket_index) const;

        // Debugging
        void print_bucket(buckets_t const& buckets, const std::size_t start_idx, const std::size_t stop_idx) const;
        void check_buckets(buckets_t& buckets, buckets_md_t const& metadata) const;
        // void cuckoo_hashing_cpu_debug(buckets_t& buckets, buckets_md_t& metadata);
        // void collision_array_cpu_debug(buckets_t& buckets, buckets_md_t& metadata);
        // friend bool operator==(mphf const& a, mphf const& b); // not supported because of, guess what, BuRR
        // friend bool operator!=(mphf const& a, mphf const& b) {return not (a == b);}
};

mphf load(std::string const& path); // friend function

template <class Iterator>
mphf::mphf(
    options_t const& opts, 
    Iterator start, 
    Iterator const& stop, 
    const std::size_t nthreads, 
    const std::size_t ndpus,
    const std::size_t max_memory, 
    std::string const& temporary_directory
) : options(opts), nbuckets(0), sizes(start, 0, 0), squeeze_seeds(start, 0, 0), remap_free(start, 0, 0)
{
    if (options.verbose > 0) {
        std::cerr << "[MPHF] Building with parameters:\n";
        std::cerr << options;
    }
    if (options.p1 + options.p2 > 1) throw std::logic_error("The sum of the class probabilities is > 1");
    if (options.load_factor > 1) throw std::logic_error("Load factor must be <= 1\n");
    logging_tools::micro_timer clock(6);

    nbuckets = options.number_of_keys / options.bucket_size + ((options.number_of_keys % options.bucket_size) ? 1 : 0);
    {
        buckets_md_t metadata;
        buckets_t buckets;
        clock.start();
        buckets.resize(options.number_of_keys);
        auto max_bucket_size = bucket_keys(start, stop, buckets, metadata, max_memory, temporary_directory);
        clock.stop();
#ifndef NDEBUG
        check_buckets(buckets, metadata);
#endif
        
        {
            clock.start();
            auto squeezed_buckets = squeeze_buckets(buckets, metadata, nthreads);
            clock.stop();
            // if (options.dpu_binary != "") cuckoo_hashing_pim(squeezed_buckets, metadata, max_bucket_size, ndpus);
            // else cuckoo_hashing_cpu(squeezed_buckets, metadata, nthreads);
            clock.start();
            cuckoo_hashing_cpu(squeezed_buckets, metadata, nthreads);
            clock.stop();
            clock.start();
            cuckoo_hashing_pim(squeezed_buckets, metadata, max_bucket_size, ndpus);
            clock.stop();
        }
        clock.start();
        build_bucket_type_index(std::move(buckets), std::move(metadata), temporary_directory);
        clock.stop();
    }
    // re-scan the input to find holes in the phf.
    // theoretically, this should be done by each DPU independently
    // with the CPU only reconstructing the actual indexes but doing it here
    // is much simpler (both conceptually and DPU implementation-wise)
    // Since we are interested in only comparing CPU vs DPU performance
    // of the SAME implementation this is not a problem.
    {
        clock.start();
        if (options.verbose > 0) std::cerr << "[MPHF] Remap values outside codomain to fill holes..."; 
        std::vector<std::size_t> outside_codomain;
        std::vector<std::size_t> holes;
        {
            bit::vector<std::size_t> bv(options.number_of_keys, false);
            for (auto itr = start; itr != stop; ++itr) {
                auto phv = phf_output(*itr);
                if (phv < options.number_of_keys) {
                    if (bv.at(phv)) throw std::runtime_error("[mphf constructor] collision in codomain while building Elias-Fano sequence for remapping");
                    bv.set(phv);
                } else {
                    outside_codomain.push_back(phv);
                }
            }
            for (std::size_t i = 0; i < bv.size(); ++i) {
                if (not bv.at(i)) holes.push_back(i);
            }
        }
        assert(outside_codomain.size() == holes.size());
        std::sort(outside_codomain.begin(), outside_codomain.end());
        // we need to do this complicated thing because values outside the mphf can have holes too, 
        // so we need to duplicate some values in the elias-fano sequence
        std::vector<std::size_t> ef_sequence;
        std::size_t cumulative_sum = 0;
        std::size_t out_idx = 0;
        std::size_t hole_idx = 0;
        if (options.verbose > 1) std::cerr << "\n\t" << outside_codomain.size() << " keys outside codomain\n";
        for (std::size_t outside = outside_codomain.front(); outside <= outside_codomain.back(); ++outside) { 
            if (outside == outside_codomain.at(out_idx)) {
                cumulative_sum += holes.at(hole_idx);
                ef_sequence.push_back(cumulative_sum);
                ++hole_idx;
                ++out_idx;
            } else {
                assert(outside < outside_codomain.at(out_idx));
                ef_sequence.push_back(cumulative_sum);
            }
        }
        remap_free = sizes_vector_t(ef_sequence.begin(), ef_sequence.size(), cumulative_sum);
        auto ef_size_theory = std::ceil(std::log2(static_cast<double>(cumulative_sum) / ef_sequence.size())) + 2;
        if (options.verbose > 1) {
            std::cerr << "\tEF remapping of size " << ef_sequence.size() << " elements\n";
            std::cerr << "\tuniverse: " << cumulative_sum << "\n";
            std::cerr << "\tEF remapping size from theory = " << (ef_size_theory * ef_sequence.size()) / 8 << " Bytes\n";
        }
        if (options.verbose > 0) std::cerr << "DONE\n";
        clock.stop();
    }
    build_times = clock.data();
}

template <typename KeyType> 
std::size_t
mphf::phf_output(KeyType const& key) const noexcept
{
    const host_hash_t hval = hash::hash64::hash(key, options.seed);
    const auto bucket_index = hval % nbuckets;
    const auto global_offset = get_global_offset(bucket_index);
    const auto local_offset = get_local_offset(bucket_index, hval);
    const auto phf_result = local_offset + global_offset;
    return phf_result;
}

template <typename KeyType> 
std::size_t
mphf::mphf_output(KeyType const& key) const noexcept
{
    auto phf_result = phf_output(key);
    if (phf_result < options.number_of_keys) return phf_result;
    else return remap_free.diff_at(phf_result - options.number_of_keys);
}

template <typename KeyType> 
std::size_t
mphf::operator()(KeyType const& key) const noexcept
{
    return mphf_output(key);
}

template <class Iterator> 
std::size_t 
mphf::bucket_keys(Iterator start, Iterator const& stop, buckets_t& buckets, buckets_md_t& metadata, std::size_t available_memory, std::string const& tmp_dir) const
{
    if (options.verbose > 0) std::cerr << "[MPHF] bucketing keys...";
    auto coll_prob_one_bucket = get_hash_collision_probability<dpu_hash_t>(options.bucket_size);
    auto coll_prob_buckets = 1 - std::pow(1.0 - coll_prob_one_bucket, nbuckets);
    if (options.verbose > 1) {
        std::cerr << "\n\tHash collision probability of " << 8*sizeof(dpu_hash_t) << "-bit keys for " << options.bucket_size << " keys in buckets = " << coll_prob_one_bucket << "\n";
        std::cerr << "\tProbability of having at least one collision among " << nbuckets << " buckets: " << coll_prob_buckets << "\n";
    }
    // if (coll_prob_buckets > 0.01) throw std::runtime_error("Collison probability too large to have a successful construction");
    metadata.resize(nbuckets, {0, 0, 0, nullptr});
    for (auto itr = start; itr != stop; ++itr) { // find buckets sizes
        auto hval = hash::hash64::hash(*itr, options.seed);
        std::size_t i = hval % nbuckets;
        if (metadata.at(i).bucket_size == std::numeric_limits<decltype(metadata.at(i).bucket_size)>::max()) throw std::runtime_error("Bucket size > than allowed limit");
        ++metadata[i].bucket_size;
    }
    if (options.verbose > 1) std::cerr << "\tbucket sizes counted\n";
    std::vector<std::size_t> bucket_size_cumulative_sums;
    bucket_size_cumulative_sums.reserve(nbuckets);
    std::size_t max_size = 0;
    std::size_t cs = 0;
    for (std::size_t i = 0; i < nbuckets; ++i) { // prefix sums of sizes to quickly find buckets start positions
        bucket_size_cumulative_sums.push_back(cs);
        cs += metadata.at(i).bucket_size;
        if (max_size < metadata.at(i).bucket_size) max_size = metadata.at(i).bucket_size;
    }
    // std::cerr << "[debug] number of buckets: " << nbuckets << "\nsize vector size: " << metadata.size() << "\ncumulative vector size: " << bucket_size_cumulative_sums.size() << "\n";
    assert(metadata.size() == bucket_size_cumulative_sums.size());
    if (options.verbose > 1) std::cerr << "\tcumulative sums computed\n";
    std::vector<std::size_t> bucket_local_displacements;
    bucket_local_displacements.resize(nbuckets, 0);
    assert(metadata.size() == bucket_local_displacements.size());
    for (; start != stop; ++start) { // actual construction
        auto hval = hash::hash64::hash(*start, options.seed);
        // find the type of each key by using pengyhash32 since DPUs will compute it on the fly
        // auto type = pengyhash32(reinterpret_cast<void*>(&hval), sizeof(hval), std::numeric_limits<decltype(hval)>::max()); 
        // DO NOT USE constants::fastrange(constants::hash_remix(hval), 3);
        std::size_t i = hval % nbuckets; // constants::fastrange(hval, nbuckets);
        auto csum = bucket_size_cumulative_sums.at(i);
        auto ldip = bucket_local_displacements.at(i);
        buckets[csum + ldip] = hval; // / nbuckets;//hash2hash<hash_t, decltype(hval)>(hash::hash64::hash(*start, seed));
        ++bucket_local_displacements[i];
    }
    if (options.verbose > 0) std::cerr << "DONE\n";
    return max_size;
}

template <class Visitor>
void mphf::options_t::visit(Visitor& visitor) const
{   
    visitor.visit(number_of_keys);
    visitor.visit(seed);
    visitor.visit(bucket_size);
    visitor.visit(load_factor);
    visitor.visit(p1);
    visitor.visit(p2);
    visitor.visit(pim);
    visitor.visit(verbose);
}

template <class Visitor>
void mphf::options_t::visit(Visitor& visitor)
{   
    visitor.visit(number_of_keys);
    visitor.visit(seed);
    visitor.visit(bucket_size);
    visitor.visit(load_factor);
    visitor.visit(p1);
    visitor.visit(p2);
    visitor.visit(pim);
    visitor.visit(verbose);
} 

// -------------------------------------------------------------------------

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

/*
ribbon_wrapper::ribbon_wrapper<1, uint8_t, metadata_iterator> rs1;
ribbon_wrapper::ribbon_wrapper<2, uint8_t, metadata_iterator> rs2;
ribbon_wrapper::ribbon_wrapper<3, uint8_t, metadata_iterator> rs3;

class metadata_iterator
{
    public:
        using iterator_category = std::forward_iterator_tag;
        using difference_type   = std::ptrdiff_t;
        using value_type        = std::pair<host_hash_t, assignment_t>;
        using pointer           = value_type*;
        using reference         = value_type&;

        metadata_iterator(buckets_t const& buckets, buckets_md_t const& mmetadata, uint8_t type, std::size_t size); // get end iterator
        metadata_iterator(mphf const& parent, buckets_t const& buckets, buckets_md_t const& metadata, uint8_t type); // get begin iterator
        value_type operator*() const;
        metadata_iterator const& operator++();
        metadata_iterator operator++(int);

    private:
        buckets_t const& mbuckets;
        buckets_md_t const& mmetadata;
        uint8_t mtype;
        std::size_t midx;
        std::size_t bssum;
        std::size_t bmidx;
        cuckoo_opt_t bucket_options;
        void update_bucket_index();

        friend bool operator==(metadata_iterator const& a, metadata_iterator const& b) {
            bool c1 = a.mtype == b.mtype;
            // bool c2 = a.bmidx == b.bmidx;
            // bool c3 = a.bssum == b.bssum;
            bool c4 = a.midx == b.midx;
            return c1 and c4;
        };
        friend bool operator!=(metadata_iterator const& a, metadata_iterator const& b) {return not (a == b);};

        friend difference_type operator-(metadata_iterator const& a, metadata_iterator const& b) {
            assert(a.mtype == b.mtype);
            // This is a (very) ugly workaround for BuRR where iterators are required to be differentiable 
            // even if the total number of elements is an explicit parameter in the constructor.
            return a.bssum; // bssum is not directly used by end iterators, so the variable is reused to store the number of elements having this particular type
        }
};

std::array<std::size_t, 3> count_hashes_by_type(buckets_t const& buckets, buckets_md_t const& metadata);

------------------------------------------------------------------------------------------------------------

            if (options.dpu_binary != "") {
                auto metadata_cpu = metadata;
                std::cerr << "PIM: --------------------------------------------\n";
                cuckoo_hashing_pim(squeezed_buckets, metadata, max_bucket_size, ndpus);
                // std::cerr << "CPU: --------------------------------------------\n";
                cuckoo_hashing_cpu(squeezed_buckets, metadata_cpu, nthreads);
                assert(metadata.size() == metadata_cpu.size());
                std::size_t diff_assignment_count = 0;
                std::size_t diff_seed_count = 0;
                for (std::size_t i = 0; i < metadata.size(); ++i) {
                    // std::cerr << "bucket " << i << ":\n";
                    for (std::size_t j = 0; j < metadata.at(i).bucket_size; ++j) {
                        // std::cerr << 
                        //     (std::size_t)metadata.at(i).assignments[j] << 
                        //     " =?= " << 
                        //     (std::size_t)metadata_cpu.at(i).assignments[j];
                        if (metadata.at(i).assignments[j] != metadata_cpu.at(i).assignments[j]) {
                            // std:: cerr << " --";
                            ++diff_assignment_count;
                        }
                        // std::cerr << "\n";
                    }
                    if (metadata.at(i).seed != metadata_cpu.at(i).seed) ++diff_seed_count;
                }
                // std::cerr << "different assignments: " << diff_assignment_count << "\n";
                // std::cerr << "different seeds: " << diff_seed_count << "\n";
                assert(diff_assignment_count == 0);
                assert(diff_seed_count == 0);
            } else { 
                cuckoo_hashing_cpu(squeezed_buckets, metadata, nthreads);
            }
*/