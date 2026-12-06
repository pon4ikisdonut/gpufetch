# gpufetch

Простая и быстрая CLI-утилита на чистом C (C11) в стиле `cpufetch` для вывода информации о видеокарте (GPU) с цветным ASCII-логотипом.

## Возможности
- Читает данные напрямую из Linux DRM sysfs (`/sys/class/drm/card*`), `hwmon` и `/usr/share/hwdata/pci.ids` (без тяжёлых зависимостей).
- Поддерживает **AMD** (`amdgpu` — VRAM, частоты DPM SCLK/MCLK, температура, питание), **NVIDIA** (через sysfs + `nvidia-smi`), **Intel** (`i915` / `xe`).
- Определяет микроархитектуру (`uArch`) и техпроцесс по PCI Device ID.
- Опции: `-g/--gpu <n>`, `-a/--all`, `-l/--list`, `--no-color`, `-v/--version`, `-h/--help`.

## Сборка и установка

```bash
make
sudo make install
```

Удаление:
```bash
sudo make uninstall
```
