#ifndef PIMHASH_HPP
#define PIMHASH_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <iterator>
#include "../bundled/biolib/include/hash.hpp"
#include "../bundled/biolib/include/memory_mapped_file.hpp"
#include "../bundled/biolib/include/io.hpp"

namespace pimhash {

class mphf
{
    public:
        using hash_t = hash::hash64::hash_type;
        using bucket_t = std::vector<hash_t>;

        template <class Iterator>
        mphf(Iterator start, Iterator stop, std::size_t key_count, uint64_t seed, std::size_t available_memory, std::string const& temporary_directory, std::size_t bucket_size = 5000);
        mphf(mphf &) = default;
        mphf(mphf &&) = default;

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

        template <class Iterator> 
        void bucket_keys(Iterator start, Iterator const& stop, std::vector<bucket_t>& buckets, std::size_t available_memory, std::string const& tmp_dir) const;
        void cuckoo_hashing(std::vector<bucket_t>& buckets);
        void collect_bucket_metadata();
        void build_bucket_type_index();

        uint32_t get_bucket_seed(std::size_t bucket_index) const;
        uint8_t get_key_class(uint64_t key) const;
        uint64_t get_local_offset(uint8_t key_class, uint32_t bucket_seed) const;
        uint64_t get_global_offset(uint64_t bucket_index) const;
};

template <class Iterator>
mphf::mphf(Iterator start, Iterator stop, std::size_t key_count, uint64_t seed, std::size_t available_memory, std::string const& temporary_directory, std::size_t bucket_size)
    : _seed(seed), _bucket_size(bucket_size), _key_count(0)
{
    _key_count = key_count;//std::distance(start, stop);
    _bucket_count = _key_count / _bucket_size + 1;
    std::vector<bucket_t> buckets;
    bucket_keys(start, stop, buckets, available_memory, temporary_directory);
    cuckoo_hashing(buckets); // normal or PIM implementation
    collect_bucket_metadata(); // normal or PIM implementation
    build_bucket_type_index();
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
mphf::bucket_keys(Iterator start, Iterator const& stop, std::vector<bucket_t>& buckets, std::size_t available_memory, std::string const& tmp_dir) const
{
    for(; start != stop; ++start) {
        auto hval = hash::hash64::hash(*start, _seed); // hash key
        auto bucket_index = hval % _bucket_count;
        buckets[hval % _bucket_count].push_back(hval); // bucket hash value
    }
}

} // namespace pimhash

#endif // PIMHAS_HPP