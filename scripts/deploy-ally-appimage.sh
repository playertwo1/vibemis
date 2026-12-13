#!/usr/bin/env bash
# deploy-ally-appimage.sh — Idempotent, verified deployment of Vibemis AppImage on ROG Xbox Ally (SteamOS)
#
# Usage:
#   ./scripts/deploy-ally-appimage.sh [--remove-old | --keep-old] /path/to/Vibemis-<version>-x86_64.AppImage
#   ./scripts/deploy-ally-appimage.sh --rollback
#
# Steps:
#   1. Pre-flight verification of the candidate AppImage (before touching existing install):
#      - Exists and is executable
#      - Extracts to a temporary directory (cleaned via trap) and verifies:
#        * libavcodec.so.62 (FFmpeg 8.1) present and libavcodec.so.58 (FFmpeg 4.4) absent
#        * apprun-hooks/00-steam-overlay-guard.sh and apprun-hooks/01-libva-driver-paths.sh present
#        * libplacebo.so.* present
#      - Runs smoke test (--appimage-extract-and-run --help / --version)
#   2. Atomic installation to ~/Applications/Vibemis.AppImage (staging + mv). The version
#      being replaced is first copied to ~/backups/vibemis/<sha256>.AppImage and verified;
#      if that fails, the active executable is not touched.
#   3. Updates ~/.local/share/applications/vibemis.desktop, icon, and Steam artwork (if available)
#   4. Backs up ~/Downloads/Vibemis-0.5.0-x86_64.AppImage (if present) to
#      ~/backups/steamos-pre-opt/home/Vibemis-0.5.0-x86_64.AppImage and removes the old file
#      (default, or controlled by --remove-old / --keep-old) only after smoke-test & install pass.
#      It is removed only if the stored backup is byte-identical to it.
#
# Rollback (--rollback): restores, byte for byte, the version the last deploy replaced.
# The install path and the .desktop entry do not change. Close Vibemis first.

set -euo pipefail

REMOVE_OLD=1
ROLLBACK=0
NEW_APPIMAGE=""

usage() {
    cat <<'EOF'
Usage: deploy-ally-appimage.sh [--remove-old | --keep-old] <path-to-AppImage>
       deploy-ally-appimage.sh --rollback

Options:
  --remove-old   Remove ~/Downloads/Vibemis-0.5.0-x86_64.AppImage after backup & smoke-test (default)
  --keep-old     Keep ~/Downloads/Vibemis-0.5.0-x86_64.AppImage after backup
  --rollback     Restore the version replaced by the last deploy
  -h, --help     Show this help message
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --rollback)
            ROLLBACK=1
            shift
            ;;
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

APP_DIR="$HOME/Applications"
DEST="$APP_DIR/Vibemis.AppImage"
BACKUP_ROOT="$HOME/backups/vibemis"
ROLLBACK_POINTER="$BACKUP_ROOT/rollback.sha256"
TMP_DIR=""
STAGING_FILE=""
NEW_STAGING=""

cleanup() {
    for f in "$STAGING_FILE" "$NEW_STAGING"; do
        if [ -n "$f" ]; then
            rm -f "$f"
        fi
    done
    if [ -n "$TMP_DIR" ] && [ -d "$TMP_DIR" ]; then
        rm -rf "$TMP_DIR"
    fi
}
trap cleanup EXIT
trap 'exit 130' INT TERM

die() {
    echo "ERROR: $*" >&2
    exit 1
}

sha_of() {
    sha256sum < "$1" | awk '{print $1}'
}

# stage_copy <source> <destination> <sha256>: copies into a temporary file next to
# the destination, verifies it and leaves its path in STAGING_FILE.
stage_copy() {
    STAGING_FILE="$(dirname "$2")/.$(basename "$2").tmp.$$"
    cp -f "$1" "$STAGING_FILE" || return 1
    [ "$(sha_of "$STAGING_FILE")" = "$3" ] || return 1
    chmod +x "$STAGING_FILE"
}

