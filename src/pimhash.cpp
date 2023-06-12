#include "../include/pimhash.hpp"

namespace pimhash {

mphf 
load(std::string const& path)
{
    //TODO
}

void 
mphf::cuckoo_hashing(std::vector<bucket_t>& buckets)
{
    // TODO
}

void 
mphf::collect_bucket_metadata()
{
    // TODO
}

void 
mphf::build_bucket_type_index()
{
    // TODO
}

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
    //
}



} // namespace pimhash