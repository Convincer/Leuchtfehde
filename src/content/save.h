#ifndef LF_SAVE_H
#define LF_SAVE_H
#include "core/progress.h"

enum { LF_SAVE_SIZE = 36 };
bool lf_encode(uint8_t *bytes, const LfProgress *p);
bool lf_decode(LfProgress *out, const uint8_t *bytes, size_t size);
#endif
