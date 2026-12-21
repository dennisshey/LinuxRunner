#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "app/LinuxRunner/DisplayPolicy.h"

static void test_retina_fit_geometry(void) {
    uint16_t w = 0, h = 0;

    // Hardware-accelerated / Metal cap (2880x2880), native physical pixels.
    lr_desktop_geometry_scaled(393.0, 852.0, 3.0, true, &w, &h);
    assert(w == 2552 && h == 1176 && w % 8 == 0 && h % 8 == 0);

    lr_desktop_geometry_scaled(1366.0, 1024.0, 2.0, true, &w, &h);
    assert(w == 2728 && h == 2048 && w <= LR_FIT_HW_MAX_WIDTH && h <= LR_FIT_HW_MAX_HEIGHT);

    lr_desktop_geometry_scaled(1920.0, 1080.0, 1.0, true, &w, &h);
    assert(w == 1920 && h == 1080);

    lr_desktop_geometry_scaled(3840.0, 2160.0, 1.0, true, &w, &h);
    assert(w == 2880 && h == 1616);

    // Explicit Duo top-half target viewport (840x430 pt @ 3x).
    lr_desktop_geometry_scaled(840.0, 430.0, 3.0, true, &w, &h);
    assert(w == 2520 && h == 1288);

    // Software-rendered cap (1600x1200).
    lr_desktop_geometry_scaled(393.0, 852.0, 3.0, false, &w, &h);
    assert(w == 1600 && h == 736 && w <= LR_FIT_SW_MAX_WIDTH && h <= LR_FIT_SW_MAX_HEIGHT);

    lr_desktop_geometry_scaled(1366.0, 1024.0, 2.0, false, &w, &h);
    assert(w == 1600 && h == 1192);

    lr_desktop_geometry_scaled(1024.0, 768.0, 2.0, false, &w, &h);
    assert(w == 1600 && h == 1200);

    lr_desktop_geometry_scaled(1920.0, 1080.0, 1.0, false, &w, &h);
    assert(w == 1600 && h == 896);

    lr_desktop_geometry_scaled(840.0, 430.0, 3.0, false, &w, &h);
    assert(w == 1600 && h == 816);

    // Native scales 1x, 2x, 3x on a small viewport and minimum 320x240 clamping.
    lr_desktop_geometry_scaled(100.0, 50.0, 1.0, true, &w, &h);
    assert(w == 320 && h == 240);

    lr_desktop_geometry_scaled(400.0, 300.0, 1.0, true, &w, &h);
    assert(w == 400 && h == 296);

    lr_desktop_geometry_scaled(400.0, 300.0, 2.0, true, &w, &h);
    assert(w == 800 && h == 600);

    lr_desktop_geometry_scaled(400.0, 300.0, 3.0, true, &w, &h);
    assert(w == 1200 && h == 896);

    // Orientation symmetry and 8-pixel alignment across varied viewports.
    const double viewports[][2] = {
        {390, 844}, {844, 390}, {840, 430}, {1024, 1366}, {800, 800},
        {256, 800}, {1, 1}, {1e308, 1}
    };
    const double scales[] = {1.0, 2.0, 3.0};
    for (unsigned i = 0; i < sizeof(viewports) / sizeof(viewports[0]); i++) {
        for (unsigned s = 0; s < 3; s++) {
            for (int hw = 0; hw <= 1; hw++) {
                uint16_t rw = 0, rh = 0;
                lr_desktop_geometry_scaled(viewports[i][0], viewports[i][1], scales[s], hw != 0, &w, &h);
                lr_desktop_geometry_scaled(viewports[i][1], viewports[i][0], scales[s], hw != 0, &rw, &rh);
                uint16_t max_w = hw ? LR_FIT_HW_MAX_WIDTH : LR_FIT_SW_MAX_WIDTH;
                uint16_t max_h = hw ? LR_FIT_HW_MAX_HEIGHT : LR_FIT_SW_MAX_HEIGHT;
                assert(w == rw && h == rh);
                assert(w >= LR_FIT_MIN_WIDTH && h >= LR_FIT_MIN_HEIGHT);
                assert(w <= max_w && h <= max_h);
                assert(w % 8 == 0 && h % 8 == 0);
            }
        }
    }

    // Invalid viewport inputs fall back to 960x540; invalid scales fall back to 1x.
    lr_desktop_geometry_scaled(0.0, 100.0, 3.0, true, &w, &h);
    assert(w == 960 && h == 540);
    lr_desktop_geometry_scaled(-50.0, 400.0, 2.0, true, &w, &h);
    assert(w == 960 && h == 540);
    lr_desktop_geometry_scaled(NAN, 500.0, 2.0, true, &w, &h);
    assert(w == 960 && h == 540);
    lr_desktop_geometry_scaled(INFINITY, 500.0, 2.0, true, &w, &h);
    assert(w == 960 && h == 540);
    lr_desktop_geometry_scaled(800.0, 600.0, NAN, true, &w, &h);
    assert(w == 800 && h == 600);
    lr_desktop_geometry_scaled(800.0, 600.0, 0.0, true, &w, &h);
    assert(w == 800 && h == 600);
}

