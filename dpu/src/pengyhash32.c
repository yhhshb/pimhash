#include <assert.h>
#include "../include/pengyhash32.h"

#define BUFFER_SIZE 4
typedef uint32_t ph_t;

// Reassemble a reinterpred casted int into a true int (little endian)
static inline ph_t V32(uint8_t const * const p) {
    return 
    (ph_t)(p)[0] | 
    (ph_t)(p)[1]<<8 | 
    (ph_t)(p)[2]<<16 | 
    (ph_t)(p)[3]<<24;
}

static inline ph_t rotl(ph_t x, const uint8_t shift) {
    return (x << shift) | (x >> ((sizeof(x) << 3) - shift)); // sizeof(x) << 3 is the equivalent of sizeof(x) * 8
}

ph_t pengyhash32(const void *key, ph_t size, ph_t seed) {
    const uint32_t fold_threshold = sizeof(ph_t) << 2; // => sizeof(ph_t) * BUFFER_SIZE 
    const uint8_t *p = (const uint8_t*) key;
    ph_t s[BUFFER_SIZE] = { 0 };
    ph_t f[BUFFER_SIZE] = { 0 };
    uint8_t i, j;
    uint16_t k;

    s[0] = size;
    while (size >= fold_threshold) {
        s[1] = (s[0] += (s[1] += V32(p+4)) + V32(p)) ^ rotl(s[1], 7); //(s[1] << 14 | s[1] >> 50)
        s[3] = (s[2] += (s[3] += V32(p+12)) + V32(p+8)) ^ rotl(s[3], 13); //(s[3] << 23 | s[3] >> 41);
        s[3] = (s[0] += (s[3] += V32(p+12)) + V32(p)) ^ rotl(s[3], 5); //(s[3] << 11 | s[3] >> 53);
        s[1] = (s[2] += (s[1] += V32(p+4)) + V32(p+8)) ^ rotl(s[1], 20); //(s[1] << 40 | s[1] >> 24);
        size -= fold_threshold;
        p += fold_threshold;
    }

    for(i = 0, j = 0; i + 4 < size; i += 4, ++j, p += 4) f[j] = V32(p);
    for(k = 0; i < size; ++i, ++k) f[j] |= ((ph_t)p[k]) << (k << 3);

    for(i = 0; i < 6; ++i) {
        s[1] = (s[0] += (s[1] += f[1] + seed) + f[0]) ^ rotl(s[1], 7); //(s[1] << 14 | s[1] >> 50);
        s[3] = (s[2] += (s[3] += f[3]) + f[2]) ^ rotl(s[3], 13); //(s[3] << 23 | s[3] >> 41);
        s[3] = (s[0] += (s[3] += f[3]) + f[0]) ^ rotl(s[3], 6); //(s[3] << 9 | s[3] >> 55);
        s[1] = (s[2] += (s[1] += f[1]) + f[2]) ^ rotl(s[1], 20); //(s[1] << 40 | s[1] >> 24);
    }

    return s[0] + s[1] + s[2] + s[3];
}
