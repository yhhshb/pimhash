/**
* Fair maps to intervals without division.
* From http://lemire.me/blog/2016/06/27/a-fast-alternative-to-the-modulo-reduction/
* (c) Daniel Lemire
* 
* Modified by Yoshihiro Shibuya
* 
* Note: this version has not been tested on MS Visual C++
* 
* Apache License 2.0
*/
#ifndef FASTRANGE_HPP
#define FASTRANGE_HPP

#include <cinttypes>
#include <type_traits>

namespace constants { // TODO merge into biolib

struct null_t {};

template <typename T>
class precision_selector {public: using type = null_t;}; // implement this one as well, if you want to have a default...

#if defined(__SIZEOF_INT128__)
template <> class precision_selector<uint64_t> {public: using type = __uint128_t;};
#else
template <> class precision_selector<uint64_t> {public: using type = null_t;};
#endif
template <> class precision_selector<uint32_t> {public: using type = uint64_t;};
template <> class precision_selector<uint16_t> {public: using type = uint32_t;};
template <> class precision_selector<uint8_t>  {public: using type = uint16_t;};

template <typename I>
static inline I fastrange(I word, uint8_t p)
{
	using B = typename precision_selector<I>::type;
	if constexpr (std::is_same<B, null_t>::value) return word % static_cast<I>(p);
	else return static_cast<I>((static_cast<B>(word) * static_cast<B>(p)) >> (8 * sizeof(I)));
}

/** David Stafford's (http://zimbry.blogspot.com/2011/09/better-bit-mixing-improving-on.html)
 * 13th variant of the 64-bit finalizer function in Austin Appleby's
 * MurmurHash3 (https://github.com/aappleby/smhasher).
 *
 * @param z a 64-bit integer.
 * @return a 64-bit integer obtained by mixing the bits of `z`.
 */

uint64_t inline hash_remix(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) * 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

} // namespace constant

#endif // FASTRANGE_H
