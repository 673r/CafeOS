#!/usr/bin/env python3
"""
Wii Channel Banner Processor & Synthesizer.

Processes any existing raw banners in /Volumes/MUFO2/CafeOS/shell/assets/raw/banner_*.png
and synthesizes 4x-supersampled 2006 Wii Frutiger Aero banners for any missing
standard channels (`disc`, `mii`, `photo`, `library`, `wiimote`, `nand`).

Outputs 768x396 RGBA PNGs with:
  - Smooth SDF rounded-rectangle alpha mask (r=28)
  - Subtle top Frutiger Aero glass dome highlight
  - Gentle light-translucent right-side readability wash for sharp Wii typography
"""

import math
import os
import time
import numpy as np
from PIL import Image, ImageFilter

RAW_DIR = "/Volumes/MUFO2/CafeOS/shell/assets/raw"
OUT_DIR = "/Volumes/MUFO2/CafeOS/shell/assets/ui"

TARGET_W = 768
TARGET_H = 396
CORNER_R = 28.0

CHANNELS = [
    "banner_disc.png",
    "banner_mii.png",
    "banner_photo.png",
    "banner_library.png",
    "banner_wiimote.png",
    "banner_nand.png",
]


# ---------------------------------------------------------------------------
# SDF & Premultiplied Compositing Helpers
# ---------------------------------------------------------------------------

def make_grid(w, h):
    xs = np.arange(w, dtype=np.float32) + 0.5
    ys = np.arange(h, dtype=np.float32) + 0.5
    return np.meshgrid(xs, ys)


def sdf_circle(xx, yy, cx, cy, r):
    return np.hypot(xx - cx, yy - cy) - r


def sdf_rounded_box(xx, yy, cx, cy, hw, hh, r):
    qx = np.abs(xx - cx) - (hw - r)
    qy = np.abs(yy - cy) - (hh - r)
    return np.hypot(np.maximum(qx, 0.0), np.maximum(qy, 0.0)) + np.minimum(np.maximum(qx, qy), 0.0) - r


def sdf_segment(xx, yy, ax, ay, bx, by):
    vx, vy = bx - ax, by - ay
    wx, wy = xx - ax, yy - ay
    denom = vx * vx + vy * vy
    if denom < 1e-8:
        return np.hypot(wx, wy)
    t = np.clip((wx * vx + wy * vy) / denom, 0.0, 1.0)
    return np.hypot(wx - t * vx, wy - t * vy)


def rotate_coords(xx, yy, cx, cy, deg):
    rad = math.radians(deg)
    c, s = math.cos(rad), math.sin(rad)
    dx, dy = xx - cx, yy - cy
    return cx + c * dx + s * dy, cy - s * dx + c * dy


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def aa_fill(sdf, feather=1.0):
    return 1.0 - smoothstep(-0.5 * feather, 0.5 * feather, sdf)


def aa_stroke(sdf, half_w, feather=1.0):
    return 1.0 - smoothstep(half_w - 0.5 * feather, half_w + 0.5 * feather, np.abs(sdf))


def premul_layer(rgb, alpha):
    h, w = alpha.shape
    out = np.zeros((h, w, 4), dtype=np.float32)
    a = np.clip(alpha, 0.0, 1.0)
    if np.ndim(rgb) == 1:
        for c in range(3):
            out[..., c] = (rgb[c] / 255.0) * a
    else:
        out[..., :3] = (rgb / 255.0) * a[..., None]
    out[..., 3] = a
    return out


def over(dst, src):
    return src + dst * (1.0 - src[..., 3:4])


def gaussian_shadow_layer(alpha_mask, dx, dy, radius, color_rgb, opacity):
    h, w = alpha_mask.shape
    img = Image.fromarray(np.clip(alpha_mask * 255.0, 0, 255).astype(np.uint8), mode="L")
    if dx != 0 or dy != 0:
        sh = Image.new("L", (w, h), 0)
        sh.paste(img, (int(round(dx)), int(round(dy))))
        img = sh
    if radius > 0:
        img = img.filter(ImageFilter.GaussianBlur(radius=radius))
    blurred = (np.asarray(img, dtype=np.float32) / 255.0) * opacity
    return premul_layer(color_rgb, blurred)


