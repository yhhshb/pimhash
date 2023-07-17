#ifndef CUCKOO_BUILDER_H
#define CUCKOO_BUILDER_H

#include "dpu_types.h"

#define EMPTY_BUCKET_MARKER 0xFFFF
#define IRREGULAR_HASH_MASK 0x07

typedef struct {
    bucket_seed_t seed;          // bucket primary seed used for placing elements
    bucket_seed_t squeeze_seed;  // seed used to squeeze long hashes into smaller representations (without collisions)
    bucket_size_t bucket_size;   // number of keys in the bucket
    assignment_t* assignments;   // for each key save the hash function index used to place it
} bucket_metadata_t;

typedef struct {
    bucket_size_t origin_bucket_index;
} cell_t;
typedef cell_t* cuckoo_table_t;

int ict_create(cuckoo_table_t* table, bucket_size_t size);
int ict_init(cuckoo_table_t table, bucket_size_t size);
int ict_destroy(cuckoo_table_t* table);
bucket_size_t ict_at(cuckoo_table_t table, bucket_size_t size, bucket_size_t idx);
int ict_build(cuckoo_table_t table, bucket_metadata_t* metadata, dpu_hash_t const * const bucket);

int try_building_cuckoo_table(host_hash_t const * const bucket, bucket_metadata_t* metadata);

#endif