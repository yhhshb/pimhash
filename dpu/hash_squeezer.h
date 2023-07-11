#ifndef HASH_SQUEEZER_H
#define HASH_SQUEEZER_H

#include "dpu_types.h"

int squeeze_hashes(host_hash_t const * const bucket, bucket_size_t size, bucket_seed_t* squeeze_seed, dpu_hash_t* squeezed_bucket);

#endif /*HASH_SQUEEZER_H*/