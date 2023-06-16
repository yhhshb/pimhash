#ifndef CUCKOO_TYPES_H
#define CUCKOO_TYPES_H

typedef unsigned short bucket_size_t;
typedef unsigned int bucket_seed_t;
typedef unsigned char cuckoo_trial_t;

typedef struct {
    bucket_size_t bucket_size;
    bucket_seed_t seed;
    cuckoo_trial_t hash_function_index;
} bucket_metadata_t;

#endif