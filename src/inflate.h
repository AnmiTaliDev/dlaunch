#ifndef DLAUNCH_INFLATE_H
#define DLAUNCH_INFLATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool inflate_raw(const uint8_t *src, size_t src_len, size_t size_hint, uint8_t **out, size_t *out_len, size_t *consumed);

#endif
