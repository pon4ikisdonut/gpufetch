#ifndef GPUFETCH_CONFIG_H
#define GPUFETCH_CONFIG_H

#include "gpu.h"
#include <stdbool.h>

#define CONFIG_MAX_MODULES 32

typedef enum {
    MOD_NAME = 0,
    MOD_UARCH,
    MOD_TECHNOLOGY,
    MOD_VENDOR,
    MOD_SUBVENDOR,
    MOD_DRIVER,
    MOD_SHADERS,
    MOD_CORE_FREQ,
    MOD_MEM_FREQ,
    MOD_VRAM,
    MOD_PCIE,
    MOD_TEMPERATURE,
    MOD_POWER,
    MOD_PCI_ID,
    MOD_TITLE,
    MOD_BREAK,
    MOD_SEPARATOR,
    MOD_CUSTOM
} ModuleType;

typedef struct {
    ModuleType type;
    char key[32];      /* Optional custom key override */
    char format[128];  /* Used for MOD_CUSTOM */
} ModuleEntry;

typedef enum {
    LOGO_AUTO = 0,
    LOGO_AMD,
    LOGO_NVIDIA,
    LOGO_INTEL,
    LOGO_GENERIC,
    LOGO_NONE,
    LOGO_FILE
} LogoType;

typedef struct {
    LogoType logo_type;
    char logo_source[512];
    char logo_color[32];     /* ANSI sequence or empty for auto */
    int pad_left;
    int pad_right;
    int pad_top;

    char key_color[32];      /* ANSI sequence or empty for auto */
    char value_color[32];    /* ANSI sequence or empty for auto */
    char separator[16];      /* Default ": " */
    int key_width;           /* Default 13 */
    bool no_color;

    ModuleEntry modules[CONFIG_MAX_MODULES];
    int module_count;
} GpufetchConfig;

/* Initialize config with fastfetch-like defaults. */
void config_init_defaults(GpufetchConfig *cfg);

/* Load config from explicit path, or ~/.config/gpufetch/config.jsonc / config.json.
 * Returns true if a file was loaded, false if defaults are used. */
bool config_load(GpufetchConfig *cfg, const char *explicit_path);

/* Generate default ~/.config/gpufetch/config.jsonc (or explicit_path). */
bool config_generate_default(const char *explicit_path, bool force);

#endif /* GPUFETCH_CONFIG_H */
