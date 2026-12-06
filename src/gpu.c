#include "gpu.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

typedef struct {
    uint16_t vendor_id;
    uint16_t device_min;
    uint16_t device_max;
    const char *uarch;
    const char *tech;
} ArchRange;

/* Common GPU device ID ranges for uArch & lithography detection */
static const ArchRange k_arch_ranges[] = {
    /* AMD Radeon */
    {0x1002, 0x67df, 0x67df, "Polaris (GCN 4.0)",    "14nm"},
    {0x1002, 0x67ef, 0x67ff, "Polaris (GCN 4.0)",    "14nm"},
    {0x1002, 0x6980, 0x699f, "Polaris (GCN 4.0)",    "14nm"},
    {0x1002, 0x6860, 0x687f, "Vega (GCN 5.0)",       "14nm"},
    {0x1002, 0x66a0, 0x66af, "Vega 20 (GCN 5.1)",    "7nm"},
    {0x1002, 0x7310, 0x731f, "RDNA 1 (Navi 10)",     "7nm"},
    {0x1002, 0x7340, 0x734f, "RDNA 1 (Navi 14)",     "7nm"},
    {0x1002, 0x73a0, 0x73bf, "RDNA 2 (Navi 21)",     "7nm"},
    {0x1002, 0x73df, 0x73df, "RDNA 2 (Navi 22)",     "7nm"},
    {0x1002, 0x73ef, 0x73ff, "RDNA 2 (Navi 23)",     "7nm"},
    {0x1002, 0x7420, 0x743f, "RDNA 2 (Navi 24)",     "6nm"},
    {0x1002, 0x7440, 0x744f, "RDNA 3 (Navi 31)",     "5nm/6nm"},
    {0x1002, 0x7470, 0x748f, "RDNA 3 (Navi 32/33)",  "5nm/6nm"},
    {0x1002, 0x7550, 0x755f, "RDNA 4 (Navi 48)",     "4nm"},
    {0x1002, 0x15bf, 0x15bf, "RDNA 3 (Phoenix iGPU)","4nm"},
    {0x1002, 0x1636, 0x164f, "Vega (Renoir/Cezanne)","7nm"},

    /* NVIDIA GeForce / Quadro / RTX */
    {0x10de, 0x1380, 0x13ff, "Maxwell (GM107/GM20x)", "28nm"},
    {0x10de, 0x1400, 0x143f, "Maxwell (GM206)",       "28nm"},
    {0x10de, 0x15f0, 0x15ff, "Pascal (GP100)",        "16nm"},
    {0x10de, 0x1b00, 0x1d8f, "Pascal (GP10x)",        "16nm/14nm"},
    {0x10de, 0x1e00, 0x1f9f, "Turing (TU10x/TU11x)",  "12nm"},
    {0x10de, 0x2180, 0x21ff, "Turing (TU116)",        "12nm"},
    {0x10de, 0x2200, 0x25ff, "Ampere (GA10x)",        "8nm"},
    {0x10de, 0x2680, 0x28ff, "Ada Lovelace (AD10x)",  "4nm"},
    {0x10de, 0x2b80, 0x2cff, "Blackwell (GB20x)",     "4nm"},

    /* Intel */
    {0x8086, 0x5690, 0x56ff, "Xe-HPG (Alchemist)",    "6nm"},
    {0x8086, 0xe200, 0xe21f, "Xe2-HPG (Battlemage)",  "5nm"},
    {0x8086, 0x4680, 0x46ff, "Xe-LP (Alder Lake)",    "10nm"},
    {0x8086, 0xa780, 0xa7af, "Xe-LP (Raptor Lake)",   "10nm"},
    {0x8086, 0x9a40, 0x9aff, "Xe-LP (Tiger Lake)",    "10nm"},
    {0x8086, 0x3e90, 0x3e9f, "Gen9.5 (Coffee Lake)",  "14nm"},
    {0x8086, 0x5910, 0x592f, "Gen9.5 (Kaby Lake)",    "14nm"},
};

