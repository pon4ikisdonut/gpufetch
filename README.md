# gpufetch

A fast, lightweight CLI tool written in pure C (C11) in the style of `cpufetch` and `fastfetch` that displays GPU architecture, hardware specifications, and real-time telemetry with colored vendor logos.

## Features

- **Zero-dependency core**: Reads directly from Linux DRM sysfs (`/sys/class/drm/card*`), `hwmon`, and `/usr/share/hwdata/pci.ids` (with `nvidia-smi` fallback for NVIDIA proprietary drivers).
- **Vendor logos & colors**:
  - **AMD Radeon** (Red)
  - **NVIDIA** (Green)
  - **Intel** (Cyan / Light Blue)
  - **Generic** or custom ASCII/UTF-8 art from a file
- **Fake / GPU Lookup Mode (`-f` / `--fake`)**: Look up and display specs for *any* GPU (2,800+ cards from an open TechPowerUp-derived JSON database cached in `~/.cache/gpufetch/`).
- **Fastfetch-style JSONC Config**: Customize logo, colors (`#RRGGBB` or named), padding, separators, key widths, and module order in `~/.config/gpufetch/config.jsonc`.

## Installation

### Quick Install (`install.sh`)

If a compiled `./gpufetch` binary is already present in the directory, `install.sh` installs it directly; otherwise it compiles with `make` first:

```bash
git clone https://github.com/pon4ikisdonut/gpufetch.git
cd gpufetch
./install.sh          # Installs to /usr/local/bin/gpufetch (uses sudo if needed)
```

Options for `install.sh`:
- `./install.sh --user` — install to `~/.local/bin/gpufetch` without `sudo`
- `./install.sh --prefix /custom/path` — custom install prefix
- `./install.sh --uninstall` — remove installed binary

### Manual Build (`make`)

```bash
make
sudo make install
```

### Arch Linux (`PKGBUILD`)

Ready-to-use `PKGBUILD` and `PKGBUILD-git` are available in `packaging/`. See [docs/packaging.md](docs/packaging.md).

## Usage

```text
gpufetch [OPTIONS]
```

| Flag | Description |
| :--- | :--- |
| `-g, --gpu <index>` | Select GPU by index (default: `0`) |
| `-a, --all` | Display all detected GPUs |
| `-l, --list` | List detected GPUs in compact one-line format |
| `-f, --fake [n\|a\|i] [name]` | Fake / lookup any GPU (e.g. `gpufetch -f n gtx 550 ti` or `gpufetch -f n`) |
| `-c, --config <path>` | Use a custom JSONC configuration file |
| `--gen-config` | Generate default `~/.config/gpufetch/config.jsonc` |
| `--gen-config-force` | Overwrite existing `~/.config/gpufetch/config.jsonc` |
| `--update-db` | Force refresh of cached GPU database (`~/.cache/gpufetch/`) |
| `--no-color` | Disable ANSI colors |
| `-v, --version` | Print version |
| `-h, --help` | Print help message |

## Documentation

- [Configuration Guide (JSONC)](docs/configuration.md) — `logo`, `display`, `modules`, custom colors & ASCII art
- [Fake / GPU Database Mode](docs/fake-mode.md) — `-f`/`--fake`, vendor shorthands, caching & `--update-db`
- [Packaging & AUR Guide](docs/packaging.md) — `makepkg`, `pacman -U`, and publishing to AUR

## License

[MIT](LICENSE)
