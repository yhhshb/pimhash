#ifndef CUCKOO_TYPES_H
#define CUCKOO_TYPES_H

#include <inttypes.h>

#define TRUE 1
#define FALSE 0

typedef uint64_t hash_t; // bad for DPU 64KB wram

typedef uint32_t dpu_size_t;
typedef uint16_t bucket_size_t;
typedef uint32_t bucket_seed_t;
typedef uint8_t assignment_t;

typedef struct {
    bucket_seed_t seed;          // bucket primary seed used for placing elements
    bucket_seed_t squeeze_seed;  // seed used to squeeze long hashes into smaller representations (without collisions)
    bucket_size_t bucket_size;   // number of keys in the bucket
    assignment_t* assignments;   // for each key save the hash function index used to place it
} bucket_metadata_t;

typedef struct {
    uint16_t origin_bucket_index;
} cell_t;
typedef cell_t* cuckoo_table_t;

enum {
    SUCCESS = 0,
    ERROR_BAD_ALLOC,
    ERROR_DOUBLE_FREE,
    ERROR_NULL_OBJECT, 
    ERROR_MEMORY_LEAK,
    ERROR_OUT_OF_BOUND,
    ERROR_SEED_OVERFLOW
};

#endif