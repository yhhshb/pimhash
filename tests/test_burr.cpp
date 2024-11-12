#include <random>
#include <iostream>
#include <cassert>

#include "../include/ribbon_wrapper.hpp"

int test_burr(std::size_t nkeys) 
{
    std::mt19937 gen(42);
    std::uniform_int_distribution<uint8_t> bool_distrib(0, 1);
    std::uniform_int_distribution<uint8_t> quartet_distrib(0, 3);
    std::uniform_int_distribution<uint8_t> oct_distrib(0, 7);

    typedef std::vector<std::pair<uint64_t, uint8_t>> vec_t;
    ribbon_wrapper::ribbon_wrapper<1, uint64_t, vec_t::iterator> rs1;
    ribbon_wrapper::ribbon_wrapper<2, uint64_t, vec_t::iterator> rs2;
    ribbon_wrapper::ribbon_wrapper<3, uint64_t, vec_t::iterator> rs3;

    vec_t set1, set2, set3;
    for (std::size_t key = 0; key < nkeys; ++key) {
        auto valbool = bool_distrib(gen);
        assert(valbool < 2);
        set1.emplace_back(key, valbool);
        auto valquartet = quartet_distrib(gen);
        assert(valquartet < 4);
        set2.emplace_back(key, valquartet);
        auto valoct = oct_distrib(gen);
        assert(valoct < 8);
        set3.emplace_back(key, valoct);
    }

    rs1.build(set1.begin(), set1.end(), set1.size());
    rs2.build(set2.begin(), set2.end(), set2.size());
    rs3.build(set3.begin(), set3.end(), set3.size());

    for (std::size_t key = 0; key < nkeys; ++key) {
        if (rs1.retrieve(key) != set1.at(key).second) return 1;
        if (rs2.retrieve(key) != set2.at(key).second) return 2;
        if (rs3.retrieve(key) != set3.at(key).second) return 3;
    }
    return 0;
}

int main(int args, char *argv[]) 
{
    for (std::size_t i = 10; i <= 100000000; i *= 10) {
        std::cerr << "trying " << i << " keys...";
        auto err = test_burr(i);
        if (err) std::cerr << "FAIL (" << err << ")\n";
        else std::cerr << "OK\n";
    }
    return 0;
}