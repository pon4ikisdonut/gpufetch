#ifndef GPUFETCH_ASCII_H
#define GPUFETCH_ASCII_H

#include "gpu.h"

typedef struct {
    const char *const *lines;
    int line_count;
    int width;
    const char *primary_color;   /* ANSI escape for logo & keys */
    const char *accent_color;    /* ANSI escape for highlights */
} AsciiLogo;

const AsciiLogo *ascii_get_logo(GpuVendor vendor);

#endif /* GPUFETCH_ASCII_H */