# Same, then renames over the destination: it only ever holds a complete file.
verified_copy() {
    stage_copy "$1" "$2" "$3" || return 1
    mv -f "$STAGING_FILE" "$2" || return 1
    STAGING_FILE=""
}

# Keeps a verified copy of the active install, named by its own checksum, and
# leaves that checksum in ACTIVE_SHA. Older copies are never deleted.
backup_active() {
    mkdir -p "$BACKUP_ROOT" || return 1
    ACTIVE_SHA="$(sha_of "$DEST")" || return 1
    local copy="$BACKUP_ROOT/$ACTIVE_SHA.AppImage"
    if [ -f "$copy" ] && [ "$(sha_of "$copy")" = "$ACTIVE_SHA" ]; then
        return 0
    fi
    verified_copy "$DEST" "$copy" "$ACTIVE_SHA"
}

if [ "$ROLLBACK" = 1 ]; then
    [ -z "$NEW_APPIMAGE" ] || die "--rollback takes no AppImage argument"
    [ -f "$ROLLBACK_POINTER" ] || die "nothing to roll back to ($ROLLBACK_POINTER not found)"
    WANTED="$(cat "$ROLLBACK_POINTER")"
    SOURCE="$BACKUP_ROOT/$WANTED.AppImage"
    [ -f "$SOURCE" ] || die "backup missing: $SOURCE"
    [ "$(sha_of "$SOURCE")" = "$WANTED" ] || die "backup is corrupted (SHA-256 mismatch): $SOURCE"
    mkdir -p "$APP_DIR"
    if [ -e "$DEST" ]; then
        backup_active || die "could not back up the active version; nothing was changed"
    fi
    verified_copy "$SOURCE" "$DEST" "$WANTED" || die "restore failed; the active version was not changed"
    echo "Restored $DEST (SHA-256 $WANTED)"
    exit 0
fi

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

CANDIDATE_SHA="$(sha_of "$NEW_APPIMAGE_ABS")"
TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/vibemis-deploy.XXXXXX")"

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

ICON_DIR="$HOME/.local/share/icons/hicolor/256x256/apps"
DESKTOP_DIR="$HOME/.local/share/applications"
DESKTOP_FILE="$DESKTOP_DIR/vibemis.desktop"

mkdir -p "$APP_DIR" "$ICON_DIR" "$DESKTOP_DIR"

echo "[3/4] Installing atomically to $DEST ..."
ROLLBACK_STATUS="unchanged"
if [ -f "$DEST" ] && [ "$(sha_of "$DEST")" = "$CANDIDATE_SHA" ]; then
    # Same bytes already active: keep the rollback slot pointing at the previous one.
    chmod +x "$DEST"
else
    # Stage the candidate first, so a copy failure changes nothing at all.
    stage_copy "$NEW_APPIMAGE_ABS" "$DEST" "$CANDIDATE_SHA" \
        || die "copying the candidate failed; the active version was not changed"
    NEW_STAGING="$STAGING_FILE"
    STAGING_FILE=""
    if [ -e "$DEST" ] || [ -L "$DEST" ]; then
        backup_active || die "backup of the active version failed; it was not touched"
        printf '%s\n' "$ACTIVE_SHA" > "$ROLLBACK_POINTER.tmp"
        mv -f "$ROLLBACK_POINTER.tmp" "$ROLLBACK_POINTER"
        ROLLBACK_STATUS="$BACKUP_ROOT/$ACTIVE_SHA.AppImage"
    fi
    mv -f "$NEW_STAGING" "$DEST"
    NEW_STAGING=""
fi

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

    if [ "$REMOVE_OLD" = 1 ] && cmp -s "$OLD_APPIMAGE" "$BACKUP_FILE"; then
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
echo "Previous    : $ROLLBACK_STATUS"
echo "Rollback    : $0 --rollback"
echo "Desktop     : $DESKTOP_FILE"
echo "Icon        : $ICON_LINE"
echo "Steam Art   : $ART_STATUS"
echo "Legacy 0.5  : $OLD_ACTION ($BACKUP_FILE)"
echo "==================================="
