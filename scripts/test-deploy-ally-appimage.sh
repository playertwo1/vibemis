#!/usr/bin/env bash
# Exercises deploy-ally-appimage.sh against throw-away fake AppImages inside a
# temporary HOME. Never touches the real HOME.
#
# Usage: bash scripts/test-deploy-ally-appimage.sh

set -u

REPO_SCRIPTS="$(cd "$(dirname "$0")" && pwd)"
T="$(mktemp -d "${TMPDIR:-/tmp}/vibemis-deploy-test.XXXXXX")"
trap 'rm -rf "$T"' EXIT

# Run a copy of the script so it finds no install-steam-artwork.py beside it:
# on Windows, python resolves "~" without looking at HOME.
cp "$REPO_SCRIPTS/deploy-ally-appimage.sh" "$T/deploy.sh"

# PATH shim: lets a test make `cp` fail halfway for a matching destination.
mkdir -p "$T/bin"
REAL_CP="$(command -v cp)"
cat > "$T/bin/cp" <<EOF
#!/usr/bin/env bash
last="\${@: -1}"
if [ -n "\${FAIL_CP_MATCH:-}" ] && [[ "\$last" == *\$FAIL_CP_MATCH* ]]; then
    echo partial > "\$last"
    echo "cp: injected failure: \$last" >&2
    exit 1
fi
exec "$REAL_CP" "\$@"
EOF
chmod +x "$T/bin/cp"

# make_appimage <path> <tag> [good|no-ffmpeg|smoke-fail]
make_appimage() {
    local kind="${3:-good}" lib="libavcodec.so.62" smoke=0
    [ "$kind" = no-ffmpeg ] && lib="libavcodec.so.99"
    [ "$kind" = smoke-fail ] && smoke=1
    cat > "$1" <<EOF
#!/usr/bin/env bash
# fake AppImage $2
case "\${1:-}" in
    --appimage-extract)
        mkdir -p squashfs-root/apprun-hooks squashfs-root/usr/lib
        : > squashfs-root/apprun-hooks/00-steam-overlay-guard.sh
        : > squashfs-root/apprun-hooks/01-libva-driver-paths.sh
        : > squashfs-root/usr/lib/$lib
        : > squashfs-root/usr/lib/libplacebo.so.1
        ;;
    --appimage-extract-and-run) exit $smoke ;;
esac
EOF
    chmod +x "$1"
}

make_appimage "$T/a.AppImage" A
make_appimage "$T/b.AppImage" B
make_appimage "$T/c.AppImage" C
make_appimage "$T/no-ffmpeg.AppImage" BAD1 no-ffmpeg
make_appimage "$T/smoke-fail.AppImage" BAD2 smoke-fail

export HOME="$T/home"
mkdir -p "$HOME"
DEST="$HOME/Applications/Vibemis.AppImage"
DESKTOP="$HOME/.local/share/applications/vibemis.desktop"
BACKUPS="$HOME/backups/vibemis"
POINTER="$BACKUPS/rollback.sha256"

fails=0
ok()   { echo "PASS: $1"; }
fail() { echo "FAIL: $1"; fails=$((fails + 1)); sed 's/^/    | /' "$T/out.txt"; }
check() { local label="$1"; shift; if "$@"; then ok "$label"; else fail "$label"; fi; }
deploy() { PATH="$T/bin:$PATH" bash "$T/deploy.sh" "$@" > "$T/out.txt" 2>&1; }
sha() { sha256sum < "$1" | awk '{print $1}'; }
no_staging() { [ -z "$(find "$HOME/Applications" "$BACKUPS" -name '.*' -type f 2>/dev/null)" ]; }
# The active install is still exactly $1 and the rollback slot still names $2.
unchanged() { cmp -s "$1" "$DEST" && [ "$(cat "$POINTER")" = "$(sha "$2")" ] && no_staging; }

