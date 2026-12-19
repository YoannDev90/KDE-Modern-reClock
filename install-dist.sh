#!/usr/bin/env bash
set -e

REPO_URL="https://github.com/YoannDev90/KDE-Modern-reClock"

# The distro scripts use bash-only features ([[ ]], BASH_SOURCE); dash would
# fail with "source: not found" halfway through.
if [ -z "${BASH_VERSION:-}" ]; then
    echo "This installer must run under bash. Use:" >&2
    echo "  bash -c \"\$(curl -fsSL ${REPO_URL}/releases/latest/download/install-dist.sh)\"" >&2
    echo "  bash -c \"\$(curl -fsSL ${REPO_URL}/releases/latest/download/install-dist.sh)\" _ --taskbar" >&2
    echo "or download it and run: bash install-dist.sh [--taskbar]" >&2
    exit 1
fi

# ---- Parse args ----
VARIANT="full"
for arg in "$@"; do
    case "$arg" in
        --taskbar) VARIANT="taskbar" ;;
        --full)    VARIANT="full" ;;
        -h|--help)
            echo "Usage: $0 [--full|--taskbar]"
            echo ""
            echo "  --full      Install 'Modern reClock' (desktop widget, default)"
            echo "  --taskbar   Install 'Modern reClock Taskbar' (panel variant)"
            exit 0 ;;
        *) echo "Unknown option: $arg" >&2; exit 1 ;;
    esac
done
export VARIANT

# ---- Detect distro ----
detect_distro() {
    local id id_like
    id=$(grep -oP '^ID=\K.*' /etc/os-release 2>/dev/null || echo "")
    id_like=$(grep -oP '^ID_LIKE=\K.*' /etc/os-release 2>/dev/null || echo "")

    # Match by ID first, then by ID_LIKE
    for distro in "$id" "$id_like"; do
        case "$distro" in
            fedora|rhel|centos|rocky|alma|nobara) echo "fedora"; return ;;
            debian|ubuntu|linuxmint|pop|kdeaneon|zorin|elementary|raspbian) echo "debian"; return ;;
            arch|manjaro|endeavouros|cachyos|garuda|artix) echo "arch"; return ;;
            suse|opensuse|sles) echo "suse"; return ;;
        esac
    done
    echo "unknown"
}

DISTRO=$(detect_distro)

if [ "$DISTRO" = "unknown" ]; then
    echo "Unsupported distro. Install manually:"
    echo "  - C++ compiler (g++ or clang++)"
    echo "  - cmake (optional)"
    echo "  - Qt6 development headers"
    echo "  - fontconfig development headers"
    echo "  - zlib development headers"
    echo "Then clone the repo and run: bash scripts/install-common.sh"
    exit 1
fi

echo "Detected: $DISTRO"

# ---- Clone repo ----
# MODERNRECLOCK_REF pins a branch/tag (used for prereleases, e.g. MODERNRECLOCK_REF=v10.10.11)
TEMP_DIR=$(mktemp -d)
echo "--- Downloading Modern reClock ---"
if [ -n "${MODERNRECLOCK_REF:-}" ]; then
    echo "Ref: $MODERNRECLOCK_REF"
    git clone --depth 1 --branch "$MODERNRECLOCK_REF" "$REPO_URL" "$TEMP_DIR"
else
    git clone --depth 1 "$REPO_URL" "$TEMP_DIR"
fi
cd "$TEMP_DIR"

# ---- Run distro script ----
# The per-distro script is linted and syntax-checked on its own.
chmod +x "scripts/install-${DISTRO}.sh"
# shellcheck source=/dev/null
source "scripts/install-${DISTRO}.sh"

# ---- Cleanup ----
rm -rf "$TEMP_DIR"
