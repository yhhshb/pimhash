#include <string.h>
#include <assert.h>

#include "../include/cuckoo_common.h"

long roundup(long numToRound, long multiple) 
{
    assert(multiple && ((multiple & (multiple - 1)) == 0));
    return (numToRound + multiple - 1) & -multiple;
}

int ict_init(cuckoo_table_t table,  dpu_size_t size) {
    dpu_size_t i;
    if (table == NULL) return ERROR_NULL_OBJECT;
    for (i = 0; i < size; ++i) {
        table[i].origin_bucket_index = EMPTY_BUCKET_MARKER;
    }
    return SUCCESS;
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
