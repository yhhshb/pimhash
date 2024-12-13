#ifndef CUCKOO_DEBUG_HELPER_H
#define CUCKOO_DEBUG_HELPER_H

#include "../dpu/include/cuckoo_common.h"

void print_bucket_info(host_hash_t const * const bucket, bucket_metadata_t const * const metadata, cuckoo_opt_t const * const cuckoo_opts);
int ict_create(cuckoo_table_t* table, dpu_size_t size);
int ict_destroy(cuckoo_table_t* table);
int try_building_cuckoo_table(dpu_hash_t const * const squeezed_bucket, bucket_metadata_t* metadata, cuckoo_opt_t cuckoo_opts, uint8_t verbose);

#endif