static void copy_trunc(char *dst, size_t dst_sz, const char *src) {
    if (dst_sz == 0) return;
    size_t i = 0;
    while (i + 1 < dst_sz && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static bool read_file_str(const char *path, char *buf, size_t size) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    if (!fgets(buf, (int)size, f)) {
        fclose(f);
        return false;
    }
    fclose(f);
    size_t len = strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' || buf[len - 1] == ' ')) {
        buf[--len] = '\0';
    }
    return len > 0;
}

static bool read_file_u64(const char *path, uint64_t *out) {
    char buf[64];
    if (!read_file_str(path, buf, sizeof(buf))) return false;
    char *end = NULL;
    unsigned long long val = strtoull(buf, &end, 0);
    if (end == buf) return false;
    *out = (uint64_t)val;
    return true;
}

static GpuVendor vendor_from_id(uint16_t vid) {
    switch (vid) {
        case 0x1002: return GPU_VENDOR_AMD;
        case 0x10de: return GPU_VENDOR_NVIDIA;
        case 0x8086: return GPU_VENDOR_INTEL;
        default:     return GPU_VENDOR_UNKNOWN;
    }
}

static const char *default_vendor_name(GpuVendor v) {
    switch (v) {
        case GPU_VENDOR_AMD:    return "AMD / ATI";
        case GPU_VENDOR_NVIDIA: return "NVIDIA";
        case GPU_VENDOR_INTEL:  return "Intel";
        default:                return "Unknown";
    }
}

static void lookup_arch(GpuInfo *gpu) {
    size_t n = sizeof(k_arch_ranges) / sizeof(k_arch_ranges[0]);
    for (size_t i = 0; i < n; i++) {
        if (k_arch_ranges[i].vendor_id == gpu->vendor_id &&
            gpu->device_id >= k_arch_ranges[i].device_min &&
            gpu->device_id <= k_arch_ranges[i].device_max) {
            snprintf(gpu->uarch, sizeof(gpu->uarch), "%s", k_arch_ranges[i].uarch);
            snprintf(gpu->technology, sizeof(gpu->technology), "%s", k_arch_ranges[i].tech);
            return;
        }
    }
    snprintf(gpu->uarch, sizeof(gpu->uarch), "Unknown");
    snprintf(gpu->technology, sizeof(gpu->technology), "Unknown");
}

static FILE *open_pci_ids(void) {
    static const char *paths[] = {
        "/usr/share/hwdata/pci.ids",
        "/usr/share/misc/pci.ids",
        "/usr/share/pci.ids",
        NULL
    };
    for (int i = 0; paths[i]; i++) {
        FILE *f = fopen(paths[i], "r");
        if (f) return f;
    }
    return NULL;
}