def downsample_premul_rgb(premul, target_size):
    chans = []
    for c in range(4):
        im = Image.fromarray(np.clip(premul[..., c], 0.0, 1.0), mode="F")
        im = im.resize(target_size, Image.Resampling.LANCZOS)
        chans.append(np.asarray(im, dtype=np.float32))
    ds = np.stack(chans, axis=-1)
    a = np.maximum(ds[..., 3:4], 1e-5)
    rgb = np.clip(ds[..., :3] / a, 0.0, 1.0) * 255.0
    return rgb


# ---------------------------------------------------------------------------
# Post-Processing (Crop/Resize + SDF Rounded Mask + Dome + Readability Wash)
# ---------------------------------------------------------------------------

def center_crop_and_resize(img, tw=TARGET_W, th=TARGET_H):
    rgb = img.convert("RGB")
    sw, sh = rgb.size
    target_ratio = tw / float(th)
    src_ratio = sw / float(sh)
    if src_ratio > target_ratio:
        new_w = int(round(sh * target_ratio))
        left = (sw - new_w) // 2
        rgb = rgb.crop((left, 0, left + new_w, sh))
    elif src_ratio < target_ratio:
        new_h = int(round(sw / target_ratio))
        top = (sh - new_h) // 2
        rgb = rgb.crop((0, top, sw, top + new_h))
    if rgb.size != (tw, th):
        rgb = rgb.resize((tw, th), Image.Resampling.LANCZOS)
    return np.asarray(rgb, dtype=np.float32)


def finalize_banner(rgb_768):
    """Apply SDF r=28 rounded mask, top glass dome highlight, and right-side readability wash."""
    w, h = TARGET_W, TARGET_H
    ss = 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)

    # Upsample rgb cleanly to 2x for subpixel masking & smooth highlights
    base_img = Image.fromarray(np.clip(np.rint(rgb_768), 0, 255).astype(np.uint8), mode="RGB")
    rgb_hi = np.asarray(base_img.resize((W, H), Image.Resampling.LANCZOS), dtype=np.float32)

    nx = xx / float(W)
    ny = yy / float(H)

    # 1) Gentle light-translucent right-side readability wash (x=0.38..1.0)
    wash_x = smoothstep(0.34, 0.78, nx)
    wash_rgb = np.array([248.0, 251.0, 255.0], dtype=np.float32)
    wash_alpha = wash_x * 0.42
    rgb_hi = rgb_hi * (1.0 - wash_alpha[..., None]) + wash_rgb * wash_alpha[..., None]

    # 2) Subtle top Frutiger Aero glass dome highlight
    dome_cut = 1.0 - smoothstep(0.32 + 0.12 * np.sin(nx * math.pi), 0.44 + 0.12 * np.sin(nx * math.pi), ny)
    dome_strength = dome_cut * (0.24 * (1.0 - ny / 0.55).clip(0.0, 1.0))
    rgb_hi = rgb_hi * (1.0 - dome_strength[..., None]) + 255.0 * dome_strength[..., None]

    # 3) Smooth SDF rounded-rectangle alpha mask (r=28 at 768x396)
    d = sdf_rounded_box(xx, yy, W * 0.5, H * 0.5, W * 0.5 - 0.5, H * 0.5 - 0.5, CORNER_R * ss)
    alpha = aa_fill(d, feather=1.0)

    # Subtle glossy inner rim highlight
    rim = aa_stroke(d + 1.4 * ss, 0.9 * ss, feather=1.0) * 0.25
    rgb_hi = np.clip(rgb_hi + rim[..., None] * 255.0, 0.0, 255.0)

    canvas = premul_layer(rgb_hi, alpha)

    # Downsample premultiplied back to 768x396
    chans = []
    for c in range(4):
        im = Image.fromarray(np.clip(canvas[..., c], 0.0, 1.0), mode="F")
        im = im.resize((w, h), Image.Resampling.LANCZOS)
        chans.append(np.asarray(im, dtype=np.float32))
    out_pre = np.stack(chans, axis=-1)
    a = np.clip(out_pre[..., 3], 0.0, 1.0)
    out_rgb = np.zeros((h, w, 3), dtype=np.float32)
    nz = a > 1e-5
    out_rgb[nz] = np.clip(out_pre[nz, :3] / a[nz, None], 0.0, 1.0)
    rgba = np.empty((h, w, 4), dtype=np.uint8)
    rgba[..., :3] = np.rint(out_rgb * 255.0).astype(np.uint8)
    rgba[..., 3] = np.rint(a * 255.0).astype(np.uint8)
    return Image.fromarray(rgba, mode="RGBA")


