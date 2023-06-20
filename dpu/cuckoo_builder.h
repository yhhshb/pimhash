#ifndef CUCKOO_BUILDER_H
#define CUCKOO_BUILDER_H

#include "cuckoo_types.h"

int ict_create(cuckoo_table_t* table, bucket_size_t size);
int ict_init(cuckoo_table_t table, bucket_size_t size);
int ict_destroy(cuckoo_table_t* table);
int ict_build(cuckoo_table_t table, bucket_size_t size, hash_t const * const bucket, hash_t seed);
int squeeze_hashes(hash_t const * const bucket, bucket_size_t bucket_size, bucket_seed_t* squeeze_seed);
int try_building_cuckoo_table(hash_t const * const bucket, bucket_metadata_t* metadata);

#endif