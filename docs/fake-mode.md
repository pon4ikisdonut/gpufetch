# Fake & GPU Database Lookup Mode (`-f` / `--fake`)

`gpufetch` can display logos and full hardware specifications for **any** GPU model, even if it is not installed in your machine.

## Usage

```bash
# Full lookup with vendor shorthand + model name
gpufetch -f n gtx 550 ti
gpufetch -f a rx 7900 xtx
gpufetch -f i arc b580

# Auto-detect vendor from model name
gpufetch -f rtx 4090

# Logo-only / minimal vendor view
gpufetch -f n
gpufetch -f a
gpufetch -f i
```

### Vendor Shorthands

| Shorthand | Vendor |
| :--- | :--- |
| `n`, `nv`, `nvidia` | NVIDIA |
| `a`, `amd`, `ati`, `radeon` | AMD / ATI |
| `i`, `intel` | Intel |

## How the Database Works

1. On the first lookup for a vendor, `gpufetch` downloads the corresponding JSON dataset from the open TechPowerUp-derived repository (`JascalAI/gpu-database`) using `curl`:
   - `~/.cache/gpufetch/nvidia.json`
   - `~/.cache/gpufetch/amd.json`
   - `~/.cache/gpufetch/intel.json`
2. Subsequent lookups are completely **offline** and read from `~/.cache/gpufetch/`.
3. Token-based fuzzy matching selects the best match (for example, `gtx 550 ti` resolves to `GeForce GTX 550 Ti` rather than OEM variants), populating `uArch`, `Technology`, `Shaders`, `Max Freq`, `Mem Freq`, `VRAM`, `PCIe Link`, and `Power` (TDP).
4. If you are offline and the cache has not been populated yet, `gpufetch` gracefully falls back to displaying the vendor logo and the requested card name.

### Refreshing the Cache

```bash
gpufetch -f n rtx 5090 --update-db
```
