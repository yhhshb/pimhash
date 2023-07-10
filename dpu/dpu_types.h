#ifndef CUCKOO_TYPES_H
#define CUCKOO_TYPES_H

#include <inttypes.h>

#define TRUE 1
#define FALSE 0

typedef uint32_t dpu_size_t;
typedef uint16_t bucket_size_t;
typedef uint32_t bucket_seed_t;
typedef uint8_t assignment_t;

#define BUCKET_SEED_MAX UINT32_MAX

typedef uint64_t host_hash_t;
typedef uint64_t dpu_hash_t; // bad for DPU 64KB wram

enum {
    SUCCESS = 0,
    ERROR_BAD_ALLOC,
    ERROR_DOUBLE_FREE,
    ERROR_NULL_OBJECT, 
    ERROR_MEMORY_LEAK,
    ERROR_OUT_OF_BOUND,
    ERROR_SEED_OVERFLOW,
    ERROR_DUPLICATED_HASH
};

#endif