# ---------------------------------------------------------------------------
# 4x-Supersampled Frutiger Aero Banner Synthesizers (for missing raw banners)
# ---------------------------------------------------------------------------

def render_aero_backdrop(W, H, ss, c_tl, c_tr, c_bl, c_br, ribbon_rgb1, ribbon_rgb2, floor_y=0.76):
    """Shared 2006 Wii Frutiger Aero glowing backdrop + reflective floor + translucent ribbons."""
    xx, yy = make_grid(W, H)
    nx = xx / float(W)
    ny = yy / float(H)

    # Bilinear soft sky backdrop
    top = c_tl * (1.0 - nx[..., None]) + c_tr * nx[..., None]
    bot = c_bl * (1.0 - nx[..., None]) + c_br * nx[..., None]
    bg = top * (1.0 - ny[..., None]) + bot * ny[..., None]

    # Radial center-left luminous bloom
    bloom = np.exp(-((nx - 0.30) ** 2 / 0.14 + (ny - 0.36) ** 2 / 0.16)) * 34.0
    bg = np.clip(bg + bloom[..., None], 0.0, 255.0)
    canvas = premul_layer(bg, np.ones((H, W), dtype=np.float32))

    # Sweeping translucent glass ribbons across the frame
    wave1_y = (0.58 + 0.16 * np.sin(nx * 4.2 + 0.4) - 0.12 * nx) * H
    d_w1 = np.abs(yy - wave1_y) - 24.0 * ss * (0.65 + 0.5 * np.sin(nx * 3.1))
    w1_mask = aa_fill(d_w1, feather=2.0 * ss) * 0.24
    canvas = over(canvas, premul_layer(ribbon_rgb1, w1_mask))
    # Bright specular edge on ribbon 1
    w1_edge = aa_stroke(yy - (wave1_y - 22.0 * ss * (0.65 + 0.5 * np.sin(nx * 3.1))), 1.4 * ss, feather=1.5 * ss) * 0.45
    canvas = over(canvas, premul_layer((255, 255, 255), w1_edge))

    wave2_y = (0.72 - 0.18 * np.sin(nx * 3.6 - 0.6) - 0.16 * nx) * H
    d_w2 = np.abs(yy - wave2_y) - 18.0 * ss * (0.8 + 0.4 * np.cos(nx * 2.7))
    w2_mask = aa_fill(d_w2, feather=2.0 * ss) * 0.20
    canvas = over(canvas, premul_layer(ribbon_rgb2, w2_mask))
    w2_edge = aa_stroke(yy - (wave2_y - 16.0 * ss), 1.2 * ss, feather=1.4 * ss) * 0.38
    canvas = over(canvas, premul_layer((255, 255, 255), w2_edge))

    # Subtle glossy reflective floor plane
    fy = floor_y * H
    floor_mask = smoothstep(fy - 1.5 * ss, fy + 1.5 * ss, yy)
    f_t = np.clip((yy - fy) / (H - fy), 0.0, 1.0)
    floor_col = np.array([250.0, 253.0, 255.0], dtype=np.float32) * (1.0 - 0.35 * f_t[..., None]) + c_br * (0.35 * f_t[..., None])
    canvas = over(canvas, premul_layer(floor_col, floor_mask * 0.78))
    horizon = aa_stroke(yy - fy, 0.8 * ss, feather=1.0 * ss) * 0.45
    canvas = over(canvas, premul_layer((255, 255, 255), horizon))

    return canvas, xx, yy


