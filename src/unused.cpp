
#include "../bundled/biolib/include/bit_operations.hpp"
// #include <nmmintrin.h>
#include "../bundled/BuRR/include/ribbon.hpp"

// TODO: port it to DPU (find a way to check for collisions efficiently)
/*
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
} */


int main()
{
    return 0;
}