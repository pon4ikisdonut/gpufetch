#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static void add_default_mod(GpufetchConfig *cfg, ModuleType t) {
    if (cfg->module_count >= CONFIG_MAX_MODULES) return;
    ModuleEntry *m = &cfg->modules[cfg->module_count++];
    memset(m, 0, sizeof(*m));
    m->type = t;
}

void config_init_defaults(GpufetchConfig *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->logo_type = LOGO_AUTO;
    cfg->pad_left = 0;
    cfg->pad_right = 2;
    cfg->pad_top = 0;
    snprintf(cfg->separator, sizeof(cfg->separator), ": ");
    cfg->key_width = 12;
    cfg->no_color = false;

    add_default_mod(cfg, MOD_NAME);
    add_default_mod(cfg, MOD_UARCH);
    add_default_mod(cfg, MOD_TECHNOLOGY);
    add_default_mod(cfg, MOD_VENDOR);
    add_default_mod(cfg, MOD_SUBVENDOR);
    add_default_mod(cfg, MOD_DRIVER);
    add_default_mod(cfg, MOD_SHADERS);
    add_default_mod(cfg, MOD_CORE_FREQ);
    add_default_mod(cfg, MOD_MEM_FREQ);
    add_default_mod(cfg, MOD_VRAM);
    add_default_mod(cfg, MOD_PCIE);
    add_default_mod(cfg, MOD_TEMPERATURE);
    add_default_mod(cfg, MOD_POWER);
    add_default_mod(cfg, MOD_PCI_ID);
}

static void resolve_color(const char *val, char *out, size_t sz) {
    if (!val || !val[0] || strcasecmp(val, "auto") == 0) {
        out[0] = '\0';
        return;
    }
    if (val[0] == '#' && strlen(val) == 7) {
        unsigned r = 0, g = 0, b = 0;
        if (sscanf(val + 1, "%02x%02x%02x", &r, &g, &b) == 3) {
            snprintf(out, sz, "\033[1;38;2;%u;%u;%um", r, g, b);
            return;
        }
    }
    if (strcasecmp(val, "red") == 0)          snprintf(out, sz, "\033[1;31m");
    else if (strcasecmp(val, "green") == 0)  snprintf(out, sz, "\033[1;32m");
    else if (strcasecmp(val, "yellow") == 0) snprintf(out, sz, "\033[1;33m");
    else if (strcasecmp(val, "blue") == 0)   snprintf(out, sz, "\033[1;34m");
    else if (strcasecmp(val, "magenta") == 0)snprintf(out, sz, "\033[1;35m");
    else if (strcasecmp(val, "cyan") == 0)   snprintf(out, sz, "\033[1;36m");
    else if (strcasecmp(val, "white") == 0)  snprintf(out, sz, "\033[1;37m");
    else if (strcasecmp(val, "black") == 0)  snprintf(out, sz, "\033[1;30m");
    else if (strcasecmp(val, "gray") == 0 || strcasecmp(val, "grey") == 0)
        snprintf(out, sz, "\033[0;90m");
    else
        out[0] = '\0';
}

