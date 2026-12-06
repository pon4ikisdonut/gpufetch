#ifndef GPUFETCH_PRINTER_H
#define GPUFETCH_PRINTER_H

#include "config.h"
#include "gpu.h"
#include <stdbool.h>

void print_gpu_info(const GpuInfo *gpu, const GpufetchConfig *cfg, bool use_color);

#endif /* GPUFETCH_PRINTER_H */
