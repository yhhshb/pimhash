#include <stdlib.h>
#include <string.h>
#include "cuckoo_builder.h"
#include "pengyhash32.h"
#include "hash_squeezer.h"


int ict_create(cuckoo_table_t* table, bucket_size_t size) {
    if (table == NULL) return ERROR_NULL_OBJECT;
    if (*table != NULL) return ERROR_MEMORY_LEAK;
    if ((*table = (cuckoo_table_t) malloc(size * sizeof(cell_t))) == NULL) return ERROR_BAD_ALLOC;
    return SUCCESS;
}

int ict_init(cuckoo_table_t table, bucket_size_t size) {
    if (table == NULL) return ERROR_NULL_OBJECT;
    memset((void*)(table), EMPTY_BUCKET_MARKER, size * sizeof(cell_t));
    return SUCCESS;
}

int ict_destroy(cuckoo_table_t* table) {
    if (*table) {
        free(*table);
        *table = NULL;
        return SUCCESS;
    } else {
        return ERROR_DOUBLE_FREE;
    }
}

uint16_t ict_at(cuckoo_table_t table, bucket_size_t size, bucket_size_t idx) {
    if (idx >= size) return UINT16_MAX;
    return table[idx].origin_bucket_index;
}

int ict_build(cuckoo_table_t table, bucket_metadata_t* metadata, dpu_hash_t const * const bucket) {
    bucket_size_t i, origin_i, origin_j;
    dpu_size_t hval;
    bucket_size_t idx;
    uint8_t current_hash_index;
    int err;
    err = SUCCESS;
    for (i = 0; !err && i < metadata->bucket_size; ++i) {
        hval = pengyhash32(&bucket[i], sizeof(dpu_hash_t), metadata->seed + metadata->assignments[i]);
        idx = ((uint64_t)hval * (uint64_t)metadata->bucket_size) >> 32; /* bad performance on DPU -> can we do better? */
        if (!err) {
            if ((origin_i = ict_at(table, metadata->bucket_size, idx)) != UINT16_MAX) {
                table[idx].origin_bucket_index = i; /*new value is always placed since it's a cuckoo*/
                while (origin_i != EMPTY_BUCKET_MARKER) { /*bucket was occupied, cuckoo hashing applies*/
                    hval = pengyhash32(&origin_i, sizeof(origin_i), UINT32_MAX) & IRREGULAR_HASH_MASK; /*assignemnt seed is fixed*/
                    current_hash_index = ++metadata->assignments[origin_i];
                    if (current_hash_index == hval) return ERROR_OUT_OF_BOUND;
                    hval = pengyhash32(&bucket[origin_i], sizeof(dpu_hash_t), metadata->seed + metadata->assignments[i]);
                    idx = ((uint64_t)hval * (uint64_t)metadata->bucket_size) >> 32; /* same as before */
                    origin_j = ict_at(table, metadata->bucket_size, origin_i); /* save previous value of the new position for origin_i */
                    table[idx].origin_bucket_index = origin_i; /* actual placement of origin_i into its new bucket */
                }
            } else {
                err = ERROR_OUT_OF_BOUND; /*This should never happen*/
            }
        }
    }
    return err;
}

int try_building_cuckoo_table(host_hash_t const * const bucket, bucket_metadata_t* metadata) {
    dpu_hash_t* squeezed_bucket;
    cuckoo_table_t ct;
    int err;

    ct = NULL;
    metadata->seed = 0;
    ict_create(&ct, metadata->bucket_size);
    ict_init(ct, metadata->bucket_size);
    squeezed_bucket = (dpu_hash_t*) malloc(metadata->bucket_size * sizeof(dpu_hash_t));
    if ((err = squeeze_hashes(bucket, metadata->bucket_size, &metadata->squeeze_seed, squeezed_bucket)) != SUCCESS) return err;
    while (ict_build(ct, metadata, squeezed_bucket) != SUCCESS) {
        ++metadata->seed;
        if (metadata->seed == 0) return ERROR_SEED_OVERFLOW;
        ict_init(ct, metadata->bucket_size);
    }
    free(squeezed_bucket);
    ict_destroy(&ct);
    return SUCCESS;
}
