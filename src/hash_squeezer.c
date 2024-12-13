#include <stdlib.h>
#include "../include/hash_squeezer.h"
#include "../dpu/include/pengyhash32.h"

typedef dpu_hash_t buffer_value_t;

int try_seed(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t seed, dpu_hash_t* const buffer);

int squeeze_hashes(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t* squeeze_seed, dpu_hash_t* squeezed_bucket) {
    int err;
    if (bucket == NULL) return ERROR_NULL_OBJECT;
    if (squeeze_seed == NULL) return ERROR_NULL_OBJECT;
    *squeeze_seed = BUCKET_SEED_MAX;
    // if ((err = dat_create_squeezed(&buffer, size, 2, DPU_MAX_TRANSFER_SIZE)) != SUCCESS) return err;
    err = ERROR_DUPLICATED_HASH;
    do {
        ++(*squeeze_seed);
        if ((*squeeze_seed) == BUCKET_SEED_MAX) return ERROR_SEED_OVERFLOW;
        err = try_seed(bucket, size, *squeeze_seed, squeezed_bucket);
    } while (err == ERROR_DUPLICATED_HASH);
    return err;
}

/* try_seed is quadratic in the number of keys inside the buckets but,
 * since we expect at most ~5000 keys it should be reasonably fast in practice
 * without being too complex for the DPUs (and the the guy who's writing the code)
 */
int try_seed(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t seed, dpu_hash_t* const buffer) {
    bucket_size_t i, j;
    int err;
    for (i = 0; i < size; ++i) {
        buffer[i] = get_squeezed_hash(bucket[i], seed);
        for(j = 0; j < i; ++j) {
            if (buffer[i] == buffer[j]) return ERROR_DUPLICATED_HASH;
        }
    }
    return SUCCESS;
}

dpu_hash_t get_squeezed_hash(host_hash_t inhash, bucket_seed_t squeeze_seed)
{
    return (dpu_hash_t) pengyhash32((void const*)(&inhash), sizeof(host_hash_t), squeeze_seed);
}