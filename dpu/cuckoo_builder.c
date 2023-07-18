#include <stdlib.h>
#include <string.h>
#include "cuckoo_builder.h"
#include "pengyhash32.h"
#include "hash_squeezer.h"

#include <assert.h>

#include "stdio.h"

void print_bucket_info(host_hash_t const * const bucket, bucket_metadata_t const * const metadata, cuckoo_opt_t const * const cuckoo_opts) {
    fprintf(stderr, "(seed, squeeze seed, bucket size, threshold 1, threshold 2, cuckoo table size) = %lu, %lu, %lu, %lu, %lu, %lu\n", 
        metadata->seed, metadata->squeeze_seed, metadata->bucket_size, cuckoo_opts->p1_thr, cuckoo_opts->p2_thr, cuckoo_opts->cuckoo_size
    );
}

int ict_create(cuckoo_table_t* table, bucket_size_t size) {
    if (table == NULL) return ERROR_NULL_OBJECT;
    if (*table != NULL) return ERROR_MEMORY_LEAK;
    if ((*table = (cuckoo_table_t) malloc(size * sizeof(cell_t))) == NULL) return ERROR_BAD_ALLOC;
    return SUCCESS;
}

int ict_init(cuckoo_table_t table, bucket_size_t size) {
    dpu_size_t i;
    if (table == NULL) return ERROR_NULL_OBJECT;
    for (i = 0; i < size; ++i) {
        table[i].origin_bucket_index = EMPTY_BUCKET_MARKER;
    }
    // memset((void*)(table), EMPTY_BUCKET_MARKER, size * sizeof(cell_t));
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

int ict_at(cuckoo_table_t table, bucket_size_t size, bucket_size_t idx, bucket_size_t* value) {
    if (idx >= size) return ERROR_OUT_OF_BOUND;
    *value = table[idx].origin_bucket_index;
    return SUCCESS;
}

int get_key_class(dpu_hash_t val, cuckoo_opt_t const * const probs) {
    dpu_hash_t hval = pengyhash32(&val, sizeof(val), UINT32_MAX); /*assignemnt seed is fixed*/
    if (hval < probs->p1_thr) return 1;
    else if (hval < probs->p2_thr) return 2;
    else return 3;
    // dpu_size_t class_idx = (dpu_size_t)((((uint64_t)hval << 2) + hval) >> 32); /* Fastmod for mod 3 */
    // return class_idx + 1;
}

int ict_build(cuckoo_table_t table, bucket_metadata_t* metadata, dpu_hash_t const * const bucket, cuckoo_opt_t const * const cuckoo_opts) {
    bucket_size_t i, origin_i, origin_j;
    dpu_size_t hval;
    bucket_size_t idx;
    uint8_t current_hash_index;
    int err;

    dpu_size_t count;

    err = SUCCESS;
    for (i = 0; !err && i < metadata->bucket_size; ++i) {
        hval = pengyhash32(&bucket[i], sizeof(dpu_hash_t), metadata->seed + metadata->assignments[i]); 
        idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32; /* bad performance on DPU -> can we do better? */
        err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_i); /* TODO implement rattle kicking */
        fprintf(stderr, "table[%lu] = %lu\n", idx, i);
        table[idx].origin_bucket_index = i; /* new value is always placed since it's a cuckoo */
        count = 0;
        while (!err && origin_i != EMPTY_BUCKET_MARKER) { /*bucket was occupied, cuckoo hashing applies */
            ++count;
            current_hash_index = ++metadata->assignments[origin_i];
            hval = get_key_class(bucket[origin_i], cuckoo_opts); /* reusing hval variable and hashing actual key */
            fprintf(stderr, "key %lu, class %lu, hf %lu\n", origin_i, hval, current_hash_index);
            if (current_hash_index >= ((uint8_t)1 << hval)) return ERROR_OUT_OF_BOUND;
            hval = pengyhash32(&bucket[origin_i], sizeof(dpu_hash_t), metadata->seed + metadata->assignments[origin_i]);
            idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32; /* same as before */
            err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_j); /* save previous value of the new position for origin_i */
            fprintf(stderr, "table[%lu] = %lu\n", idx, origin_i);
            table[idx].origin_bucket_index = origin_i; /* actual placement of origin_i into its new bucket */
            origin_i = origin_j;
        }
        fprintf(stderr, "# displacements = %lu\n", count);
    }
    return err;
}

int try_building_cuckoo_table(host_hash_t const * const bucket, bucket_metadata_t* metadata, cuckoo_opt_t cuckoo_opts) {
    dpu_hash_t* squeezed_bucket;
    cuckoo_table_t ct;
    int err;

    ct = NULL;
    metadata->seed = 0;
    // ict_create(&ct, metadata->bucket_size);
    // ict_init(ct, metadata->bucket_size);
    ict_create(&ct, cuckoo_opts.cuckoo_size);
    ict_init(ct, cuckoo_opts.cuckoo_size);
    print_bucket_info(bucket, metadata, &cuckoo_opts);

    squeezed_bucket = (dpu_hash_t*) malloc(metadata->bucket_size * sizeof(dpu_hash_t));
    if ((err = squeeze_hashes(bucket, metadata->bucket_size, &metadata->squeeze_seed, squeezed_bucket)) != SUCCESS) return err;
    while ((err = ict_build(ct, metadata, squeezed_bucket, &cuckoo_opts)) != SUCCESS) { 
        fprintf(stderr, "cuckoo construction failed with error code %d\n", err);
        ++metadata->seed;
        if (metadata->seed != 0) return ERROR_SEED_OVERFLOW; /* FIXME == outside debug */
        ict_init(ct, metadata->bucket_size);
        memset(metadata->assignments, 0, metadata->bucket_size * sizeof(assignment_t));
    }
    free(squeezed_bucket);
    ict_destroy(&ct);
    return SUCCESS;
}