static ModuleType parse_module_type(const char *s) {
    if (strcasecmp(s, "name") == 0) return MOD_NAME;
    if (strcasecmp(s, "uarch") == 0 || strcasecmp(s, "arch") == 0) return MOD_UARCH;
    if (strcasecmp(s, "technology") == 0 || strcasecmp(s, "tech") == 0) return MOD_TECHNOLOGY;
    if (strcasecmp(s, "vendor") == 0) return MOD_VENDOR;
    if (strcasecmp(s, "subvendor") == 0) return MOD_SUBVENDOR;
    if (strcasecmp(s, "driver") == 0) return MOD_DRIVER;
    if (strcasecmp(s, "shaders") == 0) return MOD_SHADERS;
    if (strcasecmp(s, "core_freq") == 0 || strcasecmp(s, "freq") == 0) return MOD_CORE_FREQ;
    if (strcasecmp(s, "mem_freq") == 0) return MOD_MEM_FREQ;
    if (strcasecmp(s, "vram") == 0) return MOD_VRAM;
    if (strcasecmp(s, "pcie") == 0 || strcasecmp(s, "pcie_link") == 0) return MOD_PCIE;
    if (strcasecmp(s, "temperature") == 0 || strcasecmp(s, "temp") == 0) return MOD_TEMPERATURE;
    if (strcasecmp(s, "power") == 0 || strcasecmp(s, "tdp") == 0) return MOD_POWER;
    if (strcasecmp(s, "pci_id") == 0) return MOD_PCI_ID;
    if (strcasecmp(s, "title") == 0) return MOD_TITLE;
    if (strcasecmp(s, "break") == 0) return MOD_BREAK;
    if (strcasecmp(s, "separator") == 0) return MOD_SEPARATOR;
    if (strcasecmp(s, "custom") == 0) return MOD_CUSTOM;
    return MOD_BREAK;
}

static LogoType parse_logo_type(const char *s) {
    if (strcasecmp(s, "auto") == 0)    return LOGO_AUTO;
    if (strcasecmp(s, "amd") == 0)     return LOGO_AMD;
    if (strcasecmp(s, "nvidia") == 0)  return LOGO_NVIDIA;
    if (strcasecmp(s, "intel") == 0)   return LOGO_INTEL;
    if (strcasecmp(s, "generic") == 0) return LOGO_GENERIC;
    if (strcasecmp(s, "none") == 0)    return LOGO_NONE;
    if (strcasecmp(s, "file") == 0)    return LOGO_FILE;
    return LOGO_AUTO;
}

/* Strip // and block comments from JSONC while preserving string literals. */
static char *strip_json_comments(const char *src) {
    size_t len = strlen(src);
    char *out = malloc(len + 1);
    if (!out) return NULL;
    size_t j = 0;
    bool in_str = false;

    for (size_t i = 0; i < len; i++) {
        if (in_str) {
            out[j++] = src[i];
            if (src[i] == '\\' && i + 1 < len) {
                out[j++] = src[++i];
            } else if (src[i] == '"') {
                in_str = false;
            }
        } else {
            if (src[i] == '"') {
                in_str = true;
                out[j++] = src[i];
            } else if (src[i] == '/' && i + 1 < len && src[i + 1] == '/') {
                i += 2;
                while (i < len && src[i] != '\n') i++;
                if (i < len) out[j++] = '\n';
            } else if (src[i] == '/' && i + 1 < len && src[i + 1] == '*') {
                i += 2;
                while (i + 1 < len && !(src[i] == '*' && src[i + 1] == '/')) i++;
                i++;
            } else {
                out[j++] = src[i];
            }
        }
    }
    out[j] = '\0';
    return out;
}

static const char *skip_ws(const char *p) {
    while (*p && (isspace((unsigned char)*p) || *p == ',')) p++;
    return p;
}

static const char *parse_string(const char *p, char *dst, size_t sz) {
    if (*p != '"') return p;
    p++;
    size_t i = 0;
    while (*p && *p != '"') {
        if (*p == '\\' && *(p + 1)) {
            p++;
            char c = *p;
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
            if (i + 1 < sz) dst[i++] = c;
            p++;
        } else {
            if (i + 1 < sz) dst[i++] = *p;
            p++;
        }
    }
    dst[i] = '\0';
    if (*p == '"') p++;
    return p;
}

static const char *skip_value(const char *p);

static const char *skip_bracketed(const char *p, char open, char close) {
    if (*p != open) return p;
    int depth = 1;
    bool in_str = false;
    p++;
    while (*p && depth > 0) {
        if (in_str) {
            if (*p == '\\' && *(p + 1)) p++;
            else if (*p == '"') in_str = false;
        } else {
            if (*p == '"') in_str = true;
            else if (*p == open) depth++;
            else if (*p == close) depth--;
        }
        p++;
    }
    return p;
}

