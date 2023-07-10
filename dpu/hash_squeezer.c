#include <stdlib.h>
#include "hash_squeezer.h"
#include "dpu_array.h"

typedef dpu_hash_t buffer_value_t;
typedef dpu_array_t(dpu_hash_t) buffer_t;

int try_seed(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t seed, buffer_t const buffer);

int squeeze_hashes(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t* squeeze_seed) {
    buffer_t buffer;
    int err;
    if (bucket == NULL) return ERROR_NULL_OBJECT;
    if (squeeze_seed == NULL) return ERROR_NULL_OBJECT;
    *squeeze_seed = 0;
    if ((err = dat_create(buffer_value_t, &buffer, size)) != SUCCESS) return err;
    err = ERROR_DUPLICATED_HASH;
    while (err == ERROR_DUPLICATED_HASH && squeeze_seed != BUCKET_SEED_MAX) {
        err = try_seed(bucket, size, *squeeze_seed, buffer);
        if (err != ERROR_DUPLICATED_HASH && err != SUCCESS) {
            dat_destroy(&buffer); /*clean before throwing*/
            return err;
        }
        ++(*squeeze_seed);
    }
    dat_destroy(&buffer);
    return SUCCESS;
}

/* try_seed is quadratic in the number of keys inside the buckets but,
 * since we expect at most ~5000 keys it should be reasonably fast in practice
 * without being too complex for the DPUs (and the the guy who's writing the code)
 */
int try_seed(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t seed, buffer_t const buffer) {
    bucket_size_t i, j;
    int err;
    for (i = 0; i < size; ++i) {
        if ((err = dat_set(buffer_value_t, buffer, i, (dpu_hash_t) pengyhash32((void const*)&bucket[i], sizeof(host_hash_t), seed))) != SUCCESS) {
            return err;
        }
        for(j = 0; j < i; ++j) {
            if (dat_at(buffer_value_t, buffer, i) == dat_at(buffer, j)) {
                return ERROR_DUPLICATED_HASH;
            }
        }
    }
    return SUCCESS;
}