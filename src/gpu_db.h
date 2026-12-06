#ifndef GPUFETCH_GPU_DB_H
#define GPUFETCH_GPU_DB_H

#include "gpu.h"
#include <stdbool.h>

/* Parse vendor shorthand ("n", "nvidia", "a", "amd", "i", "intel"). */
GpuVendor gpu_db_parse_vendor(const char *s);

/* Infer vendor from GPU model name (e.g. "gtx 550 ti" -> NVIDIA). */
GpuVendor gpu_db_infer_vendor(const char *query);

/* Populate GpuInfo for -f/--fake mode.
 * If query is NULL or empty, fills generic vendor info (logo-only style).
 * If query is non-empty, searches ~/.cache/gpufetch/<vendor>.json
 * (auto-downloading from open TechPowerUp-derived JSON DB via curl if needed).
 */
bool gpu_db_lookup_fake(GpuVendor vendor, const char *query, bool force_update, GpuInfo *out);

#endif /* GPUFETCH_GPU_DB_H */
