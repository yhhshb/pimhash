#include <new> // for std::bad_alloc
#include <limits>
#include <format>
#include <cassert>

#include <dpu>

extern "C" {
#include "../dpu/cuckoo_builder.h"
#include "../dpu/hash_squeezer.h"
}

#include <member_iterator.hpp>
#include <cumulative_iterator.hpp>
#include <external_memory_vector.hpp>
#include <logtools.hpp>

#include "../bundled/thread-pool/include/BS_thread_pool.hpp"
#include "../include/pimhash.hpp"
#include "../include/utils.hpp"

#include <unordered_map> // remove in final version

namespace pimhash {

void 
mphf::space_breakdown(std::ostream& os) const
{
    logging_tools::libra scale;
    scale.visit(nbuckets);
    scale.visit(options);
    auto info_size = scale.get_byte_size();
    scale.reset();
    scale.visit(placement_seeds);
    auto pls_size = scale.get_byte_size();
    scale.reset();
    scale.visit(sizes);
    auto sizes_size = scale.get_byte_size();
    scale.reset();
    scale.visit(squeeze_seeds);
    auto sqs_size = scale.get_byte_size();
    scale.reset();
    scale.visit(remap_free);
    auto remap_size = scale.get_byte_size();
    scale.reset();
    os << "option size = " << info_size << " Bytes\n";
    os << "placement seeds size = " << pls_size << " Bytes\n";
    os << "cuckoo sizes size = " << sizes_size << " Bytes\n";
    os << "squeeze seeds size = " << sqs_size << " Bytes\n";
    os << "remapping size = " << remap_size << " Bytes\n";
    os << "size of BuRR for 1-bit values = " << rs1.size() << " Bytes\n";
    os << "size of BuRR for 2-bit values = " << rs2.size() << " Bytes\n";
    os << "size of BuRR for 3-bit values = " << rs3.size() << " Bytes\n";
    auto sum_bytes = 
        info_size + 
        pls_size + 
        sizes_size + 
        sqs_size + 
        rs1.size() + 
        rs2.size() + 
        rs3.size();
    os << "size of PHF: " << static_cast<double>(8 * sum_bytes) / options.number_of_keys << " bits/key\n";
    sum_bytes += remap_size;
    os << "size of MPHF: " << static_cast<double>(8 * sum_bytes) / options.number_of_keys << " bits/key\n";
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
mphf::get_bucket_cuckoo_options(const bucket_size_t bucket_size) const
{
    cuckoo_opt_t r = get_light_cuckoo_options();
    auto c = static_cast<std::size_t>(static_cast<double>(bucket_size) / options.load_factor);
    if (c > MAX_BUCKET_SIZE - 4) throw std::overflow_error("Cuckoo size greater than maximum representable value");
    r.cuckoo_size = c;
    r.bucket_size = bucket_size;
    return r;
}

mphf::squeezed_bucket_t 
mphf::squeeze_buckets(buckets_t const& buckets, buckets_md_t& metadata, std::size_t nthreads)
{
    // if (options.verbose > 0) std::cerr << "[MPHF] squeezing hashes...";
    std::size_t bucket_start = 0;
    std::vector<dpu_hash_t> squeezed_buckets;
    squeezed_buckets.resize(buckets.size());
    BS::thread_pool pool(nthreads);
#ifndef NDEBUG
    std::vector<std::future<int>> exits;
#endif
    for (std::size_t i = 0; i < metadata.size(); ++i) {
#ifndef NDEBUG
        exits.push_back(pool.submit(squeeze_hashes, &buckets.at(bucket_start), metadata.at(i).bucket_size, &metadata.at(i).squeeze_seed, &squeezed_buckets[bucket_start]));
#else
        pool.push_task(squeeze_hashes, &buckets.at(bucket_start), metadata.at(i).bucket_size, &metadata.at(i).squeeze_seed, &squeezed_buckets[bucket_start])
#endif
        bucket_start += metadata.at(i).bucket_size;
    }
    // if (options.verbose > 0) std::cerr << "DONE\n";
    return squeezed_buckets;
}

void 
mphf::cuckoo_hashing_cpu(buckets_t& buckets, buckets_md_t& metadata, const std::size_t nthreads)
{
    if (options.verbose > 0) std::cerr << "[MPHF] cuckoo hashing...";
    std::size_t bucket_start = 0;
    auto squeezed_buckets = squeeze_buckets(buckets, metadata, nthreads);
    BS::thread_pool pool(nthreads);
#ifndef NDEBUG
    std::vector<std::future<int>> exits;
#endif
    for (std::size_t i = 0; i < metadata.size(); ++i) {
        if (metadata.at(i).assignments == nullptr) {
            metadata[i].assignments = (assignment_t*)calloc(metadata.at(i).bucket_size, sizeof(assignment_t)); // FLAG: ASSIGNMENTS_MALLOC
            if (metadata.at(i).assignments == nullptr) throw std::bad_alloc();
        }
#ifndef NDEBUG
        exits.push_back(pool.submit(try_building_cuckoo_table, &squeezed_buckets.at(bucket_start), &metadata.at(i), get_bucket_cuckoo_options(metadata.at(i).bucket_size), uint8_t(options.verbose)));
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
    if (options.verbose > 0) std::cerr << "DONE\n";
}

void 
mphf::collect_bucket_metadata_cpu() const noexcept
{
    /* When using the CPU everything is shared in-place -> nothing to do */
    if (options.verbose > 0) std::cerr << "[MPHF] retrieving metadata...DONE\n";
} 

void 
mphf::cuckoo_hashing_pim(buckets_t& buckets, buckets_md_t& metadata, std::size_t max_bucket_size, std::size_t number_of_dpus)
{
    auto roundup = [](std::size_t n, std::size_t unit) {
        if (unit == 0) return n;
        unsigned long remainder = n % unit;
        if (remainder == 0) return n;
        return n + unit - remainder;
    };
    struct dpu_set_t dpu_set, dpu_itr;
    uint32_t ndpus, dpu_idx;
    bool done, fault;
    assert(number_of_dpus < std::numeric_limits<uint32_t>::max());
    if (options.verbose > 0) std::cerr << "[MPHF] cuckoo hashing...";
    ndpus = static_cast<uint32_t>(number_of_dpus);
    std::size_t nchunks = buckets.size() / ndpus + (buckets.size() % ndpus == 0 ? 0 : 1);
    // we need a buffer since buckets have different sizes and we are forced to download with the maximum possible size
    // +4 is because we pack the seed used for construction at the end of assignments
    const std::size_t assignment_transfer_size = roundup((max_bucket_size + 4), 8);
    std::vector<assignment_t> assignment_buffer;
    assignment_buffer.resize(assignment_transfer_size * ndpus);
    std::size_t bucket_start = 0;
    std::size_t j = 0; // we need to remember where we were at when we charge consecutive chunks
    std::vector<cuckoo_opt_t> cuckoo_option_buffer;
    cuckoo_option_buffer.reserve(metadata.size() + 1);
    for (auto const& meta : metadata) cuckoo_option_buffer.push_back(get_bucket_cuckoo_options(meta.bucket_size));
    auto squeezed_buckets = squeeze_buckets(buckets, metadata, std::thread::hardware_concurrency());
    for (std::size_t i = 0; i < nchunks; ++i) {
        DPU_ASSERT(dpu_alloc(ndpus, NULL, &dpu_set)); // "backend=simulator" instead of NULL for explicit simulator use
        DPU_ASSERT(dpu_load(dpu_set, options.dpu_binary.c_str(), NULL));
        DPU_ASSERT(dpu_get_nr_dpus(dpu_set, &ndpus));
        if (ndpus != number_of_dpus) throw std::runtime_error("Unable to allocate the required number of DPUs");
        if (options.verbose > 1) std::cerr << "\tLoading data to DPUs...";
        DPU_FOREACH(dpu_set, dpu_itr, dpu_idx) {
            DPU_ASSERT(dpu_prepare_xfer(dpu_itr, &squeezed_buckets[bucket_start]));
            bucket_start += metadata.at(j).bucket_size;
            ++j;
        }
        DPU_ASSERT(dpu_push_xfer(
            dpu_set,
            DPU_XFER_TO_DPU,
            "bucket",
            0,
            roundup(sizeof(dpu_hash_t) * max_bucket_size, 8),
            DPU_XFER_ASYNC
        ));
        if (options.verbose > 1) std::cerr << "DONE\n";
        if (options.verbose > 1) std::cerr << "\tLoading bucket options...";
        DPU_FOREACH(dpu_set, dpu_itr, dpu_idx) {
            DPU_ASSERT(dpu_prepare_xfer(dpu_itr, &cuckoo_option_buffer[i * ndpus + dpu_idx]));
        }
        DPU_ASSERT(dpu_push_xfer(
            dpu_set,
            DPU_XFER_TO_DPU,
            "cuckoo_opts",
            0,
            roundup(sizeof(cuckoo_opt_t), 8),
            DPU_XFER_ASYNC
        ));
        if (options.verbose > 1) std::cerr << "DONE\n";

        if (options.verbose > 1) std::cerr << "\tStart DPUs asynchronously\n";
        DPU_ASSERT(dpu_launch(dpu_set, DPU_ASYNCHRONOUS));
        // Do other stuff on the CPU..

        if (options.verbose > 1) std::cerr << "\tWaiting for DPU programs...";
        DPU_ASSERT(dpu_sync(dpu_set));
        DPU_ASSERT(dpu_status(dpu_set, &done, &fault));
        if (!done) std::runtime_error("[cuckoo_hashing_pim] The DPUs are not done yet, yet we continued\n");
        if (fault) std::runtime_error("[cuckoo_hashing_pim] One or more DPUs failed\n");
        if (options.verbose > 1)  std::cerr << "DONE!\n";

        if (options.verbose > 1) std::cerr << "\tRetrieving results...";
        // DPU_FOREACH(dpu_set, dpu_itr, dpu_idx) {
        //     DPU_ASSERT(dpu_prepare_xfer(dpu_itr, &metadata[i * ndpus + dpu_idx].squeeze_seed));
        // }
        // DPU_ASSERT(dpu_push_xfer(
        //     dpu_set,
        //     DPU_XFER_FROM_DPU,
        //     "squeeze_seed",
        //     0,
        //     roundup(sizeof(bucket_seed_t), 8),
        //     DPU_XFER_ASYNC
        // ));
        DPU_FOREACH(dpu_set, dpu_itr, dpu_idx) {
            DPU_ASSERT(dpu_prepare_xfer(dpu_itr, &assignment_buffer[dpu_idx * assignment_transfer_size]));
        }
        DPU_ASSERT(dpu_push_xfer(
            dpu_set,
            DPU_XFER_FROM_DPU,
            "assignments",
            0,
            assignment_transfer_size,
            DPU_XFER_ASYNC
        ));
        DPU_ASSERT(dpu_sync(dpu_set));
        if (options.verbose > 1) std::cerr << "DONE!\n";
        /* Copy from buffer to metadata */
        for (std::size_t i = 0; i < ndpus; ++i) {
            assignment_t* assignment_start = &assignment_buffer[i * assignment_transfer_size];
            auto check = memcpy(metadata.at(j).assignments, assignment_start, metadata.at(j).bucket_size);
            if (check != metadata.at(j).assignments) throw std::runtime_error("Error while copying assignments from buffer to metadata");
            metadata.at(j).seed = *reinterpret_cast<bucket_seed_t*>(assignment_start + metadata.at(j).bucket_size); // starting position of the packed squeeze_seed
        }
        /* Logging */
        if (options.verbose > 2) {
            DPU_FOREACH(dpu_set, dpu_itr) {
                dpu_log_read(dpu_itr, stderr);
            }
        }

        DPU_ASSERT(dpu_free(dpu_set));
    }
    if (options.verbose > 0) std::cerr << "DONE\n";
}

void 
mphf::collect_bucket_metadata_pim()
{
    if (options.verbose > 0) std::cerr << "[MPHF] retrieving metadata...";
    if (options.verbose > 0) std::cerr << "DONE\n";
}

void 
mphf::build_bucket_type_index(buckets_t const&& buckets, buckets_md_t&& metadata, std::string const& tmp_dir)
{
    using namespace iterators;
    if (options.verbose > 0) std::cerr << "[MPHF] building retrieval data structures for hash function choices...";
    assert(metadata.size() == nbuckets);
    { // pack offsets (bucket sizes)
        auto size_itr = member_iterator(metadata.begin(), [&](bucket_metadata_t const& bucket) {return get_bucket_cuckoo_options(bucket.bucket_size).cuckoo_size;});
        auto citr = cumulative_iterator<decltype(size_itr), std::size_t>(size_itr);
        sizes = sizes_vector_t(citr, metadata.size());
        if (options.verbose > 1) std::cerr << "\n\tcuckoo sizes compressed using Elias-Fano\n";
    }
    { // pack squeeze seeds
        std::size_t squeeze_sum = 0;
        for (auto const& b : metadata) squeeze_sum += b.squeeze_seed; // compute squeeze buckets sum
        auto squeeze_itr = member_iterator(metadata.begin(), [](bucket_metadata_t const& bucket) {return bucket.squeeze_seed;});
        auto citr = cumulative_iterator<decltype(squeeze_itr), std::size_t>(squeeze_itr);
        squeeze_seeds = squeeze_seeds_vector_t(citr, metadata.size(), squeeze_sum); // FIXME RLE instead ?
        if (options.verbose > 1) std::cerr << "\tseeds used for hash squeezing compressed using Elias-Fano\n";
    }
    { // pack placement seeds
        auto placement_seed_extractor = [](bucket_metadata_t const& bucket) {return bucket.seed;};
        placement_seeds = placement_seeds_vector_t (
            member_iterator(metadata.begin(), placement_seed_extractor), 
            member_iterator(metadata.end(), placement_seed_extractor)
        );
        if (options.verbose > 1) std::cerr << "\tbucket seeds are now bit-packed\n";
    }
    { // build retrieval data-structures
        emem::external_memory_vector<hash_assignment_pair_t, false> b1(4000000, tmp_dir, get_random_name("BuRR_2bits_", 20));
        emem::external_memory_vector<hash_assignment_pair_t, false> b2(4000000, tmp_dir, get_random_name("BuRR_4bits_", 20));
        emem::external_memory_vector<hash_assignment_pair_t, false> b3(4000000, tmp_dir, get_random_name("BuRR_8bits_", 20));
        const auto probs = get_light_cuckoo_options();
        std::size_t bucket_offset = 0; // cumulative index
        for (auto meta : metadata) {
            for (std::size_t i = 0; i < meta.bucket_size; ++i) {
                auto hval = buckets.at(bucket_offset + i);
                auto type = get_key_class(get_squeezed_hash(hval, meta.squeeze_seed), &probs);
                // auto mask = ((static_cast<std::size_t>(1) << type) - 1); // 
                switch(type) {
                    case 1: 
                        b1.push_back(std::make_pair(hval, meta.assignments[i] & 0x01));
                        break;
                    case 2: 
                        b2.push_back(std::make_pair(hval, meta.assignments[i] & 0x03));
                        break;
                    case 3: 
                        b3.push_back(std::make_pair(hval, meta.assignments[i] & 0x07));
                        break;
                    default:
                        throw std::runtime_error("[build_bucket_type_index] Unrecognized hash type");
                }
            }
            bucket_offset += meta.bucket_size;
        }
        retrieval_input_t input; // IMPROVE Loading BuRR inputs into memory because BuRR does not support streaming
        input.clear();
        input.insert(input.end(), b1.cbegin(), b1.cend());
        rs1.build(input.begin(), input.end(), input.size());
        if (options.verbose > 1) std::cerr << "\t1-bit BuRR done: " << static_cast<float>(8*rs1.size()) / b1.size() <<" bits/element\n";
        input.clear();
        input.insert(input.end(), b2.cbegin(), b2.cend());
        rs2.build(input.begin(), input.end(), input.size());
        if (options.verbose > 1) std::cerr << "\t2-bit BuRR done: " << static_cast<float>(8*rs2.size()) / b2.size() <<" bits/element\n";
        input.clear();
        input.insert(input.end(), b3.cbegin(), b3.cend());
        rs3.build(input.begin(), input.end(), input.size());
        if (options.verbose > 1) std::cerr << "\t3-bit BuRR done: " << static_cast<float>(8*rs3.size()) / (b3.size() == 0 ? 1 : b3.size()) <<" bits/element\n";
#ifndef NDEBUG
        for (auto itr = b1.cbegin(); itr != b1.cend(); ++itr) {
            assert((*itr).second == rs1.retrieve((*itr).first));
        }
        for (auto itr = b2.cbegin(); itr != b2.cend(); ++itr) {
            assert((*itr).second == rs2.retrieve((*itr).first));
        }
        for (auto itr = b3.cbegin(); itr != b3.cend(); ++itr) {
            assert((*itr).second == rs3.retrieve((*itr).first));
        }
#endif
    }

    for (auto bucket_metadata : metadata) { // dealloc
        if (bucket_metadata.assignments != nullptr) free(bucket_metadata.assignments); // ASSIGNMENTS_DEALLOC
    }
    if (options.verbose > 0) std::cerr << "DONE\n";
}

bucket_seed_t 
mphf::get_bucket_seed(const std::size_t bucket_index) const
{
    return placement_seeds.at(bucket_index);
}

bucket_seed_t 
mphf::get_bucket_squeeze_seed(const std::size_t bucket_index) const
{
    const auto r = squeeze_seeds.diff_at(bucket_index);
    assert(r < std::numeric_limits<bucket_seed_t>::max());
    return r;
}

std::size_t 
mphf::get_local_offset(const std::size_t bucket_index, const host_hash_t host_hash) const
{
    // compute cuckoo placement
    const auto bucket_seed = get_bucket_seed(bucket_index);
    const auto squeeze_seed = get_bucket_squeeze_seed(bucket_index);
    const auto cuckoo_options = get_light_cuckoo_options(); // this is not needed anymore, since the cuckoo sizes are stored in sizes
    const auto squeezed_hash = get_squeezed_hash(host_hash, squeeze_seed);
    const auto key_class = get_key_class(squeezed_hash, &cuckoo_options);
    assignment_t hash_function_idx;
    switch(key_class) {
        case 1: 
            hash_function_idx = rs1.retrieve(host_hash);
            break;
        case 2: 
            hash_function_idx = rs2.retrieve(host_hash);
            break;
        case 3: 
            hash_function_idx = rs3.retrieve(host_hash);
            break;
        default:
            throw std::runtime_error("[get_local_offset] Unrecognized hash type");
    }
    const auto dpu_hash = pengyhash32(&squeezed_hash, sizeof(dpu_hash_t), bucket_seed + hash_function_idx); 
    const auto idx = ((uint64_t)dpu_hash * sizes.diff_at(bucket_index)) >> 32;
    return idx;
}

std::size_t 
mphf::get_global_offset(const std::size_t bucket_index) const
{
    if (bucket_index != 0) return sizes.at(bucket_index - 1); // not diff_at since we want the cumulative sum
    return 0;
}

void 
mphf::save(std::string const& path) // BuRR does not support visit
{
    std::ofstream os(path, std::ios::binary);
    io::saver saver(os);

    io::basic_store(nbuckets, os);
    io::basic_store(placement_seeds, os);
    options.visit(saver);
    sizes.visit(saver);
    squeeze_seeds.visit(saver);
    remap_free.visit(saver);
    rs1.store(os);
    rs2.store(os);
    rs3.store(os);
}

mphf::mphf() {} // private default constructor for load function

mphf
load(std::string const& path) // BuRR does not support visit
{
    mphf hf;
    std::ifstream is(path, std::ios::binary);
    io::loader loader(is);

    io::basic_load(is, hf.nbuckets);
    io::basic_load(is, hf.placement_seeds);
    hf.options.visit(loader);
    hf.sizes.visit(loader);
    hf.squeeze_seeds.visit(loader);
    hf.remap_free.visit(loader);
    hf.rs1.load(is);
    hf.rs2.load(is);
    hf.rs3.load(is);
    return hf;
}

// Debugging ---------------------------------------------------------------------------------------------------------

void 
mphf::print_bucket(buckets_t const& buckets, const std::size_t start_idx, const std::size_t stop_idx) const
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

// void 
// mphf::cuckoo_hashing_cpu_debug(buckets_t& buckets, buckets_md_t& metadata)
// {
//     std::cerr << "WARNING: Using CPU debug construction (slow)\n"; 
//     if (options.verbose > 1) std::cerr << "[mphf] cuckoo hashing on CPU\n";
//     std::size_t bucket_start = 0;
//     for (std::size_t i = 0; i < metadata.size(); ++i) {
//         if (metadata.at(i).assignments == nullptr) {
//             metadata[i].assignments = (assignment_t*)calloc(metadata.at(i).bucket_size, sizeof(assignment_t)); // FLAG: ASSIGNMENTS_MALLOC
//         }
//         int err = try_building_cuckoo_table(&buckets.at(bucket_start), &metadata.at(i), get_bucket_cuckoo_options(metadata.at(i).bucket_size), uint8_t(options.verbose));
//         bucket_start += metadata.at(i).bucket_size;
//         if (err) throw std::runtime_error("[Cuckoo CPU (Debug)] One of the DPU threads failed with error code = " + std::to_string(err) + " (bucket " + std::to_string(i) + ")");
//     }
//     if (options.verbose > 0) std::cerr << "[mphf] cuckoo hashing done\n";
// }

// void 
// mphf::collision_array_cpu_debug(buckets_t& buckets, buckets_md_t& metadata)
// { // generate histogram to see the distribution of seeds when inserting into a simple binary array
//     std::cerr << "WARNING: Using exploratory analysis right now\n"; 
//     if (options.verbose > 1) std::cerr << "[mphf] try placing keys into binary vector\n";
//     std::size_t bucket_start = 0, size_sum = 0;
//     std::vector<pilot_t> pilots;
//     std::unordered_map<std::size_t, std::size_t> histogram;
//     for (std::size_t i = 0; i < metadata.size(); ++i) {
//         std::cerr << "Placing keys of bucket " << i << "\n";
//         size_sum += metadata.at(i).bucket_size;
//         pilots.resize(metadata.at(i).bucket_size, 0);
//         int err = try_placing_keys(&buckets.at(bucket_start), &metadata.at(i), pilots.data(), uint8_t(options.verbose));
//         if (err) throw std::runtime_error("[Placement CPU (Debug)] One of the DPU threads failed with error code: " + std::to_string(err));
//         for (auto pilot : pilots) {
//             if(histogram.find(pilot) == histogram.end()) {
//                 histogram[pilot] = 1;
//             } else {
//                 ++histogram[pilot];
//             }
//         }
//         bucket_start += metadata.at(i).bucket_size;
//     }
//     if (options.verbose > 0) std::cerr << "[mphf] collision array done\n";
//     std::size_t total_elements = 0;
//     for (auto p : histogram) {
//         total_elements += p.second;
//         std::cout << p.first << "," << p.second << "\n";
//     }
//     assert(total_elements == size_sum);
// }

// bool operator==(mphf const& a, mphf const& b)
// {
//     bool same_options = a.options == b.options;
//     bool same_sizes = a.sizes == b.sizes;
//     bool same_sqs = a.squeeze_seeds == b.squeeze_seeds;
//     bool same_pls = a.placement_seeds == b.placement_seeds;
//     bool same_remap = a.remap_free == b.remap_free;
//     // bool same_r1 = a.rs1 == b.rs1;
//     // bool same_r2 = a.rs2 == b.rs2;
//     // bool same_r3 = a.rs3 == b.rs3;
//     return same_options and same_sizes and same_sqs and same_pls and same_remap; // and same_r1 and same_r2 and same_r3;
// }

} // namespace pimhash



/*
std::array<std::size_t, 3>
mphf::count_hashes_by_type(buckets_t const& buckets, buckets_md_t const& metadata)
{
    const auto probs = get_light_cuckoo_options();
    std::array<std::size_t, 3> counts;
    std::size_t bucket_offset;
    counts[0] = counts[1] = counts[2] = 0;
    bucket_offset = 0; // cumulative index
    for (auto meta : metadata) {
        for (std::size_t i = 0; i < meta.bucket_size; ++i) {
            ++counts[get_key_class(get_squeezed_hash(buckets.at(bucket_offset + i), meta.squeeze_seed), &probs) - 1];
        }
    }
    return counts;
}

mphf::metadata_iterator::metadata_iterator(buckets_t const& buckets, buckets_md_t const& metadata, uint8_t type, std::size_t size)
    : mbuckets(buckets), mmetadata(metadata), mtype(type), midx(buckets.size()), bssum(size), bmidx(std::numeric_limits<decltype(bmidx)>::max())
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
*/