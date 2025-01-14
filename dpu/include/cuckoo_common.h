#ifndef CUCKOO_COMMON_H
#define CUCKOO_COMMON_H

#include "dpu_types.h"
#include "../include/pengyhash32.h"

#define EMPTY_BUCKET_MARKER 0xFFFF
#define IRREGULAR_HASH_MASK 0x07
#define MAX_TRIALS 10000
#define RATTLE_KICKING

typedef struct {
    bucket_size_t bucket_size;   // number of keys in the bucket
    bucket_seed_t squeeze_seed;  // seed used to squeeze long hashes into smaller representations (without collisions)
    bucket_seed_t seed;          // bucket primary seed used for placing elements
    assignment_t* assignments;   // for each key save the hash function index used to place it
} bucket_metadata_t;

typedef struct {
    bucket_size_t origin_bucket_index;
} cell_t;
typedef cell_t* cuckoo_table_t;

typedef struct {
    dpu_size_t p1_thr;
    dpu_size_t p2_thr;
    bucket_size_t cuckoo_size;
    bucket_size_t bucket_size; // copy of bucket_size for CPU <--> DPU transmission
    uint32_t dummy; // multiple of 64 bits
} cuckoo_opt_t __attribute__((aligned(64)));

uint8_t get_key_class(dpu_hash_t val, cuckoo_opt_t const * const probs);

int ict_init(cuckoo_table_t table, dpu_size_t size); // initialize an allocated cuckoo table
int ict_at(cuckoo_table_t table, dpu_size_t size, bucket_size_t idx, bucket_size_t* value);
uint8_t get_key_class(dpu_hash_t val, cuckoo_opt_t const * const probs);
uint8_t get_key_mask(dpu_hash_t val, cuckoo_opt_t const * const probs);
long roundup(long numToRound, long multiple);

#endif
