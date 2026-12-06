#include "config.h"
#include "gpu.h"
#include "gpu_db.h"
#include "printer.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define GPUFETCH_VERSION "0.3.0"

static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n\n"
           "Simple CLI tool to display GPU architecture and hardware info.\n\n"
           "Options:\n"
           "  -g, --gpu <index>          Select GPU by index (default: 0)\n"
           "  -a, --all                  Show all detected GPUs\n"
           "  -l, --list                 List detected GPUs in compact form\n"
           "  -f, --fake [n|a|i] [name]  Fake/lookup GPU (e.g. -f n gtx 550 ti, or -f n)\n"
           "  -c, --config <path>        Use custom config file (JSONC)\n"
           "      --gen-config           Generate ~/.config/gpufetch/config.jsonc\n"
           "      --gen-config-force     Overwrite ~/.config/gpufetch/config.jsonc\n"
           "      --update-db            Force refresh of cached GPU database\n"
           "      --no-color             Disable ANSI colors\n"
           "  -v, --version              Show version\n"
           "  -h, --help                 Show this help message\n",
           prog);
}

int main(int argc, char **argv) {
    int gpu_index = 0;
    bool show_all = false;
    bool list_only = false;
    bool fake_mode = false;
    bool force_update = false;
    bool gen_config = false;
    bool gen_config_force = false;
    bool use_color = isatty(STDOUT_FILENO) != 0;

    const char *config_path = NULL;
    GpuVendor fake_vendor = GPU_VENDOR_UNKNOWN;
    char fake_query[256] = {0};

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
            printf("gpufetch %s\n", GPUFETCH_VERSION);
            return 0;
        } else if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--all") == 0) {
            show_all = true;
        } else if (strcmp(argv[i], "-l") == 0 || strcmp(argv[i], "--list") == 0) {
            list_only = true;
        } else if (strcmp(argv[i], "--update-db") == 0) {
            force_update = true;
        } else if (strcmp(argv[i], "--gen-config") == 0) {
            gen_config = true;
        } else if (strcmp(argv[i], "--gen-config-force") == 0) {
            gen_config = true;
            gen_config_force = true;
        } else if (strcmp(argv[i], "--no-color") == 0) {
            use_color = false;
        } else if (strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--config") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: %s requires a file path\n", argv[i]);
                return 1;
            }
            config_path = argv[++i];
        } else if (strcmp(argv[i], "-g") == 0 || strcmp(argv[i], "--gpu") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: %s requires an index argument\n", argv[i]);
                return 1;
            }
            gpu_index = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-f") == 0 || strcmp(argv[i], "--fake") == 0) {
            fake_mode = true;
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: %s requires a vendor (n/a/i) and/or GPU name\n", argv[i]);
                return 1;
            }
            GpuVendor v = gpu_db_parse_vendor(argv[i + 1]);
            if (v != GPU_VENDOR_UNKNOWN) {
                fake_vendor = v;
                i++;
            }
            while (i + 1 < argc && argv[i + 1][0] != '-') {
                if (fake_query[0] != '\0') {
                    strncat(fake_query, " ", sizeof(fake_query) - strlen(fake_query) - 1);
                }
                strncat(fake_query, argv[i + 1], sizeof(fake_query) - strlen(fake_query) - 1);
                i++;
            }
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (gen_config) {
        return config_generate_default(config_path, gen_config_force) ? 0 : 1;
    }

    GpufetchConfig cfg;
    config_load(&cfg, config_path);

    if (fake_mode) {
        GpuInfo fake_gpu;
        gpu_db_lookup_fake(fake_vendor, fake_query, force_update, &fake_gpu);
        print_gpu_info(&fake_gpu, &cfg, use_color);
        return 0;
    }

    GpuList list;
    int count = gpu_probe_all(&list);
    if (count == 0) {
        fprintf(stderr, "gpufetch: no GPUs found in /sys/class/drm\n");
        return 1;
    }

    if (list_only) {
        for (int i = 0; i < count; i++) {
            const GpuInfo *g = &list.gpus[i];
            printf("[%d] %s (%s, %04x:%04x, %s)\n",
                   i, g->name, g->drm_card, g->vendor_id, g->device_id,
                   g->driver[0] ? g->driver : "no driver");
        }
        return 0;
    }

    if (show_all) {
        for (int i = 0; i < count; i++) {
            print_gpu_info(&list.gpus[i], &cfg, use_color);
        }
        return 0;
    }

    if (gpu_index < 0 || gpu_index >= count) {
        fprintf(stderr, "gpufetch: GPU index %d out of range (0..%d)\n", gpu_index, count - 1);
        return 1;
    }

    print_gpu_info(&list.gpus[gpu_index], &cfg, use_color);
    return 0;
}