static void lookup_pci_ids(GpuInfo *gpu) {
    FILE *f = open_pci_ids();
    if (!f) {
        snprintf(gpu->vendor_name, sizeof(gpu->vendor_name), "%s", default_vendor_name(gpu->vendor));
        snprintf(gpu->name, sizeof(gpu->name), "PCI Device %04x:%04x", gpu->vendor_id, gpu->device_id);
        return;
    }

    char line[512];
    bool in_vendor = false;
    bool in_device = false;
    bool got_subvendor = false;
    char dev_name[GPUFETCH_STR_LEN] = {0};
    char sub_name[GPUFETCH_STR_LEN] = {0};

    char vid_hex[8], did_hex[8], svid_hex[8], sdid_hex[8];
    snprintf(vid_hex, sizeof(vid_hex), "%04x", gpu->vendor_id);
    snprintf(did_hex, sizeof(did_hex), "%04x", gpu->device_id);
    snprintf(svid_hex, sizeof(svid_hex), "%04x", gpu->subsys_vendor_id);
    snprintf(sdid_hex, sizeof(sdid_hex), "%04x", gpu->subsys_device_id);

    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        if (line[0] == 'C' && line[1] == ' ') break; /* Device classes section starts */

        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }

        if (line[0] != '\t') {
            /* Top-level vendor line: "1002  Advanced Micro Devices, Inc. [AMD/ATI]" */
            in_vendor = (strncasecmp(line, vid_hex, 4) == 0 && isspace((unsigned char)line[4]));
            in_device = false;
            if (in_vendor) {
                const char *p = line + 4;
                while (*p && isspace((unsigned char)*p)) p++;
                copy_trunc(gpu->vendor_name, sizeof(gpu->vendor_name), p);
            }
            if (!got_subvendor && gpu->subsys_vendor_id != 0 &&
                strncasecmp(line, svid_hex, 4) == 0 && isspace((unsigned char)line[4])) {
                const char *p = line + 4;
                while (*p && isspace((unsigned char)*p)) p++;
                copy_trunc(gpu->subvendor_name, sizeof(gpu->subvendor_name), p);
                got_subvendor = true;
            }
        } else if (in_vendor && line[0] == '\t' && line[1] != '\t') {
            /* Device line: "\t67df  Ellesmere [Radeon RX ...]" */
            if (strncasecmp(line + 1, did_hex, 4) == 0 && isspace((unsigned char)line[5])) {
                in_device = true;
                const char *p = line + 5;
                while (*p && isspace((unsigned char)*p)) p++;
                copy_trunc(dev_name, sizeof(dev_name), p);
            } else {
                in_device = false;
            }
        } else if (in_device && line[0] == '\t' && line[1] == '\t') {
            /* Subsystem line: "\t\t174b e347  ..." */
            if (len >= 13 &&
                strncasecmp(line + 2, svid_hex, 4) == 0 &&
                isspace((unsigned char)line[6]) &&
                strncasecmp(line + 7, sdid_hex, 4) == 0 &&
                isspace((unsigned char)line[11])) {
                const char *p = line + 11;
                while (*p && isspace((unsigned char)*p)) p++;
                copy_trunc(sub_name, sizeof(sub_name), p);
            }
        }
    }
    fclose(f);

    if (gpu->vendor_name[0] == '\0') {
        snprintf(gpu->vendor_name, sizeof(gpu->vendor_name), "%s", default_vendor_name(gpu->vendor));
    }

    if (sub_name[0] != '\0') {
        snprintf(gpu->name, sizeof(gpu->name), "%s", sub_name);
    } else if (dev_name[0] != '\0') {
        /* Extract bracketed marketing name if present, e.g. "Ellesmere [Radeon RX ...]" */
        char *lbr = strchr(dev_name, '[');
        char *rbr = lbr ? strrchr(lbr, ']') : NULL;
        if (lbr && rbr && rbr > lbr + 1) {
            *rbr = '\0';
            snprintf(gpu->name, sizeof(gpu->name), "%s", lbr + 1);
        } else {
            snprintf(gpu->name, sizeof(gpu->name), "%s", dev_name);
        }
    } else {
        snprintf(gpu->name, sizeof(gpu->name), "%s GPU [%04x:%04x]",
                 default_vendor_name(gpu->vendor), gpu->vendor_id, gpu->device_id);
    }
}

static void parse_dpm_clocks(const char *path, int *max_mhz, int *cur_mhz) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128];
    int max_v = 0;
    int cur_v = 0;
    while (fgets(line, sizeof(line), f)) {
        int idx = 0, mhz = 0;
        if (sscanf(line, "%d: %dMhz", &idx, &mhz) == 2 ||
            sscanf(line, "%d: %dMHz", &idx, &mhz) == 2) {
            if (mhz > max_v) max_v = mhz;
            if (strchr(line, '*')) cur_v = mhz;
        }
    }
    fclose(f);
    if (max_v > 0) *max_mhz = max_v;
    if (cur_v > 0) *cur_mhz = cur_v;
}

