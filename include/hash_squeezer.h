#ifndef HASH_SQUEEZER_H
#define HASH_SQUEEZER_H

#include "../dpu/include/dpu_types.h"

dpu_hash_t get_squeezed_hash(host_hash_t inhash, bucket_seed_t squeeze_seed);
int squeeze_hashes(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t* squeeze_seed, dpu_hash_t* squeezed_bucket);

#endif /*HASH_SQUEEZER_H*/