echo "--- first install"
check "deploy succeeds" deploy "$T/a.AppImage"
check "installed byte for byte and executable" eval 'cmp -s "$T/a.AppImage" "$DEST" && [ -x "$DEST" ]'
check "desktop entry points at the stable path" grep -qxF "Exec=\"$DEST\" %U" "$DESKTOP"
check "no rollback slot yet" test ! -e "$POINTER"
check "rollback without a backup fails" eval '! deploy --rollback && cmp -s "$T/a.AppImage" "$DEST"'
cp "$DESKTOP" "$T/desktop.first"

echo "--- update"
check "deploy succeeds" deploy "$T/b.AppImage"
check "new version active" cmp -s "$T/b.AppImage" "$DEST"
check "previous version backed up byte for byte" cmp -s "$T/a.AppImage" "$BACKUPS/$(sha "$T/a.AppImage").AppImage"
check "rollback slot names the previous version" test "$(cat "$POINTER")" = "$(sha "$T/a.AppImage")"
check "desktop entry unchanged" cmp -s "$T/desktop.first" "$DESKTOP"

echo "--- redeploying the active version keeps the rollback slot"
check "deploy succeeds" deploy "$T/b.AppImage"
check "slot still the previous version" unchanged "$T/b.AppImage" "$T/a.AppImage"

echo "--- copy failure while staging the candidate"
export FAIL_CP_MATCH=".Vibemis.AppImage.tmp"
check "deploy fails" eval '! deploy "$T/c.AppImage"'
check "active and slot unchanged" unchanged "$T/b.AppImage" "$T/a.AppImage"

echo "--- copy failure while backing up the active version"
export FAIL_CP_MATCH="backups/vibemis"
check "deploy fails" eval '! deploy "$T/c.AppImage"'
check "active and slot unchanged" unchanged "$T/b.AppImage" "$T/a.AppImage"
unset FAIL_CP_MATCH

echo "--- rejected candidates"
for bad in no-ffmpeg smoke-fail; do
    check "$bad: deploy fails" eval '! deploy "$T/$bad.AppImage"'
    check "$bad: active and slot unchanged" unchanged "$T/b.AppImage" "$T/a.AppImage"
done

echo "--- rollback"
check "rollback succeeds" deploy --rollback
check "previous version restored byte for byte" eval 'cmp -s "$T/a.AppImage" "$DEST" && [ -x "$DEST" ]'
check "replaced version kept in backups" cmp -s "$T/b.AppImage" "$BACKUPS/$(sha "$T/b.AppImage").AppImage"
check "desktop entry unchanged" cmp -s "$T/desktop.first" "$DESKTOP"
check "second rollback is a no-op" eval 'deploy --rollback && cmp -s "$T/a.AppImage" "$DEST"'

echo "--- corrupted backup is refused"
deploy "$T/b.AppImage"
echo garbage >> "$BACKUPS/$(sha "$T/a.AppImage").AppImage"
check "rollback fails" eval '! deploy --rollback'
check "active unchanged" eval 'cmp -s "$T/b.AppImage" "$DEST" && no_staging'
check "deploy over a corrupted stored copy repairs it" eval 'deploy "$T/a.AppImage" && deploy "$T/c.AppImage" && cmp -s "$T/a.AppImage" "$BACKUPS/$(sha "$T/a.AppImage").AppImage"'

echo "--- legacy Downloads AppImage that differs from its stored backup is kept"
LEGACY="$HOME/Downloads/Vibemis-0.5.0-x86_64.AppImage"
mkdir -p "$HOME/Downloads" "$HOME/backups/steamos-pre-opt/home"
echo "legacy-now" > "$LEGACY"
echo "something-else" > "$HOME/backups/steamos-pre-opt/home/Vibemis-0.5.0-x86_64.AppImage"
check "deploy succeeds" deploy "$T/b.AppImage"
check "legacy file not removed" test -f "$LEGACY"

echo ""
if [ "$fails" -ne 0 ]; then
    echo "$fails check(s) FAILED"
    exit 1
fi
echo "All checks passed."
