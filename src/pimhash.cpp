#include <limits>
#include <cassert>
#include "../include/pimhash.hpp"
#include "../bundled/thread-pool/include/BS_thread_pool.hpp"
extern "C" {
#include "../dpu/cuckoo_builder.h"
}

namespace pimhash {

void 
mphf::cuckoo_hashing_cpu(std::vector<hash_t>& buckets, std::vector<bucket_metadata_t>& metadata)
{
    BS::thread_pool pool;
    std::size_t bucket_start = 0;
    for (std::size_t i = 0; i < buckets.size(); ++i) {
        pool.push_task(build_cuckoo_table, &buckets.at(bucket_start), metadata.at(i).bucket_size);
        bucket_start += metadata.at(i).bucket_size;
    }
    pool.wait_for_tasks();
}

void 
mphf::cuckoo_hashing_pim(std::vector<hash_t>& buckets, std::vector<bucket_metadata_t>& metadata)
{
    // TODO
}

void 
mphf::build_bucket_type_index(std::vector<bucket_metadata_t>& metadata)
{
    // TODO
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