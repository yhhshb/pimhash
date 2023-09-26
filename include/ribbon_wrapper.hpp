#pragma once

#include <cstdint>
#include <cstddef>
#include "../bundled/BuRR/include/ribbon.hpp"

namespace ribbon_wrapper {

template<size_t result_bits, typename coefficient_t, class Iterator>
class ribbon_wrapper
{
    
    public:
        struct RetrievalConfig : public ribbon::RConfig<
            8*sizeof(coefficient_t), 
            result_bits,
            (result_bits >= 64) ? ribbon::ThreshMode::twobit : ribbon::ThreshMode::onebit, // threshold mode
            false, /* sparse */
            true, /* interleaved */
            false, /* cls */
            0, /* bucket_sh */
            uint64_t> /* key type */
        {
            static constexpr bool log = false;
            static constexpr bool kIsFilter = false;
            static constexpr bool kUseMHC = false;
        };

        using config_t = RetrievalConfig;
        using ribbon_t = ribbon::ribbon_filter<2, config_t>;

        ribbon_wrapper();
        void build(Iterator start, Iterator stop, std::size_t n);
        typename Iterator::value_type::second_type retrieve(uint64_t key);
        std::size_t size();

    private:
        ribbon_t ribbon;
};

template<size_t result_bits, typename coefficient_t, class Iterator>
ribbon_wrapper<result_bits, coefficient_t, Iterator>::ribbon_wrapper() {}

template<size_t result_bits, typename coefficient_t, class Iterator>
void
ribbon_wrapper<result_bits, coefficient_t, Iterator>::build(Iterator start, Iterator stop, std::size_t n) 
{
    // IMPORT_RIBBON_CONFIG(config_t);
    ribbon = ribbon::ribbon_filter<2, config_t>(n, 0.95, 42);
    ribbon.AddRange(start, stop);
    ribbon.BackSubst();
}

template<size_t result_bits, typename coefficient_t, class Iterator>
typename Iterator::value_type::second_type
ribbon_wrapper<result_bits, coefficient_t, Iterator>::retrieve(uint64_t key) 
{
    return ribbon.QueryRetrieval(key).second;
}

template<size_t result_bits, typename coefficient_t, class Iterator>
std::size_t 
ribbon_wrapper<result_bits, coefficient_t, Iterator>::size() 
{
    // assert(ribbon.Size() > 0);
    return ribbon.Size();
}

} // namespace ribbon_wrapper