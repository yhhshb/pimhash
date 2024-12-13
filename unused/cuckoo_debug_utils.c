#include "bit_array.h"

int ict_check_table(bucket_metadata_t const * const metadata, dpu_hash_t const * const bucket, cuckoo_table_t const table, cuckoo_opt_t const * const cuckoo_opts) {
    dpu_size_t count;
    uint8_t* cells;
    uint8_t hash_function_index;
    dpu_size_t hval;
    bucket_size_t i, idx, origin_index;
    int err;
    err = SUCCESS;
    
    for (i = 0; !err && i < metadata->bucket_size; ++i) {
        hash_function_index = metadata->assignments[i] & get_key_mask(bucket[i], cuckoo_opts);
        hval = pengyhash32(&bucket[i], sizeof(dpu_hash_t), metadata->seed + hash_function_index);
        idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32;
        err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_index);
        if (i != origin_index) err = ERROR_CHECK_FAIL_INDEX_RETRIEVAL;
    }

    count = 0;
    cells = (uint8_t*)calloc(metadata->bucket_size, 1);
    for (i = 0; !err && i < cuckoo_opts->cuckoo_size; ++i) {
        if (table[i].origin_bucket_index != EMPTY_BUCKET_MARKER) {
            ++count;
            if (cells[table[i].origin_bucket_index]) err = ERROR_CHECK_FAIL_CUCKOO_DUPLICATES;
            else ++cells[table[i].origin_bucket_index];
        }
    }
    free(cells);
    if (!err && count != metadata->bucket_size) err = ERROR_CHECK_FAIL_NOT_PERFECT;
    return err;
}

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
            idx = ((uint64_t)hval * (uint64_t)metadata->bucket_size) >> 32; / bad performance on DPU -> can we do better? /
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