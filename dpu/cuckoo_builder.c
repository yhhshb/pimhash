#include <stdlib.h>
#include <string.h>
#include "cuckoo_builder.h"
#include "pengyhash32.h"
#include "hash_squeezer.h"

#include <assert.h>

#include "stdio.h"

void print_bucket_info(host_hash_t const * const bucket, bucket_metadata_t const * const metadata, cuckoo_opt_t const * const cuckoo_opts) {
    fprintf(stderr, "(seed, squeeze seed, bucket size, threshold 1, threshold 2, cuckoo table size) = %u, %u, %u, %u, %u, %u\n", 
        metadata->seed, metadata->squeeze_seed, metadata->bucket_size, cuckoo_opts->p1_thr, cuckoo_opts->p2_thr, cuckoo_opts->cuckoo_size
    );
}

int ict_create(cuckoo_table_t* table, dpu_size_t size) {
    if (table == NULL) return ERROR_NULL_OBJECT;
    if (*table != NULL) return ERROR_MEMORY_LEAK;
    if ((*table = (cuckoo_table_t) malloc(size * sizeof(cell_t))) == NULL) return ERROR_BAD_ALLOC;
    return SUCCESS;
}

int ict_init(cuckoo_table_t table,  dpu_size_t size) {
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

int ict_at(cuckoo_table_t table, dpu_size_t size, bucket_size_t idx, bucket_size_t* value) {
    if (idx >= size) return ERROR_OUT_OF_BOUND;
    *value = table[idx].origin_bucket_index;
    return SUCCESS;
}

uint8_t get_key_class(dpu_hash_t val, cuckoo_opt_t const * const probs) {
    /* OPTIMIZATION: pre-calculate keys types? */
    dpu_hash_t hval = pengyhash32(&val, sizeof(val), UINT32_MAX); /*assignment seed is fixed*/
    if (hval < probs->p1_thr) return 1;
    else if (hval < probs->p2_thr) return 2;
    else return 3;
}

uint8_t get_key_mask(dpu_hash_t val, cuckoo_opt_t const * const probs) { /* only for optimization purposes, use get_key_class + shifts outside of DPUs */
    /* OPTIMIZATION: pre-calculate keys types? */
    dpu_hash_t hval = pengyhash32(&val, sizeof(val), UINT32_MAX); /*assignemnt seed is fixed*/
    if (hval < probs->p1_thr) return 0x01;
    else if (hval < probs->p2_thr) return 0x03;
    else return 0x07;
}

int ict_build(cuckoo_table_t table, cuckoo_opt_t const * const cuckoo_opts, dpu_hash_t const * const bucket, bucket_metadata_t* metadata, uint8_t verbose) {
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

int ict_check_table(bucket_metadata_t const * const metadata, dpu_hash_t const * const bucket, cuckoo_table_t const table, cuckoo_opt_t const * const cuckoo_opts) {
    dpu_size_t count;
    uint8_t* cells;
    uint8_t hash_function_index;
    dpu_size_t hval;
    bucket_size_t i, idx, origin_index;
    int err;
    err = SUCCESS;
    count = 0;
    for (i = 0; !err && i < metadata->bucket_size; ++i) {
        hash_function_index = metadata->assignments[i] & get_key_mask(bucket[i], cuckoo_opts);
        hval = pengyhash32(&bucket[i], sizeof(dpu_hash_t), metadata->seed + hash_function_index);
        idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32;
        err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_index);
        if (i != origin_index) err = ERROR_CHECK_FAIL_INDEX_RETRIEVAL;
        fprintf(stderr, "assignment [%u] = %u\n", i, hash_function_index);
    }
    cells = (uint8_t*)calloc(metadata->bucket_size, 1);
    // fprintf(stderr, "Table:\n");
    for (i = 0; !err && i < cuckoo_opts->cuckoo_size; ++i) {
        // fprintf(stderr, "[%u] = %u\n", i, table[i].origin_bucket_index);
        if (table[i].origin_bucket_index != EMPTY_BUCKET_MARKER) {
            ++count;
            if (cells[table[i].origin_bucket_index]) err = ERROR_CHECK_FAIL_CUCKOO_DUPLICATES;
            else ++cells[table[i].origin_bucket_index];
        }
    }
    // fprintf(stderr, ":elbat\n");
    free(cells);
    if (!err && count != metadata->bucket_size) err = ERROR_CHECK_FAIL_NOT_PERFECT;
    return err;
}

int try_building_cuckoo_table(host_hash_t const * const bucket, bucket_metadata_t* metadata, cuckoo_opt_t cuckoo_opts, uint8_t verbose) {
    dpu_hash_t* squeezed_bucket;
    cuckoo_table_t ct;
    int err;

    ct = NULL;
    metadata->seed = 0;
    ict_create(&ct, cuckoo_opts.cuckoo_size);
    ict_init(ct, cuckoo_opts.cuckoo_size);

    squeezed_bucket = (dpu_hash_t*) malloc(metadata->bucket_size * sizeof(dpu_hash_t));
    if ((err = squeeze_hashes(bucket, metadata->bucket_size, &metadata->squeeze_seed, squeezed_bucket)) != SUCCESS) return err;
    while ((err = ict_build(ct, &cuckoo_opts, squeezed_bucket, metadata, verbose)) != SUCCESS) { 
        if (verbose) fprintf(stderr, "cuckoo construction failed for seed %lu with error code %d. Retry\n", metadata->seed, err);
        ++metadata->seed;
        if (metadata->seed == 0) return ERROR_SEED_OVERFLOW;
        ict_init(ct, cuckoo_opts.cuckoo_size);
        memset(metadata->assignments, 0, metadata->bucket_size * sizeof(assignment_t));
    }
    free(squeezed_bucket);
#ifndef NDEBUG
    if (!err) err = ict_check_table(metadata, squeezed_bucket, ct, &cuckoo_opts);
#endif
    ict_destroy(&ct);
    if (verbose) print_bucket_info(bucket, metadata, &cuckoo_opts);
    return err;
}

/*-------------------------------------------------------------------------------------------------------------------------------*/

#include "bit_array.h"

int ca_build(bv_t arr, bucket_metadata_t* metadata, host_hash_t const * const bucket, pilot_t* pilots, uint8_t verbose) {
    bucket_size_t i;
    dpu_size_t hval;
    dpu_size_t trials, count;
    bucket_size_t idx;
    uint8_t bit_val, check;
    int err;
    
    count = 0;
    err = SUCCESS;
    for (i = 0; !err && i < metadata->bucket_size; ++i) {
        if (verbose) fprintf(stderr, "now placing key at index %u\n", i);
        do {
            hval = pengyhash32(&bucket[i], sizeof(host_hash_t), metadata->seed + pilots[i]);
            idx = ((uint64_t)hval * (uint64_t)metadata->bucket_size) >> 32; /* bad performance on DPU -> can we do better? */
            err = bv_at(arr, metadata->bucket_size, idx, &bit_val);
            if (verbose) fprintf(stderr, "bit value = %u\n", bit_val);
            if (bit_val) {
                ++pilots[i];
                if (pilots[i] == 0) return ERROR_SEED_OVERFLOW;
                ++trials;
            } else {
                bv_put(arr, metadata->bucket_size, idx, 1);
                err = bv_at(arr, metadata->bucket_size, idx, &check);
                assert(check);
            }
            ++count;
        } while (!err && bit_val && trials);
    }
    if (verbose) fprintf(stderr, "Total movements in bucket due to collisions: %u\n", count);
    return err;
}

int try_placing_keys(host_hash_t const * const bucket, bucket_metadata_t* metadata, pilot_t* pilots, uint8_t verbose) {
    bv_t arr;
    int err;

    err = SUCCESS;
    if (!err) err = bv_create(&arr, metadata->bucket_size);
    if (!err) err = bv_init(arr, metadata->bucket_size);
    while((err = ca_build(arr, metadata, bucket, pilots, verbose)) != SUCCESS) {
        return ERROR_LOGIC_ERROR;
        ++metadata->seed;
        if (metadata->seed == 0) return ERROR_SEED_OVERFLOW;
        if (!err) err = bv_init(arr, metadata->bucket_size);
    }
    bv_destroy(arr);
    return err;
}

/*
int ict_build(cuckoo_table_t table, bucket_metadata_t* metadata, dpu_hash_t const * const bucket, cuckoo_opt_t const * const cuckoo_opts, uint8_t verbose) {
    bucket_size_t i, origin_i, origin_j;
    dpu_size_t hval;
    dpu_size_t trials, count;
    bucket_size_t idx;
    uint8_t current_hash_index;
    int err;

    count = 0;
    err = SUCCESS;
    for (i = 0; !err && i < metadata->bucket_size; ++i) {
        hval = get_key_mask(bucket[i], cuckoo_opts); // reusing hval variable and hashing actual key
        #ifdef PDBG 
        fprintf(stderr, "next key at index %u has mask %u\n", i, hval);
        #endif
        current_hash_index = metadata->assignments[i] & hval;
        hval = pengyhash32(&bucket[i], sizeof(dpu_hash_t), metadata->seed + current_hash_index); 
        idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32; // bad performance on DPU -> can we do better?
        err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_i);
        if (i == origin_i) return ERROR_LOGIC_ERROR;
    #ifdef RATTLE_KICKING
        if (origin_i == EMPTY_BUCKET_MARKER || metadata->assignments[i] < metadata->assignments[origin_i]) {
    #endif
        #ifdef PDBG
            fprintf(stderr, "use hash function at index %u\n", current_hash_index);
            fprintf(stderr, "table[%u] = %u (old = %u)\n", idx, i, origin_i);
        #endif
        table[idx].origin_bucket_index = i;
    #ifdef RATTLE_KICKING
        } else origin_i = i;
    #endif
        trials = 0;
        while (!err && origin_i != EMPTY_BUCKET_MARKER && trials < MAX_TRIALS) { // bucket was occupied, cuckoo hashing applies
            hval = get_key_mask(bucket[origin_i], cuckoo_opts); // reusing hval variable and hashing actual key
            #ifdef PDBG 
            fprintf(stderr, "key at index %u has mask %u\n", origin_i, hval);
            #endif
            current_hash_index = ++metadata->assignments[origin_i] & hval; // (((uint8_t)1 << hval) - 1) 
            hval = pengyhash32(&bucket[origin_i], sizeof(dpu_hash_t), metadata->seed + current_hash_index);
            idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32; // same as before 
            err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_j); // save previous value of the new position for origin_i 
            if (origin_i != origin_j) {
        #ifdef RATTLE_KICKING
                if (origin_j == EMPTY_BUCKET_MARKER || metadata->assignments[origin_j] < metadata->assignments[origin_i]) {
        #endif
                    #ifdef PDBG
                    fprintf(stderr, "use hash function at index %u\n", current_hash_index);
                    fprintf(stderr, "table[%u] = %u (old = %u)\n", idx, origin_i, origin_j);
                    #endif
                    table[idx].origin_bucket_index = origin_i; // actual placement of origin_i into its new bucket 
        #ifdef RATTLE_KICKING
                } else {
                    origin_j = origin_i; // retry origin_i in the next loop 
                }
        #endif  
            } else {
                origin_j = EMPTY_BUCKET_MARKER;
            }
            origin_i = origin_j;
            ++trials;
            ++count;
        }
        if (trials >= MAX_TRIALS) err = ERROR_OUT_OF_BOUND;
        #ifdef PDBG
            if (!err) fprintf(stderr, "success after %u trials\n", trials);
            else fprintf(stderr, "failed to build cuckoo hash table (trials = %u)\n", trials);
        #endif
    }
    if (verbose) fprintf(stderr, "Total movements in bucket due to collisions: %u\n", count);
    return err;
}
*/
