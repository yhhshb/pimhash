#include <limits>
#include <cassert>

extern "C" {
#include "../dpu/cuckoo_builder.h"
}

#include "../bundled/thread-pool/include/BS_thread_pool.hpp"
#include "../bundled/biolib/include/member_iterator.hpp"
#include "../bundled/biolib/include/cumulative_iterator.hpp"
#include "../include/pimhash.hpp"
#include "../dpu/hash_squeezer.h"

#include <unordered_map> // remove in final version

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

cuckoo_opt_t 
mphf::get_light_cuckoo_options() const noexcept
{
    cuckoo_opt_t r;
    r.p1_thr = options.p1 * std::numeric_limits<dpu_size_t>::max();
    r.p2_thr = r.p1_thr + options.p2 * std::numeric_limits<dpu_size_t>::max();
    r.cuckoo_size = 0;
    return r;
}

cuckoo_opt_t 
mphf::get_bucket_cuckoo_options(bucket_metadata_t const& metadata) const
{
    cuckoo_opt_t r = get_light_cuckoo_options();
    auto c = static_cast<std::size_t>(static_cast<double>(metadata.bucket_size) / options.load_factor);
    if (c > std::numeric_limits<bucket_size_t>::max()) throw std::overflow_error("Cuckoo size greater than maximum representable value");
    r.cuckoo_size = c;
    return r;
}

void 
mphf::cuckoo_hashing_cpu_debug(buckets_t& buckets, buckets_md_t& metadata)
{
    std::cerr << "WARNING: Using CPU debug construction (slow)\n"; 
    if (options.verbose) std::cerr << "[mphf] cuckoo hashing on CPU\n";
    std::size_t bucket_start = 0;
    for (std::size_t i = 0; i < metadata.size(); ++i) {
        if (metadata.at(i).assignments == nullptr) {
            metadata[i].assignments = (assignment_t*)calloc(metadata.at(i).bucket_size, sizeof(assignment_t)); // FLAG: ASSIGNMENTS_MALLOC
        }
        int err = try_building_cuckoo_table(&buckets.at(bucket_start), &metadata.at(i), get_bucket_cuckoo_options(metadata.at(i)), uint8_t(options.verbose));
        bucket_start += metadata.at(i).bucket_size;
        if (err) throw std::runtime_error("[Cuckoo CPU (Debug)] One of the DPU threads failed with error code = " + std::to_string(err) + " (bucket " + std::to_string(i) + ")");
    }
    if (options.verbose) std::cerr << "[mphf] cuckoo hashing done\n";
}

void 
mphf::collision_array_cpu_debug(buckets_t& buckets, buckets_md_t& metadata)
{ // generate histogram to see the distribution of seeds when inserting into a simple binary array
    std::cerr << "WARNING: Using exploratory analysis right now\n"; 
    if (options.verbose) std::cerr << "[mphf] try placing keys into binary vector\n";
    std::size_t bucket_start = 0, size_sum = 0;
    std::vector<pilot_t> pilots;
    std::unordered_map<std::size_t, std::size_t> histogram;
    for (std::size_t i = 0; i < metadata.size(); ++i) {
        std::cerr << "Placing keys of bucket " << i << "\n";
        size_sum += metadata.at(i).bucket_size;
        pilots.resize(metadata.at(i).bucket_size, 0);
        int err = try_placing_keys(&buckets.at(bucket_start), &metadata.at(i), pilots.data(), uint8_t(options.verbose));
        if (err) throw std::runtime_error("[Placement CPU (Debug)] One of the DPU threads failed with error code: " + std::to_string(err));
        for (auto pilot : pilots) {
            if(histogram.find(pilot) == histogram.end()) {
                histogram[pilot] = 1;
            } else {
                ++histogram[pilot];
            }
        }
        bucket_start += metadata.at(i).bucket_size;
    }
    if (options.verbose) std::cerr << "[mphf] collision array done\n";
    std::size_t total_elements = 0;
    for (auto p : histogram) {
        total_elements += p.second;
        std::cout << p.first << "," << p.second << "\n";
    }
    assert(total_elements == size_sum);
}