static const char *skip_value(const char *p) {
    p = skip_ws(p);
    if (*p == '"') {
        char tmp[4];
        return parse_string(p, tmp, sizeof(tmp));
    }
    if (*p == '{') return skip_bracketed(p, '{', '}');
    if (*p == '[') return skip_bracketed(p, '[', ']');
    while (*p && *p != ',' && *p != '}' && *p != ']' && !isspace((unsigned char)*p)) p++;
    return p;
}

static const char *parse_int_val(const char *p, int *out) {
    char *end = NULL;
    long v = strtol(p, &end, 10);
    if (end != p) {
        *out = (int)v;
        return end;
    }
    return skip_value(p);
}

static const char *parse_bool_val(const char *p, bool *out) {
    if (strncmp(p, "true", 4) == 0) { *out = true; return p + 4; }
    if (strncmp(p, "false", 5) == 0) { *out = false; return p + 5; }
    return skip_value(p);
}

static const char *parse_padding(const char *p, GpufetchConfig *cfg) {
    if (*p != '{') return skip_value(p);
    p++;
    while (*p && *p != '}') {
        p = skip_ws(p);
        if (*p == '}') break;
        char k[64] = {0};
        if (*p != '"') { p++; continue; }
        p = parse_string(p, k, sizeof(k));
        p = skip_ws(p);
        if (*p == ':') p++;
        p = skip_ws(p);
        if (strcmp(k, "left") == 0) p = parse_int_val(p, &cfg->pad_left);
        else if (strcmp(k, "right") == 0) p = parse_int_val(p, &cfg->pad_right);
        else if (strcmp(k, "top") == 0) p = parse_int_val(p, &cfg->pad_top);
        else p = skip_value(p);
    }
    if (*p == '}') p++;
    return p;
}

static const char *parse_logo(const char *p, GpufetchConfig *cfg) {
    if (*p != '{') return skip_value(p);
    p++;
    while (*p && *p != '}') {
        p = skip_ws(p);
        if (*p == '}') break;
        char k[64] = {0}, v[512] = {0};
        if (*p != '"') { p++; continue; }
        p = parse_string(p, k, sizeof(k));
        p = skip_ws(p);
        if (*p == ':') p++;
        p = skip_ws(p);

        if (strcmp(k, "type") == 0 && *p == '"') {
            p = parse_string(p, v, sizeof(v));
            cfg->logo_type = parse_logo_type(v);
        } else if (strcmp(k, "source") == 0 && *p == '"') {
            p = parse_string(p, v, sizeof(v));
            if (v[0] == '~' && v[1] == '/') {
                const char *home = getenv("HOME");
                snprintf(cfg->logo_source, sizeof(cfg->logo_source), "%s/%s",
                         home ? home : "", v + 2);
            } else {
                snprintf(cfg->logo_source, sizeof(cfg->logo_source), "%s", v);
            }
        } else if (strcmp(k, "color") == 0 && *p == '"') {
            p = parse_string(p, v, sizeof(v));
            resolve_color(v, cfg->logo_color, sizeof(cfg->logo_color));
        } else if (strcmp(k, "padding") == 0) {
            p = parse_padding(p, cfg);
        } else {
            p = skip_value(p);
        }
    }
    if (*p == '}') p++;
    return p;
}

