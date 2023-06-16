#include <limits>
#include <cassert>
#include "../bundled/thread-pool/include/BS_thread_pool.hpp"
#include "../bundled/biolib/include/member_iterator.hpp"
#include "../include/pimhash.hpp"

extern "C" {
#include "../dpu/cuckoo_builder.h"
}

namespace pimhash {

void 
mphf::print_bucket(buckets_t const& buckets, std::size_t start_idx, std::size_t stop_idx) const
{
    for (auto it = buckets.cbegin() + start_idx; it != buckets.cbegin() + stop_idx; ++it) {
        std::cerr << *it << "\n";
    }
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
        cs = idx_stop;
    }
}

void 
mphf::cuckoo_hashing_cpu(buckets_t& buckets, buckets_md_t& metadata)
{
    if (verbose) std::cerr << "[mphf] cuckoo hashing on CPU\n";
    BS::thread_pool pool;
    std::size_t bucket_start = 0;
    for (std::size_t i = 0; i < metadata.size(); ++i) {
        // std::cerr << "[DEBUG] " << bucket_start << " " << metadata.at(i).bucket_size << "\n";
        pool.push_task(build_cuckoo_table, &buckets.at(bucket_start), &metadata.at(i));
        bucket_start += metadata.at(i).bucket_size;
    }
    pool.wait_for_tasks();
    if (verbose) std::cerr << "[mphf] cuckoo hashing done\n";
}

void 
mphf::cuckoo_hashing_pim(buckets_t& buckets, buckets_md_t& metadata)
{
    // TODO
}

void 
mphf::build_bucket_type_index(buckets_md_t& metadata)
{
    using namespace iterators;
    assert(metadata.size() == nbuckets);
    // pack offsets (bucket sizes)
    bit::ef::array sequence(member_iterator(metadata.begin(), [](bucket_metadata_t const& bucket) {return bucket.bucket_size;}), metadata.size(), nkeys);

    // pack seeds
    auto seed_extractor = [](bucket_metadata_t const& bucket) {return bucket.seed;};
    std::vector<bucket_seed_t> bucket_seeds(member_iterator(metadata.begin(), seed_extractor), 
                                            member_iterator(metadata.  end(), seed_extractor));
    // build retrieval data-structure
}

//-----------------------------------------------------------------------------

uint32_t 
mphf::get_bucket_seed(std::size_t bucket_index) const
{
    // TODO
}

uint8_t 
mphf::get_key_class(uint64_t key) const
{
    // TODO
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

mphf 
load(std::string const& path)
{
    //TODO
}

} // namespace pimhash