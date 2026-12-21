// Shared, platform-independent geometry/lifecycle policy for external output.
#ifndef LR_DISPLAY_POLICY_H
#define LR_DISPLAY_POLICY_H
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
static inline bool lr_external_output(bool enabled, bool connected) { return enabled && connected; }
static inline bool lr_keep_desktop_transport(bool viewer_visible, bool enabled, bool connected) {
    return viewer_visible || lr_external_output(enabled, connected);
}
// Relative device-point motion, independent of the external display's aspect
// ratio. Keep fractional coordinates across events; clamp at framebuffer edges.
static inline bool lr_touchpad_move(double *x, double *y, double dx, double dy,
                                    uint16_t width, uint16_t height) {
    if (!width || !height || !isfinite(dx) || !isfinite(dy)) return false;
    *x=fmax(0,fmin(width-1,*x+dx*1.5));
    *y=fmax(0,fmin(height-1,*y+dy*1.5));
    return true;
}
static inline double lr_input_gain(double value, double fallback) {
    return isfinite(value) && value >= .25 && value <= 4 ? value : fallback;
}
// Portrait phone touchpad. The desktop keeps exactly its aspect-fit size; it
// moves to the top so the otherwise black space beneath it becomes a touchpad.
// No pad (desktop layout unchanged) in landscape, with the software keyboard
// up, while the phone is the external-display touchpad, or when too small.
typedef struct { double x, y, w, h; } lr_rect;
#define LR_PORTRAIT_PAD_MIN_HEIGHT 150.0
#define LR_PORTRAIT_PAD_MAX_HEIGHT 240.0  // owner feedback: full height was too big
#define LR_PORTRAIT_PAD_MARGIN 12.0
#define LR_PORTRAIT_PAD_SIDE_MARGIN 20.0
static inline bool lr_portrait_touchpad_layout(double bw, double bh, uint16_t pw, uint16_t ph,
        bool enabled, bool keyboard_visible, bool relative_mode, lr_rect *desktop, lr_rect *pad) {
    if (!enabled || keyboard_visible || relative_mode || !pw || !ph ||
            !isfinite(bw) || !isfinite(bh) || bw <= 0 || bh <= bw) return false;
    double fit = fmin(bw / pw, bh / ph), dw = pw * fit, dh = ph * fit;
    double pad_h = bh - dh - 2 * LR_PORTRAIT_PAD_MARGIN;
    if (pad_h < LR_PORTRAIT_PAD_MIN_HEIGHT || bw <= 2 * LR_PORTRAIT_PAD_SIDE_MARGIN) return false;
    if (pad_h > LR_PORTRAIT_PAD_MAX_HEIGHT) pad_h = LR_PORTRAIT_PAD_MAX_HEIGHT;
    // Anchored to the bottom (owner feedback): the space right under the desktop stays clear.
    *pad = (lr_rect){LR_PORTRAIT_PAD_SIDE_MARGIN, bh - LR_PORTRAIT_PAD_MARGIN - pad_h, bw - 2 * LR_PORTRAIT_PAD_SIDE_MARGIN, pad_h};
    // The desktop is centred in the space above the pad (owner feedback), same size.
    double above = pad->y - LR_PORTRAIT_PAD_MARGIN;
    *desktop = (lr_rect){(bw - dw) / 2, above > dh ? (above - dh) / 2 : 0, dw, dh};
    return true;
}
// OLED care: instructional touchpad text is shown on entry or on request,
// then faded out; the touchpad itself stays fully functional.
#define LR_TOUCHPAD_HINT_SECONDS 10.0
static inline bool lr_touchpad_hint_visible(double shown_at, double now) {
    return isfinite(shown_at) && isfinite(now) && shown_at > 0 && now >= shown_at &&
           now - shown_at < LR_TOUCHPAD_HINT_SECONDS;
}
// RFB counters restart when a viewer reconnects. Check that discontinuity
// before subtracting unsigned counters; updates/s is not application FPS.
static inline void lr_display_update_rate(double now, uint64_t frames,
                                          double *at, uint64_t *previous, double *rate) {
    if (!isfinite(now) || now <= 0) { *at=0; *previous=frames; *rate=0; return; }
    if (!isfinite(*at) || *at <= 0 || now < *at || frames < *previous) {
        *at=now; *previous=frames; *rate=0;
    } else if (now-*at >= .9) {
        *rate=(double)(frames-*previous)/(now-*at); *previous=frames; *at=now;
    }
}
// Fit/Retina (index 4) is the default everywhere; explicitly saved choices
// (0..4) are preserved.
static inline unsigned lr_desktop_resolution(int saved, bool steamos_ipad, bool migrated) {
    (void)steamos_ipad; (void)migrated;
    if (saved < 0) return 4;
    return saved > 4 ? 4 : (unsigned)saved;
}
#define LR_FIT_HW_MAX_WIDTH 2880
#define LR_FIT_HW_MAX_HEIGHT 2880
#define LR_FIT_SW_MAX_WIDTH 1600
#define LR_FIT_SW_MAX_HEIGHT 1200
#define LR_FIT_MIN_WIDTH 320
#define LR_FIT_MIN_HEIGHT 240
// Compute Fit geometry in native physical pixels (points * native_scale),
// landscape-oriented, clamped to 2560x1600 when hardware-accelerated/Metal or
// 1600x1200 when software-rendered, aligned to multiples of 8 (min 320x240).
static inline void lr_desktop_geometry_scaled(double w, double h, double native_scale,
                                              bool hardware_accelerated,
                                              uint16_t *width, uint16_t *height) {
    if (!width || !height) return;
    if (!isfinite(w) || !isfinite(h) || w < 1.0 || h < 1.0) {
        *width = 960; *height = 540; return;
    }
    double scale = (isfinite(native_scale) && native_scale >= 1.0 && native_scale <= 4.0)
                       ? native_scale : 1.0;
    double max_w = hardware_accelerated ? (double)LR_FIT_HW_MAX_WIDTH : (double)LR_FIT_SW_MAX_WIDTH;
    double max_h = hardware_accelerated ? (double)LR_FIT_HW_MAX_HEIGHT : (double)LR_FIT_SW_MAX_HEIGHT;
    double long_side = fmax(w, h);
    double short_side = fmin(w, h);
    double pw = long_side * scale;
    double ph = short_side * scale;
    double fit_w, fit_h;
    if (!isfinite(pw) || !isfinite(ph)) {
        double aspect = long_side / short_side;
        if (!isfinite(aspect) || aspect > max_w / (double)LR_FIT_MIN_HEIGHT) {
            fit_w = max_w;
            fit_h = (double)LR_FIT_MIN_HEIGHT;
        } else {
            fit_h = fmin(max_h, max_w / aspect);
            fit_w = fit_h * aspect;
        }
    } else {
        double down = fmin(1.0, fmin(max_w / pw, max_h / ph));
        fit_w = pw * down;
        fit_h = ph * down;
    }
    unsigned uw = ((unsigned)fit_w / 8u) * 8u;
    unsigned uh = ((unsigned)fit_h / 8u) * 8u;
    if (uw < LR_FIT_MIN_WIDTH) uw = LR_FIT_MIN_WIDTH;
    if (uh < LR_FIT_MIN_HEIGHT) uh = LR_FIT_MIN_HEIGHT;
    if (uw > (unsigned)max_w) uw = ((unsigned)max_w / 8u) * 8u;
    if (uh > (unsigned)max_h) uh = ((unsigned)max_h / 8u) * 8u;
    *width = (uint16_t)uw;
    *height = (uint16_t)uh;
}
static inline void lr_desktop_geometry(double w, double h, uint16_t *width, uint16_t *height) {
    lr_desktop_geometry_scaled(w, h, 1.0, false, width, height);
}
// Orientation-preserving Fit geometry matching the actual visible viewport's
// aspect ratio (unfolded landscape, unfolded portrait, or Duo half-folded top
// pane), in native physical pixels (points * native_scale), capped to hardware
// (2880x2880) or software (1600x1200) bounds and aligned to even pixels so 3x
// Retina screens (e.g. 626x890 pt -> 1878x2670 px) match 1:1 with zero blur.
static inline void lr_desktop_viewport_geometry(double w, double h, double native_scale,
                                                bool hardware_accelerated,
                                                uint16_t *width, uint16_t *height) {
    if (!width || !height) return;
    if (!isfinite(w) || !isfinite(h) || w < 1.0 || h < 1.0) {
        *width = 960; *height = 540; return;
    }
    double scale = (isfinite(native_scale) && native_scale >= 1.0 && native_scale <= 4.0)
                       ? native_scale : 1.0;
    double max_w = hardware_accelerated ? (double)LR_FIT_HW_MAX_WIDTH : (double)LR_FIT_SW_MAX_WIDTH;
    double max_h = hardware_accelerated ? (double)LR_FIT_HW_MAX_HEIGHT : (double)LR_FIT_SW_MAX_HEIGHT;
    double pw = w * scale;
    double ph = h * scale;
    double fit_w, fit_h;
    if (!isfinite(pw) || !isfinite(ph)) {
        double aspect = w / h;
        if (!isfinite(aspect) || aspect <= 0.0) {
            fit_w = max_w;
            fit_h = (double)LR_FIT_MIN_HEIGHT;
        } else if (aspect >= max_w / max_h) {
            fit_w = max_w;
            fit_h = max_w / aspect;
        } else {
            fit_h = max_h;
            fit_w = max_h * aspect;
        }
    } else {
        double down = fmin(1.0, fmin(max_w / pw, max_h / ph));
        fit_w = pw * down;
        fit_h = ph * down;
    }
    unsigned uw = (unsigned)llround(fit_w / 2.0) * 2u;
    unsigned uh = (unsigned)llround(fit_h / 2.0) * 2u;
    unsigned cap_w = ((unsigned)max_w / 2u) * 2u;
    unsigned cap_h = ((unsigned)max_h / 2u) * 2u;
    bool portrait = w < h;
    unsigned min_w = portrait ? LR_FIT_MIN_HEIGHT : LR_FIT_MIN_WIDTH;
    unsigned min_h = portrait ? LR_FIT_MIN_WIDTH : LR_FIT_MIN_HEIGHT;
    if (uw < min_w) uw = min_w;
    if (uh < min_h) uh = min_h;
    if (uw > cap_w) uw = cap_w;
    if (uh > cap_h) uh = cap_h;
    *width = (uint16_t)uw;
    *height = (uint16_t)uh;
}
#define LR_RESIZE_DEBOUNCE_SECONDS 0.30
#define LR_RESIZE_TOLERANCE_PX 8
static inline bool lr_desktop_resize_needed(uint16_t cur_w, uint16_t cur_h,
                                            uint16_t target_w, uint16_t target_h) {
    uint16_t min_w = target_w < target_h ? LR_FIT_MIN_HEIGHT : LR_FIT_MIN_WIDTH;
    uint16_t min_h = target_w < target_h ? LR_FIT_MIN_WIDTH : LR_FIT_MIN_HEIGHT;
    if (target_w < min_w || target_h < min_h ||
        target_w > LR_FIT_HW_MAX_WIDTH || target_h > LR_FIT_HW_MAX_HEIGHT)
        return false;
    if ((target_w & 1u) || (target_h & 1u))
        return false;
    int dw = (int)target_w - (int)cur_w;
    int dh = (int)target_h - (int)cur_h;
    if (dw < 0) dw = -dw;
    if (dh < 0) dh = -dh;
    return dw > LR_RESIZE_TOLERANCE_PX || dh > LR_RESIZE_TOLERANCE_PX;
}
// Laptop trackpad gesture thresholds and fractional two-finger scroll accumulator.
typedef struct {
    double accum_x;
    double accum_y;
} lr_scroll_accumulator;
#define LR_TRACKPAD_SCROLL_STEP_PT 14.0
#define LR_TRACKPAD_SCROLL_MAX_EVENTS 6
#define LR_TRACKPAD_TAP_MAX_DURATION 0.28
#define LR_TRACKPAD_MULTITAP_MAX_DURATION 0.32
#define LR_TRACKPAD_TAP_SLOP_PT 10.0
#define LR_TRACKPAD_DOUBLE_TAP_WINDOW 0.30
#define LR_TRACKPAD_DOUBLE_TAP_MAX_DIST 36.0
static inline bool lr_trackpad_scroll_step(lr_scroll_accumulator *acc,
                                           double dx, double dy,
                                           double gain,
                                           int *out_steps_x,
                                           int *out_steps_y) {
    if (!acc || !out_steps_x || !out_steps_y) return false;
    *out_steps_x = 0;
    *out_steps_y = 0;
    if (!isfinite(dx) || !isfinite(dy)) return false;
    double g = lr_input_gain(gain, 1.0);
    double threshold = LR_TRACKPAD_SCROLL_STEP_PT / g;
    acc->accum_x += dx;
    acc->accum_y += dy;
    int sx = (int)(acc->accum_x / threshold);
    int sy = (int)(acc->accum_y / threshold);
    if (sx > LR_TRACKPAD_SCROLL_MAX_EVENTS) sx = LR_TRACKPAD_SCROLL_MAX_EVENTS;
    if (sx < -LR_TRACKPAD_SCROLL_MAX_EVENTS) sx = -LR_TRACKPAD_SCROLL_MAX_EVENTS;
    if (sy > LR_TRACKPAD_SCROLL_MAX_EVENTS) sy = LR_TRACKPAD_SCROLL_MAX_EVENTS;
    if (sy < -LR_TRACKPAD_SCROLL_MAX_EVENTS) sy = -LR_TRACKPAD_SCROLL_MAX_EVENTS;
    acc->accum_x -= (double)sx * threshold;
    acc->accum_y -= (double)sy * threshold;
    if (fabs(acc->accum_x) >= threshold) acc->accum_x = fmod(acc->accum_x, threshold);
    if (fabs(acc->accum_y) >= threshold) acc->accum_y = fmod(acc->accum_y, threshold);
    *out_steps_x = sx;
    *out_steps_y = sy;
    return sx != 0 || sy != 0;
}
static inline bool lr_trackpad_tap_should_arm_drag(double last_tap_time, double now,
                                                   double last_x, double last_y,
                                                   double x, double y) {
    if (!isfinite(last_tap_time) || !isfinite(now) || last_tap_time <= 0.0) return false;
    double dt = now - last_tap_time;
    if (dt < 0.0 || dt > LR_TRACKPAD_DOUBLE_TAP_WINDOW) return false;
    if (!isfinite(last_x) || !isfinite(last_y) || !isfinite(x) || !isfinite(y)) return false;
    double dx = x - last_x, dy = y - last_y;
    return (dx * dx + dy * dy) <= (LR_TRACKPAD_DOUBLE_TAP_MAX_DIST * LR_TRACKPAD_DOUBLE_TAP_MAX_DIST);
}
enum {
    LR_HIDPI_AUTO = 0,
    LR_HIDPI_1X = 1,
    LR_HIDPI_2X = 2
};
static inline unsigned lr_hidpi_scale(int mode, double native_scale,
                                      uint16_t width, uint16_t height) {
    if (mode == LR_HIDPI_1X) return 1;
    if (mode == LR_HIDPI_2X) return 2;
    if (!isfinite(native_scale) || native_scale < 1.75) return 1;
    uint16_t long_side = width > height ? width : height;
    uint16_t short_side = width < height ? width : height;
    if (width > 0 && height > 0 && (long_side < 1280 || short_side < 720)) return 1;
    return 2;
}
// iPhone Duo half-folded laptop pose: horizontal fold across the view below
// the top quarter. Top region hosts the desktop above the hinge; bottom deck
// hosts a key/modifier row and a trackpad surface below hinge maxY.
typedef struct {
    lr_rect top_region;
    lr_rect desktop;
    lr_rect deck;
    lr_rect key_row;
    lr_rect trackpad;
} lr_duo_laptop_layout;
#define LR_DUO_KEY_ROW_HEIGHT 44.0
#define LR_DUO_DECK_GAP 8.0
#define LR_DUO_HINGE_CLEARANCE 6.0
#define LR_DUO_TRACKPAD_MIN_HEIGHT 80.0
static inline bool lr_duo_is_laptop_fold(double container_w, double container_h,
                                         bool division_active, lr_rect division) {
    if (!division_active || !isfinite(container_w) || !isfinite(container_h) ||
        container_w <= 0.0 || container_h <= 0.0 ||
        !isfinite(division.x) || !isfinite(division.y) ||
        !isfinite(division.w) || !isfinite(division.h) ||
        division.w <= 0.0 || division.h <= 0.0)
        return false;
    if (division.w <= division.h) return false;
    if (division.y <= container_h / 4.0) return false;
    if (division.y + division.h >= container_h) return false;
    return true;
}
static inline bool lr_duo_compute_laptop_layout(double bw, double bh,
                                                double safe_top, double safe_bottom,
                                                double safe_left, double safe_right,
                                                uint16_t pw, uint16_t ph,
                                                lr_rect division,
                                                bool keyboard_visible,
                                                lr_duo_laptop_layout *out) {
    if (!out || !lr_duo_is_laptop_fold(bw, bh, true, division)) return false;
    if (!isfinite(safe_top) || !isfinite(safe_bottom) ||
        !isfinite(safe_left) || !isfinite(safe_right))
        return false;
    double left = fmax(0.0, safe_left);
    double right = fmax(0.0, safe_right);
    double usable_w = bw - left - right;
    if (usable_w <= 2.0 * LR_PORTRAIT_PAD_SIDE_MARGIN) return false;

    double top_y = fmax(0.0, safe_top);
    double top_bottom = fmin(division.y - LR_DUO_HINGE_CLEARANCE, bh);
    double top_h = top_bottom - top_y;
    if (top_h < 60.0) return false;

    lr_rect top_region = { left, top_y, usable_w, top_h };
    double aspect_w = (pw > 0 && ph > 0) ? (double)pw : 16.0;
    double aspect_h = (pw > 0 && ph > 0) ? (double)ph : 9.0;
    double fit = fmin(usable_w / aspect_w, top_h / aspect_h);
    double dw = aspect_w * fit, dh = aspect_h * fit;
    lr_rect desktop = {
        left + (usable_w - dw) / 2.0,
        top_y + (top_h - dh) / 2.0,
        dw, dh
    };

    double deck_top = division.y + division.h + LR_DUO_HINGE_CLEARANCE;
    double deck_bottom = bh - fmax(safe_bottom, LR_PORTRAIT_PAD_MARGIN);
    double deck_h = deck_bottom - deck_top;
    if (deck_h < LR_DUO_KEY_ROW_HEIGHT) return false;

    double deck_x = left + LR_PORTRAIT_PAD_MARGIN;
    double deck_w = usable_w - 2.0 * LR_PORTRAIT_PAD_MARGIN;
    if (deck_w <= 0.0) return false;

    lr_rect deck = { deck_x, deck_top, deck_w, deck_h };
    lr_rect key_row = { deck_x, deck_top, deck_w, LR_DUO_KEY_ROW_HEIGHT };

    double pad_top = deck_top + LR_DUO_KEY_ROW_HEIGHT + LR_DUO_DECK_GAP;
    double pad_h = deck_bottom - pad_top;
    lr_rect trackpad = { 0.0, 0.0, 0.0, 0.0 };
    if (!keyboard_visible && pad_h >= LR_DUO_TRACKPAD_MIN_HEIGHT) {
        trackpad = (lr_rect){
            left + LR_PORTRAIT_PAD_SIDE_MARGIN,
            pad_top,
            usable_w - 2.0 * LR_PORTRAIT_PAD_SIDE_MARGIN,
            pad_h
        };
    }

    out->top_region = top_region;
    out->desktop = desktop;
    out->deck = deck;
    out->key_row = key_row;
    out->trackpad = trackpad;
    return true;
}
#define LR_PORTRAIT_DECK_PAD_MAX_HEIGHT 280.0
#define LR_PORTRAIT_DECK_TOP_MIN_HEIGHT 120.0
// Default for the portrait unfolded deck: enabled on iPhone and iPhone Duo,
// disabled by default on iPad so iPad portrait stays full-screen unless the
// user explicitly opts in. Even if an unfolded iPhone Duo reports pad idiom,
// hinge/fold/model detection or phone-class screen metrics (3x scale or short
// side < 720 pt; all iPads are >= 744 pt at <= 2x) keep Duo enabled.
static inline bool lr_portrait_deck_default_enabled(bool is_pad,
                                                    bool duo_detected,
                                                    double screen_w,
                                                    double screen_h,
                                                    double native_scale) {
    if (!is_pad || duo_detected) return true;
    if (isfinite(native_scale) && native_scale >= 2.75) return true;
    if (isfinite(screen_w) && isfinite(screen_h) && screen_w > 0.0 && screen_h > 0.0) {
        if (fmin(screen_w, screen_h) < 720.0) return true;
    }
    return false;
}
// Portrait unfolded deck layout (iPhone Duo unfolded in portrait and iPhone
// portrait): desktop fills top_region above the bottom deck; bottom deck hosts
// the same key/modifier row and trackpad used in half-folded Duo laptop mode.
// `portrait` is evaluated against unobscured window bounds so opening the iOS
// software keyboard (which may shrink container bh below bw) never drops the
// deck or hides the key row.
static inline bool lr_portrait_deck_layout(double bw, double bh,
                                           double safe_top, double safe_bottom,
                                           double safe_left, double safe_right,
                                           uint16_t pw, uint16_t ph,
                                           bool enabled, bool portrait,
                                           bool keyboard_visible, double keyboard_overlap,
                                           bool relative_mode,
                                           lr_duo_laptop_layout *out) {
    if (!out || !enabled || !portrait || relative_mode) return false;
    if (!isfinite(bw) || !isfinite(bh) || bw <= 0.0 || bh <= 0.0 ||
        !isfinite(safe_top) || !isfinite(safe_bottom) ||
        !isfinite(safe_left) || !isfinite(safe_right) ||
        !isfinite(keyboard_overlap))
        return false;
    double left = fmax(0.0, safe_left);
    double right = fmax(0.0, safe_right);
    double usable_w = bw - left - right;
    if (usable_w <= 2.0 * LR_PORTRAIT_PAD_SIDE_MARGIN) return false;

    double top_y = fmax(0.0, safe_top);
    double kb_inset = (keyboard_visible && keyboard_overlap > 0.0)
                          ? (keyboard_overlap + LR_DUO_DECK_GAP)
                          : 0.0;
    double bottom_limit = bh - fmax(fmax(safe_bottom, LR_PORTRAIT_PAD_MARGIN), kb_inset);
    double usable_h = bottom_limit - top_y;
    if (usable_h < LR_PORTRAIT_DECK_TOP_MIN_HEIGHT + LR_DUO_DECK_GAP + LR_DUO_KEY_ROW_HEIGHT)
        return false;

    double deck_x = left + LR_PORTRAIT_PAD_MARGIN;
    double deck_w = usable_w - 2.0 * LR_PORTRAIT_PAD_MARGIN;
    if (deck_w <= 0.0) return false;

    double deck_h = LR_DUO_KEY_ROW_HEIGHT;
    double pad_h = 0.0;
    if (!keyboard_visible) {
        double max_pad = usable_h - LR_PORTRAIT_DECK_TOP_MIN_HEIGHT - 2.0 * LR_DUO_DECK_GAP - LR_DUO_KEY_ROW_HEIGHT;
        if (max_pad >= LR_DUO_TRACKPAD_MIN_HEIGHT) {
            pad_h = fmin(max_pad, fmax(LR_PORTRAIT_PAD_MIN_HEIGHT, fmin(LR_PORTRAIT_DECK_PAD_MAX_HEIGHT, usable_h * 0.34)));
            if (pad_h > max_pad) pad_h = max_pad;
            deck_h = LR_DUO_KEY_ROW_HEIGHT + LR_DUO_DECK_GAP + pad_h;
        }
    }

    double deck_top = bottom_limit - deck_h;
    double top_h = deck_top - LR_DUO_DECK_GAP - top_y;
    if (top_h < LR_PORTRAIT_DECK_TOP_MIN_HEIGHT) return false;

    lr_rect top_region = { left, top_y, usable_w, top_h };
    double aspect_w = (pw > 0 && ph > 0) ? (double)pw : usable_w;
    double aspect_h = (pw > 0 && ph > 0) ? (double)ph : top_h;
    double fit = fmin(usable_w / aspect_w, top_h / aspect_h);
    double dw = aspect_w * fit, dh = aspect_h * fit;
    lr_rect desktop = {
        left + (usable_w - dw) / 2.0,
        top_y + (top_h - dh) / 2.0,
        dw, dh
    };

    lr_rect deck = { deck_x, deck_top, deck_w, deck_h };
    lr_rect key_row = { deck_x, deck_top, deck_w, LR_DUO_KEY_ROW_HEIGHT };
    lr_rect trackpad = { 0.0, 0.0, 0.0, 0.0 };
    if (!keyboard_visible && pad_h >= LR_DUO_TRACKPAD_MIN_HEIGHT) {
        trackpad = (lr_rect){
            left + LR_PORTRAIT_PAD_SIDE_MARGIN,
            deck_top + LR_DUO_KEY_ROW_HEIGHT + LR_DUO_DECK_GAP,
            usable_w - 2.0 * LR_PORTRAIT_PAD_SIDE_MARGIN,
            pad_h
        };
    }

    out->top_region = top_region;
    out->desktop = desktop;
    out->deck = deck;
    out->key_row = key_row;
    out->trackpad = trackpad;
    return true;
}
// Compute the active desktop target viewport (points) directly from the live
// unobscured container/window bounds and safe area insets so fold/unfold and
// rotation transitions never depend on stale subview layout caches.
static inline bool lr_desktop_target_viewport(double bw, double bh,
                                              double safe_top, double safe_bottom,
                                              double safe_left, double safe_right,
                                              bool duo_fold_active, lr_rect duo_division,
                                              bool portrait_deck_enabled, bool relative_mode,
                                              double *out_w, double *out_h) {
    if (!out_w || !out_h || !isfinite(bw) || !isfinite(bh) || bw < 1.0 || bh < 1.0)
        return false;
    if (!relative_mode) {
        lr_duo_laptop_layout layout;
        if (duo_fold_active &&
            lr_duo_compute_laptop_layout(bw, bh, safe_top, safe_bottom, safe_left, safe_right,
                                         0, 0, duo_division, false, &layout)) {
            *out_w = layout.top_region.w;
            *out_h = layout.top_region.h;
            return true;
        }
        if (portrait_deck_enabled && bh > bw &&
            lr_portrait_deck_layout(bw, bh, safe_top, safe_bottom, safe_left, safe_right,
                                    0, 0, true, true, false, 0.0, false, &layout)) {
            *out_w = layout.top_region.w;
            *out_h = layout.top_region.h;
            return true;
        }
    }
    *out_w = bw;
    *out_h = bh;
    return true;
}
#endif
