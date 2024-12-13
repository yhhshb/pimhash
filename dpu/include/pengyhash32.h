#ifndef PENGYHASH32_H
#define PENGYHASH32_H

#include <stdint.h>
#include <stddef.h>

uint32_t pengyhash32(const void *key, uint32_t size, uint32_t seed);

#endif
