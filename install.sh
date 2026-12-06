#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

PREFIX="/usr/local"
UNINSTALL=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --user)
            PREFIX="$HOME/.local"
            shift
            ;;
        --prefix)
            PREFIX="${2:?--prefix requires a path}"
            shift 2
            ;;
        --uninstall)
            UNINSTALL=1
            shift
            ;;
        -h|--help)
            echo "Usage: ./install.sh [--user | --prefix <dir>] [--uninstall]"
            echo ""
            echo "If ./gpufetch already exists, installs it directly without recompiling."
            echo "Otherwise compiles from source with make and installs."
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
done

BINDIR="$PREFIX/bin"
TARGET="$BINDIR/gpufetch"

run_priv() {
    local check="$BINDIR"
    while [[ ! -e "$check" && "$check" != "/" ]]; do
        check="$(dirname "$check")"
    done
    if [[ -w "$check" ]] || [[ $EUID -eq 0 ]]; then
        "$@"
    elif command -v sudo >/dev/null 2>&1; then
        sudo "$@"
    else
        echo "Error: need root privileges to write to $BINDIR (or use ./install.sh --user)" >&2
        exit 1
    fi
}

if [[ $UNINSTALL -eq 1 ]]; then
    if [[ -f "$TARGET" ]]; then
        echo "==> Removing $TARGET..."
        run_priv rm -f "$TARGET"
        echo "==> Uninstalled."
    else
        echo "==> $TARGET is not installed."
    fi
    exit 0
fi

if [[ -x "./gpufetch" ]]; then
    echo "==> Found existing binary ./gpufetch, skipping compilation."
else
    echo "==> Binary ./gpufetch not found, compiling..."
    if ! command -v make >/dev/null 2>&1; then
        echo "Error: 'make' is required to compile gpufetch." >&2
        exit 1
    fi
    make
fi

echo "==> Installing gpufetch to $TARGET..."
run_priv install -Dm755 "./gpufetch" "$TARGET"
echo "==> Done! Run 'gpufetch' (or 'gpufetch --gen-config' to create a fastfetch-style config)."
