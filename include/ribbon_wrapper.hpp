#pragma once

#include <cstdint>
#include <cstddef>
#include "../bundled/BuRR/ribbon.hpp"

template<size_t result_bits, typename coefficient_t = uint64_t, class Iterator>
class ribbon_wrapper
{
    
    public:
        template<size_t bits>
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

        using config_t = RetrievalConfig<bits, coeff_bits>;
        using ribbon_t = ribbon::ribbon_filter<2, Config>;

        explicit ribbon_wrapper(Iterator start, Iterator stop);
        Iterator::value_type::second_type retrieve(uint64_t key);
        std::size_t size();

    private:
        ribbon_t ribbon;
};

template<size_t result_bits, typename coefficient_t = uint64_t, class Iterator>
ribbon_wrapper<bits, coefficient_t, Iterator>::ribbon_wrapper(Iterator start, Iterator stop) 
{
    // IMPORT_RIBBON_CONFIG(config_t);
    ribbon = ribbon::ribbon_filter<2, config_t>(data.size(), 0.95, 42);
    ribbon.AddRange(start, stop);
    ribbon.BackSubst();
}

template<size_t result_bits, typename coefficient_t = uint64_t, class Iterator>
typename Iterator::value_type::second_type
ribbon_wrapper<bits, coefficient_t, Iterator>::retrieve(uint64_t key) 
{
    return ribbon.QueryRetrieval(key).second;
}

template<size_t result_bits, typename coefficient_t = uint64_t, class Iterator>
std::size_t 
ribbon_wrapper<bits, coefficient_t, Iterator>::size() 
{
    // assert(ribbon.Size() > 0);
    return ribbon.Size();
}
