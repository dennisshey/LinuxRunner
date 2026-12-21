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
#    varied RandR output names, --dpi fallback, modeline fallback,
#    xvfb-software skip, missing xrandr diagnostic, and invalid bounds.
mkdir -p "$work/bin" "$work/session"
cat > "$work/bin/xrandr" <<'EOF'
#!/bin/sh
echo "XRANDR_CALL: $*" >> "$MOCK_LOG"
case "$1" in
    --query)
        echo "Screen 0: minimum 320 x 200, current 1178 x 1322, maximum 2880 x 2880"
        echo "${MOCK_OUTPUT:-Virtual-1} ${MOCK_STATE:-connected} primary 1178x1322+0+0 0mm x 0mm"
        echo "   2670x1878     60.00*+"
        exit 0
        ;;
    --output)
        if [ "${MOCK_FAIL_DPI:-0}" = 1 ]; then
            for arg in "$@"; do
                if [ "$arg" = "--dpi" ]; then
                    echo "xrandr: cannot set dpi" >&2
                    exit 1
                fi
            done
        fi
        if [ "${MOCK_FAIL_DIRECT:-0}" = 1 ] && [ "$4" != "lr_1878x1398" ]; then
            echo "xrandr: cannot find mode $4" >&2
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

# xorg-kms live landscape resize (iPhone Duo 3x: 1178x1322 -> 2670x1878)
echo xorg-kms > "$work/session/display-backend"
out=$(/bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 2670 1878)
case "$out" in *"applied backend=xorg-kms output=Virtual-1 before=1178x1322 after=2670x1878 dpi=192"*) ;; *) echo "Unexpected output: $out"; exit 1;; esac

# xorg-kms modeline fallback back to portrait deck top (1878x1398)
out=$(MOCK_FAIL_DIRECT=1 /bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 1878 1398)
case "$out" in *"applied backend=xorg-kms-modeline output=Virtual-1 before=1178x1322 after=1878x1398 dpi=192"*) ;; *) echo "Unexpected output: $out"; exit 1;; esac

# xorg-virgl across connector output names (Virtual-1, Virtual1, None-1, Unknown-1, default)
echo xorg-virgl > "$work/session/display-backend"
for out_name in Virtual-1 Virtual1 None-1 Unknown-1 default; do
    out=$(MOCK_OUTPUT="$out_name" /bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 2008 1554)
    case "$out" in *"applied backend=xorg-virgl output=$out_name before=1178x1322 after=2008x1554 dpi=192"*) ;; *) echo "Unexpected output for $out_name: $out"; exit 1;; esac
done

# unknown connection state fallback & --dpi rejection fallback
out=$(MOCK_OUTPUT=None-1 MOCK_STATE=unknown MOCK_FAIL_DPI=1 /bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 2854 2008)
case "$out" in *"applied backend=xorg-virgl output=None-1 before=1178x1322 after=2854x2008 dpi=unchanged"*) ;; *) echo "Unexpected fallback output: $out"; exit 1;; esac

# Missing xrandr reports explicit diagnostic (not generic unsupported backend)
mkdir -p "$work/noxrandr"
for cmd in cat awk tr head; do
    p=$(command -v "$cmd")
    ln -s "$p" "$work/noxrandr/$cmd"
done
if out=$(PATH="$work/noxrandr" /bin/sh "$root/app/LinuxRunner/GUISupport.bundle/resize-display.sh" "$work/session" 1878 1398 2>&1); then
    echo "Expected failure when xrandr is missing"; exit 1
fi
case "$out" in *"reason=xrandr-missing backend=xorg-virgl target=1878x1398"*) ;; *) echo "Unexpected missing-xrandr output: $out"; exit 1;; esac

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

# 3. Verify upgraded-rootfs auto-repair detection in desktop-profile.sh:
#    missing xrandr OR missing Xorg must mark gui missing so check triggers repair.
profile="$root/app/LinuxRunner/GUISupport.bundle/desktop-profile.sh"
cat > "$work/bin/pkg-config" <<'EOF'
#!/bin/sh
exit 0
EOF
chmod +x "$work/bin/pkg-config"
(
    cd "$work"
    eval "$(sed -n '/^gui_missing() {/,/^}/p' "$profile")"
    distro=alpine
    touch focus-manager gui-test
    chmod +x focus-manager gui-test

    # Complete environment: both xrandr and Xorg present -> NOT missing (returns 1).
    have() { return 0; }
    xorg_present() { return 0; }
    if gui_missing; then echo "FAIL: complete env reported gui_missing"; exit 1; fi

    # Upgraded rootfs missing xrandr -> MUST report gui_missing (returns 0).
    have() { [ "$1" != xrandr ]; }
    xorg_present() { return 0; }
    if ! gui_missing; then echo "FAIL: missing xrandr not detected by gui_missing"; exit 1; fi

    # Upgraded rootfs missing Xorg -> MUST report gui_missing (returns 0).
    have() { return 0; }
    xorg_present() { return 1; }
    if ! gui_missing; then echo "FAIL: missing Xorg not detected by gui_missing"; exit 1; fi
)

# Verify core repair package lists include Xorg and xrandr across distros,
# and session.sh keeps software KMS Xorg fallback available alongside native VirGL Xorg.
grep -q 'xvfb xserver-xorg-core' "$profile"
grep -q 'xvfb xorg-server' "$profile"
grep -q 'xorg-server-xvfb xorg-server' "$profile"
grep -q 'xorg-x11-server-Xvfb xorg-x11-server-Xorg' "$profile"
grep -q 'falling back to software KMS Xorg' "$root/app/LinuxRunner/GUISupport.bundle/session.sh"
if grep -q '\[ ! -f "\$session/native-xorg" \] && \[ ! -f "\$session/steamos-gpu" \] && lr_software_xorg_eligible' "$root/app/LinuxRunner/GUISupport.bundle/session.sh"; then
    echo "FAIL: session.sh still skips software-xorg preparation when native-xorg is present"
    exit 1
fi

echo 'RESIZE_DISPLAY_TEST PASS software-xorg-policy, xorg-kms, xorg-virgl-outputs, dpi-fallback, modeline-fallback, missing-xrandr, upgraded-rootfs-repair, virgl-kms-fallback, xvfb-skip, bounds'
