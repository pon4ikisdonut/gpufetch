#include "gpu_db.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define DB_BASE_URL "https://raw.githubusercontent.com/JascalAI/gpu-database/main/data"

static void str_tolower(const char *src, char *dst, size_t sz) {
    size_t i = 0;
    while (i + 1 < sz && src[i] != '\0') {
        dst[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

GpuVendor gpu_db_parse_vendor(const char *s) {
    if (!s || !s[0]) return GPU_VENDOR_UNKNOWN;
    if (strcasecmp(s, "n") == 0 || strcasecmp(s, "nv") == 0 || strcasecmp(s, "nvidia") == 0)
        return GPU_VENDOR_NVIDIA;
    if (strcasecmp(s, "a") == 0 || strcasecmp(s, "amd") == 0 || strcasecmp(s, "ati") == 0 || strcasecmp(s, "radeon") == 0)
        return GPU_VENDOR_AMD;
    if (strcasecmp(s, "i") == 0 || strcasecmp(s, "intel") == 0)
        return GPU_VENDOR_INTEL;
    return GPU_VENDOR_UNKNOWN;
}

GpuVendor gpu_db_infer_vendor(const char *query) {
    if (!query || !query[0]) return GPU_VENDOR_UNKNOWN;
    char low[256];
    str_tolower(query, low, sizeof(low));

    if (strstr(low, "gtx") || strstr(low, "rtx") || strstr(low, "geforce") ||
        strstr(low, "quadro") || strstr(low, "tesla") || strstr(low, "titan") ||
        strstr(low, "nvidia") || strstr(low, "gt ")) {
        return GPU_VENDOR_NVIDIA;
    }
    if (strstr(low, "rx ") || strstr(low, "radeon") || strstr(low, "vega") ||
        strstr(low, "firepro") || strstr(low, "r9 ") || strstr(low, "r7 ") ||
        strstr(low, "hd ") || strstr(low, "amd")) {
        return GPU_VENDOR_AMD;
    }
    if (strstr(low, "arc") || strstr(low, "iris") || strstr(low, "uhd") ||
        strstr(low, "intel")) {
        return GPU_VENDOR_INTEL;
    }
    return GPU_VENDOR_UNKNOWN;
}

static const char *vendor_slug(GpuVendor v) {
    switch (v) {
        case GPU_VENDOR_NVIDIA: return "nvidia";
        case GPU_VENDOR_AMD:    return "amd";
        case GPU_VENDOR_INTEL:  return "intel";
        default:                return NULL;
    }
}

static const char *vendor_display(GpuVendor v) {
    switch (v) {
        case GPU_VENDOR_NVIDIA: return "NVIDIA Corporation";
        case GPU_VENDOR_AMD:    return "Advanced Micro Devices, Inc. [AMD/ATI]";
        case GPU_VENDOR_INTEL:  return "Intel Corporation";
        default:                return "Unknown";
    }
}

static void mkdir_p(const char *path) {
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

static bool ensure_db_file(GpuVendor vendor, bool force_update, char *out_path, size_t out_sz) {
    const char *slug = vendor_slug(vendor);
    if (!slug) return false;

    const char *home = getenv("HOME");
    if (!home) home = "/tmp";

    char cache_dir[400];
    snprintf(cache_dir, sizeof(cache_dir), "%s/.cache/gpufetch", home);
    mkdir_p(cache_dir);

    snprintf(out_path, out_sz, "%s/%s.json", cache_dir, slug);

    struct stat st;
    if (!force_update && stat(out_path, &st) == 0 && st.st_size > 1024) {
        return true;
    }

    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
             "curl -fsSL -m 15 \"%s/%s.json\" -o \"%s.tmp\" 2>/dev/null && mv \"%s.tmp\" \"%s\"",
             DB_BASE_URL, slug, out_path, out_path, out_path);
    int rc = system(cmd);
    if (rc == 0 && stat(out_path, &st) == 0 && st.st_size > 1024) {
        return true;
    }
    unlink(out_path);
    return false;
}

static bool json_get_str(const char *obj, const char *key, char *dst, size_t dst_sz) {
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(obj, pat);
    if (!p) return false;
    p += strlen(pat);
    while (*p && (*p == ' ' || *p == '\t' || *p == ':')) p++;
    if (strncmp(p, "null", 4) == 0) return false;
    if (*p != '"') return false;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < dst_sz) {
        if (*p == '\\' && *(p + 1)) p++;
        dst[i++] = *p++;
    }
    dst[i] = '\0';
    return i > 0;
}

static bool json_get_double(const char *obj, const char *key, double *out) {
    char pat[128];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(obj, pat);
    if (!p) return false;
    p += strlen(pat);
    while (*p && (*p == ' ' || *p == '\t' || *p == ':')) p++;
    if (strncmp(p, "null", 4) == 0) return false;
    char *end = NULL;
    double v = strtod(p, &end);
    if (end == p) return false;
    *out = v;
    return true;
}

static int score_match(const char *candidate, const char *query) {
    char cand_low[256], q_low[256];
    str_tolower(candidate, cand_low, sizeof(cand_low));
    str_tolower(query, q_low, sizeof(q_low));

    if (strcmp(cand_low, q_low) == 0) return 10000;

    /* Tokenize query and require every token to appear in candidate */
    char q_copy[256];
    snprintf(q_copy, sizeof(q_copy), "%s", q_low);
    int tokens = 0;
    char *tok = strtok(q_copy, " \t");
    while (tok) {
        if (!strstr(cand_low, tok)) return 0;
        tokens++;
        tok = strtok(NULL, " \t");
    }
    if (tokens == 0) return 0;

    /* Prefer shorter / cleaner names (e.g. "GeForce GTX 550 Ti" over "... OEM") */
    int len = (int)strlen(cand_low);
    int score = 1000 - len;
    if (strstr(cand_low, "oem") || strstr(cand_low, "mobile") || strstr(cand_low, "max-q")) {
        if (!strstr(q_low, "oem") && !strstr(q_low, "mobile") && !strstr(q_low, "max-q")) {
            score -= 200;
        }
    }
    return score > 0 ? score : 1;
}

static bool search_json_file(const char *path, const char *query, GpuInfo *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 32 * 1024 * 1024) {
        fclose(f);
        return false;
    }

    char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';

    int best_score = 0;
    char *best_obj = NULL;
    size_t best_len = 0;

    char *p = buf;
    while ((p = strchr(p, '{')) != NULL) {
        char *end = strchr(p, '}');
        if (!end) break;
        char saved = *end;
        *end = '\0';

        char name[256] = {0};
        if (json_get_str(p, "name", name, sizeof(name))) {
            int sc = score_match(name, query);
            if (sc > best_score) {
                best_score = sc;
                best_obj = p;
                best_len = (size_t)(end - p);
            }
        }
        *end = saved;
        p = end + 1;
    }

    bool found = false;
    if (best_obj && best_len > 0) {
        char *obj = malloc(best_len + 1);
        if (obj) {
            memcpy(obj, best_obj, best_len);
            obj[best_len] = '\0';

            json_get_str(obj, "name", out->name, sizeof(out->name));
            if (!json_get_str(obj, "architecture", out->uarch, sizeof(out->uarch))) {
                json_get_str(obj, "generation", out->uarch, sizeof(out->uarch));
            }

            double nm = 0, boost = 0, base = 0, mclk = 0, vram_gb = 0, shaders = 0, tdp = 0;
            if (json_get_double(obj, "process_size_nm", &nm) && nm > 0) {
                snprintf(out->technology, sizeof(out->technology), "%.0fnm", nm);
            }
            if (json_get_double(obj, "boost_clock_mhz", &boost) && boost > 0) {
                out->max_core_mhz = (int)boost;
            } else if (json_get_double(obj, "base_clock_mhz", &base) && base > 0) {
                out->max_core_mhz = (int)base;
            }
            if (json_get_double(obj, "memory_clock_mhz", &mclk) && mclk > 0) {
                out->max_mem_mhz = (int)mclk;
            }
            if (json_get_double(obj, "memory_size_gb", &vram_gb) && vram_gb > 0) {
                out->vram_bytes = (uint64_t)(vram_gb * 1024.0 * 1024.0 * 1024.0);
            }
            if (json_get_double(obj, "shading_units", &shaders) && shaders > 0) {
                out->shaders = (int)shaders;
            }
            if (json_get_double(obj, "thermal_design_power_w", &tdp) && tdp > 0) {
                out->power_w = tdp;
            }
            json_get_str(obj, "bus_interface", out->pcie_link, sizeof(out->pcie_link));

            free(obj);
            found = true;
        }
    }

    free(buf);
    return found;
}

bool gpu_db_lookup_fake(GpuVendor vendor, const char *query, bool force_update, GpuInfo *out) {
    memset(out, 0, sizeof(*out));
    out->temp_c = -1;
    out->power_w = -1.0;

    if (vendor == GPU_VENDOR_UNKNOWN && query && query[0]) {
        vendor = gpu_db_infer_vendor(query);
    }
    out->vendor = vendor;
    snprintf(out->vendor_name, sizeof(out->vendor_name), "%s", vendor_display(vendor));

    if (!query || !query[0]) {
        /* Logo-only mode, e.g. `gpufetch -f n` */
        snprintf(out->name, sizeof(out->name), "%s GPU", vendor_display(vendor));
        return true;
    }

    /* Try JSON database for the chosen vendor (or all 3 if unknown) */
    GpuVendor candidates[3] = { GPU_VENDOR_NVIDIA, GPU_VENDOR_AMD, GPU_VENDOR_INTEL };
    int count = (vendor != GPU_VENDOR_UNKNOWN) ? 1 : 3;
    if (vendor != GPU_VENDOR_UNKNOWN) candidates[0] = vendor;

    for (int i = 0; i < count; i++) {
        char db_path[512];
        if (ensure_db_file(candidates[i], force_update, db_path, sizeof(db_path))) {
            if (search_json_file(db_path, query, out)) {
                out->vendor = candidates[i];
                snprintf(out->vendor_name, sizeof(out->vendor_name), "%s", vendor_display(candidates[i]));
                return true;
            }
        }
    }

    /* Offline / not found fallback: still show requested name with vendor logo */
    snprintf(out->name, sizeof(out->name), "%s", query);
    snprintf(out->uarch, sizeof(out->uarch), "Unknown");
    return true;
}
