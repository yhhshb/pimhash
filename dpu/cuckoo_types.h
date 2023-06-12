#ifndef CUCKOO_TYPES_H
#define CUCKOO_TYPES_H

typedef unsigned short bucket_size_t;
typedef unsigned char cuckoo_trial_t;

typedef struct {
    bucket_size_t bucket_size;
    cuckoo_trial_t hash_function_index;
} bucket_metadata_t;

#endif