static void probe_hwmon(const char *dev_path, GpuInfo *gpu) {
    char hwmon_dir[600];
    snprintf(hwmon_dir, sizeof(hwmon_dir), "%s/hwmon", dev_path);
    DIR *d = opendir(hwmon_dir);
    if (!d) return;

    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strncmp(ent->d_name, "hwmon", 5) != 0) continue;
        char path[1024];
        uint64_t val = 0;

        snprintf(path, sizeof(path), "%s/%s/temp1_input", hwmon_dir, ent->d_name);
        if (gpu->temp_c < 0 && read_file_u64(path, &val)) {
            gpu->temp_c = (int)(val / 1000);
        }

        snprintf(path, sizeof(path), "%s/%s/power1_average", hwmon_dir, ent->d_name);
        if (gpu->power_w < 0.0 && read_file_u64(path, &val)) {
            gpu->power_w = (double)val / 1000000.0;
        } else {
            snprintf(path, sizeof(path), "%s/%s/power1_input", hwmon_dir, ent->d_name);
            if (gpu->power_w < 0.0 && read_file_u64(path, &val)) {
                gpu->power_w = (double)val / 1000000.0;
            }
        }
    }
    closedir(d);
}

static void probe_pcie(const char *dev_path, GpuInfo *gpu) {
    char path[1024], speed[64] = {0}, width[32] = {0};
    snprintf(path, sizeof(path), "%s/current_link_speed", dev_path);
    if (!read_file_str(path, speed, sizeof(speed))) {
        snprintf(path, sizeof(path), "%s/max_link_speed", dev_path);
        read_file_str(path, speed, sizeof(speed));
    }
    snprintf(path, sizeof(path), "%s/current_link_width", dev_path);
    if (!read_file_str(path, width, sizeof(width))) {
        snprintf(path, sizeof(path), "%s/max_link_width", dev_path);
        read_file_str(path, width, sizeof(width));
    }

    if (speed[0] && width[0]) {
        const char *gen = "";
        if (strstr(speed, "2.5")) gen = "PCIe 1.0";
        else if (strstr(speed, "5.0")) gen = "PCIe 2.0";
        else if (strstr(speed, "8.0")) gen = "PCIe 3.0";
        else if (strstr(speed, "16.0")) gen = "PCIe 4.0";
        else if (strstr(speed, "32.0")) gen = "PCIe 5.0";
        if (gen[0]) {
            snprintf(gpu->pcie_link, sizeof(gpu->pcie_link), "%s x%s (%s)", gen, width, speed);
        } else {
            snprintf(gpu->pcie_link, sizeof(gpu->pcie_link), "x%s @ %s", width, speed);
        }
    }
}

static void probe_nvidia_smi(GpuInfo *gpu) {
    if (gpu->bus_id[0] == '\0') return;
    char cmd[256];
    snprintf(cmd, sizeof(cmd),
             "nvidia-smi -i %s --query-gpu=name,memory.total,memory.used,clocks.max.graphics,clocks.max.memory,temperature.gpu,power.draw --format=csv,noheader,nounits 2>/dev/null",
             gpu->bus_id);
    FILE *p = popen(cmd, "r");
    if (!p) return;

    char line[512];
    if (fgets(line, sizeof(line), p)) {
        char name[128] = {0};
        unsigned long long mem_tot = 0, mem_used = 0;
        int clk_gfx = 0, clk_mem = 0, temp = -1;
        double pwr = -1.0;

        /* CSV: name, mem_tot, mem_used, clk_gfx, clk_mem, temp, pwr */
        char *tok = strtok(line, ",");
        int field = 0;
        while (tok) {
            while (*tok == ' ') tok++;
            switch (field) {
                case 0: snprintf(name, sizeof(name), "%s", tok); break;
                case 1: mem_tot = strtoull(tok, NULL, 10); break;
                case 2: mem_used = strtoull(tok, NULL, 10); break;
                case 3: clk_gfx = atoi(tok); break;
                case 4: clk_mem = atoi(tok); break;
                case 5: temp = atoi(tok); break;
                case 6: pwr = atof(tok); break;
                default: break;
            }
            field++;
            tok = strtok(NULL, ",");
        }
        if (name[0]) snprintf(gpu->name, sizeof(gpu->name), "%s", name);
        if (mem_tot > 0) gpu->vram_bytes = mem_tot * 1024ULL * 1024ULL;
        if (mem_used > 0) gpu->vram_used_bytes = mem_used * 1024ULL * 1024ULL;
        if (clk_gfx > 0) gpu->max_core_mhz = clk_gfx;
        if (clk_mem > 0) gpu->max_mem_mhz = clk_mem;
        if (temp >= 0) gpu->temp_c = temp;
        if (pwr >= 0.0) gpu->power_w = pwr;
    }
    pclose(p);
}

