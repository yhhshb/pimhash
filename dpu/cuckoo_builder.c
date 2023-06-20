#include <stdlib.h>
#include <string.h>
#include "cuckoo_builder.h"
#include "pengyhash32.h"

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

int ict_build(cuckoo_table_t table, bucket_size_t size, hash_t const * const bucket, hash_t seed) {
    size_t i;
    for (i = 0; i < size; ++i) {
        hash_t hval = pengyhash32(&bucket[i], sizeof(hash_t), seed);
        size_t idx = hval % size; // FIXME bad performance on DPU
        // uint16_t old_val = 
    }
    return SUCCESS;
}

#define MOD8_SHIFT 3
#define REM8_MASK 0x00000007

int bv_create(uint8_t** bv_ptr, dpu_size_t size) {
    if (bv_ptr == NULL) return ERROR_NULL_OBJECT;
    *bv_ptr = (uint8_t) malloc((size >> 2)); // 2 * (size / 8) = size / 4 = size >> 2
    return SUCCESS;
}

int bv_init(uint8_t* bv, dpu_size_t size) {
    if (bv == NULL) return ERROR_NULL_OBJECT;
    memset((void*)(bv), 0x00, size >> 2);
    return SUCCESS;
}

int bv_put(uint8_t* bv, dpu_size_t size, dpu_size_t pos, uint8_t val) {
    if (pos >= size) return ERROR_OUT_OF_BOUND;
    dpu_size_t shift = pos & REM8_MASK;
    dpu_size_t idx = pos >> MOD8_SHIFT;
    if (val) bv[idx] |= ((dpu_size_t)1) << shift;
    else bv[idx] &= ~(((dpu_size_t)1) << shift);
    return SUCCESS;
}

int squeeze_hashes(hash_t const * const bucket, bucket_size_t size, bucket_seed_t* squeeze_seed) {
    uint8_t* bv;
    bucket_size_t count;
    uint16_t p;
    bv_create(&bv, size);
    bv_init(bv, size);
    *squeeze_seed = 0;
    count = 0;
    while (count < size) {
        p = 0; //TODO (uint16_t) pengyhash32((void const *)&bucket[count], sizeof(hash_t), squeeze_seed);
        bv_put(bv, size, p, TRUE);
        ++squeeze_seed;
    }
    return SUCCESS;
}

int try_building_cuckoo_table(hash_t const * const bucket, bucket_metadata_t* metadata) {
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

