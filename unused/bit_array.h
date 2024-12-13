#ifndef BIT_ARRAY_H
#define BIT_ARRAY_H

#include "dpu_types.h"

#define MOD8_SHIFT 3
#define REM8_MASK 0x00000007

typedef uint8_t* bv_t;

int bv_create(bv_t* bv_ptr, dpu_size_t size);
int bv_init(bv_t bv, dpu_size_t size);
int bv_put(bv_t bv, dpu_size_t size, dpu_size_t pos, uint8_t val);
int bv_at(bv_t bv, dpu_size_t size, dpu_size_t pos, uint8_t* val);
int bv_destroy(bv_t bv_ptr);

#endif /*BIT_ARRAY_H*/
