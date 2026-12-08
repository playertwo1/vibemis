#!/usr/bin/env bash
# deploy-ally-appimage.sh — Idempotent, verified deployment of Vibemis AppImage on ROG Xbox Ally (SteamOS)
#
# Usage:
#   ./scripts/deploy-ally-appimage.sh [--remove-old | --keep-old] /path/to/Vibemis-<version>-x86_64.AppImage
#
# Steps:
#   1. Pre-flight verification of the candidate AppImage (before touching existing install):
#      - Exists and is executable
#      - Extracts to a temporary directory (cleaned via trap) and verifies:
#        * libavcodec.so.62 (FFmpeg 8.1) present and libavcodec.so.58 (FFmpeg 4.4) absent
#        * apprun-hooks/00-steam-overlay-guard.sh and apprun-hooks/01-libva-driver-paths.sh present
#        * libplacebo.so.* present
#      - Runs smoke test (--appimage-extract-and-run --help / --version)
#   2. Atomic installation to ~/Applications/Vibemis.AppImage (staging + mv)
#   3. Updates ~/.local/share/applications/vibemis.desktop, icon, and Steam artwork (if available)
#   4. Backs up ~/Downloads/Vibemis-0.5.0-x86_64.AppImage (if present) to
#      ~/backups/steamos-pre-opt/home/Vibemis-0.5.0-x86_64.AppImage and removes the old file
#      (default, or controlled by --remove-old / --keep-old) only after smoke-test & install pass.

set -euo pipefail

REMOVE_OLD=1
NEW_APPIMAGE=""

usage() {
    cat <<'EOF'
Usage: deploy-ally-appimage.sh [--remove-old | --keep-old] <path-to-AppImage>

Options:
  --remove-old   Remove ~/Downloads/Vibemis-0.5.0-x86_64.AppImage after backup & smoke-test (default)
  --keep-old     Keep ~/Downloads/Vibemis-0.5.0-x86_64.AppImage after backup
  -h, --help     Show this help message
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --remove-old)
            REMOVE_OLD=1
            shift
            ;;
        --keep-old)
            REMOVE_OLD=0
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        -*)
            echo "ERROR: Unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
        *)
            if [ -n "$NEW_APPIMAGE" ]; then
                echo "ERROR: Unexpected extra argument: $1" >&2
                usage >&2
                exit 2
            fi
            NEW_APPIMAGE="$1"
            shift
            ;;
    esac
done

if [ -z "$NEW_APPIMAGE" ]; then
    echo "ERROR: Missing AppImage path argument." >&2
    usage >&2
    exit 2
fi

if [ ! -f "$NEW_APPIMAGE" ]; then
    echo "ERROR: AppImage not found: $NEW_APPIMAGE" >&2
    exit 1
fi

NEW_APPIMAGE_ABS="$(cd "$(dirname "$NEW_APPIMAGE")" && pwd)/$(basename "$NEW_APPIMAGE")"
chmod +x "$NEW_APPIMAGE_ABS"

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/vibemis-deploy.XXXXXX")"
STAGING_FILE=""

cleanup() {
    if [ -n "$STAGING_FILE" ] && [ -e "$STAGING_FILE" ]; then
        rm -f "$STAGING_FILE"
    fi
    if [ -n "$TMP_DIR" ] && [ -d "$TMP_DIR" ]; then
        rm -rf "$TMP_DIR"
    fi
}
trap cleanup EXIT INT TERM

echo "[1/4] Extracting AppImage for pre-flight verification..."
(
    cd "$TMP_DIR"
    "$NEW_APPIMAGE_ABS" --appimage-extract >/dev/null
)

EXTRACT_ROOT="$TMP_DIR/squashfs-root"
if [ ! -d "$EXTRACT_ROOT" ]; then
    echo "ERROR: AppImage extraction did not produce squashfs-root" >&2
    exit 1
fi

if ! find "$EXTRACT_ROOT" -name 'libavcodec.so.62*' -print -quit | grep -q .; then
    echo "ERROR: Verification failed: libavcodec.so.62 (FFmpeg 8.1) not found in AppImage" >&2
    exit 1
fi

if find "$EXTRACT_ROOT" -name 'libavcodec.so.58*' -print -quit | grep -q .; then
    echo "ERROR: Verification failed: legacy libavcodec.so.58 (FFmpeg 4.4) found in AppImage" >&2
    exit 1
fi

for hook in \
    "apprun-hooks/00-steam-overlay-guard.sh" \
    "apprun-hooks/01-libva-driver-paths.sh"
do
    if [ ! -f "$EXTRACT_ROOT/$hook" ]; then
        echo "ERROR: Verification failed: missing $hook in AppImage" >&2
        exit 1
    fi
done

