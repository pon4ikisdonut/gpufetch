#ifndef GPUFETCH_GPU_H
#define GPUFETCH_GPU_H

#include <stdbool.h>
#include <stdint.h>

#define GPUFETCH_MAX_GPUS 16
#define GPUFETCH_STR_LEN  256

typedef enum {
    GPU_VENDOR_UNKNOWN = 0,
    GPU_VENDOR_AMD,
    GPU_VENDOR_NVIDIA,
    GPU_VENDOR_INTEL
} GpuVendor;

typedef struct {
    GpuVendor vendor;
    uint16_t vendor_id;
    uint16_t device_id;
    uint16_t subsys_vendor_id;
    uint16_t subsys_device_id;

    char vendor_name[GPUFETCH_STR_LEN];
    char subvendor_name[GPUFETCH_STR_LEN];
    char name[GPUFETCH_STR_LEN];
    char uarch[GPUFETCH_STR_LEN];
    char technology[64];
    char driver[64];
    char bus_id[32];
    char drm_card[32];

    uint64_t vram_bytes;
    uint64_t vram_used_bytes;
    int max_core_mhz;
    int cur_core_mhz;
    int max_mem_mhz;
    int temp_c;           /* -1 if unavailable */
    double power_w;       /* -1.0 if unavailable */

    char pcie_link[64];
    int shaders;          /* 0 if unknown/ambiguous */
} GpuInfo;

typedef struct {
    GpuInfo gpus[GPUFETCH_MAX_GPUS];
    int count;
} GpuList;

/* Probes all GPUs via DRM sysfs and PCI sysfs. Returns number of GPUs found. */
int gpu_probe_all(GpuList *list);

#endif /* GPUFETCH_GPU_H */
