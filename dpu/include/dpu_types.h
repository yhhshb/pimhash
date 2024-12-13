#ifndef CUCKOO_TYPES_H
#define CUCKOO_TYPES_H

#include <inttypes.h>

#define TRUE 1
#define FALSE 0
#define DPU_MAX_TRANSFER_SIZE 2048
#define DPU_MIN_TRANSFER_SIZE 8

#define MAX_BUCKET_SIZE (1 << 13) // max bucket size is ~8000 elements

typedef uint32_t dpu_size_t;
typedef uint16_t bucket_size_t;
typedef uint32_t bucket_seed_t;
typedef uint8_t assignment_t;
typedef uint64_t pilot_t; /* exploratory analysis */

#define BUCKET_SEED_MAX UINT32_MAX

typedef uint64_t host_hash_t;
typedef dpu_size_t dpu_hash_t; // can we do better (24 bit hashes) ?

enum {
    SUCCESS = 0,
    ERROR_BAD_ALLOC,
    ERROR_DOUBLE_FREE,
    ERROR_NULL_OBJECT, 
    ERROR_MEMORY_LEAK,
    ERROR_OUT_OF_BOUND,
    ERROR_LOGIC_ERROR,
    ERROR_SEED_OVERFLOW,
    ERROR_DUPLICATED_HASH,
    ERROR_CHECK_FAIL_NOT_PERFECT,
    ERROR_CHECK_FAIL_CUCKOO_DUPLICATES,
    ERROR_CHECK_FAIL_INDEX_RETRIEVAL
};

#endif