if ! find "$EXTRACT_ROOT" -name 'libplacebo.so.*' -print -quit | grep -q .; then
    echo "ERROR: Verification failed: libplacebo.so.* not found in AppImage" >&2
    exit 1
fi

echo "[2/4] Running AppImage smoke test..."
if ! "$NEW_APPIMAGE_ABS" --appimage-extract-and-run --help >/dev/null 2>&1; then
    if ! "$NEW_APPIMAGE_ABS" --appimage-extract-and-run --version >/dev/null 2>&1; then
        echo "ERROR: Smoke test failed (--help and --version both returned non-zero)" >&2
        exit 1
    fi
fi

APP_DIR="$HOME/Applications"
DEST="$APP_DIR/Vibemis.AppImage"
ICON_DIR="$HOME/.local/share/icons/hicolor/256x256/apps"
DESKTOP_DIR="$HOME/.local/share/applications"
DESKTOP_FILE="$DESKTOP_DIR/vibemis.desktop"

mkdir -p "$APP_DIR" "$ICON_DIR" "$DESKTOP_DIR"

echo "[3/4] Installing atomically to $DEST ..."
STAGING_FILE="$APP_DIR/.Vibemis.AppImage.tmp.$$"
cp -f "$NEW_APPIMAGE_ABS" "$STAGING_FILE"
chmod +x "$STAGING_FILE"
mv -f "$STAGING_FILE" "$DEST"
STAGING_FILE=""

ICON_LINE="vibemis"
EXTRACTED_ICON="$EXTRACT_ROOT/usr/share/icons/hicolor/256x256/apps/vibemis.png"
if [ -f "$EXTRACTED_ICON" ]; then
    cp -f "$EXTRACTED_ICON" "$ICON_DIR/vibemis.png"
    ICON_LINE="$ICON_DIR/vibemis.png"
fi

DESKTOP_TMP="$DESKTOP_DIR/.vibemis.desktop.tmp.$$"
cat > "$DESKTOP_TMP" <<EOF
[Desktop Entry]
Type=Application
Name=Vibemis
GenericName=Game Streaming Client
Comment=Stream games from your Apollo/Vibepollo/Sunshine host
Exec="$DEST" %U
Icon=$ICON_LINE
Categories=Game;
Keywords=moonlight;apollo;vibepollo;streaming;steam;
Terminal=false
StartupWMClass=com.vibemis.Vibemis
EOF
chmod +x "$DESKTOP_TMP"
mv -f "$DESKTOP_TMP" "$DESKTOP_FILE"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$DESKTOP_DIR" >/dev/null 2>&1 || true
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ART_STATUS="skipped"
if command -v python3 >/dev/null 2>&1 && [ -f "$SCRIPT_DIR/install-steam-artwork.py" ]; then
    if python3 "$SCRIPT_DIR/install-steam-artwork.py" 2>/dev/null | grep -q "^Installed"; then
        ART_STATUS="installed"
    else
        ART_STATUS="no-matching-shortcut"
    fi
fi

OLD_APPIMAGE="$HOME/Downloads/Vibemis-0.5.0-x86_64.AppImage"
BACKUP_DIR="$HOME/backups/steamos-pre-opt/home"
BACKUP_FILE="$BACKUP_DIR/Vibemis-0.5.0-x86_64.AppImage"
OLD_ACTION="not-present"

echo "[4/4] Checking legacy AppImage..."
if [ -e "$OLD_APPIMAGE" ] || [ -L "$OLD_APPIMAGE" ]; then
    if [ -f "$OLD_APPIMAGE" ] && [ ! -L "$OLD_APPIMAGE" ] && [ ! -e "$BACKUP_FILE" ]; then
        mkdir -p "$BACKUP_DIR"
        cp -p "$OLD_APPIMAGE" "$BACKUP_FILE"
        OLD_ACTION="backed-up"
    else
        OLD_ACTION="backup-already-exists"
    fi

    if [ "$REMOVE_OLD" = 1 ]; then
        rm -f "$OLD_APPIMAGE"
        OLD_ACTION="${OLD_ACTION}+removed"
    else
        OLD_ACTION="${OLD_ACTION}+kept"
    fi
fi

SHA256="$(sha256sum "$DEST" | awk '{print $1}')"

echo ""
echo "=== Vibemis Ally Deploy Summary ==="
echo "Source      : $NEW_APPIMAGE_ABS"
echo "Installed   : $DEST"
echo "SHA-256     : $SHA256"
echo "Desktop     : $DESKTOP_FILE"
echo "Icon        : $ICON_LINE"
echo "Steam Art   : $ART_STATUS"
echo "Legacy 0.5  : $OLD_ACTION ($BACKUP_FILE)"
echo "==================================="