static void parse_uevent(const char *dev_path, GpuInfo *gpu) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/uevent", dev_path);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (strncmp(line, "DRIVER=", 7) == 0) {
            copy_trunc(gpu->driver, sizeof(gpu->driver), line + 7);
        } else if (strncmp(line, "PCI_SLOT_NAME=", 14) == 0) {
            copy_trunc(gpu->bus_id, sizeof(gpu->bus_id), line + 14);
        }
    }
    fclose(f);
}

static bool probe_drm_card(const char *card_name, GpuInfo *gpu) {
    memset(gpu, 0, sizeof(*gpu));
    gpu->temp_c = -1;
    gpu->power_w = -1.0;
    copy_trunc(gpu->drm_card, sizeof(gpu->drm_card), card_name);

    char dev_path[512], path[1024];
    snprintf(dev_path, sizeof(dev_path), "/sys/class/drm/%s/device", card_name);

    uint64_t v = 0;
    snprintf(path, sizeof(path), "%s/vendor", dev_path);
    if (!read_file_u64(path, &v)) return false;
    gpu->vendor_id = (uint16_t)v;
    gpu->vendor = vendor_from_id(gpu->vendor_id);

    snprintf(path, sizeof(path), "%s/device", dev_path);
    if (!read_file_u64(path, &v)) return false;
    gpu->device_id = (uint16_t)v;

    snprintf(path, sizeof(path), "%s/subsystem_vendor", dev_path);
    if (read_file_u64(path, &v)) gpu->subsys_vendor_id = (uint16_t)v;

    snprintf(path, sizeof(path), "%s/subsystem_device", dev_path);
    if (read_file_u64(path, &v)) gpu->subsys_device_id = (uint16_t)v;

    parse_uevent(dev_path, gpu);
    lookup_pci_ids(gpu);
    lookup_arch(gpu);
    probe_pcie(dev_path, gpu);
    probe_hwmon(dev_path, gpu);

    /* AMD sysfs VRAM & DPM clocks */
    snprintf(path, sizeof(path), "%s/mem_info_vram_total", dev_path);
    read_file_u64(path, &gpu->vram_bytes);

    snprintf(path, sizeof(path), "%s/mem_info_vram_used", dev_path);
    read_file_u64(path, &gpu->vram_used_bytes);

    snprintf(path, sizeof(path), "%s/pp_dpm_sclk", dev_path);
    parse_dpm_clocks(path, &gpu->max_core_mhz, &gpu->cur_core_mhz);

    snprintf(path, sizeof(path), "%s/pp_dpm_mclk", dev_path);
    int dummy = 0;
    parse_dpm_clocks(path, &gpu->max_mem_mhz, &dummy);

    /* Intel i915 max freq */
    if (gpu->vendor == GPU_VENDOR_INTEL && gpu->max_core_mhz == 0) {
        snprintf(path, sizeof(path), "/sys/class/drm/%s/gt_max_freq_mhz", card_name);
        if (read_file_u64(path, &v)) gpu->max_core_mhz = (int)v;
    }

    /* NVIDIA fallback via nvidia-smi */
    if (gpu->vendor == GPU_VENDOR_NVIDIA) {
        probe_nvidia_smi(gpu);
    }

    return true;
}

int gpu_probe_all(GpuList *list) {
    memset(list, 0, sizeof(*list));
    DIR *d = opendir("/sys/class/drm");
    if (!d) return 0;

    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && list->count < GPUFETCH_MAX_GPUS) {
        if (strncmp(ent->d_name, "card", 4) != 0) continue;
        if (!isdigit((unsigned char)ent->d_name[4])) continue;
        if (strchr(ent->d_name, '-') != NULL) continue; /* skip connectors like card1-DP-1 */

        GpuInfo info;
        if (probe_drm_card(ent->d_name, &info)) {
            list->gpus[list->count++] = info;
        }
    }
    closedir(d);
    return list->count;
}