def synth_banner_photo():
    """Synthesize 4x-supersampled Frutiger Aero Photo Channel banner (camera + polaroids)."""
    ss = 4
    W, H = TARGET_W * ss, TARGET_H * ss
    canvas, xx, yy = render_aero_backdrop(
        W, H, ss,
        np.array([202, 236, 255], dtype=np.float32),
        np.array([238, 249, 255], dtype=np.float32),
        np.array([224, 243, 255], dtype=np.float32),
        np.array([244, 250, 255], dtype=np.float32),
        (82, 198, 252), (120, 224, 248),
        floor_y=0.77,
    )

    # Subtle floating bokeh glass bubbles
    for bx, by, br, op in [(0.09, 0.22, 22, 0.25), (0.38, 0.18, 15, 0.22), (0.86, 0.24, 26, 0.16), (0.72, 0.70, 14, 0.18)]:
        db = sdf_circle(xx, yy, bx * W, by * H, br * ss)
        canvas = over(canvas, premul_layer((255, 255, 255), aa_fill(db, feather=1.5) * op))
        canvas = over(canvas, premul_layer((140, 225, 255), aa_stroke(db, 1.0 * ss, feather=1.2) * (op * 1.4)))

    # 2 tilted glossy Polaroid photos tucked behind right of camera
    for angle, px, py, tint in [(-14.0, 268 * ss, 204 * ss, (130, 212, 252)), (11.0, 296 * ss, 214 * ss, (112, 224, 196))]:
        rx, ry = rotate_coords(xx, yy, px, py, angle)
        d_card = sdf_rounded_box(rx, ry, px, py, 54 * ss, 62 * ss, 6 * ss)
        c_mask = aa_fill(d_card, feather=1.0)
        canvas = over(canvas, gaussian_shadow_layer(c_mask, 2 * ss, 5 * ss, 4 * ss, (60, 95, 130), 0.22))
        canvas = over(canvas, premul_layer((248, 251, 255), c_mask))
        canvas = over(canvas, premul_layer((198, 214, 230), aa_stroke(d_card + 0.8 * ss, 0.8 * ss, feather=1.0)))
        # Inner photo frame (sky gradient)
        d_pic = sdf_rounded_box(rx, ry, px, py - 8 * ss, 44 * ss, 40 * ss, 3 * ss)
        pic_mask = aa_fill(d_pic, feather=1.0)
        ny_p = np.clip((ry - (py - 48 * ss)) / (80 * ss), 0.0, 1.0)
        pic_col = np.array(tint, dtype=np.float32) * (1 - 0.55 * ny_p[..., None]) + np.array([235, 248, 255], dtype=np.float32) * (0.55 * ny_p[..., None])
        canvas = over(canvas, premul_layer(pic_col, pic_mask))

    # Glossy silver-white 3D Frutiger Aero Camera on left-center
    cx, cy = 178 * ss, 222 * ss
    # Camera shutter button & top bump
    d_shut = sdf_rounded_box(xx, yy, cx - 52 * ss, cy - 58 * ss, 16 * ss, 8 * ss, 4 * ss)
    d_vf = sdf_rounded_box(xx, yy, cx, cy - 58 * ss, 30 * ss, 12 * ss, 6 * ss)
    d_body = sdf_rounded_box(xx, yy, cx, cy, 88 * ss, 54 * ss, 18 * ss)
    d_cam = np.minimum(np.minimum(d_body, d_vf), d_shut)
    cam_mask = aa_fill(d_cam, feather=1.0)

    canvas = over(canvas, gaussian_shadow_layer(cam_mask, 2 * ss, 8 * ss, 5.5 * ss, (50, 86, 128), 0.28))

    ny_c = np.clip((yy - (cy - 54 * ss)) / (108 * ss), 0.0, 1.0)
    cam_col = np.array([250, 252, 255], dtype=np.float32) * (1 - ny_c[..., None]) + np.array([204, 215, 228], dtype=np.float32) * ny_c[..., None]
    canvas = over(canvas, premul_layer(cam_col, cam_mask))
    # Top glass highlight on camera body
    hi_cam = (1.0 - smoothstep(cy - 6 * ss, cy - 2 * ss, yy)) * (1 - ny_c) * 0.55
    canvas = over(canvas, premul_layer((255, 255, 255), aa_fill(d_cam + 2.5 * ss, feather=1.0) * hi_cam))
    canvas = over(canvas, premul_layer((168, 186, 208), aa_stroke(d_cam + 0.9 * ss, 0.9 * ss, feather=1.0)))

    # Flash window (top right of camera body)
    d_flash = sdf_rounded_box(xx, yy, cx + 56 * ss, cy - 28 * ss, 16 * ss, 10 * ss, 4 * ss)
    canvas = over(canvas, premul_layer((156, 224, 255), aa_fill(d_flash, feather=1.0)))
    canvas = over(canvas, premul_layer((92, 165, 215), aa_stroke(d_flash, 0.9 * ss, feather=0.9)))

    # Multi-ring glossy cyan-blue camera lens
    lx, ly = cx - 6 * ss, cy + 4 * ss
    d_l_outer = sdf_circle(xx, yy, lx, ly, 40 * ss)
    canvas = over(canvas, gaussian_shadow_layer(aa_fill(d_l_outer, feather=1.0), 1 * ss, 3 * ss, 2.5 * ss, (40, 75, 115), 0.26))
    canvas = over(canvas, premul_layer((215, 226, 238), aa_fill(d_l_outer, feather=1.0)))
    canvas = over(canvas, premul_layer((120, 185, 232), aa_stroke(d_l_outer + 1.2 * ss, 1.2 * ss, feather=1.0)))

    d_l_ring = sdf_circle(xx, yy, lx, ly, 31 * ss)
    canvas = over(canvas, premul_layer((42, 62, 88), aa_fill(d_l_ring, feather=1.0)))

    d_glass = sdf_circle(xx, yy, lx, ly, 24 * ss)
    gx_n = (xx - lx) / (24 * ss)
    gy_n = (yy - ly) / (24 * ss)
    glass_col = np.array([24, 152, 236], dtype=np.float32) * (1 - 0.5 * gy_n[..., None]) + np.array([12, 64, 130], dtype=np.float32) * (0.5 * (gy_n[..., None] + 1.0) * 0.5)
    canvas = over(canvas, premul_layer(np.clip(glass_col, 0, 255), aa_fill(d_glass, feather=1.0)))
    # Glossy crescent reflection & specular orb inside lens
    d_spec = sdf_circle(xx, yy, lx - 8 * ss, ly - 8 * ss, 7.5 * ss)
    canvas = over(canvas, premul_layer((230, 248, 255), aa_fill(d_spec, feather=1.5) * 0.78))
    d_spec2 = sdf_circle(xx, yy, lx + 9 * ss, ly + 9 * ss, 4.0 * ss)
    canvas = over(canvas, premul_layer((140, 228, 255), aa_fill(d_spec2, feather=1.2) * 0.65))

    return downsample_premul_rgb(canvas, (TARGET_W, TARGET_H))


