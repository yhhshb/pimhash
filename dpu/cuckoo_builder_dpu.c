#include <defs.h>
#include <alloc.h>
#include <barrier.h>
#include <mram.h>

#include "cuckoo_builder.h"

__mram_noinit cuckoo_opt_t cuckoo_opts;
__mram_noinit dpu_hash_t bucket[MAX_BUCKET_SIZE];
__mram_noinit assignment_t assignments[MAX_BUCKET_SIZE]; // pack construction seed at the end of the buffer

BARRIER_INIT(barrier, NR_TASKLETS)

static inline int ict_build(cuckoo_opt_t const * const options, dpu_hash_t const * const bucket, cuckoo_opt_t* table, assignment_t* assignments)
{
    bucket_size_t i, origin_i, origin_j;
    dpu_size_t hval;
    dpu_size_t trials, count;
    bucket_size_t idx;
    uint8_t current_hash_index;
    int err;

    count = 0;
    err = SUCCESS;
    for (i = 0; !err && i < options->bucket_size; ++i) {
        trials = 0;
        origin_i = i;
        do {
            hval = get_key_mask(bucket[origin_i], cuckoo_opts); /* reusing hval variable and hashing actual key */
            current_hash_index = assignments[origin_i] & hval;
            hval = pengyhash32(&bucket[origin_i], sizeof(dpu_hash_t), options->seed + current_hash_index);
            idx = ((uint64_t)hval * (uint64_t)cuckoo_opts->cuckoo_size) >> 32; /* bad performance on DPU -> can we do better? */
            err = ict_at(table, cuckoo_opts->cuckoo_size, idx, &origin_j);
        #ifdef RATTLE_KICKING
            if (origin_j == EMPTY_BUCKET_MARKER || assignments[origin_i] >= assignments[origin_j]) {
        #endif
                table[idx].origin_bucket_index = origin_i;
        #ifdef RATTLE_KICKING
            } else {
                origin_j = origin_i;
            }
        #endif
            ++trials;
            ++count;
            origin_i = origin_j;
            if (origin_i != EMPTY_BUCKET_MARKER) ++assignments[origin_i];
        } while (!err && origin_i != EMPTY_BUCKET_MARKER && trials < MAX_TRIALS);
        if (trials >= MAX_TRIALS) err = ERROR_OUT_OF_BOUND;
    }
    return err;
}

int main(int argc, char** argv) {
    cuckoo_opt_t options; /* 128 bytes */
    dpu_hash_t input[MAX_BUCKET_SIZE]; /* squeezed_seeds (4 * 8000) ~= 32 K of space */
    assignment_t output[MAX_BUCKET_SIZE]; /* allocate assignments in WRAM (1 * 8004) = 8 KB*/
    cuckoo_table_t ct = cell_t[MAX_BUCKET_SIZE]; /* allocate cuckoo table (2 * 8000) = 16 KB */
    bucket_seed_t seed;
    /* total = 32 + 8 + 16 = 56 KB (+ 132 bytes) */

    seed = 0;
    if (!me()) { /* setup done by tasklet 0 */
        mem_reset();
        mram_read(&cuckoo_opts, &options, sizeof(cuckoo_opt_t));
        mram_read(bucket, input, MAX_BUCKET_SIZE);
        ict_init(ct, cuckoo_opts.cuckoo_size);
        while ((err = ict_build(&options, input, ct, output)) != SUCCESS) { 
            ++seed;
            if (seed == 0) return ERROR_SEED_OVERFLOW;
            ict_init(ct, cuckoo_opts.cuckoo_size);
            memset(output, 0, options.bucket_size * sizeof(assignment_t));
        }
    }
    mram_write(output, assignments, options.bucket_size); // No race conditions since each tasklet handles one single pair of sequences
    mram_write((void*)&seed, assignments[options.bucket_size], sizeof(seed));
    barrier_wait(&barrier);
    /* everything is done by tasklet 0 to limit memory usage */
    return 0;
}