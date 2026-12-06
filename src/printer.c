#include "printer.h"
#include "ascii.h"

#include <stdio.h>
#include <string.h>

#define MAX_INFO_ROWS 16

typedef struct {
    char key[32];
    char val[600];
} InfoRow;

static int utf8_display_width(const char *s) {
    int w = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if ((*p & 0xC0) != 0x80) w++;
    }
    return w;
}

static void add_row(InfoRow *rows, int *count, const char *key, const char *val) {
    if (*count >= MAX_INFO_ROWS || !val || val[0] == '\0') return;
    snprintf(rows[*count].key, sizeof(rows[*count].key), "%s", key);
    snprintf(rows[*count].val, sizeof(rows[*count].val), "%s", val);
    (*count)++;
}

static void format_bytes(uint64_t bytes, char *buf, size_t sz) {
    double mib = (double)bytes / (1024.0 * 1024.0);
    double gib = mib / 1024.0;
    if (gib >= 1.0) {
        snprintf(buf, sz, "%.0f MiB (%.1f GiB)", mib, gib);
    } else {
        snprintf(buf, sz, "%.0f MiB", mib);
    }
}

void print_gpu_info(const GpuInfo *gpu, bool use_color) {
    const AsciiLogo *logo = ascii_get_logo(gpu->vendor);
    const char *c_pri = use_color ? logo->primary_color : "";
    const char *c_acc = use_color ? logo->accent_color  : "";
    const char *c_rst = use_color ? "\033[0m"           : "";

    InfoRow rows[MAX_INFO_ROWS];
    int n_rows = 0;
    char tmp[600];

    add_row(rows, &n_rows, "Name:", gpu->name);
    add_row(rows, &n_rows, "uArch:", gpu->uarch);
    if (gpu->technology[0] && strcmp(gpu->technology, "Unknown") != 0) {
        add_row(rows, &n_rows, "Technology:", gpu->technology);
    }

    add_row(rows, &n_rows, "Vendor:", gpu->vendor_name);
    if (gpu->subvendor_name[0]) {
        add_row(rows, &n_rows, "Subvendor:", gpu->subvendor_name);
    }

    if (gpu->driver[0]) {
        add_row(rows, &n_rows, "Driver:", gpu->driver);
    }

    if (gpu->shaders > 0) {
        snprintf(tmp, sizeof(tmp), "%d", gpu->shaders);
        add_row(rows, &n_rows, "Shaders:", tmp);
    }

    if (gpu->max_core_mhz > 0) {
        if (gpu->cur_core_mhz > 0) {
            snprintf(tmp, sizeof(tmp), "%d MHz (current: %d MHz)", gpu->max_core_mhz, gpu->cur_core_mhz);
        } else {
            snprintf(tmp, sizeof(tmp), "%d MHz", gpu->max_core_mhz);
        }
        add_row(rows, &n_rows, "Max Freq:", tmp);
    }

    if (gpu->max_mem_mhz > 0) {
        snprintf(tmp, sizeof(tmp), "%d MHz", gpu->max_mem_mhz);
        add_row(rows, &n_rows, "Mem Freq:", tmp);
    }

    if (gpu->vram_bytes > 0) {
        char total_s[64];
        format_bytes(gpu->vram_bytes, total_s, sizeof(total_s));
        if (gpu->vram_used_bytes > 0) {
            double used_mib = (double)gpu->vram_used_bytes / (1024.0 * 1024.0);
            snprintf(tmp, sizeof(tmp), "%s (used: %.0f MiB)", total_s, used_mib);
        } else {
            snprintf(tmp, sizeof(tmp), "%s", total_s);
        }
        add_row(rows, &n_rows, "VRAM:", tmp);
    }

    if (gpu->pcie_link[0]) {
        add_row(rows, &n_rows, "PCIe Link:", gpu->pcie_link);
    }

    if (gpu->temp_c >= 0) {
        snprintf(tmp, sizeof(tmp), "%d °C", gpu->temp_c);
        add_row(rows, &n_rows, "Temperature:", tmp);
    }

    if (gpu->power_w > 0.0) {
        snprintf(tmp, sizeof(tmp), "%.1f W", gpu->power_w);
        add_row(rows, &n_rows, "Power:", tmp);
    }

    if (gpu->bus_id[0]) {
        snprintf(tmp, sizeof(tmp), "%s (%04x:%04x)", gpu->bus_id, gpu->vendor_id, gpu->device_id);
        add_row(rows, &n_rows, "PCI ID:", tmp);
    }

    int total_lines = (logo->line_count > n_rows) ? logo->line_count : n_rows;
    int info_offset = (logo->line_count > n_rows) ? (logo->line_count - n_rows) / 2 : 0;

    printf("\n");
    for (int i = 0; i < total_lines; i++) {
        int pad = logo->width;
        if (i < logo->line_count) {
            int w = utf8_display_width(logo->lines[i]);
            pad = (logo->width > w) ? (logo->width - w) : 0;
            printf("%s%s%s%*s", c_pri, logo->lines[i], c_rst, pad, "");
        } else {
            printf("%*s", logo->width, "");
        }

        int r = i - info_offset;
        if (r >= 0 && r < n_rows) {
            printf("  %s%-13s%s %s%s%s", c_pri, rows[r].key, c_rst, c_acc, rows[r].val, c_rst);
        }
        printf("\n");
    }
    printf("\n");
}