def synth_banner_library():
    """Synthesize 4x-supersampled Frutiger Aero Game Library banner (aqua-emerald game cases + arcs)."""
    ss = 4
    W, H = TARGET_W * ss, TARGET_H * ss
    canvas, xx, yy = render_aero_backdrop(
        W, H, ss,
        np.array([196, 246, 238], dtype=np.float32),
        np.array([236, 253, 250], dtype=np.float32),
        np.array([218, 248, 244], dtype=np.float32),
        np.array([244, 253, 252], dtype=np.float32),
        (36, 212, 184), (72, 206, 242),
        floor_y=0.77,
    )

    # Sweeping aqua-emerald orbital arcs
    for r_arc, acx, acy, col in [(175 * ss, 205 * ss, 235 * ss, (40, 218, 190)), (225 * ss, 235 * ss, 255 * ss, (78, 210, 248))]:
        da = sdf_circle(xx, yy, acx, acy, r_arc)
        arc_cov = aa_stroke(da, 2.8 * ss, feather=1.6 * ss) * 0.55
        canvas = over(canvas, premul_layer(col, arc_cov))

    # 3 fanned glossy aqua-emerald Wii game cases on left third
    cases = [
        (-13.0, 146 * ss, 212 * ss, (28, 186, 168), (112, 238, 216)),
        (-3.0,  204 * ss, 204 * ss, (22, 198, 188), (126, 244, 228)),
        (8.0,   262 * ss, 212 * ss, (36, 174, 232), (132, 228, 255)),
    ]
    for angle, kx, ky, c_bot, c_top in cases:
        rx, ry = rotate_coords(xx, yy, kx, ky, angle)
        d_case = sdf_rounded_box(rx, ry, kx, ky, 46 * ss, 66 * ss, 8 * ss)
        c_mask = aa_fill(d_case, feather=1.0)
        canvas = over(canvas, gaussian_shadow_layer(c_mask, 2 * ss, 6 * ss, 4.5 * ss, (26, 88, 92), 0.25))

        ny_k = np.clip((ry - (ky - 66 * ss)) / (132 * ss), 0.0, 1.0)
        case_col = np.array(c_top, dtype=np.float32) * (1 - ny_k[..., None]) + np.array(c_bot, dtype=np.float32) * ny_k[..., None]
        canvas = over(canvas, premul_layer(case_col, c_mask))

        # White glossy Wii case header bar at top
        d_hdr = np.maximum(d_case, ry - (ky - 42 * ss))
        canvas = over(canvas, premul_layer((246, 252, 253), aa_fill(d_hdr, feather=1.0) * 0.94))

        # Left spine highlight
        d_spine = np.maximum(d_case, rx - (kx - 36 * ss))
        canvas = over(canvas, premul_layer((255, 255, 255), aa_fill(d_spine, feather=1.0) * 0.35))

        # Mini translucent disc emblem in center of case cover
        d_ring = sdf_circle(rx, ry, kx + 4 * ss, ky + 10 * ss, 20 * ss)
        d_hole = sdf_circle(rx, ry, kx + 4 * ss, ky + 10 * ss, 6 * ss)
        emblem = aa_fill(np.maximum(d_ring, -d_hole), feather=1.0) * 0.42
        canvas = over(canvas, premul_layer((255, 255, 255), emblem))

        # Diagonal glossy glass reflection across case
        diag = ((rx - kx) / (46 * ss)) * 0.6 + ((ry - ky) / (66 * ss))
        hi = aa_fill(d_case + 1.5 * ss, feather=1.0) * (1.0 - smoothstep(-0.15, 0.05, diag)) * 0.32
        canvas = over(canvas, premul_layer((255, 255, 255), hi))

        canvas = over(canvas, premul_layer((210, 248, 244), aa_stroke(d_case + 0.9 * ss, 0.9 * ss, feather=1.0) * 0.85))

    return downsample_premul_rgb(canvas, (TARGET_W, TARGET_H))


