#ifndef PIMHASH_HPP
#define PIMHASH_HPP

extern "C" {
#include "../dpu/cuckoo_types.h"
}

#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>
#include <iterator>
#include "../bundled/biolib/include/hash.hpp"
#include "../bundled/biolib/include/memory_mapped_file.hpp"
#include "../bundled/biolib/include/io.hpp"
#include "../bundled/biolib/include/cumulative_iterator.hpp"
#include "../bundled/biolib/include/elias_fano.hpp"

namespace pimhash {

class mphf
{
    public:
        using hash_t = hash::hash64::hash_type;
        // using bucket_t = std::vector<hash_t>;

        template <class Iterator>
        mphf(Iterator start, Iterator stop, std::size_t key_count, uint64_t seed, bool pim, std::size_t available_memory, std::string const& temporary_directory, std::size_t bucket_size = 5000);
        mphf(mphf const&) = default;
        mphf(mphf &&) = default;
        mphf& operator=(mphf const&) = default;
        mphf& operator=(mphf&&) = default;

        std::size_t get_key_count() const noexcept {return _key_count;}
        std::size_t get_bucket_count() const noexcept {return _bucket_count;}
        std::size_t get_bucket_size() const noexcept {return _bucket_size;}

        template <typename KeyType> 
        std::size_t operator()(KeyType const& key) const noexcept;

        template <class Visitor> 
        void visit(Visitor& visitor);

        friend mphf load(std::string const& path);
    
    private:
        uint32_t _seed;
        std::size_t _bucket_size;
        std::size_t _key_count;
        std::size_t _bucket_count;
        bool ispim;

        template <class Iterator> 
        void bucket_keys(Iterator start, Iterator const& stop, std::vector<hash_t>& buckets, std::vector<bucket_metadata_t>& metadata, std::size_t available_memory, std::string const& tmp_dir) const;
        void cuckoo_hashing_cpu(std::vector<hash_t>& buckets, std::vector<bucket_metadata_t>& metadata);
        void cuckoo_hashing_pim(std::vector<hash_t>& buckets, std::vector<bucket_metadata_t>& metadata);
        // void collect_bucket_metadata_cpu();
        // void collect_bucket_metadata_pim();
        void build_bucket_type_index(std::vector<bucket_metadata_t>& metadata);

        uint32_t get_bucket_seed(std::size_t bucket_index) const;
        uint8_t get_key_class(uint64_t key) const;
        uint64_t get_local_offset(uint8_t key_class, uint32_t bucket_seed) const;
        uint64_t get_global_offset(uint64_t bucket_index) const;
};

template <class Iterator>
mphf::mphf(Iterator start, Iterator stop, std::size_t key_count, uint64_t seed, bool pim, std::size_t available_memory, std::string const& temporary_directory, std::size_t bucket_size)
    : _seed(seed), _key_count(0), _bucket_size(bucket_size), ispim(pim)
{
    _key_count = key_count;//std::distance(start, stop);
    _bucket_count = _key_count / _bucket_size + 1;
    std::vector<bucket_metadata_t> metadata;
    {
        std::vector<hash_t> buckets;
        bucket_keys(start, stop, buckets, metadata, available_memory, temporary_directory);
        if (ispim) { // normal or PIM implementation
            cuckoo_hashing_pim(buckets);
            // collect_bucket_metadata_pim();
        } else {
            cuckoo_hashing_cpu(buckets);
            // collect_bucket_metadata_cpu();
        }
    }
    build_bucket_type_index(metadata);
}

template <typename KeyType> 
std::size_t
mphf::operator()(KeyType const& key) const noexcept
{
    uint64_t hval = hash::hash64::hash(key, _seed);
    auto bucket_index = hval % _bucket_count;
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
    visitor.apply(_bucket_size);
    visitor.apply(_key_count);
    visitor.apply(_bucket_count);
}

template <class Iterator> 
void 
mphf::bucket_keys(Iterator start, Iterator const& stop, std::vector<hash_t>& buckets, std::vector<bucket_metadata_t>& metadata, std::size_t available_memory, std::string const& tmp_dir) const
{
    metadata.resize(_bucket_count, {0, 0});
    for (auto itr = start; itr != stop; ++itr) {
        auto hval = hash::hash64::hash(*itr, _seed); // hash key
        auto bucket_index = hval % _bucket_count;
        if (metadata.at(i).bucket_size == std::numeric_limits<decltype(metadata.at(i).bucket_size)>::max()) throw std::runtime_error("Bucket size > than allowed limit");
        ++metadata[i].bucket_size;
    }
    std::vector<std::size_t> bucket_local_displacements;
    bucket_local_displacements.resize(_bucket_count, 0);
    std::vector<std::size_t> bucket_size_cumulative_sums;
    bucket_size_cumulative_sums.reserve(_bucket_count);
    std::size_t cs = 0;
    for (std::size_t i = 0; i < bucket_local_displacements.size() - 1; ++i) {
        bucket_size_cumulative_sums.push_back(cs);
        cs += metadata.at(i).bucket_size;
    }
    assert(metadata.size() == bucket_local_displacements.size());
    assert(metadata.size() == bucket_size_cumulative_sums.size());
    for (; start != stop; ++start) {
        auto hval = hash::hash64::hash(*start, _seed); // hash key
        auto bucket_index = hval % _bucket_count;
        buckets[bucket_size_cumulative_sums.at(bucket_index) + bucket_local_displacements.at(i)] = hval; // bucket hash value
        ++bucket_local_displacements.at[i];
    }
}

mphf load(std::string const& path);

} // namespace pimhash

#endif // PIMHAS_HPP