static const char *parse_display(const char *p, GpufetchConfig *cfg) {
    if (*p != '{') return skip_value(p);
    p++;
    while (*p && *p != '}') {
        p = skip_ws(p);
        if (*p == '}') break;
        char k[64] = {0}, v[128] = {0};
        if (*p != '"') { p++; continue; }
        p = parse_string(p, k, sizeof(k));
        p = skip_ws(p);
        if (*p == ':') p++;
        p = skip_ws(p);

        if (strcmp(k, "keyColor") == 0 && *p == '"') {
            p = parse_string(p, v, sizeof(v));
            resolve_color(v, cfg->key_color, sizeof(cfg->key_color));
        } else if (strcmp(k, "valueColor") == 0 && *p == '"') {
            p = parse_string(p, v, sizeof(v));
            resolve_color(v, cfg->value_color, sizeof(cfg->value_color));
        } else if (strcmp(k, "separator") == 0 && *p == '"') {
            p = parse_string(p, cfg->separator, sizeof(cfg->separator));
        } else if (strcmp(k, "keyWidth") == 0) {
            p = parse_int_val(p, &cfg->key_width);
        } else if (strcmp(k, "noColor") == 0) {
            p = parse_bool_val(p, &cfg->no_color);
        } else {
            p = skip_value(p);
        }
    }
    if (*p == '}') p++;
    return p;
}

static const char *parse_modules(const char *p, GpufetchConfig *cfg) {
    if (*p != '[') return skip_value(p);
    cfg->module_count = 0;
    p++;
    while (*p && *p != ']') {
        p = skip_ws(p);
        if (*p == ']') break;
        if (*p == '"') {
            char v[64] = {0};
            p = parse_string(p, v, sizeof(v));
            add_default_mod(cfg, parse_module_type(v));
        } else if (*p == '{') {
            ModuleEntry entry;
            memset(&entry, 0, sizeof(entry));
            entry.type = MOD_BREAK;
            p++;
            while (*p && *p != '}') {
                p = skip_ws(p);
                if (*p == '}') break;
                char k[64] = {0}, v[128] = {0};
                if (*p != '"') { p++; continue; }
                p = parse_string(p, k, sizeof(k));
                p = skip_ws(p);
                if (*p == ':') p++;
                p = skip_ws(p);
                if (strcmp(k, "type") == 0 && *p == '"') {
                    p = parse_string(p, v, sizeof(v));
                    entry.type = parse_module_type(v);
                } else if (strcmp(k, "key") == 0 && *p == '"') {
                    p = parse_string(p, entry.key, sizeof(entry.key));
                } else if (strcmp(k, "format") == 0 && *p == '"') {
                    p = parse_string(p, entry.format, sizeof(entry.format));
                } else {
                    p = skip_value(p);
                }
            }
            if (*p == '}') p++;
            if (cfg->module_count < CONFIG_MAX_MODULES) {
                cfg->modules[cfg->module_count++] = entry;
            }
        } else {
            p = skip_value(p);
        }
    }
    if (*p == ']') p++;
    return p;
}

static bool parse_config_text(const char *raw, GpufetchConfig *cfg) {
    char *json = strip_json_comments(raw);
    if (!json) return false;

    const char *p = skip_ws(json);
    if (*p != '{') {
        free(json);
        return false;
    }
    p++;
    while (*p && *p != '}') {
        p = skip_ws(p);
        if (*p == '}') break;
        char k[64] = {0};
        if (*p != '"') { p++; continue; }
        p = parse_string(p, k, sizeof(k));
        p = skip_ws(p);
        if (*p == ':') p++;
        p = skip_ws(p);

        if (strcmp(k, "logo") == 0) p = parse_logo(p, cfg);
        else if (strcmp(k, "display") == 0) p = parse_display(p, cfg);
        else if (strcmp(k, "modules") == 0) p = parse_modules(p, cfg);
        else p = skip_value(p);
    }

    free(json);
    return true;
}