static void test_resolution_and_hidpi_defaults(void) {
    // Fit/Retina (index 4) is the default everywhere when unset (-1).
    assert(lr_desktop_resolution(-1, false, false) == 4);
    assert(lr_desktop_resolution(-1, true, false) == 4);
    assert(lr_desktop_resolution(-1, false, true) == 4);

    // Every explicitly saved user choice (0..4) is preserved.
    for (int saved = 0; saved <= 4; saved++) {
        assert(lr_desktop_resolution(saved, false, false) == (unsigned)saved);
        assert(lr_desktop_resolution(saved, true, false) == (unsigned)saved);
        assert(lr_desktop_resolution(saved, true, true) == (unsigned)saved);
    }
    assert(lr_desktop_resolution(9, false, true) == 4);

    // Guest HiDPI scaling: Auto derives from nativeScale and orientation-independent
    // geometry; 1x/2x override.
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 2520, 1288) == 2);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 2670, 1878) == 2);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 1878, 1398) == 2);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 1176, 1320) == 2); // portrait Retina iPhone
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 2.0, 1600, 896) == 2);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 1.0, 1920, 1080) == 1);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 960, 540) == 1);
    assert(lr_hidpi_scale(LR_HIDPI_1X, 3.0, 2520, 1288) == 1);
    assert(lr_hidpi_scale(LR_HIDPI_2X, 1.0, 960, 540) == 2);

    // B1 regression: starting Fit in portrait with the portrait deck on 375-pt
    // Retina phones produces a deck top_region smaller than 1280px long side,
    // which would lock guest HiDPI to 1x if fed directly to lr_hidpi_scale.
    // Computing Fit HiDPI against the full unobscured screen keeps 2x for the
    // whole session (including after rotating to landscape).
    lr_duo_laptop_layout pdeck;
    uint16_t tw = 0, th = 0, fw = 0, fh = 0;

    // iPhone X / 12 mini / 13 mini: 375x812 @ 3x, safe 44/34.
    assert(lr_portrait_deck_layout(375.0, 812.0, 44.0, 34.0, 0.0, 0.0,
                                   0, 0, true, true, false, 0.0, false, &pdeck));
    lr_desktop_viewport_geometry(pdeck.top_region.w, pdeck.top_region.h, 3.0, true, &tw, &th);
    assert(tw == 1126 && th == 1274); // top_region framebuffer alone is < 1280px
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, tw, th) == 1);
    lr_desktop_geometry_scaled(375.0, 812.0, 3.0, true, &fw, &fh);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, fw, fh) == 2);
    lr_desktop_geometry_scaled(375.0, 812.0, 3.0, false, &fw, &fh);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, fw, fh) == 2);

    // iPhone SE: 375x667 @ 2x, safe 20/0.
    assert(lr_portrait_deck_layout(375.0, 667.0, 20.0, 0.0, 0.0, 0.0,
                                   0, 0, true, true, false, 0.0, false, &pdeck));
    lr_desktop_viewport_geometry(pdeck.top_region.w, pdeck.top_region.h, 2.0, true, &tw, &th);
    assert(tw == 750 && th == 718); // top_region framebuffer alone is < 1280x720
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 2.0, tw, th) == 1);
    lr_desktop_geometry_scaled(375.0, 667.0, 2.0, true, &fw, &fh);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 2.0, fw, fh) == 2);
    lr_desktop_geometry_scaled(375.0, 667.0, 2.0, false, &fw, &fh);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 2.0, fw, fh) == 2);

    // iPhone Duo: 626x890 @ 3x portrait deck start and 890x626 landscape both resolve to 2x.
    assert(lr_portrait_deck_layout(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                   0, 0, true, true, false, 0.0, false, &pdeck));
    lr_desktop_geometry_scaled(626.0, 890.0, 3.0, true, &fw, &fh);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, fw, fh) == 2);
    lr_desktop_geometry_scaled(890.0, 626.0, 3.0, true, &fw, &fh);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, fw, fh) == 2);

    // Fixed low-res presets still stay 1x in Auto mode.
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 1024, 768) == 1);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 800, 600) == 1);
    assert(lr_hidpi_scale(LR_HIDPI_AUTO, 3.0, 640, 480) == 1);
}

static void test_duo_fold_detection(void) {
    // Valid seated horizontal laptop fold across the middle.
    lr_rect horizontal = {0.0, 440.0, 840.0, 20.0};
    assert(lr_duo_is_laptop_fold(840.0, 900.0, true, horizontal));

    // Inactive fold rejected.
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, false, horizontal));

    // Vertical book-pose fold rejected (w <= h).
    lr_rect vertical = {410.0, 0.0, 20.0, 900.0};
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, true, vertical));

    // Square division rejected (w == h).
    lr_rect square = {0.0, 440.0, 20.0, 20.0};
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, true, square));

    // Top/edge fold rejected (y <= container_h / 4).
    lr_rect top_edge = {0.0, 0.0, 840.0, 20.0};
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, true, top_edge));
    lr_rect upper_quarter = {0.0, 225.0, 840.0, 20.0};
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, true, upper_quarter));

    // Bottom-edge division rejected (y + h >= container_h).
    lr_rect bottom_edge = {0.0, 880.0, 840.0, 20.0};
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, true, bottom_edge));

    // Invalid dimensions rejected.
    assert(!lr_duo_is_laptop_fold(0.0, 900.0, true, horizontal));
    assert(!lr_duo_is_laptop_fold(NAN, 900.0, true, horizontal));
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, true, (lr_rect){0.0, 440.0, 0.0, 20.0}));
    assert(!lr_duo_is_laptop_fold(840.0, 900.0, true, (lr_rect){0.0, NAN, 840.0, 20.0}));
}

