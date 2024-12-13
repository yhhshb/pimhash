#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "../include/cuckoo_builder_cpu.h"

int ict_create(cuckoo_table_t* table, dpu_size_t size) {
    if (table == NULL) return ERROR_NULL_OBJECT;
    if (*table != NULL) return ERROR_MEMORY_LEAK;
    if ((*table = (cuckoo_table_t) malloc(size * sizeof(cell_t))) == NULL) return ERROR_BAD_ALLOC;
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

int ict_build(cuckoo_opt_t const * const cuckoo_opts, dpu_hash_t const * const bucket, cuckoo_table_t table, bucket_metadata_t* metadata, uint8_t verbose) {
    bucket_size_t i, origin_i, origin_j;
    dpu_size_t hval;
    dpu_size_t trials, count;
    bucket_size_t idx;
    uint8_t current_hash_index;
    int err;

    count = 0;
    err = SUCCESS;
    for (i = 0; !err && i < metadata->bucket_size; ++i) {
        trials = 0;
        origin_i = i;
        do {
            hval = get_key_mask(bucket[origin_i], cuckoo_opts); /* reusing hval variable and hashing actual key */
        #ifdef PDBG 
            fprintf(stderr, "key at index %u has mask %u\n", origin_i, hval);
        #endif
            current_hash_index = metadata->assignments[origin_i] & hval;
            hval = pengyhash32(&bucket[origin_i], sizeof(dpu_hash_t), metadata->seed + current_hash_index);
            idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32; /* bad performance on DPU -> can we do better? */
            err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_j);
        #ifdef RATTLE_KICKING
            if (origin_j == EMPTY_BUCKET_MARKER || metadata->assignments[origin_i] >= metadata->assignments[origin_j]) {
        #endif
            #ifdef PDBG
                fprintf(stderr, "use hash function at index %u\n", current_hash_index);
                fprintf(stderr, "table[%u] = %u (old = %u)\n", idx, origin_i, origin_j);
            #endif
                    table[idx].origin_bucket_index = origin_i;
        #ifdef RATTLE_KICKING
            } else {
            #ifdef PDBG
                fprintf(stderr, "no swap, retry origin_i\n");
            #endif
                origin_j = origin_i;
            }
        #endif
            ++trials;
            ++count;
            origin_i = origin_j;
            if (origin_i != EMPTY_BUCKET_MARKER) ++metadata->assignments[origin_i];
        } while (!err && origin_i != EMPTY_BUCKET_MARKER && trials < MAX_TRIALS);
        if (trials >= MAX_TRIALS) err = ERROR_OUT_OF_BOUND;
    }
#ifdef PDBG
    if (!err) fprintf(stderr, "success after %u trials\n", trials);
    else fprintf(stderr, "failed to build cuckoo hash table (trials = %u)\n", trials);
#endif
    return err;
}

int try_building_cuckoo_table(dpu_hash_t const * const squeezed_bucket, bucket_metadata_t* metadata, cuckoo_opt_t cuckoo_opts, uint8_t verbose) {
    cuckoo_table_t ct;
    int err;

    metadata->seed = 0;
    ct = NULL;
    ict_create(&ct, cuckoo_opts.cuckoo_size);
    ict_init(ct, cuckoo_opts.cuckoo_size);
    // squeezed_bucket = (dpu_hash_t*) malloc(metadata->bucket_size * sizeof(dpu_hash_t));
    // if ((err = squeeze_hashes(bucket, metadata->bucket_size, &metadata->squeeze_seed, squeezed_bucket)) != SUCCESS) return err;
    while ((err = ict_build(&cuckoo_opts, squeezed_bucket, ct, metadata, verbose)) != SUCCESS) { 
#ifdef PDBG
        if (verbose > 3) fprintf(stderr, "cuckoo construction failed for seed %lu with error code %d. Retry\n", metadata->seed, err);
#endif
        ++metadata->seed;
        if (metadata->seed == 0) return ERROR_SEED_OVERFLOW;
        ict_init(ct, cuckoo_opts.cuckoo_size);
        memset(metadata->assignments, 0, metadata->bucket_size * sizeof(assignment_t));
    }
    ict_destroy(&ct);
    // free(squeezed_bucket);
    return err;
}

void print_bucket_info(host_hash_t const * const bucket, bucket_metadata_t const * const metadata, cuckoo_opt_t const * const cuckoo_opts) {
    fprintf(stderr, "(seed, squeeze seed, bucket size, threshold 1, threshold 2, cuckoo table size) = (%u, %u, %u, %u, %u, %u)\n", 
        metadata->seed, metadata->squeeze_seed, metadata->bucket_size, cuckoo_opts->p1_thr, cuckoo_opts->p2_thr, cuckoo_opts->cuckoo_size
    );
}
