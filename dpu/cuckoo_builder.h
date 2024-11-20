#ifndef CUCKOO_BUILDER_H
#define CUCKOO_BUILDER_H

#include "dpu_types.h"

#define EMPTY_BUCKET_MARKER 0xFFFF
#define IRREGULAR_HASH_MASK 0x07
#define MAX_TRIALS 10000
#define RATTLE_KICKING
// #define PDBG

typedef struct {
    bucket_size_t bucket_size;   // number of keys in the bucket
    bucket_seed_t seed;          // bucket primary seed used for placing elements
    bucket_seed_t squeeze_seed;  // seed used to squeeze long hashes into smaller representations (without collisions)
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
} cuckoo_opt_t;

int ict_create(cuckoo_table_t* table, dpu_size_t size);
int ict_init(cuckoo_table_t table, dpu_size_t size);
int ict_destroy(cuckoo_table_t* table);
int ict_at(cuckoo_table_t table, dpu_size_t size, bucket_size_t idx, bucket_size_t* value);
/* int ict_build(cuckoo_table_t table, bucket_metadata_t* metadata, dpu_hash_t const * const bucket, cuckoo_opt_t const * const cuckoo_opts, uint8_t verbose); */
/* int ict_check_table(cuckoo_table_t table, bucket_size_t cuckoo_size, bucket_size_t bucket_size); */

uint8_t get_key_class(dpu_hash_t val, cuckoo_opt_t const * const probs);
int try_building_cuckoo_table(host_hash_t const * const bucket, bucket_metadata_t* metadata, cuckoo_opt_t cuckoo_opts, uint8_t verbose);
int try_placing_keys(host_hash_t const * const bucket, bucket_metadata_t* metadata, pilot_t* pilots, uint8_t verbose);

#endif