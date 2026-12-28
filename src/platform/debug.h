#ifndef LF_DEBUG_H
#define LF_DEBUG_H

/* Enabled explicitly by Debug builds; release builds do not evaluate arguments. */
#ifdef LF_DEBUG
#include <stdio.h>
#define LF_DEBUG_LOG(...) ((void)fprintf(stderr, __VA_ARGS__))
#else
#define LF_DEBUG_LOG(...) ((void)0)
#endif

#endif