static void test_duo_laptop_layout(void) {
    lr_rect division = {0.0, 440.0, 840.0, 20.0};
    lr_duo_laptop_layout layout;

    // Standard seated laptop layout with safe area insets (camera / side bar / home indicator).
    assert(lr_duo_compute_laptop_layout(840.0, 900.0, 24.0, 20.0, 44.0, 12.0,
                                        2520, 1288, division, false, &layout));

    // Top region and desktop stay cleanly above the hinge and inside horizontal safe areas.
    assert(layout.top_region.x == 44.0);
    assert(layout.top_region.y == 24.0);
    assert(fabs(layout.top_region.w - (840.0 - 44.0 - 12.0)) < 1e-9);
    assert(layout.top_region.y + layout.top_region.h <= division.y - LR_DUO_HINGE_CLEARANCE + 1e-9);
    assert(layout.desktop.w > 0.0 && layout.desktop.h > 0.0);
    assert(layout.desktop.x >= layout.top_region.x - 1e-9);
    assert(layout.desktop.y >= layout.top_region.y - 1e-9);
    assert(layout.desktop.x + layout.desktop.w <= layout.top_region.x + layout.top_region.w + 1e-9);
    assert(layout.desktop.y + layout.desktop.h <= division.y - LR_DUO_HINGE_CLEARANCE + 1e-9);

    // Bottom deck, key row, and trackpad stay strictly below hinge maxY with positive sizes.
    double hinge_max_y = division.y + division.h;
    assert(layout.deck.y >= hinge_max_y + LR_DUO_HINGE_CLEARANCE - 1e-9);
    assert(layout.key_row.y == layout.deck.y);
    assert(layout.key_row.w > 0.0 && layout.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(layout.trackpad.y >= layout.key_row.y + layout.key_row.h + LR_DUO_DECK_GAP - 1e-9);
    assert(layout.trackpad.w > 0.0 && layout.trackpad.h >= LR_DUO_TRACKPAD_MIN_HEIGHT);
    assert(layout.trackpad.y + layout.trackpad.h <= 900.0 - 20.0 + 1e-9);
    assert(layout.trackpad.x >= 44.0 + LR_PORTRAIT_PAD_SIDE_MARGIN - 1e-9);

    // Software keyboard visible: desktop stays above hinge, key row stays below hinge, trackpad hides.
    lr_duo_laptop_layout kb_layout;
    assert(lr_duo_compute_laptop_layout(840.0, 900.0, 24.0, 20.0, 44.0, 12.0,
                                        2520, 1288, division, true, &kb_layout));
    assert(fabs(kb_layout.desktop.x - layout.desktop.x) < 1e-9);
    assert(fabs(kb_layout.desktop.y - layout.desktop.y) < 1e-9);
    assert(fabs(kb_layout.desktop.w - layout.desktop.w) < 1e-9);
    assert(fabs(kb_layout.desktop.h - layout.desktop.h) < 1e-9);
    assert(kb_layout.key_row.y >= hinge_max_y + LR_DUO_HINGE_CLEARANCE - 1e-9);
    assert(kb_layout.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(kb_layout.trackpad.w == 0.0 && kb_layout.trackpad.h == 0.0);

    // Reject vertical book fold and NaN safe areas.
    lr_rect vertical = {410.0, 0.0, 20.0, 900.0};
    assert(!lr_duo_compute_laptop_layout(840.0, 900.0, 0, 0, 0, 0, 1600, 900, vertical, false, &layout));
    assert(!lr_duo_compute_laptop_layout(840.0, 900.0, NAN, 0, 0, 0, 1600, 900, division, false, &layout));

    // Fold detection alone must not drive keyboard avoidance: geometry can pass
    // lr_duo_is_laptop_fold while lr_duo_compute_laptop_layout rejects it and falls
    // back to normal layout.
    // 1) Deck too short (840x900, division {0,820,840,20}, safe_bottom 20 -> deck_h 34 < 44).
    lr_rect low_division = {0.0, 820.0, 840.0, 20.0};
    assert(lr_duo_is_laptop_fold(840.0, 900.0, true, low_division));
    assert(!lr_duo_compute_laptop_layout(840.0, 900.0, 0.0, 20.0, 0.0, 0.0,
                                         2520, 1288, low_division, false, &layout));
    assert(!lr_duo_compute_laptop_layout(840.0, 900.0, 0.0, 20.0, 0.0, 0.0,
                                         2520, 1288, low_division, true, &layout));

    // 2) Top region too short (top_h < 60): both large safe_top and short container.
    lr_rect high_division = {0.0, 240.0, 840.0, 20.0};
    assert(lr_duo_is_laptop_fold(840.0, 900.0, true, high_division));
    assert(!lr_duo_compute_laptop_layout(840.0, 900.0, 180.0, 20.0, 0.0, 0.0,
                                         2520, 1288, high_division, false, &layout));
    lr_rect short_top_division = {0.0, 62.0, 840.0, 20.0};
    assert(lr_duo_is_laptop_fold(840.0, 240.0, true, short_top_division));
    assert(!lr_duo_compute_laptop_layout(840.0, 240.0, 0.0, 0.0, 0.0, 0.0,
                                         2520, 1288, short_top_division, false, &layout));

    // Chicken-and-egg eligibility must be decided against full-bleed view bounds,
    // not the inset/keyboard-avoiding surface frame.
    // Repro 1: mid-hinge {0,440,840,20} while software keyboard is open (~400pt).
    // Full-bleed 840x900 (safe_top 24) succeeds; inset 760x450 surface at (56,32)
    // with converted division {-56,408,840,20} fails (deck_top 434, deck_h < 44).
    lr_duo_laptop_layout repro1;
    assert(lr_duo_compute_laptop_layout(840.0, 900.0, 24.0, 0.0, 0.0, 0.0,
                                        2520, 1288, division, true, &repro1));
    assert(repro1.desktop.y + repro1.desktop.h <= division.y - LR_DUO_HINGE_CLEARANCE + 1e-9);
    assert(repro1.key_row.y >= division.y + division.h + LR_DUO_HINGE_CLEARANCE - 1e-9);
    assert(repro1.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(repro1.trackpad.w == 0.0 && repro1.trackpad.h == 0.0);
    lr_rect repro1_inset_division = {division.x - 56.0, division.y - 32.0, division.w, division.h};
    assert(lr_duo_is_laptop_fold(760.0, 450.0, true, repro1_inset_division));
    assert(!lr_duo_compute_laptop_layout(760.0, 450.0, 0.0, 0.0, 0.0, 0.0,
                                         2520, 1288, repro1_inset_division, true, &layout));

    // Repro 2: inset-only with keyboard closed. Full-bleed 840x900 (safe 24,20,44,12)
    // with hinge {0,800,840,20} succeeds (deck_h = 54 >= 44), whereas the inset
    // 760x840 surface at (56,32) with converted division {-56,768,840,20} fails
    // (deck_h = 34 < 44).
    lr_rect repro2_division = {0.0, 800.0, 840.0, 20.0};
    lr_duo_laptop_layout repro2;
    assert(lr_duo_compute_laptop_layout(840.0, 900.0, 24.0, 20.0, 44.0, 12.0,
                                        2520, 1288, repro2_division, false, &repro2));
    assert(fabs(repro2.deck.h - 54.0) < 1e-9);
    assert(repro2.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(repro2.trackpad.w == 0.0 && repro2.trackpad.h == 0.0);
    lr_rect repro2_inset_division = {repro2_division.x - 56.0, repro2_division.y - 32.0,
                                     repro2_division.w, repro2_division.h};
    assert(lr_duo_is_laptop_fold(760.0, 840.0, true, repro2_inset_division));
    assert(!lr_duo_compute_laptop_layout(760.0, 840.0, 0.0, 0.0, 0.0, 0.0,
                                         2520, 1288, repro2_inset_division, false, &layout));

    // Repro 3 (fold-while-typing): software keyboard open (~400pt) shrinks view to
    // 840x500 before laptop mode activates. Unobscured window 840x900 with center
    // hinge {0,440,840,20} succeeds, whereas keyboard-shrunk 840x500 fails
    // (deck_top = 466, deck_bottom = 488 -> deck_h = 22 < 44).
    lr_duo_laptop_layout fold_typing;
    assert(lr_duo_compute_laptop_layout(840.0, 900.0, 24.0, 20.0, 0.0, 0.0,
                                        2520, 1288, division, true, &fold_typing));
    assert(fold_typing.desktop.y + fold_typing.desktop.h <= division.y - LR_DUO_HINGE_CLEARANCE + 1e-9);
    assert(fold_typing.key_row.y >= division.y + division.h + LR_DUO_HINGE_CLEARANCE - 1e-9);
    assert(fold_typing.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(fold_typing.trackpad.w == 0.0 && fold_typing.trackpad.h == 0.0);
    assert(!lr_duo_compute_laptop_layout(840.0, 500.0, 24.0, 0.0, 0.0, 0.0,
                                         2520, 1288, division, true, &layout));
}

static void test_viewport_dynamic_resolution(void) {
    uint16_t w = 0, h = 0;

    // 1) Unfolded landscape & portrait viewports: exact 1:1 native 3x pixels within 2880x2880.
    struct { double vw, vh, scale; bool hw; } cases[] = {
        // Unfolded wide phone landscape @ 3x (HW)
        {852.0, 393.0, 3.0, true},
        {932.0, 430.0, 3.0, true},
        // Physical iPhone Duo unfolded landscape & portrait @ 3x (626x890 pt = 1878x2670 px)
        {890.0, 626.0, 3.0, true},
        {626.0, 890.0, 3.0, true},
        {626.0, 466.0, 3.0, true}, // portrait unfolded above deck
        // Unfolded tablet landscape (HW & SW)
        {1000.0, 750.0, 3.0, true},
        {1366.0, 1024.0, 2.0, true},
        {1000.0, 750.0, 3.0, false},
        // External monitor landscape
        {1920.0, 1080.0, 1.0, true},
        {3840.0, 2160.0, 1.0, true},
        // Unfolded portrait viewports (must preserve portrait orientation!)
        {393.0, 852.0, 3.0, true},
        {768.0, 1024.0, 2.0, true},
        {840.0, 900.0, 3.0, true},
        {393.0, 852.0, 3.0, false},
        // Half-folded Duo top panes (~2:1 wide, HW & SW)
        {840.0, 410.0, 3.0, true},
        {900.0, 420.0, 3.0, true},
        {784.0, 410.0, 3.0, true},
        {840.0, 410.0, 3.0, false},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        lr_desktop_viewport_geometry(cases[i].vw, cases[i].vh, cases[i].scale, cases[i].hw, &w, &h);
        uint16_t max_w = cases[i].hw ? LR_FIT_HW_MAX_WIDTH : LR_FIT_SW_MAX_WIDTH;
        uint16_t max_h = cases[i].hw ? LR_FIT_HW_MAX_HEIGHT : LR_FIT_SW_MAX_HEIGHT;
        uint16_t min_w = cases[i].vw < cases[i].vh ? LR_FIT_MIN_HEIGHT : LR_FIT_MIN_WIDTH;
        uint16_t min_h = cases[i].vw < cases[i].vh ? LR_FIT_MIN_WIDTH : LR_FIT_MIN_HEIGHT;
        assert(w >= min_w && w <= max_w);
        assert(h >= min_h && h <= max_h);
        assert(w % 2 == 0 && h % 2 == 0);
        // Orientation must match viewport.
        if (cases[i].vw > cases[i].vh) assert(w > h);
        else if (cases[i].vh > cases[i].vw) assert(h > w);
        // Aspect ratio must closely match the viewport (no 4:3 fallback).
        double vp_aspect = cases[i].vw / cases[i].vh;
        double out_aspect = (double)w / (double)h;
        assert(fabs(out_aspect - vp_aspect) / vp_aspect < 0.02);
    }

    // Physical iPhone Duo (626x890 pt @ 3x = 1878x2670 px): exact 1:1 native pixels!
    lr_desktop_viewport_geometry(890.0, 626.0, 3.0, true, &w, &h);
    assert(w == 2670 && h == 1878);
    lr_desktop_viewport_geometry(626.0, 890.0, 3.0, true, &w, &h);
    assert(w == 1878 && h == 2670);
    lr_desktop_viewport_geometry(626.0, 466.0, 3.0, true, &w, &h);
    assert(w == 1878 && h == 1398);

    // Specific Duo half-folded top pane check (~2.05:1 must not collapse to 4:3).
    lr_desktop_viewport_geometry(840.0, 410.0, 3.0, true, &w, &h);
    assert(w == 2520 && h == 1230);
    assert((double)w / (double)h > 1.9);

    // Minimum clamping (orientation-preserving: 320x240 landscape, 240x320 portrait),
    // extreme overflow, and invalid inputs.
    lr_desktop_viewport_geometry(100.0, 50.0, 1.0, true, &w, &h);
    assert(w == 320 && h == 240);
    lr_desktop_viewport_geometry(50.0, 100.0, 1.0, true, &w, &h);
    assert(w == 240 && h == 320);
    lr_desktop_viewport_geometry(100.0, 200.0, 1.0, false, &w, &h);
    assert(w == 240 && h == 320);
    lr_desktop_viewport_geometry(200.0, 300.0, 1.0, true, &w, &h);
    assert(w == 240 && h == 320);
    lr_desktop_viewport_geometry(1.0, 1e308, 3.0, true, &w, &h);
    assert(w == 240 && h == 2880);
    lr_desktop_viewport_geometry(1e308, 1.0, 3.0, true, &w, &h);
    assert(w == 2880 && h == 240);
    lr_desktop_viewport_geometry(0.0, 400.0, 3.0, true, &w, &h);
    assert(w == 960 && h == 540);
    lr_desktop_viewport_geometry(NAN, 400.0, 2.0, true, &w, &h);
    assert(w == 960 && h == 540);
}

static void test_portrait_unfolded_deck_layout(void) {
    lr_duo_laptop_layout layout;

    // Physical iPhone Duo portrait unfolded: 626x890 pt, safe_top=59, safe_bottom=34.
    assert(lr_portrait_deck_layout(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                   1878, 1398, true, true, false, 0.0, false, &layout));
    // Desktop sits cleanly on top; key row + trackpad deck sit below with no overlap.
    assert(layout.top_region.x == 0.0 && layout.top_region.y == 59.0);
    assert(layout.top_region.w == 626.0 && layout.top_region.h >= 400.0);
    assert(layout.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(layout.key_row.y >= layout.top_region.y + layout.top_region.h + LR_DUO_DECK_GAP - 1e-9);
    assert(layout.trackpad.w > 500.0 && layout.trackpad.h >= LR_PORTRAIT_PAD_MIN_HEIGHT);
    assert(layout.trackpad.y >= layout.key_row.y + layout.key_row.h + LR_DUO_DECK_GAP - 1e-9);
    assert(layout.trackpad.y + layout.trackpad.h <= 890.0 - 34.0 + 1e-9);
    assert(layout.desktop.y + layout.desktop.h <= layout.key_row.y - LR_DUO_DECK_GAP + 1e-9);

    // Compute exact native 3x resolution for top_region above the deck -> crisp 1:1.
    uint16_t tw = 0, th = 0;
    lr_desktop_viewport_geometry(layout.top_region.w, layout.top_region.h, 3.0, true, &tw, &th);
    assert(tw == 1878 && th > 1300 && th <= 1600 && tw % 2 == 0 && th % 2 == 0);

    // Software keyboard open in portrait unfolded (full-height container + 340pt keyboard overlap):
    // Trackpad hides; key row stays cleanly above keyboard; desktop stays above key row with zero overlap.
    lr_duo_laptop_layout kb_full;
    assert(lr_portrait_deck_layout(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                   tw, th, true, true, true, 340.0, false, &kb_full));
    assert(kb_full.trackpad.w == 0.0 && kb_full.trackpad.h == 0.0);
    assert(kb_full.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(kb_full.key_row.y + kb_full.key_row.h <= 890.0 - 340.0 + 1e-9);
    assert(kb_full.top_region.y + kb_full.top_region.h <= kb_full.key_row.y - LR_DUO_DECK_GAP + 1e-9);

    // Software keyboard open when SwiftUI shrinks container height below width (626x550 < width!):
    // Passing window-based portrait=true keeps deck active and non-overlapping.
    lr_duo_laptop_layout kb_shrunk;
    assert(lr_portrait_deck_layout(626.0, 550.0, 59.0, 0.0, 0.0, 0.0,
                                   tw, th, true, true, true, 0.0, false, &kb_shrunk));
    assert(kb_shrunk.trackpad.w == 0.0 && kb_shrunk.trackpad.h == 0.0);
    assert(kb_shrunk.key_row.h == LR_DUO_KEY_ROW_HEIGHT);
    assert(kb_shrunk.key_row.y + kb_shrunk.key_row.h <= 550.0 - LR_PORTRAIT_PAD_MARGIN + 1e-9);
    assert(kb_shrunk.top_region.y + kb_shrunk.top_region.h <= kb_shrunk.key_row.y - LR_DUO_DECK_GAP + 1e-9);

    // Standard iPhone portrait (393x852 pt): works cleanly too.
    lr_duo_laptop_layout iphone;
    assert(lr_portrait_deck_layout(393.0, 852.0, 59.0, 34.0, 0.0, 0.0,
                                   0, 0, true, true, false, 0.0, false, &iphone));
    assert(iphone.top_region.h >= 380.0 && iphone.trackpad.h >= LR_PORTRAIT_PAD_MIN_HEIGHT);

    // Landscape unfolded (portrait=false), disabled, or DeX relative mode -> returns false (deck hidden).
    assert(!lr_portrait_deck_layout(890.0, 626.0, 0.0, 21.0, 59.0, 59.0,
                                    2670, 1878, true, false, false, 0.0, false, &layout));
    assert(!lr_portrait_deck_layout(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                    1878, 1398, false, true, false, 0.0, false, &layout));
    assert(!lr_portrait_deck_layout(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                    1878, 1398, true, true, false, 0.0, true, &layout));

    // M2 regression: iPad portrait excludes the unfolded deck by default so iPad
    // keeps full-screen native resolution (1668x2388), while iPhone Duo (even if
    // reporting pad idiom) and regular iPhone stay enabled by default.
    bool ipad_default = lr_portrait_deck_default_enabled(true, false, 834.0, 1194.0, 2.0);
    assert(!ipad_default);
    assert(!lr_portrait_deck_default_enabled(true, false, 744.0, 1133.0, 2.0));  // iPad mini
    assert(!lr_portrait_deck_default_enabled(true, false, 1024.0, 1366.0, 2.0)); // iPad Pro 13"
    assert(!lr_portrait_deck_default_enabled(true, false, 0.0, 0.0, 2.0));       // missing bounds
    assert(!lr_portrait_deck_layout(834.0, 1194.0, 24.0, 20.0, 0.0, 0.0,
                                    1668, 2388, ipad_default, true, false, 0.0, false, &layout));
    uint16_t ipad_w = 0, ipad_h = 0;
    lr_desktop_viewport_geometry(834.0, 1194.0, 2.0, true, &ipad_w, &ipad_h);
    assert(ipad_w == 1668 && ipad_h == 2388);
    // Explicit user opt-in on iPad still allows the portrait deck.
    assert(lr_portrait_deck_layout(834.0, 1194.0, 24.0, 20.0, 0.0, 0.0,
                                   1668, 2388, true, true, false, 0.0, false, &layout));

    // iPhone Duo 626x890 @ 3x: enabled regardless of whether iOS reports phone or pad idiom.
    bool duo_phone_default = lr_portrait_deck_default_enabled(false, false, 626.0, 890.0, 3.0);
    bool duo_pad_default = lr_portrait_deck_default_enabled(true, false, 626.0, 890.0, 3.0);
    bool duo_hinge_default = lr_portrait_deck_default_enabled(true, true, 626.0, 890.0, 3.0);
    assert(duo_phone_default && duo_pad_default && duo_hinge_default);
    assert(lr_portrait_deck_layout(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                   0, 0, duo_pad_default, true, false, 0.0, false, &layout));
    assert(layout.top_region.w == 626.0 && layout.top_region.h < 890.0 - LR_PORTRAIT_PAD_MIN_HEIGHT);
    assert(layout.key_row.y >= layout.top_region.y + layout.top_region.h + LR_DUO_DECK_GAP - 1e-9);

    // Regular iPhone portrait: enabled by default.
    bool phone_default = lr_portrait_deck_default_enabled(false, false, 393.0, 852.0, 3.0);
    assert(phone_default);
    assert(lr_portrait_deck_default_enabled(false, false, 375.0, 667.0, 2.0));
    assert(lr_portrait_deck_layout(393.0, 852.0, 59.0, 34.0, 0.0, 0.0,
                                   0, 0, phone_default, true, false, 0.0, false, &iphone));
}

static void test_dynamic_resize_policy(void) {
    // Identical or within 8px tolerance does not re-trigger resize.
    assert(!lr_desktop_resize_needed(2520, 1232, 2520, 1232));
    assert(!lr_desktop_resize_needed(2520, 1232, 2528, 1232));
    assert(!lr_desktop_resize_needed(2520, 1232, 2520, 1224));

    // Fold / unfold / rotation transitions trigger resize (including physical Duo portrait <-> landscape).
    assert(lr_desktop_resize_needed(1878, 1398, 2670, 1878));
    assert(lr_desktop_resize_needed(2670, 1878, 1878, 1398));
    assert(lr_desktop_resize_needed(1496, 1600, 2520, 1232));
    assert(lr_desktop_resize_needed(2520, 1232, 1496, 1600));
    assert(lr_desktop_resize_needed(2552, 1176, 736, 1600));
    assert(lr_desktop_resize_needed(0, 0, 2520, 1232));

    // Invalid or odd target dimensions rejected.
    assert(!lr_desktop_resize_needed(960, 540, 2882, 1200));
    assert(!lr_desktop_resize_needed(960, 540, 1200, 2882));
    assert(lr_desktop_resize_needed(960, 540, 240, 320));
    assert(!lr_desktop_resize_needed(960, 540, 300, 240));
    assert(!lr_desktop_resize_needed(960, 540, 240, 300));
    assert(!lr_desktop_resize_needed(960, 540, 224, 320));
    assert(!lr_desktop_resize_needed(960, 540, 1001, 600));
    assert(!lr_desktop_resize_needed(960, 540, 1000, 601));
}

static void test_duo_folded_to_unfolded_lifecycle(void) {
    lr_rect no_div = {0.0, 0.0, 0.0, 0.0};
    double vw = 0.0, vh = 0.0;
    uint16_t folded_w = 0, folded_h = 0;
    uint16_t port_626_w = 0, port_626_h = 0;
    uint16_t land_890_w = 0, land_890_h = 0;
    uint16_t port_669_w = 0, port_669_h = 0;
    uint16_t land_951_w = 0, land_951_h = 0;

    // 1) Boot folded on outer cover screen (393x852 @ 3x, safe 59/34) with portrait deck:
    // produces a ~1:1 square top viewport above the deck (393x441 pt -> 1180x1322 px).
    assert(lr_desktop_target_viewport(393.0, 852.0, 59.0, 34.0, 0.0, 0.0,
                                      false, no_div, true, false, &vw, &vh));
    assert(fabs(vw - 393.0) < 1e-6 && vh > 400.0 && vh < 480.0);
    lr_desktop_viewport_geometry(vw, vh, 3.0, true, &folded_w, &folded_h);
    assert(folded_w == 1180 && folded_h == 1322);
    double folded_aspect = (double)folded_w / (double)folded_h;
    assert(folded_aspect > 0.80 && folded_aspect < 1.15);

    // 2) Unfold to inner portrait (626x890 @ 3x, safe 59/34): portrait deck active,
    // target viewport widens to 626x466 pt -> 1878x1398 px, MUST trigger resize!
    assert(lr_desktop_target_viewport(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                      false, no_div, true, false, &vw, &vh));
    assert(fabs(vw - 626.0) < 1e-6 && vh > 450.0 && vh < 490.0);
    lr_desktop_viewport_geometry(vw, vh, 3.0, true, &port_626_w, &port_626_h);
    assert(port_626_w == 1878 && port_626_h == 1398);
    assert(lr_desktop_resize_needed(folded_w, folded_h, port_626_w, port_626_h));

    // 3) Rotate unfolded inner screen to landscape (890x626 @ 3x): deck hides,
    // full-screen 890x626 pt -> 2670x1878 px, MUST trigger resize!
    assert(lr_desktop_target_viewport(890.0, 626.0, 0.0, 21.0, 59.0, 59.0,
                                      false, no_div, true, false, &vw, &vh));
    assert(fabs(vw - 890.0) < 1e-6 && fabs(vh - 626.0) < 1e-6);
    lr_desktop_viewport_geometry(vw, vh, 3.0, true, &land_890_w, &land_890_h);
    assert(land_890_w == 2670 && land_890_h == 1878);
    assert(lr_desktop_resize_needed(port_626_w, port_626_h, land_890_w, land_890_h));

    // 4) Alternate Duo inner dimensions (669x951 @ 3x portrait -> 951x669 @ 3x landscape):
    assert(lr_desktop_target_viewport(669.0, 951.0, 59.0, 34.0, 0.0, 0.0,
                                      false, no_div, true, false, &vw, &vh));
    assert(fabs(vw - 669.0) < 1e-6 && vh > 500.0 && vh < 540.0);
    lr_desktop_viewport_geometry(vw, vh, 3.0, true, &port_669_w, &port_669_h);
    assert(port_669_w == 2008 && port_669_h == 1554);
    assert(lr_desktop_resize_needed(folded_w, folded_h, port_669_w, port_669_h));

    assert(lr_desktop_target_viewport(951.0, 669.0, 0.0, 21.0, 59.0, 59.0,
                                      false, no_div, true, false, &vw, &vh));
    assert(fabs(vw - 951.0) < 1e-6 && fabs(vh - 669.0) < 1e-6);
    lr_desktop_viewport_geometry(vw, vh, 3.0, true, &land_951_w, &land_951_h);
    assert(land_951_w == 2854 && land_951_h == 2008);
    assert(lr_desktop_resize_needed(port_669_w, port_669_h, land_951_w, land_951_h));

    // 5) Half-folded Duo laptop pose -> top pane above hinge, then back to folded outer screen.
    lr_rect hinge = {0.0, 440.0, 840.0, 20.0};
    assert(lr_desktop_target_viewport(840.0, 900.0, 24.0, 20.0, 0.0, 0.0,
                                      true, hinge, true, false, &vw, &vh));
    assert(fabs(vw - 840.0) < 1e-6 && fabs(vh - 410.0) < 1e-6);
    uint16_t half_w = 0, half_h = 0;
    lr_desktop_viewport_geometry(vw, vh, 3.0, true, &half_w, &half_h);
    assert(half_w == 2520 && half_h == 1230);
    assert(lr_desktop_resize_needed(land_890_w, land_890_h, half_w, half_h));
    assert(lr_desktop_resize_needed(half_w, half_h, folded_w, folded_h));

    // 6) Relative touchpad (DeX) keeps full bounds; invalid inputs return false.
    assert(lr_desktop_target_viewport(626.0, 890.0, 59.0, 34.0, 0.0, 0.0,
                                      false, no_div, true, true, &vw, &vh));
    assert(fabs(vw - 626.0) < 1e-6 && fabs(vh - 890.0) < 1e-6);
    assert(!lr_desktop_target_viewport(0.0, 890.0, 0.0, 0.0, 0.0, 0.0,
                                       false, no_div, true, false, &vw, &vh));
}

static void test_trackpad_scroll_and_tap_drag(void) {
    lr_scroll_accumulator acc = {0.0, 0.0};
    int sx = 0, sy = 0;

    // Sub-threshold deltas accumulate smoothly without firing prematurely.
    assert(!lr_trackpad_scroll_step(&acc, 0.0, -5.0, 1.0, &sx, &sy) && sx == 0 && sy == 0);
    assert(!lr_trackpad_scroll_step(&acc, 0.0, -5.0, 1.0, &sx, &sy) && sx == 0 && sy == 0);
    // Total -15.0 crosses 14.0 threshold -> 1 downward scroll step, -1.0 remainder kept.
    assert(lr_trackpad_scroll_step(&acc, 0.0, -5.0, 1.0, &sx, &sy) && sx == 0 && sy == -1);
    assert(fabs(acc.accum_y - (-1.0)) < 1e-9);

    // Horizontal and vertical scroll simultaneously.
    assert(lr_trackpad_scroll_step(&acc, 29.0, 15.0, 1.0, &sx, &sy));
    assert(sx == 2 && sy == 1);
    assert(fabs(acc.accum_x - 1.0) < 1e-9);
    assert(fabs(acc.accum_y - 0.0) < 1e-9);

    // Gain 2.0 halves threshold to 7.0pt per step.
    acc = (lr_scroll_accumulator){0.0, 0.0};
    assert(lr_trackpad_scroll_step(&acc, -14.5, 7.5, 2.0, &sx, &sy));
    assert(sx == -2 && sy == 1);

    // Invalid gain falls back to 1.0; huge delta is clamped to LR_TRACKPAD_SCROLL_MAX_EVENTS.
    acc = (lr_scroll_accumulator){0.0, 0.0};
    assert(lr_trackpad_scroll_step(&acc, 500.0, -500.0, NAN, &sx, &sy));
    assert(sx == LR_TRACKPAD_SCROLL_MAX_EVENTS && sy == -LR_TRACKPAD_SCROLL_MAX_EVENTS);
    assert(fabs(acc.accum_x) < LR_TRACKPAD_SCROLL_STEP_PT);
    assert(fabs(acc.accum_y) < LR_TRACKPAD_SCROLL_STEP_PT);

    // Non-finite inputs are ignored cleanly.
    assert(!lr_trackpad_scroll_step(&acc, NAN, 10.0, 1.0, &sx, &sy) && sx == 0 && sy == 0);
    assert(!lr_trackpad_scroll_step(&acc, 10.0, INFINITY, 1.0, &sx, &sy) && sx == 0 && sy == 0);
    assert(!lr_trackpad_scroll_step(NULL, 10.0, 10.0, 1.0, &sx, &sy));

    // Double-tap-and-drag arming window and spatial proximity.
    assert(lr_trackpad_tap_should_arm_drag(10.0, 10.18, 100.0, 100.0, 112.0, 108.0));
    assert(!lr_trackpad_tap_should_arm_drag(10.0, 10.40, 100.0, 100.0, 100.0, 100.0)); // too late
    assert(!lr_trackpad_tap_should_arm_drag(10.0, 10.10, 100.0, 100.0, 150.0, 100.0)); // too far
    assert(!lr_trackpad_tap_should_arm_drag(0.0, 10.10, 100.0, 100.0, 100.0, 100.0));  // no prior tap
    assert(!lr_trackpad_tap_should_arm_drag(10.0, 9.90, 100.0, 100.0, 100.0, 100.0));  // clock backwards
    assert(!lr_trackpad_tap_should_arm_drag(NAN, 10.10, 100.0, 100.0, 100.0, 100.0));
}

int main(void) {
    test_retina_fit_geometry();
    test_viewport_dynamic_resolution();
    test_portrait_unfolded_deck_layout();
    test_dynamic_resize_policy();
    test_duo_folded_to_unfolded_lifecycle();
    test_trackpad_scroll_and_tap_drag();
    test_resolution_and_hidpi_defaults();
    test_duo_fold_detection();
    test_duo_laptop_layout();
    puts("DISPLAY_POLICY_DUO_PASS retina-fit, viewport-fit, portrait-deck, dynamic-resize, duo-unfold-lifecycle, trackpad-scroll, default-res, hidpi, duo-fold, duo-layout");
    return 0;
}
