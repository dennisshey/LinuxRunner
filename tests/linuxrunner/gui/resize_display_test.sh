#!/bin/sh
# Unit test for live guest display resize (resize-display.sh) and software KMS
# Xorg eligibility (xorg-native.sh). Uses mock xrandr without touching host X11.
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/../../.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/lr-resize-test.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM

# 1. Verify software KMS Xorg eligibility helper.
. "$root/app/LinuxRunner/GUISupport.bundle/xorg-native.sh"
lr_xorg_binary() { echo /test/Xorg; }
lr_software_xorg_eligible desktop linuxrunner
lr_software_xorg_eligible desktop xfce
lr_software_xorg_eligible desktop gnome
for unsupported in plasma hyprland wayfire; do
    if lr_software_xorg_eligible desktop "$unsupported"; then exit 1; fi
done
if lr_software_xorg_eligible custom linuxrunner; then exit 1; fi
lr_xorg_binary() { return 1; }
if lr_software_xorg_eligible desktop linuxrunner; then exit 1; fi

# 2. Verify resize-display.sh with mock xrandr across xorg-kms, xorg-virgl,
#    modeline fallback, xvfb-software skip, and invalid bounds.
mkdir -p "$work/bin" "$work/session"
cat > "$work/bin/xrandr" <<'EOF'
#!/bin/sh
echo "XRANDR_CALL: $*" >> "$MOCK_LOG"
case "$1" in
    --query)
        echo "Screen 0: minimum 320 x 200, current 1878 x 1398, maximum 2880 x 2880"
        echo "Virtual-1 connected primary 1878x1398+0+0 0mm x 0mm"
        echo "   2670x1878     60.00*+"
        exit 0
        ;;
    --output)
        if [ "${MOCK_FAIL_DIRECT:-0}" = 1 ] && [ "$4" != "lr_1878x1398" ]; then
            exit 1
        fi
        exit 0
        ;;
    --newmode|--addmode)
        exit 0
        ;;
esac
exit 1
EOF
chmod +x "$work/bin/xrandr"

export PATH="$work/bin:$PATH"
export DISPLAY=:99
export LR_HIDPI_SCALE=2
export MOCK_LOG="$work/xrandr.log"

# xorg-kms live landscape resize (iPhone Duo 3x: 2670x1878)
echo xorg-kms > "$work/session/display-backend"
out=$(/bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 2670 1878)
case "$out" in *"applied backend=xorg-kms output=Virtual-1 before=1878x1398 after=2670x1878 dpi=192"*) ;; *) echo "Unexpected output: $out"; exit 1;; esac

# xorg-kms modeline fallback back to portrait deck top (1878x1398)
out=$(MOCK_FAIL_DIRECT=1 /bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 1878 1398)
case "$out" in *"applied backend=xorg-kms-modeline output=Virtual-1 before=1878x1398 after=1878x1398 dpi=192"*) ;; *) echo "Unexpected output: $out"; exit 1;; esac

# xorg-virgl full portrait Duo (1878x2670)
echo xorg-virgl > "$work/session/display-backend"
out=$(/bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 1878 2670)
case "$out" in *"applied backend=xorg-virgl output=Virtual-1 before=1878x1398 after=1878x2670 dpi=192"*) ;; *) echo "Unexpected output: $out"; exit 1;; esac

# xvfb-software honest skip
echo xvfb-software > "$work/session/display-backend"
out=$(/bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 1878 1398)
case "$out" in *"skipped backend=xvfb-software geometry=1878x1398"*) ;; *) echo "Unexpected output: $out"; exit 1;; esac

# Bounds validation: reject >2880 and odd dimensions
for bad in "2882 1200" "1200 2882" "1879 1398" "200 200"; do
    set -- $bad
    if /bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" "$1" "$2" >/dev/null 2>&1; then
        echo "Expected failure for $1x$2"; exit 1
    fi
done

echo 'RESIZE_DISPLAY_TEST PASS software-xorg-policy, xorg-kms, modeline-fallback, xorg-virgl, xvfb-skip, bounds'