def synth_banner_wiimote():
    """Synthesize 4x-supersampled Frutiger Aero Wiimote & Sync banner (Wiimote + 4 LEDs + waves)."""
    ss = 4
    W, H = TARGET_W * ss, TARGET_H * ss
    canvas, xx, yy = render_aero_backdrop(
        W, H, ss,
        np.array([204, 232, 255], dtype=np.float32),
        np.array([238, 248, 255], dtype=np.float32),
        np.array([224, 240, 255], dtype=np.float32),
        np.array([245, 251, 255], dtype=np.float32),
        (50, 189, 247), (105, 214, 255),
        floor_y=0.79,
    )

    # Radiating cyan wireless signal waves from top of Wiimote
    wx, wy = 196 * ss, 210 * ss
    rx, ry = rotate_coords(xx, yy, wx, wy, -14.0)
    emit_x, emit_y = wx, wy - 108 * ss
    for r_w, op in [(38 * ss, 0.55), (62 * ss, 0.42), (86 * ss, 0.28)]:
        dw = sdf_circle(rx, ry, emit_x, emit_y, r_w)
        # Only top arc (ry < emit_y - 6*ss)
        ang_mask = smoothstep(emit_y - 2 * ss, emit_y - 16 * ss, ry) * (1.0 - smoothstep(42 * ss, 72 * ss, np.abs(rx - emit_x)))
        wave_cov = aa_stroke(dw, 2.6 * ss, feather=1.4 * ss) * ang_mask * op
        canvas = over(canvas, premul_layer((41, 191, 255), wave_cov))

    # Sleek glossy white Wii Remote rotated slightly (-14 deg) on left third
    d_mote = sdf_rounded_box(rx, ry, wx, wy, 36 * ss, 114 * ss, 16 * ss)
    mote_mask = aa_fill(d_mote, feather=1.0)
    canvas = over(canvas, gaussian_shadow_layer(mote_mask, 3 * ss, 8 * ss, 5.5 * ss, (52, 88, 128), 0.28))

    nx_m = (rx - (wx - 36 * ss)) / (72 * ss)
    ny_m = (ry - (wy - 114 * ss)) / (228 * ss)
    mote_col = np.array([252, 253, 255], dtype=np.float32) * (1 - 0.14 * nx_m[..., None]) + np.array([214, 224, 236], dtype=np.float32) * (0.14 * nx_m[..., None])
    mote_col = mote_col * (1 - 0.08 * ny_m[..., None]) + np.array([200, 212, 226], dtype=np.float32) * (0.08 * ny_m[..., None])
    canvas = over(canvas, premul_layer(mote_col, mote_mask))
    canvas = over(canvas, premul_layer((172, 188, 208), aa_stroke(d_mote + 0.9 * ss, 0.9 * ss, feather=1.0)))

    # Glossy dark IR sensor window at top edge
    d_ir = sdf_rounded_box(rx, ry, wx, wy - 104 * ss, 20 * ss, 6 * ss, 3 * ss)
    canvas = over(canvas, premul_layer((34, 42, 56), aa_fill(d_ir, feather=1.0)))

    # Power button (top left)
    d_pwr = sdf_circle(rx, ry, wx - 19 * ss, wy - 86 * ss, 4.5 * ss)
    canvas = over(canvas, premul_layer((210, 220, 232), aa_fill(d_pwr, feather=1.0)))
    canvas = over(canvas, premul_layer((145, 160, 178), aa_stroke(d_pwr, 0.7 * ss, feather=0.9)))

    # Crisp `+` D-pad
    d_h = sdf_rounded_box(rx, ry, wx, wy - 56 * ss, 13 * ss, 4.5 * ss, 1.5 * ss)
    d_v = sdf_rounded_box(rx, ry, wx, wy - 56 * ss, 4.5 * ss, 13 * ss, 1.5 * ss)
    d_pad = np.minimum(d_h, d_v)
    canvas = over(canvas, premul_layer((232, 238, 246), aa_fill(d_pad, feather=1.0)))
    canvas = over(canvas, premul_layer((162, 176, 194), aa_stroke(d_pad, 0.8 * ss, feather=0.9)))

    # Translucent glossy `A` button with cyan rim
    d_a = sdf_circle(rx, ry, wx, wy - 18 * ss, 11.5 * ss)
    canvas = over(canvas, premul_layer((242, 250, 255), aa_fill(d_a, feather=1.0)))
    canvas = over(canvas, premul_layer((50, 189, 247), aa_stroke(d_a + 0.8 * ss, 0.9 * ss, feather=0.9)))

    # `-`, `HOME`, `+` trio
    for dx_b, col_b in [(-16 * ss, (218, 226, 236)), (0, (92, 196, 248)), (16 * ss, (218, 226, 236))]:
        db = sdf_circle(rx, ry, wx + dx_b, wy + 12 * ss, 4.2 * ss)
        canvas = over(canvas, premul_layer(col_b, aa_fill(db, feather=1.0)))
        canvas = over(canvas, premul_layer((150, 165, 184), aa_stroke(db, 0.6 * ss, feather=0.9)))

    # Speaker grille dots
    for row in range(3):
        for col in range(3):
            ds = sdf_circle(rx, ry, wx + (col - 1) * 6 * ss, wy + 30 * ss + row * 5.5 * ss, 1.3 * ss)
            canvas = over(canvas, premul_layer((150, 162, 178), aa_fill(ds, feather=0.9)))

    # `1` and `2` buttons
    for dy_n in [56 * ss, 76 * ss]:
        dn = sdf_circle(rx, ry, wx, wy + dy_n, 6.2 * ss)
        canvas = over(canvas, premul_layer((236, 242, 248), aa_fill(dn, feather=1.0)))
        canvas = over(canvas, premul_layer((160, 174, 192), aa_stroke(dn, 0.7 * ss, feather=0.9)))

    # 4 glowing #29BFFF cyan Player LEDs at bottom of Wiimote
    for k in range(4):
        lx = wx - 16.5 * ss + k * 11 * ss
        ly = wy + 98 * ss
        d_led = sdf_rounded_box(rx, ry, lx, ly, 2.8 * ss, 3.8 * ss, 1.0 * ss)
        led_m = aa_fill(d_led, feather=1.0)
        canvas = over(canvas, gaussian_shadow_layer(led_m, 0, 0, 2.6 * ss, (41, 191, 255), 0.85))
        canvas = over(canvas, premul_layer((130, 234, 255), led_m))

    # Glossy glass sheen along left edge of Wiimote
    sheen_m = aa_fill(d_mote + 2 * ss, feather=1.0) * (1.0 - smoothstep(0.32, 0.48, nx_m)) * 0.40
    canvas = over(canvas, premul_layer((255, 255, 255), sheen_m))

    return downsample_premul_rgb(canvas, (TARGET_W, TARGET_H))


