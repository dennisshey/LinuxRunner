#!/bin/sh
# Live desktop resize request handler. Validates bounds and applies the updated
# DRM/RandR mode without restarting the display server or guest applications.
[ ! -d /run/current-system/sw/bin ] || . "${0%/*}/nixos-path.sh"
set -eu
session=${1:-}
width=${2:-}
height=${3:-}
case "$width:$height" in ''|*[!0-9:]*|:*) echo 'GUI_RESIZE: invalid dimensions'; exit 2;; esac
if [ "$width" -lt 240 ] || [ "$width" -gt 2880 ] || [ "$height" -lt 240 ] || [ "$height" -gt 2880 ] ||
    { [ "$width" -lt 320 ] && [ "$height" -lt 320 ]; } ||
    [ $((width % 2)) -ne 0 ] || [ $((height % 2)) -ne 0 ]; then
    echo "GUI_RESIZE: out-of-range dimensions ${width}x${height}"
    exit 2
fi
backend=
[ -z "$session" ] || [ ! -r "$session/display-backend" ] || backend=$(cat "$session/display-backend" 2>/dev/null || true)
if [ -n "${DISPLAY:-}" ]; then
    if [ "$backend" = xvfb-software ]; then
        echo "GUI_RESIZE: skipped backend=xvfb-software geometry=${width}x${height}"
        exit 0
    fi
    if ! command -v xrandr >/dev/null 2>&1; then
        echo "GUI_RESIZE: failed reason=xrandr-missing backend=${backend:-unknown} target=${width}x${height}"
        exit 1
    fi
    hidpi_scale=${LR_HIDPI_SCALE:-1}
    case "$hidpi_scale" in 1|2|3) ;; *) hidpi_scale=1;; esac
    dpi=$((96 * hidpi_scale))
    # Querying RandR prompts Xorg modesetting to reprobe /dev/dri/card0 or card1
    # for the updated preferred mode installed by drm_set_display_size.
    query=$(xrandr --query 2>&1 || true)
    before=$(printf '%s\n' "$query" | awk '/current [0-9]+ x [0-9]+/ { for (i = 1; i <= NF; i++) if ($i == "current") { gsub(/,/, "", $(i+3)); print $(i+1) "x" $(i+3); exit } }')
    output=$(printf '%s\n' "$query" | awk '$2 == "connected" { print $1; exit }')
    if [ -z "$output" ]; then
        output=$(printf '%s\n' "$query" | awk '$2 == "unknown" { print $1; exit }')
    fi
    if [ -z "$output" ]; then
        first_line=$(printf '%s\n' "$query" | head -n 1 | tr '\r\n' '  ')
        echo "GUI_RESIZE: no connected RandR output for ${width}x${height} backend=${backend:-unknown} detail=${first_line:-empty}"
        exit 1
    fi
    err=
    if err=$(xrandr --output "$output" --mode "${width}x${height}" --dpi "$dpi" 2>&1); then
        echo "GUI_RESIZE: applied backend=${backend:-xrandr} output=$output before=${before:-unknown} after=${width}x${height} dpi=$dpi"
        exit 0
    fi
    if xrandr --output "$output" --mode "${width}x${height}" 2>/dev/null; then
        echo "GUI_RESIZE: applied backend=${backend:-xrandr} output=$output before=${before:-unknown} after=${width}x${height} dpi=unchanged"
        exit 0
    fi
    mode_name="lr_${width}x${height}"
    htotal=$((width + 160))
    vtotal=$((height + 30))
    clock=$(awk -v ht="$htotal" -v vt="$vtotal" 'BEGIN { printf "%.2f", (ht * vt * 60.0) / 1000000.0 }')
    xrandr --newmode "$mode_name" "$clock" "$width" $((width + 48)) $((width + 80)) "$htotal" "$height" $((height + 3)) $((height + 8)) "$vtotal" 2>/dev/null || true
    xrandr --addmode "$output" "$mode_name" 2>/dev/null || true
    if err=$(xrandr --output "$output" --mode "$mode_name" --dpi "$dpi" 2>&1); then
        echo "GUI_RESIZE: applied backend=${backend:-xrandr}-modeline output=$output before=${before:-unknown} after=${width}x${height} dpi=$dpi"
        exit 0
    fi
    if xrandr --output "$output" --mode "$mode_name" 2>/dev/null; then
        echo "GUI_RESIZE: applied backend=${backend:-xrandr}-modeline output=$output before=${before:-unknown} after=${width}x${height} dpi=unchanged"
        exit 0
    fi
    err_one=$(printf '%s' "$err" | tr '\r\n' '  ')
    echo "GUI_RESIZE: failed backend=${backend:-xrandr} output=$output before=${before:-unknown} target=${width}x${height} err=${err_one:-unknown}"
    exit 1
fi
if [ -n "${WAYLAND_DISPLAY:-}" ] && command -v kscreen-doctor >/dev/null 2>&1; then
    if kscreen-doctor "output.Virtual-LinuxRunner.mode.${width}x${height}@60" 2>/dev/null; then
        echo "GUI_RESIZE: applied backend=kscreen geometry=${width}x${height}"
        exit 0
    fi
    echo "GUI_RESIZE: failed backend=kscreen geometry=${width}x${height}"
    exit 1
fi
echo "GUI_RESIZE: unsupported backend=${backend:-unknown} geometry=${width}x${height}"
exit 1