void 
mphf::cuckoo_hashing_cpu(buckets_t& buckets, buckets_md_t& metadata)
{
    if (options.verbose) std::cerr << "[mphf] cuckoo hashing on CPU, hardware concurrency = " << std::thread::hardware_concurrency() << "\n";
    BS::thread_pool pool;
    std::size_t bucket_start = 0;
#ifndef NDEBUG
    std::vector<std::future<int>> exits;
#endif
    for (std::size_t i = 0; i < metadata.size(); ++i) {
        if (metadata.at(i).assignments == nullptr) {
            metadata[i].assignments = (assignment_t*)calloc(metadata.at(i).bucket_size, sizeof(assignment_t)); // FLAG: ASSIGNMENTS_MALLOC
        }
        // std::cerr << "[DEBUG] " << bucket_start << " " << metadata.at(i).bucket_size << "\n";
#ifndef NDEBUG
        exits.push_back(pool.submit(try_building_cuckoo_table, &buckets.at(bucket_start), &metadata.at(i), get_bucket_cuckoo_options(metadata.at(i)), uint8_t(options.verbose)));
#else
        pool.push_task(try_building_cuckoo_table, &buckets.at(bucket_start), &metadata.at(i), uint8_t(options.verbose));
#endif
        bucket_start += metadata.at(i).bucket_size;
    }
#ifndef NDEBUG
    for (auto& e : exits) {
        if (not e.valid()) throw std::runtime_error("Invalid future");
        if (e.get() != SUCCESS) throw std::runtime_error("One of the DPU threads failed");
    }
#else
    pool.wait_for_tasks();
#endif
    if (options.verbose) std::cerr << "[mphf] cuckoo hashing done\n";
}

void 
mphf::collect_bucket_metadata_cpu()
{
    return; /* When using the CPU everything is shared in-place -> nothing to do */
}

void 
mphf::cuckoo_hashing_pim(buckets_t& buckets, buckets_md_t& metadata)
{
    // TODO
}

void 
mphf::collect_bucket_metadata_pim()
{
    // TODO
}

void 
mphf::build_bucket_type_index(buckets_t const& buckets, buckets_md_t& metadata)
{
    using namespace iterators;
    assert(metadata.size() == nbuckets);
    { // pack offsets (bucket sizes)
        auto size_itr = member_iterator(metadata.begin(), [](bucket_metadata_t const& bucket) {return bucket.bucket_size;});
        auto citr = cumulative_iterator<decltype(size_itr), std::size_t>(size_itr);
        sizes = sizes_vector_t(citr, metadata.size(), options.number_of_keys);
    }
    { // pack squeeze seeds
        std::size_t squeeze_sum = 0;
        for (auto const& b : metadata) squeeze_sum += b.squeeze_seed; // compute squeeze buckets sum
        auto squeeze_itr = member_iterator(metadata.begin(), [](bucket_metadata_t const& bucket) {return bucket.squeeze_seed;});
        auto citr = cumulative_iterator<decltype(squeeze_itr), std::size_t>(squeeze_itr);
        squeeze_seeds = squeeze_seeds_vector_t(citr, metadata.size(), squeeze_sum); // FIXME RLE instead ?
    }
    { // pack placement seeds
        auto placement_seed_extractor = [](bucket_metadata_t const& bucket) {return bucket.seed;};
        placement_seeds = placement_seeds_vector_t (
            member_iterator(metadata.begin(), placement_seed_extractor), 
            member_iterator(metadata.end(), placement_seed_extractor)
        );
    }
    // build retrieval data-structures
    auto [count1, count2, count3] = count_hashes_by_type(buckets, metadata);
    metadata_iterator itr1_begin(*this, buckets, metadata, 1);
    metadata_iterator itr1_end(buckets, metadata, 1);
    metadata_iterator itr2_begin(*this, buckets, metadata, 2);
    metadata_iterator itr2_end(buckets, metadata, 2);
    metadata_iterator itr3_begin(*this, buckets, metadata, 3);
    metadata_iterator itr3_end(buckets, metadata, 3);
    rs1.build(itr1_begin, itr1_end, count1);
    rs2.build(itr2_begin, itr2_end, count2);
    rs3.build(itr3_begin, itr3_end, count3);

    for (auto bucket_metadata : metadata) { // dealloc
        if (bucket_metadata.assignments != nullptr) free(bucket_metadata.assignments); // ASSIGNMENTS_DEALLOC
    }
    // TODO (analyze output data)
}

