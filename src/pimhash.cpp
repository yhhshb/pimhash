#include <limits>
#include <cassert>
#include "../bundled/thread-pool/include/BS_thread_pool.hpp"
#include "../bundled/biolib/include/member_iterator.hpp"
#include "../bundled/biolib/include/cumulative_iterator.hpp"
#include "../include/pimhash.hpp"

extern "C" {
#include "../dpu/cuckoo_builder.h"
}

#include <unordered_set>

namespace pimhash {

void 
mphf::print_bucket(buckets_t const& buckets, std::size_t start_idx, std::size_t stop_idx) const
{
    for (auto it = buckets.cbegin() + start_idx; it != buckets.cbegin() + stop_idx; ++it) {
        std::cerr << *it << "\n";
    }
}

// TODO: port it to DPU (find a way to check for collisions efficiently)
template <typename T, typename Iterator>
void
squeeze_bucket(Iterator start, Iterator stop) 
{
    std::size_t bucket_size = stop - start;
    std::unordered_set<T> squeezed_set;
    uint32_t seed = 0;
    bool cnt = true;
    while(squeezed_set.size() != bucket_size and seed < std::numeric_limits<decltype(seed)>::max()) {
        cnt = true;
        for(auto itr = start; itr != stop and cnt; ++itr) {
            auto shash = hash2hash<T>(hash::hash64::hash(*itr, seed));
            if (squeezed_set.find(shash) != squeezed_set.end()) {
                ++seed;
                squeezed_set.clear();
                cnt = false;
            } else {
                squeezed_set.insert(shash);
            }
        }
    }
    if (squeezed_set.size() != bucket_size) std::cerr << "Unable to squeeze bucket\n";
    else std::cerr << "Squeezing bucket was successful with seed = " << seed << "\n";
}

void 
mphf::check_buckets(buckets_t& buckets, buckets_md_t const& metadata) const
{
    std::size_t cs = 0;
    for (std::size_t i = 0; i < metadata.size(); ++i) {
        std::size_t idx_start = cs;
        std::size_t idx_stop = idx_start + metadata.at(i).bucket_size;
        std::sort(buckets.begin() + idx_start, buckets.begin() + idx_stop); // recompute everytime to avoid invalid iterators
        auto it = std::adjacent_find(buckets.begin() + idx_start, buckets.begin() + idx_stop);
        if (it != buckets.begin() + idx_stop) {
            if (false) print_bucket(buckets, idx_start, idx_stop);
            throw std::runtime_error("duplicated hash values in bucket " + std::to_string(i) + "(idx = " + std::to_string((it - buckets.begin()) - idx_start) + ")"); // or retry construction with different initial seed
        }
        // squeeze_bucket<uint16_t>(buckets.begin() + idx_start, buckets.begin() + idx_stop);
        cs = idx_stop;
    }
}

void 
mphf::cuckoo_hashing_cpu(buckets_t& buckets, buckets_md_t& metadata)
{
    if (options.verbose) std::cerr << "[mphf] cuckoo hashing on CPU\n";
    BS::thread_pool pool;
    std::size_t bucket_start = 0;
    for (std::size_t i = 0; i < metadata.size(); ++i) {
        // std::cerr << "[DEBUG] " << bucket_start << " " << metadata.at(i).bucket_size << "\n";
        pool.push_task(try_building_cuckoo_table, &buckets.at(bucket_start), &metadata.at(i));
        bucket_start += metadata.at(i).bucket_size;
    }
    pool.wait_for_tasks();
    if (options.verbose) std::cerr << "[mphf] cuckoo hashing done\n";
}

void 
mphf::cuckoo_hashing_pim(buckets_t& buckets, buckets_md_t& metadata)
{
    // TODO
}

void 
mphf::build_bucket_type_index(buckets_t& buckets, buckets_md_t& metadata)
{
    using namespace iterators;
    assert(metadata.size() == nbuckets);
    // pack offsets (bucket sizes)
    auto size_itr = member_iterator(metadata.begin(), [](bucket_metadata_t const& bucket) {return bucket.bucket_size;});
    auto citr = cumulative_iterator<decltype(size_itr), std::size_t>(size_itr);
    bit::ef::array sequence(citr, metadata.size(), options.number_of_keys);
    // sizes(std::move(sequence));
    // pack seeds
    auto seed_extractor = [](bucket_metadata_t const& bucket) {return bucket.seed;};
    std::vector<bucket_seed_t> bucket_seeds(member_iterator(metadata.begin(), seed_extractor), 
                                            member_iterator(metadata.  end(), seed_extractor));
    seeds.swap(bucket_seeds);
    // build retrieval data-structure
    // TODO (analyze output data)
}

//-----------------------------------------------------------------------------

bucket_seed_t 
mphf::get_bucket_seed(std::size_t bucket_index) const
{
    return seeds.at(bucket_index);
}

uint8_t 
mphf::get_key_class(uint64_t key, bucket_seed_t bseed) const
{
    void* key_view = reinterpret_cast<void*>(&key);
    return pengyhash32(key_view, sizeof(key), bseed) % 3 + 1; // class 1, 2 or 3 --> (2, 4, 8) hash functions
}

uint64_t 
mphf::get_local_offset(uint8_t key_class, uint32_t bucket_seed) const
{
    // TODO
}

uint64_t 
mphf::get_global_offset(uint64_t bucket_index) const
{
    // TODO
}

mphf&&
load(std::string const& path)
{
    //TODO
}

} // namespace pimhash