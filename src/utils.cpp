#include "../include/utils.hpp"
#include <random>


std::string get_random_name(std::string prefix, std::size_t nrandom_chars)
{
    std::random_device rd;  // a seed source for the random number engine
    std::mt19937 gen(rd()); // mersenne_twister_engine seeded with rd()
    std::uniform_int_distribution<std::size_t> distrib(0, 61);
    for (std::size_t i = 0; i < nrandom_chars; ++i) {
        auto n = distrib(gen);
        if (n < 10) prefix.append(std::to_string(n));
        else if (n < 36) prefix.push_back(static_cast<char>(65 + (n - 10)));
        else if (n < 62) prefix.push_back(static_cast<char>(97 + (n - 36)));
        else throw std::out_of_range("[het_random_name] Letter code out of bounds");
    }
    return prefix;
}