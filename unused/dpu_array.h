#ifndef DPU_ARRAY_H
#define DPU_ARRAY_H

/*
 * Library for static arrays in MRAM.
 * WRAM/MRAM management is transparent to the user.
 * 
 * TODO: use DPU supporting library to write implementation
 */

#include <stdlib.h>
#include "dpu_types.h"

#ifndef dat_inline
#ifdef _MSC_VER
#define dat_inline __inline
#else
#define dat_inline inline
#endif
#endif /* dat_inline */

#ifndef dat_unused
#if (defined __clang__ && __clang_major__ >= 3) || (defined __GNUC__ && __GNUC__ >= 3)
#define dat_unused __attribute__ ((__unused__))
#else
#define dat_unused
#endif
#endif /* dat_unused */

#define __DPU_ARRAY_TYPE(name, T) \
	typedef struct dpu_array_##name##_s { \
		dpu_size_t size; \
		T* data; \
	} dpu_array_##name##_t;

#define __DPU_ARRAY_IMPL(name, SCOPE,  T) \
    SCOPE int dat_create_##name (dpu_array_##name##_t* array, dpu_size_t size, dpu_size_t cache_block_size, dpu_size_t cache_nblocks) { \
        if (array == NULL) return ERROR_NULL_OBJECT; \
        array->size = size; \
        array->data = (T*) malloc(sizeof(T) * size); /* FIXME allocate DPU MRAM */ \
        if (array->data == NULL) return ERROR_BAD_ALLOC; \
        return SUCCESS; \
    } \
    SCOPE int dat_destroy_##name (dpu_array_##name##_t *array) { \
        if (array == NULL) return ERROR_NULL_OBJECT; \
        free(array->data); \
        array->data = NULL; \
        return SUCCESS; \
    } /*TODO*/

// #define dat_at(type, arr, idx) ()
// #define dat_set(type, arr, idx, val) ()

#define DPU_ARRAY_INSTALL_HELPER(name, SCOPE, val_t) \
	__DPU_ARRAY_TYPE(name, val_t) \
	__DPU_ARRAY_IMPL(name, SCOPE, val_t)

#define DPU_ARRAY_INSTALL(name, val_t) \
	DPU_ARRAY_INSTALL_HELPER(name, static dat_inline dat_unused, val_t)

#endif /*DPU_ARRAY_H*/