std::tuple<std::size_t, std::size_t, std::size_t>
mphf::count_hashes_by_type(buckets_t const& buckets, buckets_md_t const& metadata)
{

}

//-----------------------------------------------------------------------------

bucket_seed_t 
mphf::get_bucket_seed(std::size_t bucket_index) const
{
    return placement_seeds.at(bucket_index);
}

// uint8_t 
// mphf::get_key_class(uint64_t key, bucket_seed_t bucket_seed) const
// {
//     void* key_view = reinterpret_cast<void*>(&key);
//     return pengyhash32(key_view, sizeof(key), bucket_seed) % 3 + 1; // class 1, 2 or 3 --> (2, 4, 8) hash functions
// }

uint64_t 
mphf::get_local_offset(uint8_t key_class, uint32_t bucket_seed) const
{
    // compute cuckoo placement
    // auto bucket_size = 
}

uint64_t 
mphf::get_global_offset(uint64_t bucket_index) const
{
    return sizes.diff_at(bucket_index);
}

mphf&&
load(std::string const& path)
{
    //TODO
}

mphf::metadata_iterator::metadata_iterator(buckets_t const& buckets, buckets_md_t const& metadata, uint8_t type)
    : mbuckets(buckets), mmetadata(metadata), mtype(type), midx(buckets.size()), bssum(0), bmidx(std::numeric_limits<decltype(bmidx)>::max())
{}

mphf::metadata_iterator::metadata_iterator(mphf const& parent, buckets_t const& buckets, buckets_md_t const& metadata, uint8_t type)
    : mbuckets(buckets), mmetadata(metadata), mtype(type), midx(0), bssum(0), bmidx(std::numeric_limits<decltype(bmidx)>::max())
{
    if (mtype > 3) throw std::runtime_error("[metadata iterator] Emplacements with more than 8 choices are not supported");
    if (midx > buckets.size()) throw std::out_of_range("[metadata iterator] Index out of range");
    update_bucket_index();
    bucket_options = parent.get_light_cuckoo_options();
}

mphf::metadata_iterator::value_type 
mphf::metadata_iterator::operator*() const
{
    std::size_t index_inside_bucket = mmetadata.at(bmidx).bucket_size - (bmidx - midx);
    return std::make_pair(mbuckets.at(midx), mmetadata.at(bmidx).assignments[index_inside_bucket]);
}

mphf::metadata_iterator const& 
mphf::metadata_iterator::operator++()
{
    ++midx;
    if (midx < mbuckets.size()) {
        update_bucket_index();
        while (get_key_class(get_squeezed_hash(mbuckets.at(midx), mmetadata.at(bmidx).squeeze_seed), &bucket_options) != mtype) {
            ++midx;
            update_bucket_index();
        }
    }
    return *this;
}

mphf::metadata_iterator
mphf::metadata_iterator::operator++(int)
{
    auto res = *this;
    operator++();
    return res;
}

void
mphf::metadata_iterator::update_bucket_index()
{
    if (midx >= bssum) {
        ++bmidx; 
        bssum += mmetadata.at(bmidx).bucket_size;
    }
}

} // namespace pimhash