#include <stdlib.h>
#include <string.h>
#include "pengyhash32.h"
#include "cuckoo_builder.h"

int ict_create(cuckoo_table_t* table, bucket_size_t size) {
    if (table == NULL) return ERROR_NULL_OBJECT;
    if (*table != NULL) return ERROR_MEMORY_LEAK;
    if ((*table = (cuckoo_table_t) malloc(size * sizeof(cell_t))) == NULL) return ERROR_BAD_ALLOC;
    return SUCCESS;
}

int ict_init(cuckoo_table_t table, bucket_size_t size) {
    if (table == NULL) return ERROR_NULL_OBJECT;
    memset((void*)(table), 0xFF, size * sizeof(cell_t));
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

int ict_build(cuckoo_table_t table, bucket_size_t size, dpu_hash_t const * const bucket, bucket_seed_t seed) {
    size_t i;
    for (i = 0; i < size; ++i) {
        dpu_size_t hval = pengyhash32(&bucket[i], sizeof(dpu_hash_t), seed);
        size_t idx = hval % size; // FIXME bad performance on DPU
    }
    return SUCCESS;
}

int try_building_cuckoo_table(dpu_hash_t const * const bucket, bucket_metadata_t* metadata) {
    cuckoo_table_t ct;

    ct = NULL;
    metadata->seed = 0;
    ict_create(&ct, metadata->bucket_size);
    ict_init(ct, metadata->bucket_size);
    while (ict_build(ct, metadata->bucket_size, bucket, metadata->seed) != SUCCESS) {
        ++metadata->seed;
        if (metadata->seed == 0) return ERROR_SEED_OVERFLOW;
        ict_init(ct, metadata->bucket_size);
    }
    ict_destroy(&ct);
    return SUCCESS;
}

