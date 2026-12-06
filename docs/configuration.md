# Configuration Guide

`gpufetch` supports a `fastfetch`-style JSONC configuration file (standard JSON with `//` line comments and `/* ... */` block comments).

## Config File Location

By default, `gpufetch` looks for:
1. Path passed via `-c <path>` / `--config <path>`
2. `$XDG_CONFIG_HOME/gpufetch/config.jsonc` (or `~/.config/gpufetch/config.jsonc`)
3. `$XDG_CONFIG_HOME/gpufetch/config.json` (or `~/.config/gpufetch/config.json`)

Generate a starter config with:

```bash
gpufetch --gen-config
```

Use `--gen-config-force` to overwrite an existing config.

---

## Sections

### `logo`

Controls the left-hand ASCII/UTF-8 logo.

```jsonc
"logo": {
  "type": "auto",
  "source": "~/.config/gpufetch/logo.txt",
  "color": "auto",
  "padding": {
    "left": 0,
    "right": 2,
    "top": 0
  }
}
```

- **`type`**:
  - `"auto"` — automatically picks logo based on GPU vendor (default)
  - `"amd"` — AMD Radeon logo
  - `"nvidia"` — NVIDIA logo
  - `"intel"` — Intel logo
  - `"generic"` — generic GPU card logo
  - `"file"` — loads custom ASCII/UTF-8 art from `source`
  - `"none"` — hides the logo completely (text-only output)
- **`source`**: file path used when `"type": "file"`. Supports `~/` expansion.
- **`color`**: `"auto"`, `"red"`, `"green"`, `"cyan"`, `"blue"`, `"yellow"`, `"magenta"`, `"white"`, `"black"`, `"gray"`, or a 24-bit hex color like `"#ff5555"`.
- **`padding`**:
  - `left` — spaces before the logo (default: `0`)
  - `right` — spaces between logo and info column (default: `2`)
  - `top` — blank lines above the logo (default: `0`)

---

### `display`

Controls text formatting and colors in the info column.

```jsonc
"display": {
  "keyColor": "auto",
  "valueColor": "white",
  "separator": ": ",
  "keyWidth": 12,
  "noColor": false
}
```

- **`keyColor`**: color for keys (`Name`, `VRAM`, etc.). `"auto"` matches the logo color.
- **`valueColor`**: color for values (default: bright white).
- **`separator`**: string printed between key and value (default: `": "`, can be `" -> "`, `"  "`, etc.).
- **`keyWidth`**: minimum alignment width for keys (default: `12`).
- **`noColor`**: `true` disables all ANSI escape codes.

---

### `modules`

An ordered array of modules to display. You can reorder, omit, or customize any entry.

Available string modules:
- `"title"` — prints the GPU name as a header line
- `"name"` — GPU model name
- `"uarch"` — microarchitecture (e.g. `Polaris (GCN 4.0)`, `Ada Lovelace`)
- `"technology"` — process node (e.g. `14nm`, `4nm`)
- `"vendor"` — GPU silicon vendor
- `"subvendor"` — board partner / AIB (e.g. `Sapphire`, `ASUS`)
- `"driver"` — active kernel driver (`amdgpu`, `nvidia`, `i915`, `xe`)
- `"shaders"` — shading units / CUDA cores (when known)
- `"core_freq"` (or `"freq"`) — max & current core clock
- `"mem_freq"` — max memory clock
- `"vram"` — total & used VRAM
- `"pcie"` (or `"pcie_link"`) — PCIe generation and lane width
- `"temperature"` (or `"temp"`) — temperature in °C from `hwmon` / `nvidia-smi`
- `"power"` (or `"tdp"`) — live power draw or rated TDP in Watts
- `"pci_id"` — PCI bus address and `vendor:device` ID
- `"break"` — empty spacer line
- `"separator"` — horizontal rule (`──────────────────────────────`)

#### Customizing Keys & Custom Lines

Any module can be written as an object to override its display key:

```jsonc
"modules": [
  "title",
  "separator",
  { "type": "uarch", "key": "Arch" },
  { "type": "vram", "key": "Memory" },
  "core_freq",
  "temperature",
  "break",
  { "type": "custom", "key": "OS", "format": "Arch Linux" }
]
```