bool config_load(GpufetchConfig *cfg, const char *explicit_path) {
    config_init_defaults(cfg);

    char candidates[3][512];
    int n_cand = 0;

    if (explicit_path && explicit_path[0]) {
        snprintf(candidates[n_cand++], sizeof(candidates[0]), "%s", explicit_path);
    } else {
        const char *xdg = getenv("XDG_CONFIG_HOME");
        const char *home = getenv("HOME");
        char base[400];
        if (xdg && xdg[0]) {
            snprintf(base, sizeof(base), "%s/gpufetch", xdg);
        } else if (home && home[0]) {
            snprintf(base, sizeof(base), "%s/.config/gpufetch", home);
        } else {
            return false;
        }
        snprintf(candidates[n_cand++], sizeof(candidates[0]), "%s/config.jsonc", base);
        snprintf(candidates[n_cand++], sizeof(candidates[0]), "%s/config.json", base);
    }

    for (int i = 0; i < n_cand; i++) {
        FILE *f = fopen(candidates[i], "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz <= 0 || sz > 1024 * 1024) {
            fclose(f);
            continue;
        }
        char *buf = malloc((size_t)sz + 1);
        if (!buf) {
            fclose(f);
            continue;
        }
        size_t n = fread(buf, 1, (size_t)sz, f);
        fclose(f);
        buf[n] = '\0';

        bool ok = parse_config_text(buf, cfg);
        free(buf);
        if (ok) return true;
    }

    return false;
}

static void mkdir_p_cfg(const char *path) {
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

bool config_generate_default(const char *explicit_path, bool force) {
    char path[512];
    if (explicit_path && explicit_path[0]) {
        snprintf(path, sizeof(path), "%s", explicit_path);
    } else {
        const char *xdg = getenv("XDG_CONFIG_HOME");
        const char *home = getenv("HOME");
        char dir[400];
        if (xdg && xdg[0]) {
            snprintf(dir, sizeof(dir), "%s/gpufetch", xdg);
        } else if (home && home[0]) {
            snprintf(dir, sizeof(dir), "%s/.config/gpufetch", home);
        } else {
            return false;
        }
        mkdir_p_cfg(dir);
        snprintf(path, sizeof(path), "%s/config.jsonc", dir);
    }

    struct stat st;
    if (!force && stat(path, &st) == 0) {
        fprintf(stderr, "Config already exists: %s (use --gen-config-force to overwrite)\n", path);
        return false;
    }

    FILE *f = fopen(path, "w");
    if (!f) {
        perror("fopen");
        return false;
    }

    fprintf(f,
        "{\n"
        "  // gpufetch configuration (fastfetch-style JSONC)\n"
        "  \"logo\": {\n"
        "    // \"auto\", \"amd\", \"nvidia\", \"intel\", \"generic\", \"none\", \"file\"\n"
        "    \"type\": \"auto\",\n"
        "    // \"source\": \"~/.config/gpufetch/logo.txt\",\n"
        "    // \"auto\", \"red\", \"green\", \"cyan\", \"blue\", \"yellow\", \"magenta\", \"white\", or \"#RRGGBB\"\n"
        "    \"color\": \"auto\",\n"
        "    \"padding\": {\n"
        "      \"left\": 0,\n"
        "      \"right\": 2,\n"
        "      \"top\": 0\n"
        "    }\n"
        "  },\n"
        "  \"display\": {\n"
        "    \"keyColor\": \"auto\",\n"
        "    \"valueColor\": \"white\",\n"
        "    \"separator\": \": \",\n"
        "    \"keyWidth\": 12,\n"
        "    \"noColor\": false\n"
        "  },\n"
        "  \"modules\": [\n"
        "    \"name\",\n"
        "    \"uarch\",\n"
        "    \"technology\",\n"
        "    \"vendor\",\n"
        "    \"subvendor\",\n"
        "    \"driver\",\n"
        "    \"shaders\",\n"
        "    \"core_freq\",\n"
        "    \"mem_freq\",\n"
        "    \"vram\",\n"
        "    \"pcie\",\n"
        "    \"temperature\",\n"
        "    \"power\",\n"
        "    \"pci_id\"\n"
        "    // Extra modules: \"title\", \"break\", \"separator\",\n"
        "    // { \"type\": \"custom\", \"key\": \"Rig\", \"format\": \"Arch Linux\" }\n"
        "  ]\n"
        "}\n"
    );
    fclose(f);
    printf("Generated config: %s\n", path);
    return true;
}
