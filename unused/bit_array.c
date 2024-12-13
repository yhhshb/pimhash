#include <stdlib.h>
#include <string.h>
#include "../include/bit_array.h"

int bv_create(bv_t* bv_ptr, dpu_size_t size) {
    if (bv_ptr == NULL) return ERROR_NULL_OBJECT;
    *bv_ptr = (bv_t) malloc((size >> 2)); // 2 * (size / 8) = size / 4 = size >> 2
    return SUCCESS;
}

int bv_init(bv_t bv, dpu_size_t size) {
    if (bv == NULL) return ERROR_NULL_OBJECT;
    memset((void*)(bv), 0x00, size >> 2);
    return SUCCESS;
}

int bv_put(bv_t bv, dpu_size_t size, dpu_size_t pos, uint8_t val) {
    dpu_size_t shift, idx;
    if (pos >= size) return ERROR_OUT_OF_BOUND;
    shift = pos & REM8_MASK;
    idx = pos >> MOD8_SHIFT;
    if (val) bv[idx] |= ((dpu_size_t)1) << shift;
    else bv[idx] &= ~(((dpu_size_t)1) << shift);
    return SUCCESS;
}

int bv_at(bv_t bv, dpu_size_t size, dpu_size_t pos, uint8_t* val) {
    dpu_size_t shift, idx;
    if (pos >= size) return ERROR_OUT_OF_BOUND;
    shift = pos & REM8_MASK;
    idx = pos >> MOD8_SHIFT;
    *val = (bv[idx] >> shift) & 0x01;
    return SUCCESS;
}

int bv_destroy(bv_t bv_ptr) {
    if (bv_ptr == NULL) return ERROR_NULL_OBJECT;
    free(bv_ptr);
    return SUCCESS;
}
