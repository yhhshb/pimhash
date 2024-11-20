#include <string>
#include <iostream>

#include <counting_iterator.hpp>
#include <bit_vector.hpp>

#include "../include/pimhash.hpp"
#include "../include/build.hpp"

namespace pimhash {

int build_main(const argparse::ArgumentParser& parser)
{
    using namespace iterators;
    mphf::options_t opts;
    opts.dpu_binary = parser.get<std::string>("--executable");
    opts.number_of_keys = parser.get<std::size_t>("-n");
    opts.bucket_size = parser.get<bucket_size_t>("--bucket-size");
    opts.seed = parser.get<uint64_t>("--seed");
    opts.load_factor = parser.get<double>("--load-factor");
    opts.p1 = parser.get<double>("--p1");
    opts.p2 = parser.get<double>("--p2");
    opts.verbose = parser.get<std::size_t>("--verbose");

    std::size_t threads = parser.get<std::size_t>("--threads");
    std::size_t max_memory = parser.get<std::size_t>("--max-ram");
    std::string temporary_directory = parser.get<std::string>("--tmp-dir");
    bool check = parser.get<bool>("--check");
    std::string output_filename = parser.get<std::string>("-o");
    if (opts.verbose > 2) std::cerr << "Arguments parsed\n";

    pimhash::mphf hf(opts, counting_iterator<std::size_t>(0), counting_iterator(opts.number_of_keys), threads, max_memory, temporary_directory);
    if (opts.verbose > 2) std::cerr << "MPHF created\n";

    if (output_filename != "") {
        hf.save(output_filename);
        if (opts.verbose > 2) std::cerr << "MPHF stored\n";
        if (check) {
            auto hf = pimhash::load(output_filename);
            if (opts.verbose > 2) std::cerr << "MPHF reloaded\n";
        }
    }

    if (check) {
        std::cerr << "[Check] checking perfection and minimality of the function...";
        std::size_t set_bit_count = 0;
        bit::vector<uint64_t> population(opts.number_of_keys);
        for(std::size_t i = 0; i < opts.number_of_keys; ++i) {
            auto idx = hf(i);
            if (population.at(idx)) throw std::runtime_error("[Check] collision");
            population.set(idx);
            ++set_bit_count;
        }
        if (set_bit_count != population.size()) throw std::runtime_error("FAIL");
        std::cerr << "OK\n";
    }
    hf.space_breakdown(std::cerr);
    return 0;
}

argparse::ArgumentParser get_parser_build()
{
    argparse::ArgumentParser parser("build");
    parser.add_description("Build a MPHF");
    parser.add_argument("-e", "--executable")
        .help("DPU executable to load [cuckoo_builder]")
        .default_value(std::string("cuckoo_builder"));
    parser.add_argument("-o", "--output-filename")
        .help("output MPHF")
        .default_value("");
    parser.add_argument("-n")
        .help("number of input keys")
        .scan<'u', std::size_t>()
        .required();
    parser.add_argument("-l", "--load-factor")
        .help("load factor")
        .scan<'f', double>()
        .default_value(double(0.9));
    parser.add_argument("-p", "--p1")
        .help("first threshold")
        .scan<'f', double>()
        .default_value(double(0.5));
    parser.add_argument("-P", "--p2")
        .help("second threshold")
        .scan<'f', double>()
        .default_value(double(0.25));
    parser.add_argument("-b", "--bucket-size")
        .help("expected bucket size")
        .scan<'u', bucket_size_t>()
        .default_value(bucket_size_t(5000));
    parser.add_argument("-s", "--seed")
        .help("random seed")
        .scan<'i', uint64_t>()
        .default_value(uint64_t(42));
    parser.add_argument("-d", "--tmp-dir")
        .help("temporary directory")
        .default_value(std::string("."));
    parser.add_argument("-t", "--threads")
        .help("number of threads [1]")
        .scan<'u', std::size_t>()
        .default_value(std::size_t(1));
    parser.add_argument("-m", "--max-ram")
        .help("RAM limit (MB)")
        .scan<'u', std::size_t>()
        .default_value(std::size_t(1000));
    parser.add_argument("-C", "--check")
        .help("check MPHF correctness")
        .implicit_value(true)
        .default_value(false);
    parser.add_argument("-v", "--verbose")
        .help("increase output verbosity")
        .scan<'u', std::size_t>()
        .default_value(static_cast<std::size_t>(0));
    return parser;
}

// if (check) { // check counting iterator
//     if (opts.verbose) std::cerr << "[Check] checking counting iterator\n";
//     std::size_t tmp_size = 1000;
//     std::vector<std::size_t> tmp(counting_iterator<std::size_t>(0), counting_iterator<std::size_t>(tmp_size));
//     std::sort(tmp.begin(), tmp.end());
//     auto it = std::adjacent_find(tmp.begin(), tmp.end());
//     if (it != tmp.end() || tmp.front() != 0 || tmp.back() != tmp_size - 1) throw std::runtime_error("counting iterator error\n");
//     if (opts.verbose) std::cerr << "[Check] counting iterator OK\n";
    // }

} // namespace pimhash