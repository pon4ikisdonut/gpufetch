#include "printer.h"
#include "ascii.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_INFO_ROWS 32
#define MAX_FILE_LOGO_LINES 64

typedef enum {
    ROW_KV = 0,
    ROW_TITLE,
    ROW_BREAK,
    ROW_SEPARATOR
} RowKind;

typedef struct {
    RowKind kind;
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

static void add_kv_row(InfoRow *rows, int *count, const char *default_key,
                       const char *override_key, const char *val) {
    if (*count >= MAX_INFO_ROWS || !val || val[0] == '\0') return;
    const char *k = (override_key && override_key[0]) ? override_key : default_key;
    rows[*count].kind = ROW_KV;
    snprintf(rows[*count].key, sizeof(rows[*count].key), "%s", k);
    snprintf(rows[*count].val, sizeof(rows[*count].val), "%s", val);
    (*count)++;
}

static void add_special_row(InfoRow *rows, int *count, RowKind kind, const char *val) {
    if (*count >= MAX_INFO_ROWS) return;
    rows[*count].kind = kind;
    rows[*count].key[0] = '\0';
    if (val) snprintf(rows[*count].val, sizeof(rows[*count].val), "%s", val);
    else rows[*count].val[0] = '\0';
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

static const AsciiLogo *select_builtin_logo(const GpuInfo *gpu, const GpufetchConfig *cfg) {
    switch (cfg->logo_type) {
        case LOGO_AMD:     return ascii_get_logo(GPU_VENDOR_AMD);
        case LOGO_NVIDIA:  return ascii_get_logo(GPU_VENDOR_NVIDIA);
        case LOGO_INTEL:   return ascii_get_logo(GPU_VENDOR_INTEL);
        case LOGO_GENERIC: return ascii_get_logo(GPU_VENDOR_UNKNOWN);
        case LOGO_AUTO:
        default:           return ascii_get_logo(gpu->vendor);
    }
}

static int load_file_logo(const char *path, char lines[MAX_FILE_LOGO_LINES][256], int *out_width) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int count = 0;
    int max_w = 0;
    while (count < MAX_FILE_LOGO_LINES && fgets(lines[count], 256, f)) {
        size_t len = strlen(lines[count]);
        while (len > 0 && (lines[count][len - 1] == '\n' || lines[count][len - 1] == '\r')) {
            lines[count][--len] = '\0';
        }
        int w = utf8_display_width(lines[count]);
        if (w > max_w) max_w = w;
        count++;
    }
    fclose(f);
    *out_width = max_w;
    return count;
}

void print_gpu_info(const GpuInfo *gpu, const GpufetchConfig *cfg, bool use_color) {
    if (cfg->no_color) use_color = false;

    const AsciiLogo *builtin = select_builtin_logo(gpu, cfg);
    char file_lines[MAX_FILE_LOGO_LINES][256];
    int logo_lines_count = builtin->line_count;
    int logo_width = builtin->width;
    bool using_file_logo = false;

    if (cfg->logo_type == LOGO_NONE) {
        logo_lines_count = 0;
        logo_width = 0;
    } else if (cfg->logo_type == LOGO_FILE && cfg->logo_source[0]) {
        int fw = 0;
        int fc = load_file_logo(cfg->logo_source, file_lines, &fw);
        if (fc > 0) {
            using_file_logo = true;
            logo_lines_count = fc;
            logo_width = fw;
        }
    }

    const char *c_logo = "";
    const char *c_key  = "";
    const char *c_val  = "";
    const char *c_rst  = "";

    if (use_color) {
        c_logo = cfg->logo_color[0]  ? cfg->logo_color  : builtin->primary_color;
        c_key  = cfg->key_color[0]   ? cfg->key_color   : c_logo;
        c_val  = cfg->value_color[0] ? cfg->value_color : builtin->accent_color;
        c_rst  = "\033[0m";
    }

    InfoRow rows[MAX_INFO_ROWS];
    int n_rows = 0;
    char tmp[600];

    for (int i = 0; i < cfg->module_count; i++) {
        const ModuleEntry *m = &cfg->modules[i];
        switch (m->type) {
            case MOD_TITLE:
                add_special_row(rows, &n_rows, ROW_TITLE, gpu->name);
                break;
            case MOD_BREAK:
                add_special_row(rows, &n_rows, ROW_BREAK, NULL);
                break;
            case MOD_SEPARATOR:
                add_special_row(rows, &n_rows, ROW_SEPARATOR, "──────────────────────────────");
                break;
            case MOD_CUSTOM:
                add_kv_row(rows, &n_rows, "Custom", m->key, m->format);
                break;
            case MOD_NAME:
                add_kv_row(rows, &n_rows, "Name", m->key, gpu->name);
                break;
            case MOD_UARCH:
                add_kv_row(rows, &n_rows, "uArch", m->key, gpu->uarch);
                break;
            case MOD_TECHNOLOGY:
                if (gpu->technology[0] && strcmp(gpu->technology, "Unknown") != 0) {
                    add_kv_row(rows, &n_rows, "Technology", m->key, gpu->technology);
                }
                break;
            case MOD_VENDOR:
                add_kv_row(rows, &n_rows, "Vendor", m->key, gpu->vendor_name);
                break;
            case MOD_SUBVENDOR:
                if (gpu->subvendor_name[0]) {
                    add_kv_row(rows, &n_rows, "Subvendor", m->key, gpu->subvendor_name);
                }
                break;
            case MOD_DRIVER:
                if (gpu->driver[0]) {
                    add_kv_row(rows, &n_rows, "Driver", m->key, gpu->driver);
                }
                break;
            case MOD_SHADERS:
                if (gpu->shaders > 0) {
                    snprintf(tmp, sizeof(tmp), "%d", gpu->shaders);
                    add_kv_row(rows, &n_rows, "Shaders", m->key, tmp);
                }
                break;
            case MOD_CORE_FREQ:
                if (gpu->max_core_mhz > 0) {
                    if (gpu->cur_core_mhz > 0) {
                        snprintf(tmp, sizeof(tmp), "%d MHz (current: %d MHz)", gpu->max_core_mhz, gpu->cur_core_mhz);
                    } else {
                        snprintf(tmp, sizeof(tmp), "%d MHz", gpu->max_core_mhz);
                    }
                    add_kv_row(rows, &n_rows, "Max Freq", m->key, tmp);
                }
                break;
            case MOD_MEM_FREQ:
                if (gpu->max_mem_mhz > 0) {
                    snprintf(tmp, sizeof(tmp), "%d MHz", gpu->max_mem_mhz);
                    add_kv_row(rows, &n_rows, "Mem Freq", m->key, tmp);
                }
                break;
            case MOD_VRAM:
                if (gpu->vram_bytes > 0) {
                    char total_s[64];
                    format_bytes(gpu->vram_bytes, total_s, sizeof(total_s));
                    if (gpu->vram_used_bytes > 0) {
                        double used_mib = (double)gpu->vram_used_bytes / (1024.0 * 1024.0);
                        snprintf(tmp, sizeof(tmp), "%s (used: %.0f MiB)", total_s, used_mib);
                    } else {
                        snprintf(tmp, sizeof(tmp), "%s", total_s);
                    }
                    add_kv_row(rows, &n_rows, "VRAM", m->key, tmp);
                }
                break;
            case MOD_PCIE:
                if (gpu->pcie_link[0]) {
                    add_kv_row(rows, &n_rows, "PCIe Link", m->key, gpu->pcie_link);
                }
                break;
            case MOD_TEMPERATURE:
                if (gpu->temp_c >= 0) {
                    snprintf(tmp, sizeof(tmp), "%d °C", gpu->temp_c);
                    add_kv_row(rows, &n_rows, "Temperature", m->key, tmp);
                }
                break;
            case MOD_POWER:
                if (gpu->power_w > 0.0) {
                    snprintf(tmp, sizeof(tmp), "%.1f W", gpu->power_w);
                    add_kv_row(rows, &n_rows, "Power", m->key, tmp);
                }
                break;
            case MOD_PCI_ID:
                if (gpu->bus_id[0]) {
                    snprintf(tmp, sizeof(tmp), "%s (%04x:%04x)", gpu->bus_id, gpu->vendor_id, gpu->device_id);
                    add_kv_row(rows, &n_rows, "PCI ID", m->key, tmp);
                }
                break;
        }
    }

    int effective_logo_lines = logo_lines_count + (logo_lines_count > 0 ? cfg->pad_top : 0);
    int total_lines = (effective_logo_lines > n_rows) ? effective_logo_lines : n_rows;
    int info_offset = (effective_logo_lines > n_rows) ? (effective_logo_lines - n_rows) / 2 : 0;
    int key_w = cfg->key_width > 0 ? cfg->key_width : 12;

    printf("\n");
    for (int i = 0; i < total_lines; i++) {
        if (logo_lines_count > 0) {
            for (int p = 0; p < cfg->pad_left; p++) putchar(' ');
            int li = i - cfg->pad_top;
            if (li >= 0 && li < logo_lines_count) {
                const char *line = using_file_logo ? file_lines[li] : builtin->lines[li];
                int w = utf8_display_width(line);
                int pad = (logo_width > w) ? (logo_width - w) : 0;
                printf("%s%s%s%*s", c_logo, line, c_rst, pad, "");
            } else {
                printf("%*s", logo_width, "");
            }
            for (int p = 0; p < cfg->pad_right; p++) putchar(' ');
        }

        int r = i - info_offset;
        if (r >= 0 && r < n_rows) {
            const InfoRow *row = &rows[r];
            if (row->kind == ROW_TITLE) {
                printf("%s%s%s", c_key, row->val, c_rst);
            } else if (row->kind == ROW_SEPARATOR) {
                printf("%s%s%s", c_key, row->val, c_rst);
            } else if (row->kind == ROW_KV) {
                char key_buf[48];
                snprintf(key_buf, sizeof(key_buf), "%s%s", row->key, cfg->separator);
                printf("%s%-*s%s %s%s%s", c_key, key_w + (int)strlen(cfg->separator), key_buf, c_rst,
                       c_val, row->val, c_rst);
            }
        }
        printf("\n");
    }
    printf("\n");
}
