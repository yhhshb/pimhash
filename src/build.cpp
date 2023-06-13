#include <string>
#include <iostream>
#include "../bundled/biolib/include/bit_vector.hpp"
#include "../bundled/biolib/include/io.hpp"
#include "../include/pimhash.hpp"
#include "../include/utils.hpp"
#include "../include/build.hpp"

namespace pimhash {

int build_main(const argparse::ArgumentParser& parser)
{
    mphf::options_t opts;
    opts.number_of_keys = parser.get<std::size_t>("-n");
    opts.temporary_directory = parser.get<std::string>("--tmp-dir");
    opts.seed = parser.get<uint64_t>("--seed");
    opts.max_memory = parser.get<std::size_t>("--max-ram");
    opts.verbose = parser.get<bool>("--verbose");

    bool check = parser.get<bool>("--check");
    std::string output_filename = parser.get<std::string>("-o");
    if (opts.verbose) std::cerr << "Arguments parsed\n";

    pimhash::mphf hf(counting_iterator<std::size_t>(0), counting_iterator(opts.number_of_keys), opts);
    if (opts.verbose) std::cerr << "MPHF created\n";

    if (output_filename != "") {
        io::store(hf, output_filename);
        if (opts.verbose) std::cerr << "MPHF stored\n";
        hf = std::move(load(output_filename));
        if (opts.verbose) std::cerr << "MPHF reloaded\n";
    }

    if (check) {
        std::size_t set_bit_count = 0;
        bit::vector<uint64_t> population(opts.number_of_keys);
        for(std::size_t i = 0; i < opts.number_of_keys; ++i) {
            auto idx = hf(i);
            if (population.at(idx)) throw std::runtime_error("[Error] collision");
            population.set(idx);
            ++set_bit_count;
        }
        if (set_bit_count != population.size()) throw std::runtime_error("[Error] the MPHF is not minimal");
        std::cerr << "[Check] everything is fine\n";
    }
    return 0;
}

argparse::ArgumentParser get_parser_build()
{
    argparse::ArgumentParser parser("build");
    parser.add_description("Build a MPHF");
    // parser.add_argument("-o", "--input-filename")
    //     .help("fastx file in input (gzipped or not)");
    parser.add_argument("-o", "--output-filename")
        .help("output MPHF")
        .default_value("");
    parser.add_argument("-n")
        .help("Number of input keys")
        .scan<'u', std::size_t>()
        .required();
    // parser.add_argument("-k")
    //     .help("k-mer length")
    //     .scan<'u', uint16_t>()
    //     .required();
    //     // .default_value(uint16_t(0)); // NOTE: casting to the correct type here is **VERY** important
    // parser.add_argument("-c", "--canonical")
    //     .help("Canonical k-mers")
    //     .implicit_value(true)
    //     .default_value(false);
    parser.add_argument("-d", "--tmp-dir")
        .help("temporary directory")
        .default_value(std::string("."));
    parser.add_argument("-s", "--seed")
        .help("random seed")
        .scan<'i', uint64_t>()
        .default_value(uint64_t(42));
    parser.add_argument("-m", "--max-ram")
        .help("RAM limit (MB)")
        .scan<'d', std::size_t>()
        .default_value(uint64_t(1000));
    parser.add_argument("-C", "--check")
        .help("Check MPHF correctness")
        .implicit_value(true)
        .default_value(false);
    parser.add_argument("-v", "--verbose")
        .help("increase output verbosity")
        .default_value(false)
        .implicit_value(true);

    return parser;
}


} // namespace pimhash