SYNTH_MAP = {
    "banner_photo.png": synth_banner_photo,
    "banner_library.png": synth_banner_library,
    "banner_wiimote.png": synth_banner_wiimote,
}


def fallback_aero_banner(name):
    """Generic clean Frutiger Aero fallback if an unknown raw banner is missing."""
    ss = 2
    W, H = TARGET_W * ss, TARGET_H * ss
    canvas, _, _ = render_aero_backdrop(
        W, H, ss,
        np.array([205, 236, 255], dtype=np.float32),
        np.array([240, 250, 255], dtype=np.float32),
        np.array([222, 242, 255], dtype=np.float32),
        np.array([245, 251, 255], dtype=np.float32),
        (50, 189, 247), (120, 224, 255),
    )
    return downsample_premul_rgb(canvas, (TARGET_W, TARGET_H))


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    t0 = time.time()

    # Collect target list: standard 6 channels + any extra raw banner_*.png present
    targets = list(CHANNELS)
    if os.path.isdir(RAW_DIR):
        for fname in sorted(os.listdir(RAW_DIR)):
            if fname.startswith("banner_") and fname.endswith(".png") and fname not in targets:
                targets.append(fname)

    results = []
    for fname in targets:
        raw_path = os.path.join(RAW_DIR, fname)
        out_path = os.path.join(OUT_DIR, fname)
        if os.path.isfile(raw_path):
            with Image.open(raw_path) as im:
                rgb = center_crop_and_resize(im)
            source = "raw"
        elif fname in SYNTH_MAP:
            rgb = SYNTH_MAP[fname]()
            source = "synth-4x"
        else:
            rgb = fallback_aero_banner(fname)
            source = "fallback"

        final_img = finalize_banner(rgb)
        final_img.save(out_path, format="PNG", optimize=True)
        sz = os.path.getsize(out_path)
        results.append((fname, source, final_img.size, sz))

    elapsed = time.time() - t0
    print(f"Processed {len(results)} Wii banners in {elapsed:.2f}s:")
    for fname, source, size, sz in results:
        print(f"  {fname:22s} [{source:8s}] {size[0]}x{size[1]}  {sz/1024.0:7.1f} KB")


if __name__ == "__main__":
    main()
