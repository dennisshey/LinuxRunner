#!/bin/sh
# Live desktop resize request handler. Validates bounds and applies the updated
# DRM/RandR mode without restarting the display server or guest applications.
set -eu
session=${1:-}
width=${2:-}
height=${3:-}
case "$width:$height" in ''|*[!0-9:]*|:*) echo 'GUI_RESIZE: invalid dimensions'; exit 2;; esac
if [ "$width" -lt 320 ] || [ "$width" -gt 2560 ] || [ "$height" -lt 240 ] || [ "$height" -gt 1600 ] ||
    [ $((width % 2)) -ne 0 ] || [ $((height % 2)) -ne 0 ]; then
    echo "GUI_RESIZE: out-of-range dimensions ${width}x${height}"
    exit 2
fi
if [ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ] && command -v hyprctl >/dev/null 2>&1; then
    hyprctl keyword monitor "Virtual-1,${width}x${height}@60,0x0,1" >/dev/null 2>&1 &&
        echo "GUI_RESIZE: applied backend=hyprland geometry=${width}x${height}" && exit 0
fi
if [ -n "${DISPLAY:-}" ] && command -v xrandr >/dev/null 2>&1; then
    backend=
    [ -z "$session" ] || [ ! -r "$session/display-backend" ] || backend=$(cat "$session/display-backend" 2>/dev/null || true)
    if [ "$backend" = xvfb-software ]; then
        echo "GUI_RESIZE: skipped backend=xvfb-software geometry=${width}x${height}"
        exit 0
    fi
    # Querying RandR prompts Xorg modesetting to reprobe /dev/dri/card1 for the
    # updated preferred mode installed by drm_set_display_size.
    output=$(xrandr --query 2>/dev/null | awk '$2 == "connected" { print $1; exit }')
    if [ -z "$output" ]; then
        echo "GUI_RESIZE: no connected RandR output for ${width}x${height}"
        exit 0
    fi
    if xrandr --output "$output" --mode "${width}x${height}" 2>/dev/null; then
        echo "GUI_RESIZE: applied backend=xrandr output=$output geometry=${width}x${height}"
        exit 0
    fi
    mode_name="lr_${width}x${height}"
    htotal=$((width + 160))
    vtotal=$((height + 30))
    clock=$(awk -v ht="$htotal" -v vt="$vtotal" 'BEGIN { printf "%.2f", (ht * vt * 60.0) / 1000000.0 }')
    xrandr --newmode "$mode_name" "$clock" "$width" $((width + 48)) $((width + 80)) "$htotal" "$height" $((height + 3)) $((height + 8)) "$vtotal" 2>/dev/null || true
    xrandr --addmode "$output" "$mode_name" 2>/dev/null || true
    if xrandr --output "$output" --mode "$mode_name" 2>/dev/null; then
        echo "GUI_RESIZE: applied backend=xrandr-modeline output=$output geometry=${width}x${height}"
        exit 0
    fi
    echo "GUI_RESIZE: failed backend=xrandr output=$output geometry=${width}x${height}"
    exit 0
fi
if [ -n "${WAYLAND_DISPLAY:-}" ] && command -v kscreen-doctor >/dev/null 2>&1; then
    if kscreen-doctor "output.Virtual-LinuxRunner.mode.${width}x${height}@60" 2>/dev/null; then
        echo "GUI_RESIZE: applied backend=kscreen geometry=${width}x${height}"
        exit 0
    fi
fi
echo "GUI_RESIZE: unsupported backend geometry=${width}x${height}"
