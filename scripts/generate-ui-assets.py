#!/usr/bin/env python3
"""
Wii Chrome Asset Studio — Generate 2006 Nintendo Wii Frutiger Aero UI Kit.

Produces ultra-clean, anti-aliased PNG assets in /Volumes/MUFO2/CafeOS/shell/assets/ui/
using 4x supersampling (2x for full-width 1280px canvases), exact Signed Distance Fields,
Gaussian drop shadows / cyan halos, and premultiplied RGBA compositing.

Does NOT overwrite the 8 existing uploaded PNGs:
  btn_wii.png, btn_mail.png, btn_wii_menu.png, btn_start.png,
  arrow_left.png, arrow_right.png, cursor_p1_shadow.png, cursor_p1_hd.png
"""

import math
import os
import time
import numpy as np
from PIL import Image, ImageFilter

OUT_DIR = "/Volumes/MUFO2/CafeOS/shell/assets/ui"

PROTECTED_FILES = {
    "btn_wii.png",
    "btn_mail.png",
    "btn_wii_menu.png",
    "btn_start.png",
    "arrow_left.png",
    "arrow_right.png",
    "cursor_p1_shadow.png",
    "cursor_p1_hd.png",
}

# Brand palette sampled to match existing Wii assets
CYAN_RIM = (50, 189, 247)       # #32BDF7
CYAN_GLOW = (41, 191, 255)      # #29BFFF
BLUE_PILL = (34, 174, 250)      # #22AEFA
BG_BASE = (235, 236, 239)       # #EBECEF
BG_STRIPE = (224, 227, 234)     # #E0E3EA


# ---------------------------------------------------------------------------
# Premultiplied RGBA & SDF Math Helpers
# ---------------------------------------------------------------------------

def make_grid(w, h):
    """Return float32 pixel-center coordinate grids (xx, yy)."""
    xs = np.arange(w, dtype=np.float32) + 0.5
    ys = np.arange(h, dtype=np.float32) + 0.5
    return np.meshgrid(xs, ys)


def sdf_circle(xx, yy, cx, cy, r):
    return np.hypot(xx - cx, yy - cy) - r


def sdf_rounded_box(xx, yy, cx, cy, hw, hh, r):
    qx = np.abs(xx - cx) - (hw - r)
    qy = np.abs(yy - cy) - (hh - r)
    out = np.hypot(np.maximum(qx, 0.0), np.maximum(qy, 0.0))
    inside = np.minimum(np.maximum(qx, qy), 0.0)
    return out + inside - r


def sdf_segment(xx, yy, ax, ay, bx, by):
    vx = bx - ax
    vy = by - ay
    wx = xx - ax
    wy = yy - ay
    denom = vx * vx + vy * vy
    if denom < 1e-8:
        return np.hypot(wx, wy)
    t = np.clip((wx * vx + wy * vy) / denom, 0.0, 1.0)
    return np.hypot(wx - t * vx, wy - t * vy)


def sdf_triangle(xx, yy, p0, p1, p2):
    """Exact SDF of triangle (p0, p1, p2) in 2D (Inigo Quilez)."""
    e0x, e0y = p1[0] - p0[0], p1[1] - p0[1]
    e1x, e1y = p2[0] - p1[0], p2[1] - p1[1]
    e2x, e2y = p0[0] - p2[0], p0[1] - p2[1]

    v0x, v0y = xx - p0[0], yy - p0[1]
    v1x, v1y = xx - p1[0], yy - p1[1]
    v2x, v2y = xx - p2[0], yy - p2[1]

    pq0_t = np.clip((v0x * e0x + v0y * e0y) / (e0x * e0x + e0y * e0y), 0.0, 1.0)
    pq1_t = np.clip((v1x * e1x + v1y * e1y) / (e1x * e1x + e1y * e1y), 0.0, 1.0)
    pq2_t = np.clip((v2x * e2x + v2y * e2y) / (e2x * e2x + e2y * e2y), 0.0, 1.0)

    pq0x, pq0y = v0x - e0x * pq0_t, v0y - e0y * pq0_t
    pq1x, pq1y = v1x - e1x * pq1_t, v1y - e1y * pq1_t
    pq2x, pq2y = v2x - e2x * pq2_t, v2y - e2y * pq2_t

    s = np.sign(e0x * e2y - e0y * e2x)

    d0_0 = pq0x * pq0x + pq0y * pq0y
    d0_1 = s * (v0x * e0y - v0y * e0x)
    d1_0 = pq1x * pq1x + pq1y * pq1y
    d1_1 = s * (v1x * e1y - v1y * e1x)
    d2_0 = pq2x * pq2x + pq2y * pq2y
    d2_1 = s * (v2x * e2y - v2y * e2x)

    min_d2 = np.minimum(np.minimum(d0_0, d1_0), d2_0)
    min_s = np.minimum(np.minimum(d0_1, d1_1), d2_1)
    return -np.sqrt(min_d2) * np.sign(min_s)


def sdf_polygon(xx, yy, pts):
    """Exact SDF of a closed polygon given list of (x, y) vertices."""
    n = len(pts)
    d = np.full_like(xx, 1e12)
    s = np.ones_like(xx)
    j = n - 1
    for i in range(n):
        ix, iy = pts[i]
        jx, jy = pts[j]
        ex, ey = jx - ix, jy - iy
        wx, wy = xx - ix, yy - iy
        denom = ex * ex + ey * ey
        t = np.clip((wx * ex + wy * ey) / max(denom, 1e-8), 0.0, 1.0)
        bx, by = wx - ex * t, wy - ey * t
        d = np.minimum(d, bx * bx + by * by)

        c0 = yy >= iy
        c1 = yy < jy
        c2 = ex * wy > ey * wx
        cond = (c0 & c1 & c2) | ((~c0) & (~c1) & (~c2))
        s = np.where(cond, -s, s)
        j = i
    return s * np.sqrt(d)


def smoothstep(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def aa_fill(sdf, feather=1.0):
    """Coverage [0..1] where sdf <= 0."""
    return 1.0 - smoothstep(-0.5 * feather, 0.5 * feather, sdf)


def aa_stroke(sdf, half_width, feather=1.0):
    """Coverage [0..1] for a stroke centered on sdf == 0."""
    return 1.0 - smoothstep(half_width - 0.5 * feather, half_width + 0.5 * feather, np.abs(sdf))


def premul_layer(rgb, alpha):
    """Create (H, W, 4) premultiplied float32 layer from rgb (3,) or (H, W, 3) in 0..255."""
    h, w = alpha.shape
    out = np.zeros((h, w, 4), dtype=np.float32)
    a = np.clip(alpha, 0.0, 1.0)
    if np.ndim(rgb) == 1:
        out[..., 0] = (rgb[0] / 255.0) * a
        out[..., 1] = (rgb[1] / 255.0) * a
        out[..., 2] = (rgb[2] / 255.0) * a
    else:
        out[..., :3] = (rgb / 255.0) * a[..., None]
    out[..., 3] = a
    return out


def over(dst, src):
    """Porter-Duff 'src over dst' in premultiplied float32 RGBA."""
    inv_a = 1.0 - src[..., 3:4]
    return src + dst * inv_a


def gaussian_shadow_layer(alpha_mask, dx, dy, radius, color_rgb, opacity):
    """Create premultiplied shadow/glow layer shifted by (dx, dy) and blurred by radius."""
    h, w = alpha_mask.shape
    a_u8 = np.clip(alpha_mask * 255.0, 0, 255).astype(np.uint8)
    img = Image.fromarray(a_u8, mode="L")
    if dx != 0 or dy != 0:
        shifted = Image.new("L", (w, h), 0)
        shifted.paste(img, (int(round(dx)), int(round(dy))))
        img = shifted
    if radius > 0:
        img = img.filter(ImageFilter.GaussianBlur(radius=radius))
    blurred = (np.asarray(img, dtype=np.float32) / 255.0) * opacity
    return premul_layer(color_rgb, blurred)


def to_image(premul, target_size=None, mode="RGBA"):
    """Un-premultiply float32 RGBA and downsample cleanly to target_size."""
    h, w, _ = premul.shape
    if target_size is not None and (w, h) != target_size:
        # Downsample premultiplied channels directly via PIL for zero dark halos
        # Split into 4 float/8bit images or resize via float32 numpy + PIL 'F'
        chans = []
        for c in range(4):
            ch_img = Image.fromarray(np.clip(premul[..., c], 0.0, 1.0), mode="F")
            ch_img = ch_img.resize(target_size, Image.Resampling.LANCZOS)
            chans.append(np.asarray(ch_img, dtype=np.float32))
        premul = np.stack(chans, axis=-1)

    a = np.clip(premul[..., 3], 0.0, 1.0)
    rgb = np.zeros((premul.shape[0], premul.shape[1], 3), dtype=np.float32)
    nz = a > 1e-5
    rgb[nz] = np.clip(premul[nz, :3] / a[nz, None], 0.0, 1.0)
    rgba_u8 = np.empty((premul.shape[0], premul.shape[1], 4), dtype=np.uint8)
    rgba_u8[..., :3] = np.rint(rgb * 255.0).astype(np.uint8)
    rgba_u8[..., 3] = np.rint(a * 255.0).astype(np.uint8)
    img = Image.fromarray(rgba_u8, mode="RGBA")
    if mode == "RGB":
        return img.convert("RGB")
    return img


def save_asset(name, img):
    assert name not in PROTECTED_FILES, f"Refusing to overwrite protected asset: {name}"
    path = os.path.join(OUT_DIR, name)
    img.save(path, format="PNG", optimize=True)
    return os.path.getsize(path)


# ---------------------------------------------------------------------------
# Reusable Frutiger Aero UI Component Builders
# ---------------------------------------------------------------------------

def render_pill(w, h, ss=4, style="white"):
    """
    Render silky Wii glass pill at (w, h) using ss-x supersampling.
    style: 'white' | 'blue' | 'hover' | 'tooltip' | 'home' | 'home_hover'
    """
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)

    if style == "tooltip":
        pad_x, pad_y = 6 * ss, 6 * ss
        stroke_w = 1.8 * ss
        shadow_dy, shadow_r, shadow_op = 2.5 * ss, 3.0 * ss, 0.24
    elif style in ("home", "home_hover"):
        pad_x, pad_y = 6 * ss, 6 * ss
        stroke_w = 2.4 * ss
        shadow_dy, shadow_r, shadow_op = 2.0 * ss, 2.5 * ss, 0.22
    else:
        pad_x, pad_y = 10 * ss, 10 * ss
        stroke_w = 3.2 * ss
        shadow_dy, shadow_r, shadow_op = 3.5 * ss, 4.5 * ss, 0.26

    hw = (W - 2 * pad_x) * 0.5
    hh = (H - 2 * pad_y) * 0.5
    r = hh  # true stadium/pill
    cx, cy = W * 0.5, H * 0.5

    d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
    body_mask = aa_fill(d, feather=1.0)
    canvas = np.zeros((H, W, 4), dtype=np.float32)

    # Outer aura / drop shadow
    if style in ("hover", "home_hover"):
        glow_op = 0.62 if style == "hover" else 0.55
        glow_r = 5.5 * ss if style == "hover" else 3.8 * ss
        canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 0, glow_r, CYAN_GLOW, glow_op))
        canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, shadow_dy * 0.7, shadow_r, (120, 145, 175), 0.18))
    else:
        # Subtle cyan outer halo like btn_wii_menu.png + soft drop shadow
        canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, shadow_dy, shadow_r, (130, 145, 165), shadow_op))
        if style in ("white", "home"):
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 0, 2.4 * ss, CYAN_RIM, 0.30))
        elif style == "blue":
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 0, 3.0 * ss, (18, 140, 235), 0.32))

    # Interior gradient (normalized local coordinates inside pill)
    ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
    nx = (xx - cx) / max(hw, 1.0)

    if style == "blue":
        # Rich glossy sky-blue gradient
        top = np.array([105, 212, 255], dtype=np.float32)
        mid = np.array([34, 174, 250], dtype=np.float32)
        bot = np.array([16, 134, 224], dtype=np.float32)
        t1 = np.clip(ny / 0.55, 0.0, 1.0)[..., None]
        t2 = np.clip((ny - 0.55) / 0.45, 0.0, 1.0)[..., None]
        col = np.where(ny[..., None] < 0.55, top * (1 - t1) + mid * t1, mid * (1 - t2) + bot * t2)
        # Subtle inner edge darkening
        edge_d = np.clip(-d / (10.0 * ss), 0.0, 1.0)
        col = col * (0.86 + 0.14 * edge_d[..., None])
    else:
        # Silky white-to-cool-silver inset matching btn_wii_menu.png
        top = np.array([253, 254, 255], dtype=np.float32)
        bot = np.array([218, 224, 233], dtype=np.float32)
        if style in ("hover", "home_hover"):
            top = np.array([255, 255, 255], dtype=np.float32)
            bot = np.array([224, 240, 252], dtype=np.float32)
        t = (ny ** 1.35)[..., None]
        col = top * (1.0 - t) + bot * t
        # Soft inner rim ambient occlusion near sides & bottom (like btn_wii_menu.png)
        edge_d = np.clip(-d / (13.0 * ss), 0.0, 1.0)
        rim_shade = 0.90 + 0.10 * edge_d
        col = col * rim_shade[..., None]

    canvas = over(canvas, premul_layer(col, body_mask))

    # Frutiger Aero top curved glass dome highlight (matching btn_wii_menu.png capsule reflection)
    inset_d = d + 3.0 * ss
    inset_mask = aa_fill(inset_d, feather=1.0)
    # Soft curved highlight dipping gently in center and curving up cleanly at rounded ends
    dome_y_limit = cy - 0.04 * hh - 0.24 * hh * (nx * nx) - 0.06 * hh * nx
    dome_cut = 1.0 - smoothstep(dome_y_limit - 2.0 * ss, dome_y_limit + 2.0 * ss, yy)
    dome_strength = (0.44 if style == "blue" else 0.72) * (1.0 - 0.50 * ny)
    hi_col = np.array([255, 255, 255], dtype=np.float32)
    canvas = over(canvas, premul_layer(hi_col, inset_mask * dome_cut * dome_strength))

    # Crisp rim border
    rim_cov = aa_stroke(d + stroke_w * 0.35, stroke_w * 0.5, feather=1.0)
    if style == "blue":
        rim_col = np.array([92, 214, 255], dtype=np.float32)
    elif style in ("hover", "home_hover"):
        rim_col = np.array([41, 191, 255], dtype=np.float32)
    else:
        rim_col = np.array(CYAN_RIM, dtype=np.float32)
    canvas = over(canvas, premul_layer(rim_col, rim_cov))

    return to_image(canvas, target_size=(w, h))


def render_sphere_bubble(size, icon_type, ss=4):
    """
    Render giant glossy silver-glass sphere (320x320) matching btn_wii.png,
    with crisp vector icon in upper-center leaving y=185..245 clear for label text.
    """
    S = size * ss
    xx, yy = make_grid(S, S)

    # Match btn_wii.png proportions: circle slightly shifted up-left to leave room for bottom-right shadow
    cx = S * 0.48
    cy = S * 0.475
    r = S * 0.425

    d = sdf_circle(xx, yy, cx, cy, r)
    body_mask = aa_fill(d, feather=1.0)

    canvas = np.zeros((S, S, 4), dtype=np.float32)
    # Soft bottom-right drop shadow matching btn_wii.png
    canvas = over(canvas, gaussian_shadow_layer(body_mask, 7.5 * ss, 9.5 * ss, 6.0 * ss, (132, 138, 148), 0.36))

    # Spherical silver-white shading (bright upper-center, soft cool-gray lower rim)
    dx_n = (xx - (cx - 0.10 * r)) / r
    dy_n = (yy - (cy - 0.14 * r)) / r
    rad = np.clip(np.hypot(dx_n, dy_n) / 1.15, 0.0, 1.0)
    c_hi = np.array([244, 245, 248], dtype=np.float32)
    c_mid = np.array([229, 232, 237], dtype=np.float32)
    c_lo = np.array([198, 203, 212], dtype=np.float32)
    t1 = np.clip(rad / 0.65, 0.0, 1.0)[..., None]
    t2 = np.clip((rad - 0.65) / 0.35, 0.0, 1.0)[..., None]
    sphere_col = np.where(rad[..., None] < 0.65, c_hi * (1 - t1) + c_mid * t1, c_mid * (1 - t2) + c_lo * t2)

    # Extra lower-edge bounce darkening like btn_wii.png
    edge_d = np.clip(-d / (14.0 * ss), 0.0, 1.0)
    sphere_col = sphere_col * (0.93 + 0.07 * edge_d[..., None])
    canvas = over(canvas, premul_layer(sphere_col, body_mask))

    # Upper-left diagonal glossy glass dome crescent matching btn_wii.png
    d_inner = sdf_circle(xx, yy, cx, cy, r - 4.5 * ss)
    # Large oval/circle shifted down-right cuts out bottom of dome highlight
    d_cut = sdf_circle(xx, yy, cx + 0.28 * r, cy + 0.38 * r, r * 0.96)
    crescent = aa_fill(d_inner, feather=1.0) * (1.0 - aa_fill(d_cut, feather=2.0 * ss))
    # Fade softly along the diagonal
    fade = np.clip(1.0 - ((yy - (cy - r)) / (1.3 * r)), 0.0, 1.0)
    canvas = over(canvas, premul_layer((255, 255, 255), crescent * (0.38 + 0.25 * fade)))

    # Subtle outer rim inner bevel highlight
    rim_ring = aa_stroke(d + 2.8 * ss, 2.8 * ss, feather=1.0)
    canvas = over(canvas, premul_layer(CYAN_RIM, rim_ring))

    # Vector-drawn gray icon in upper-center (native y = 62..166 -> clear below y=185!)
    icon_col = np.array([142, 146, 154], dtype=np.float32)
    icx = cx
    icy = cy - 0.20 * r  # ~y=124 in 320px native space

    if icon_type == "data_mgmt":
        # Crisp Wii Data Management icon: folder + SD/memory card badge
        # Back folder tab + body
        f_w, f_h = 34 * ss, 24 * ss
        fx, fy = icx - 4 * ss, icy + 4 * ss
        d_folder = sdf_rounded_box(xx, yy, fx, fy, f_w, f_h, 5 * ss)
        d_tab = sdf_rounded_box(xx, yy, fx - 14 * ss, fy - f_h - 3 * ss, 15 * ss, 6 * ss, 3.5 * ss)
        folder_sdf = np.minimum(d_folder, d_tab)

        # Front mini SD card overlapping bottom-right
        sx, sy = icx + 22 * ss, icy + 12 * ss
        sw, sh = 17 * ss, 22 * ss
        # Polygon for notched SD card
        notch = 9 * ss
        sd_pts = [
            (sx - sw, sy - sh),
            (sx + sw - notch, sy - sh),
            (sx + sw, sy - sh + notch),
            (sx + sw, sy + sh),
            (sx - sw, sy + sh),
        ]
        d_sd = sdf_polygon(xx, yy, sd_pts) - 2.5 * ss

        # White gap outline around SD card so it separates cleanly from folder
        gap_mask = aa_fill(d_sd - 3.0 * ss, feather=1.0)
        folder_mask = aa_fill(folder_sdf, feather=1.0) * (1.0 - gap_mask)

        # Subtle inner document line on folder
        d_line = sdf_rounded_box(xx, yy, fx - 6 * ss, fy - 4 * ss, 16 * ss, 2.5 * ss, 1.2 * ss)
        folder_mask = folder_mask * (1.0 - 0.55 * aa_fill(d_line, feather=1.0))

        # Contact pins on SD card (3 tiny negative bars)
        pins = 0.0
        for k in (-1, 0, 1):
            dp = sdf_rounded_box(xx, yy, sx - 2 * ss + k * 6 * ss, sy - sh + 7 * ss, 1.6 * ss, 4.0 * ss, 0.8 * ss)
            pins = np.maximum(pins, aa_fill(dp, feather=1.0))
        sd_mask = aa_fill(d_sd, feather=1.0) * (1.0 - 0.75 * pins)

        canvas = over(canvas, premul_layer(icon_col, folder_mask))
        canvas = over(canvas, premul_layer((116, 122, 132), sd_mask))

    elif icon_type == "wii_settings":
        # Crisp Wii Wrench + Gear icon in upper-center
        # 1) Gear at upper-left-center
        gx, gy = icx - 14 * ss, icy - 2 * ss
        d_gear = sdf_circle(xx, yy, gx, gy, 21 * ss)
        ang = np.arctan2(yy - gy, xx - gx)
        rad_g = np.hypot(xx - gx, yy - gy)
        for k in range(8):
            ta = k * (math.pi / 4.0)
            tx = gx + math.cos(ta) * 23 * ss
            ty = gy + math.sin(ta) * 23 * ss
            # Rotated tooth via distance to radial segment
            tx2 = gx + math.cos(ta) * 27 * ss
            ty2 = gy + math.sin(ta) * 27 * ss
            d_tooth = sdf_segment(xx, yy, tx, ty, tx2, ty2) - 4.2 * ss
            d_gear = np.minimum(d_gear, d_tooth)
        # Center hole in gear
        d_hole = sdf_circle(xx, yy, gx, gy, 8.5 * ss)
        d_gear = np.maximum(d_gear, -d_hole)

        # 2) Wrench angled diagonally at bottom-right
        wx, wy = icx + 15 * ss, icy + 12 * ss
        ax, ay = wx - 17 * ss, wy + 17 * ss
        bx, by = wx + 13 * ss, wy - 13 * ss
        d_shaft = sdf_segment(xx, yy, ax, ay, bx, by) - 5.2 * ss
        d_head = sdf_circle(xx, yy, bx + 4 * ss, by - 4 * ss, 12.5 * ss)
        # C-jaw cutout pointing upper-right
        d_jaw = sdf_segment(xx, yy, bx + 5 * ss, by - 5 * ss, bx + 18 * ss, by - 18 * ss) - 5.5 * ss
        d_head = np.maximum(d_head, -d_jaw)
        d_end = sdf_circle(xx, yy, ax, ay, 7.0 * ss)
        d_wrench = np.minimum(np.minimum(d_shaft, d_head), d_end)

        # Separate gear & wrench cleanly with gap
        gap = aa_fill(d_wrench - 3.0 * ss, feather=1.0)
        gear_mask = aa_fill(d_gear, feather=1.0) * (1.0 - gap)
        wrench_mask = aa_fill(d_wrench, feather=1.0)

        canvas = over(canvas, premul_layer(icon_col, gear_mask))
        canvas = over(canvas, premul_layer((120, 125, 134), wrench_mask))

    return to_image(canvas, target_size=(size, size))


# ---------------------------------------------------------------------------
# Individual Asset Generators
# ---------------------------------------------------------------------------

def gen_bg_wii_pinstripe():
    w, h = 1280, 720
    xx, yy = make_grid(w, h)
    # Bright #EBECEF base with subtle #E0E3EA horizontal pinstripes (every 4px)
    rgb = np.empty((h, w, 3), dtype=np.float32)
    rgb[..., 0] = BG_BASE[0]
    rgb[..., 1] = BG_BASE[1]
    rgb[..., 2] = BG_BASE[2]

    # Soft anti-aliased horizontal pinstripes every 4 pixels (1.2px soft band)
    phase = np.mod(yy, 4.0)
    stripe_w = np.exp(-0.5 * ((phase - 1.5) / 0.65) ** 2) * 0.72
    for c in range(3):
        rgb[..., c] = rgb[..., c] * (1.0 - stripe_w) + BG_STRIPE[c] * stripe_w

    # Gentle radial top-center light bloom + very soft vignette at far bottom corners
    dist = np.hypot((xx - 640.0) / 760.0, (yy - 80.0) / 520.0)
    bloom = np.clip(1.0 - dist, 0.0, 1.0) ** 1.8
    rgb = np.clip(rgb + bloom[..., None] * 13.0, 0.0, 255.0)

    vig = np.clip(np.hypot((xx - 640.0) / 860.0, (yy - 320.0) / 560.0) - 0.65, 0.0, 1.0)
    rgb = np.clip(rgb - vig[..., None] * 10.0, 0.0, 255.0)

    img = Image.fromarray(np.rint(rgb).astype(np.uint8), mode="RGB")
    return save_asset("bg_wii_pinstripe.png", img)


def dock_curve_y(x_arr, ss=2):
    """
    Smooth cubic Bezier wing-to-valley curve for dock_bottom_bar (1280x200).
    Wings sit at local y=22 (screen y=542), dropping smoothly around x=305..975
    into central clock bay valley at local y=66 (screen y=586).
    """
    x = x_arr / float(ss)
    y_wing = 22.0
    y_valley = 66.0

    # Left transition: x in [275, 375], Right transition: x in [905, 1005]
    def bezier_step(x0, x1, xv):
        t = np.clip((xv - x0) / (x1 - x0), 0.0, 1.0)
        # Smooth cubic Hermite / symmetric Bezier ease
        return t * t * (3.0 - 2.0 * t)

    t_l = bezier_step(270.0, 365.0, x)
    t_r = 1.0 - bezier_step(915.0, 1010.0, x)
    s = np.where(x < 640.0, t_l, t_r)
    return (y_wing + (y_valley - y_wing) * s) * float(ss)


def gen_dock_bottom_bar():
    w, h, ss = 1280, 200, 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)

    cy = dock_curve_y(xx, ss=ss)
    # Approximate curve normal scaling for constant stroke thickness along steep slopes
    cy_dx = (dock_curve_y(xx + 1.0, ss=ss) - dock_curve_y(xx - 1.0, ss=ss)) * 0.5
    slope_norm = np.sqrt(1.0 + cy_dx * cy_dx)
    sdf = (cy - yy) / slope_norm  # <= 0 inside dock (below curve)

    body_mask = aa_fill(sdf, feather=1.0)
    canvas = np.zeros((H, W, 4), dtype=np.float32)

    # Soft upward drop shadow above curve
    canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, -3.0 * ss, 4.5 * ss, (118, 128, 145), 0.28))
    # Subtle cyan outer glow along the curve
    rim_line_pre = aa_stroke(sdf, 1.8 * ss, feather=1.2)
    canvas = over(canvas, gaussian_shadow_layer(rim_line_pre, 0, 0, 3.2 * ss, CYAN_RIM, 0.50))

    # Brushed silver metallic gradient inside dock
    ny = np.clip((yy - cy) / ((H - cy) + 1e-5), 0.0, 1.0)
    c_top = np.array([232, 236, 242], dtype=np.float32)
    c_mid = np.array([212, 217, 226], dtype=np.float32)
    c_bot = np.array([196, 202, 212], dtype=np.float32)
    t1 = np.clip(ny / 0.25, 0.0, 1.0)[..., None]
    t2 = np.clip((ny - 0.25) / 0.75, 0.0, 1.0)[..., None]
    silver = np.where(ny[..., None] < 0.25, c_top * (1 - t1) + c_mid * t1, c_mid * (1 - t2) + c_bot * t2)

    # Subtle brushed aluminum horizontal sheen
    brush = 2.2 * np.sin((yy / float(ss)) * math.pi * 0.65)
    silver = np.clip(silver + brush[..., None], 0.0, 255.0)

    # Bright specular bevel right underneath the cyan curve
    inner_bevel = np.exp(-np.clip(-sdf / (4.0 * ss), 0.0, 10.0) ** 2) * 0.55
    silver = np.clip(silver + inner_bevel[..., None] * 24.0, 0.0, 255.0)

    canvas = over(canvas, premul_layer(silver, body_mask))

    # Crisp glowing #32BDF7 cyan curve rim
    rim_cov = aa_stroke(sdf + 1.1 * ss, 1.6 * ss, feather=1.0)
    canvas = over(canvas, premul_layer(CYAN_RIM, rim_cov))
    # Thin bright core highlight inside cyan rim
    core_cov = aa_stroke(sdf + 1.1 * ss, 0.6 * ss, feather=0.9)
    canvas = over(canvas, premul_layer((145, 228, 255), core_cov * 0.65))

    return save_asset("dock_bottom_bar.png", to_image(canvas, target_size=(w, h)))


def gen_tile_frames():
    sizes = {}
    # 1) tile_frame_idle.png (276x156): 248x128 transparent center + 14px margin
    w, h, ss = 276, 156, 4
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    cx, cy = W * 0.5, H * 0.5
    in_hw, in_hh, in_r = 124.0 * ss, 64.0 * ss, 16.0 * ss
    out_hw, out_hh, out_r = 129.0 * ss, 69.0 * ss, 19.5 * ss

    d_in = sdf_rounded_box(xx, yy, cx, cy, in_hw, in_hh, in_r)
    d_out = sdf_rounded_box(xx, yy, cx, cy, out_hw, out_hh, out_r)
    # Bezel exists where d_out <= 0 AND d_in >= 0
    bezel_sdf = np.maximum(d_out, -d_in)
    bezel_mask = aa_fill(bezel_sdf, feather=1.0)
    outer_solid = aa_fill(d_out, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    # Drop shadow only outside the transparent inner cutout
    shadow = gaussian_shadow_layer(outer_solid, 1.5 * ss, 3.5 * ss, 3.8 * ss, (125, 135, 150), 0.34)
    cutout_keep = 1.0 - aa_fill(d_in + 0.5 * ss, feather=1.0)
    shadow *= cutout_keep[..., None]
    canvas = over(canvas, shadow)

    # Glossy metallic silver CRT bezel shading
    ny = np.clip((yy - (cy - out_hh)) / (2.0 * out_hh), 0.0, 1.0)
    c_top = np.array([242, 245, 249], dtype=np.float32)
    c_bot = np.array([186, 194, 206], dtype=np.float32)
    bezel_col = c_top * (1.0 - ny[..., None]) + c_bot * ny[..., None]
    # Bright inner bevel highlight on the silver frame
    mid_ring = aa_stroke(d_in - 2.2 * ss, 1.3 * ss, feather=1.2)
    bezel_col = bezel_col * (1.0 - 0.18 * mid_ring[..., None]) + 255.0 * (0.18 * mid_ring[..., None])
    canvas = over(canvas, premul_layer(bezel_col, bezel_mask))

    # Crisp outer rim & inner cutout rim
    canvas = over(canvas, premul_layer((174, 184, 198), aa_stroke(d_out + 0.7 * ss, 0.7 * ss, feather=0.9)))
    canvas = over(canvas, premul_layer((158, 168, 182), aa_stroke(d_in - 0.5 * ss, 0.55 * ss, feather=0.9)))

    sizes["tile_frame_idle.png"] = save_asset("tile_frame_idle.png", to_image(canvas, target_size=(w, h)))

    # 2) tile_frame_hover.png (284x164): 248x128 transparent center + 18px cyan aura margin
    w, h, ss = 284, 164, 4
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    cx, cy = W * 0.5, H * 0.5
    in_hw, in_hh, in_r = 124.0 * ss, 64.0 * ss, 16.0 * ss
    out_hw, out_hh, out_r = 129.0 * ss, 69.0 * ss, 19.5 * ss

    d_in = sdf_rounded_box(xx, yy, cx, cy, in_hw, in_hh, in_r)
    d_out = sdf_rounded_box(xx, yy, cx, cy, out_hw, out_hh, out_r)
    bezel_sdf = np.maximum(d_out, -d_in)
    bezel_mask = aa_fill(bezel_sdf, feather=1.0)
    cutout_keep = 1.0 - aa_fill(d_in + 0.4 * ss, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    # Multi-layered bright #29BFFF cyan outer aura
    aura1 = gaussian_shadow_layer(bezel_mask, 0, 0, 5.5 * ss, CYAN_GLOW, 0.65)
    aura2 = gaussian_shadow_layer(bezel_mask, 0, 0, 2.2 * ss, (125, 226, 255), 0.72)
    aura1 *= cutout_keep[..., None]
    aura2 *= cutout_keep[..., None]
    canvas = over(canvas, aura1)
    canvas = over(canvas, aura2)

    # Crisp luminous cyan bezel
    ny = np.clip((yy - (cy - out_hh)) / (2.0 * out_hh), 0.0, 1.0)
    c_hi = np.array([138, 232, 255], dtype=np.float32)
    c_rim = np.array(CYAN_GLOW, dtype=np.float32)
    rim_col = c_hi * (1.0 - 0.65 * ny[..., None]) + c_rim * (0.65 * ny[..., None])
    canvas = over(canvas, premul_layer(rim_col, bezel_mask))
    # Bright white-cyan core line inside the rim
    core = aa_stroke(d_in - 2.3 * ss, 1.1 * ss, feather=1.0)
    canvas = over(canvas, premul_layer((220, 248, 255), core * 0.85))

    sizes["tile_frame_hover.png"] = save_asset("tile_frame_hover.png", to_image(canvas, target_size=(w, h)))

    # 3) tile_empty_crt.png (264x144): 248x128 inner + 8px shadow margin
    w, h, ss = 264, 144, 4
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    cx, cy = W * 0.5, H * 0.5
    hw, hh, r = 124.0 * ss, 64.0 * ss, 16.0 * ss
    d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
    outer_mask = aa_fill(d, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(outer_mask, 0.5 * ss, 2.0 * ss, 2.5 * ss, (130, 140, 155), 0.30))

    # Recessed silver-gray screen interior
    ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
    nx = (xx - cx) / hw
    bg_col = np.array([216, 221, 229], dtype=np.float32) * (1.0 - 0.15 * ny[..., None]) + np.array([232, 236, 242], dtype=np.float32) * (0.15 * ny[..., None])
    # Subtle soft horizontal CRT scanlines
    scan = 0.5 + 0.5 * np.sin((yy / float(ss)) * (2.0 * math.pi / 4.0))
    bg_col = bg_col - scan[..., None] * 6.5

    # Recessed inner shadow along top bezel
    d_in = d + 4.0 * ss
    in_mask = aa_fill(d_in, feather=1.0)
    top_shadow = np.exp(-np.clip((yy - (cy - hh + 4.0 * ss)) / (11.0 * ss), 0.0, 10.0)) * 0.12
    bg_col = bg_col * (1.0 - top_shadow[..., None])

    # Subtle diagonal glass sheen across empty CRT
    diag = (nx * 0.65 + (ny - 0.5) * 1.1)
    sheen = np.exp(-((diag + 0.15) / 0.22) ** 2) * 0.26
    bg_col = np.clip(bg_col + sheen[..., None] * 255.0 * in_mask[..., None], 0.0, 255.0)

    canvas = over(canvas, premul_layer(bg_col, outer_mask))
    # Outer bezel ring
    canvas = over(canvas, premul_layer((192, 199, 210), aa_stroke(d + 2.0 * ss, 2.0 * ss, feather=1.0)))
    canvas = over(canvas, premul_layer((172, 180, 194), aa_stroke(d + 0.6 * ss, 0.6 * ss, feather=0.9)))

    sizes["tile_empty_crt.png"] = save_asset("tile_empty_crt.png", to_image(canvas, target_size=(w, h)))
    return sizes


def gen_sd_buttons():
    sizes = {}
    for hover, name in [(False, "btn_sd_card.png"), (True, "btn_sd_card_hover.png")]:
        w, h, ss = 80, 72, 4
        W, H = w * ss, h * ss
        xx, yy = make_grid(W, H)
        cx, cy = W * 0.5, H * 0.5
        hw, hh, r = 31.0 * ss, 27.0 * ss, 10.0 * ss
        d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
        body_mask = aa_fill(d, feather=1.0)

        canvas = np.zeros((H, W, 4), dtype=np.float32)
        if hover:
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 0, 3.8 * ss, CYAN_GLOW, 0.62))
        else:
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 1.5 * ss, 2.2 * ss, (125, 136, 152), 0.28))

        ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
        if hover:
            col = np.array([250, 253, 255], dtype=np.float32) * (1 - ny[..., None]) + np.array([224, 240, 252], dtype=np.float32) * ny[..., None]
        else:
            col = np.array([236, 240, 246], dtype=np.float32) * (1 - ny[..., None]) + np.array([208, 215, 225], dtype=np.float32) * ny[..., None]
        canvas = over(canvas, premul_layer(col, body_mask))

        # Top glass sheen
        hi_cut = 1.0 - smoothstep(cy - 2.0 * ss, cy + 2.0 * ss, yy)
        canvas = over(canvas, premul_layer((255, 255, 255), aa_fill(d + 2.0 * ss, feather=1.0) * hi_cut * 0.48 * (1.0 - ny)))

        # Crisp border
        rim_col = CYAN_RIM if hover else (162, 173, 190)
        rim_w = 1.6 * ss if hover else 1.2 * ss
        canvas = over(canvas, premul_layer(rim_col, aa_stroke(d + rim_w * 0.4, rim_w * 0.5, feather=1.0)))

        # Vector SD Card icon inside
        sw, sh, notch = 11.5 * ss, 15.0 * ss, 6.2 * ss
        sd_pts = [
            (cx - sw, cy - sh),
            (cx + sw - notch, cy - sh),
            (cx + sw, cy - sh + notch),
            (cx + sw, cy + sh),
            (cx - sw, cy + sh),
        ]
        d_sd = sdf_polygon(xx, yy, sd_pts) - 1.5 * ss
        # Lock slider notch on left & label stripe
        pins = 0.0
        for k in (-1, 0, 1):
            dp = sdf_rounded_box(xx, yy, cx - 1.5 * ss + k * 4.2 * ss, cy - sh + 5.0 * ss, 1.1 * ss, 2.8 * ss, 0.5 * ss)
            pins = np.maximum(pins, aa_fill(dp, feather=1.0))
        d_slot = sdf_rounded_box(xx, yy, cx, cy + 4.5 * ss, 7.5 * ss, 5.5 * ss, 1.2 * ss)
        sd_mask = aa_fill(d_sd, feather=1.0) * (1.0 - 0.72 * pins)
        sd_col = (52, 155, 218) if hover else (98, 118, 144)
        canvas = over(canvas, premul_layer(sd_col, sd_mask))
        canvas = over(canvas, premul_layer((235, 244, 252), aa_fill(d_slot, feather=1.0) * 0.85))

        sizes[name] = save_asset(name, to_image(canvas, target_size=(w, h)))
    return sizes


def gen_preview_tv_frame():
    # 1040x496 RGBA: 980x440 transparent inner cutout + 30px bezel/shadow margin
    w, h, ss = 1040, 496, 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    cx, cy = W * 0.5, H * 0.5
    in_hw, in_hh, in_r = 490.0 * ss, 220.0 * ss, 24.0 * ss
    out_hw, out_hh, out_r = 508.0 * ss, 236.0 * ss, 34.0 * ss

    d_in = sdf_rounded_box(xx, yy, cx, cy, in_hw, in_hh, in_r)
    d_out = sdf_rounded_box(xx, yy, cx, cy, out_hw, out_hh, out_r)
    bezel_sdf = np.maximum(d_out, -d_in)
    bezel_mask = aa_fill(bezel_sdf, feather=1.0)
    outer_solid = aa_fill(d_out, feather=1.0)
    cutout_keep = 1.0 - aa_fill(d_in + 0.5 * ss, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    shadow = gaussian_shadow_layer(outer_solid, 0, 4.0 * ss, 6.0 * ss, (18, 22, 30), 0.42)
    shadow *= cutout_keep[..., None]
    canvas = over(canvas, shadow)

    # Dark slate metallic TV bezel
    ny = np.clip((yy - (cy - out_hh)) / (2.0 * out_hh), 0.0, 1.0)
    c_top = np.array([58, 66, 80], dtype=np.float32)
    c_mid = np.array([34, 40, 50], dtype=np.float32)
    c_bot = np.array([22, 26, 34], dtype=np.float32)
    t1 = np.clip(ny / 0.35, 0.0, 1.0)[..., None]
    t2 = np.clip((ny - 0.35) / 0.65, 0.0, 1.0)[..., None]
    bezel_col = np.where(ny[..., None] < 0.35, c_top * (1 - t1) + c_mid * t1, c_mid * (1 - t2) + c_bot * t2)

    # Top glass specular reflection band across upper bezel
    spec = np.exp(-((ny - 0.04) / 0.045) ** 2) * 0.28
    bezel_col = np.clip(bezel_col + spec[..., None] * 255.0, 0.0, 255.0)
    canvas = over(canvas, premul_layer(bezel_col, bezel_mask))

    # Crisp outer metallic edge & subtle inner slate rim
    canvas = over(canvas, premul_layer((92, 104, 124), aa_stroke(d_out + 1.0 * ss, 0.9 * ss, feather=0.9)))
    canvas = over(canvas, premul_layer((78, 88, 106), aa_stroke(d_in - 1.0 * ss, 0.9 * ss, feather=0.9)))

    return save_asset("preview_tv_frame.png", to_image(canvas, target_size=(w, h)))


def gen_discs():
    sizes = {}
    # 1) disc_spinner.png (256x256 RGBA): Wii optical disc with transparent center hole
    s, ss = 256, 4
    S = s * ss
    xx, yy = make_grid(S, S)
    cx = cy = S * 0.5
    r_outer = 118.0 * ss
    r_hub_outer = 38.0 * ss
    r_clamp = 27.0 * ss
    r_hole = 17.5 * ss

    rad = np.hypot(xx - cx, yy - cy)
    ang = np.arctan2(yy - cy, xx - cx)

    d_disc = np.maximum(rad - r_outer, r_hole - rad)
    disc_mask = aa_fill(d_disc, feather=1.0)

    canvas = np.zeros((S, S, 4), dtype=np.float32)
    # Subtle drop shadow
    canvas = over(canvas, gaussian_shadow_layer(disc_mask, 0, 2.5 * ss, 3.0 * ss, (70, 82, 102), 0.25))

    # Base pearlescent polycarbonate + silver data ring
    data_ring = aa_fill(np.maximum(rad - (r_outer - 2.5 * ss), r_hub_outer - rad), feather=1.0)
    hub_ring = aa_fill(np.maximum(rad - r_hub_outer, r_clamp - rad), feather=1.0)
    clamp_ring = aa_fill(np.maximum(rad - r_clamp, r_hole - rad), feather=1.0)

    # Anisotropic rainbow/cyan specular cone
    cone1 = np.cos(2.0 * (ang + 0.55)) ** 6
    cone2 = np.cos(2.0 * (ang - 0.35)) ** 10
    irid_r = 215.0 + 38.0 * np.sin(ang * 2.0 + 0.4) * cone1
    irid_g = 228.0 + 26.0 * np.sin(ang * 2.0 + 2.1) * cone1
    irid_b = 246.0 + 9.0 * np.cos(ang * 2.0)

    # Cyan/white specular sheen on upper-left & lower-right wedges
    data_col = np.stack([irid_r, irid_g, irid_b], axis=-1)
    data_col = data_col * (1.0 - 0.22 * cone2[..., None]) + np.array([150, 232, 255], dtype=np.float32) * (0.22 * cone2[..., None])
    data_col = np.clip(data_col + cone1[..., None] * 24.0, 0.0, 255.0)

    canvas = over(canvas, premul_layer(data_col, data_ring * 0.90))
    # Inner silver hub
    hub_col = np.array([224, 230, 238], dtype=np.float32) + cone1[..., None] * 20.0
    canvas = over(canvas, premul_layer(np.clip(hub_col, 0, 255), hub_ring * 0.94))
    # Translucent plastic clamping ring
    canvas = over(canvas, premul_layer((238, 243, 250), clamp_ring * 0.52))
    # Crisp outer rim & inner hole rim
    canvas = over(canvas, premul_layer((175, 208, 235), aa_stroke(rad - r_outer + 1.0 * ss, 1.0 * ss, feather=0.9)))
    canvas = over(canvas, premul_layer((185, 194, 208), aa_stroke(rad - r_hub_outer, 0.8 * ss, feather=0.9)))
    canvas = over(canvas, premul_layer((180, 188, 200), aa_stroke(rad - r_hole - 0.7 * ss, 0.7 * ss, feather=0.9)))

    sizes["disc_spinner.png"] = save_asset("disc_spinner.png", to_image(canvas, target_size=(s, s)))

    # 2) disc_gc_mini.png (96x96 RGBA): glossy indigo GameCube mini-disc
    s, ss = 96, 4
    S = s * ss
    xx, yy = make_grid(S, S)
    cx = cy = S * 0.5
    r_outer = 43.0 * ss
    r_hub = 15.0 * ss
    r_hole = 7.0 * ss

    rad = np.hypot(xx - cx, yy - cy)
    ang = np.arctan2(yy - cy, xx - cx)
    d_disc = np.maximum(rad - r_outer, r_hole - rad)
    disc_mask = aa_fill(d_disc, feather=1.0)

    canvas = np.zeros((S, S, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(disc_mask, 0, 1.2 * ss, 1.6 * ss, (36, 32, 72), 0.30))

    cone = np.cos(2.0 * (ang + 0.6)) ** 4
    data_ring = aa_fill(np.maximum(rad - r_outer, r_hub - rad), feather=1.0)
    hub_ring = aa_fill(np.maximum(rad - r_hub, r_hole - rad), feather=1.0)

    indigo = np.array([76, 68, 168], dtype=np.float32) * (1 - cone[..., None]) + np.array([154, 148, 245], dtype=np.float32) * cone[..., None]
    canvas = over(canvas, premul_layer(indigo, data_ring))
    canvas = over(canvas, premul_layer((210, 214, 228), hub_ring * 0.85))
    canvas = over(canvas, premul_layer((190, 188, 240), aa_stroke(rad - r_outer + 0.7 * ss, 0.7 * ss, feather=0.9)))
    canvas = over(canvas, premul_layer((140, 138, 195), aa_stroke(rad - r_hole - 0.5 * ss, 0.5 * ss, feather=0.9)))

    sizes["disc_gc_mini.png"] = save_asset("disc_gc_mini.png", to_image(canvas, target_size=(s, s)))
    return sizes


def gen_message_board_assets():
    sizes = {}
    # 1) msg_board_bg.png (1280x720 RGBA): grid paper + bottom curved dock + cyan rim
    w, h = 1280, 720
    xx, yy = make_grid(w, h)
    rgb = np.full((h, w, 3), 244.0, dtype=np.float32)
    rgb[..., 0] = 242.0
    rgb[..., 1] = 244.0
    rgb[..., 2] = 248.0

    # Subtle 32px engineering / calendar grid paper lines
    gx = np.abs(np.mod(xx, 32.0) - 16.0)
    gy = np.abs(np.mod(yy, 32.0) - 16.0)
    line_x = np.exp(-0.5 * (gx / 0.55) ** 2)
    line_y = np.exp(-0.5 * (gy / 0.55) ** 2)
    grid_a = np.maximum(line_x, line_y) * 0.55
    for c, gc in enumerate((218, 224, 235)):
        rgb[..., c] = rgb[..., c] * (1.0 - grid_a) + gc * grid_a

    # Soft top radial daylight glow
    dist = np.hypot((xx - 640.0) / 760.0, (yy - 60.0) / 480.0)
    bloom = np.clip(1.0 - dist, 0.0, 1.0) ** 1.6
    rgb = np.clip(rgb + bloom[..., None] * 10.0, 0.0, 255.0)

    canvas = premul_layer(rgb, np.ones((h, w), dtype=np.float32))

    # Overlay bottom dock (same curve at y=520..720)
    dock_img = Image.open(os.path.join(OUT_DIR, "dock_bottom_bar.png")).convert("RGBA")
    dock_np = np.asarray(dock_img, dtype=np.float32)
    dock_pre = np.empty_like(dock_np)
    da = dock_np[..., 3:4] / 255.0
    dock_pre[..., :3] = (dock_np[..., :3] / 255.0) * da
    dock_pre[..., 3:4] = da
    canvas[520:720, :, :] = over(canvas[520:720, :, :], dock_pre)
    sizes["msg_board_bg.png"] = save_asset("msg_board_bg.png", to_image(canvas))

    # 2) msg_memo_card.png (420x440 RGBA): warm cream sticky memo note card
    w, h, ss = 420, 440, 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    cx, cy = W * 0.5, H * 0.5
    hw, hh, r = 196.0 * ss, 206.0 * ss, 16.0 * ss
    d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
    body_mask = aa_fill(d, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(body_mask, 2.0 * ss, 5.0 * ss, 5.5 * ss, (92, 86, 70), 0.28))

    ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
    c_top = np.array([255, 253, 236], dtype=np.float32)
    c_bot = np.array([250, 241, 204], dtype=np.float32)
    memo_col = c_top * (1 - ny[..., None]) + c_bot * ny[..., None]

    # Subtle ruled notebook lines
    y_nat = (yy - (cy - hh)) / float(ss)
    rule_phase = np.mod(y_nat - 68.0, 34.0)
    in_ruled = (y_nat > 68.0) & (y_nat < 388.0) & (np.abs(xx - cx) < (hw - 18.0 * ss))
    rule_line = np.where(in_ruled, np.exp(-0.5 * ((rule_phase - 0.5) / 0.55) ** 2), 0.0)
    memo_col = memo_col * (1 - 0.55 * rule_line[..., None]) + np.array([224, 214, 174], dtype=np.float32) * (0.55 * rule_line[..., None])

    # Warm cream header tint at top
    hdr = 1.0 - smoothstep(cy - hh + 46.0 * ss, cy - hh + 48.0 * ss, yy)
    memo_col = memo_col * (1 - 0.25 * hdr[..., None]) + np.array([248, 228, 162], dtype=np.float32) * (0.25 * hdr[..., None])

    canvas = over(canvas, premul_layer(memo_col, body_mask))
    canvas = over(canvas, premul_layer((218, 204, 152), aa_stroke(d + 0.8 * ss, 0.8 * ss, feather=0.9)))
    sizes["msg_memo_card.png"] = save_asset("msg_memo_card.png", to_image(canvas, target_size=(w, h)))

    # 3) msg_envelope_card.png (740x86 RGBA): glossy white Wii mail card with cyan border
    w, h, ss = 740, 86, 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    cx, cy = W * 0.5, H * 0.5
    hw, hh, r = 360.0 * ss, 34.0 * ss, 14.0 * ss
    d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
    body_mask = aa_fill(d, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 2.5 * ss, 3.2 * ss, (115, 132, 155), 0.24))

    ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
    card_col = np.array([255, 255, 255], dtype=np.float32) * (1 - ny[..., None]) + np.array([234, 241, 249], dtype=np.float32) * ny[..., None]
    canvas = over(canvas, premul_layer(card_col, body_mask))

    # Top glass highlight
    hi = (1.0 - smoothstep(cy - 2.0 * ss, cy + 2.0 * ss, yy)) * (1.0 - ny)
    canvas = over(canvas, premul_layer((255, 255, 255), aa_fill(d + 2.0 * ss, feather=1.0) * hi * 0.55))
    # Crisp cyan border
    canvas = over(canvas, premul_layer(CYAN_RIM, aa_stroke(d + 1.1 * ss, 1.1 * ss, feather=0.9)))
    sizes["msg_envelope_card.png"] = save_asset("msg_envelope_card.png", to_image(canvas, target_size=(w, h)))

    return sizes


def gen_home_menu_assets():
    sizes = {}
    # 1) home_header.png (1280x104 RGBA)
    w, h, ss = 1280, 104, 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    ny = np.clip(yy / float(H - 12 * ss), 0.0, 1.0)
    bar_mask = 1.0 - smoothstep(H - 12 * ss, H - 10 * ss, yy)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(bar_mask, 0, 3.0 * ss, 3.8 * ss, (0, 0, 0), 0.45))

    c_top = np.array([56, 65, 80], dtype=np.float32)
    c_mid = np.array([34, 41, 52], dtype=np.float32)
    c_bot = np.array([24, 29, 38], dtype=np.float32)
    col = np.where(ny[..., None] < 0.45, c_top * (1 - ny[..., None] / 0.45) + c_mid * (ny[..., None] / 0.45),
                   c_mid * (1 - (ny[..., None] - 0.45) / 0.55) + c_bot * ((ny[..., None] - 0.45) / 0.55))
    # Glossy upper glass reflection
    dome = (1.0 - smoothstep(42 * ss, 46 * ss, yy)) * 0.14
    col = np.clip(col + dome[..., None] * 255.0, 0.0, 255.0)
    canvas = over(canvas, premul_layer(col, bar_mask))
    # Crisp bottom silver-cyan hairline
    rim = aa_stroke(yy - (H - 12 * ss), 1.0 * ss, feather=0.9)
    canvas = over(canvas, premul_layer((105, 132, 165), rim))
    sizes["home_header.png"] = save_asset("home_header.png", to_image(canvas, target_size=(w, h)))

    # 2) home_footer.png (1280x146 RGBA)
    w, h, ss = 1280, 146, 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    bar_mask = smoothstep(10 * ss, 12 * ss, yy)
    ny = np.clip((yy - 11 * ss) / float(H - 11 * ss), 0.0, 1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(bar_mask, 0, -3.0 * ss, 3.8 * ss, (0, 0, 0), 0.45))

    c_top = np.array([46, 54, 67], dtype=np.float32)
    c_bot = np.array([20, 25, 33], dtype=np.float32)
    col = c_top * (1 - ny[..., None]) + c_bot * ny[..., None]
    spec = np.exp(-((ny - 0.04) / 0.06) ** 2) * 0.12
    col = np.clip(col + spec[..., None] * 255.0, 0.0, 255.0)
    canvas = over(canvas, premul_layer(col, bar_mask))
    rim = aa_stroke(yy - 11.5 * ss, 1.0 * ss, feather=0.9)
    canvas = over(canvas, premul_layer((105, 132, 165), rim))
    sizes["home_footer.png"] = save_asset("home_footer.png", to_image(canvas, target_size=(w, h)))

    # 3) battery_on.png & battery_off.png (220x66 RGBA)
    for is_on, name in [(True, "battery_on.png"), (False, "battery_off.png")]:
        w, h, ss = 220, 66, 4
        W, H = w * ss, h * ss
        xx, yy = make_grid(W, H)
        cx, cy = W * 0.5, H * 0.5
        hw, hh, r = 102.0 * ss, 25.0 * ss, 10.0 * ss
        d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
        body_mask = aa_fill(d, feather=1.0)

        canvas = np.zeros((H, W, 4), dtype=np.float32)
        if is_on:
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 0, 3.0 * ss, CYAN_GLOW, 0.35))
        else:
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 1.5 * ss, 2.2 * ss, (0, 0, 0), 0.30))

        ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
        bg_top = np.array([58, 68, 84], dtype=np.float32) if is_on else np.array([44, 50, 60], dtype=np.float32)
        bg_bot = np.array([32, 38, 48], dtype=np.float32) if is_on else np.array([28, 32, 40], dtype=np.float32)
        col = bg_top * (1 - ny[..., None]) + bg_bot * ny[..., None]
        canvas = over(canvas, premul_layer(col, body_mask))

        # Top glass highlight
        hi = (1.0 - smoothstep(cy - 2 * ss, cy + 2 * ss, yy)) * (1 - ny)
        canvas = over(canvas, premul_layer((255, 255, 255), aa_fill(d + 2 * ss, feather=1.0) * hi * 0.14))

        # Border
        b_col = CYAN_RIM if is_on else (90, 98, 112)
        canvas = over(canvas, premul_layer(b_col, aa_stroke(d + 1.0 * ss, 1.0 * ss, feather=0.9)))

        # Battery cell icon on right side (or center-right)
        bx, by = cx + 44 * ss, cy
        # Outer battery casing
        d_bat = sdf_rounded_box(xx, yy, bx, by, 32 * ss, 12 * ss, 3.5 * ss)
        d_nub = sdf_rounded_box(xx, yy, bx + 34 * ss, by, 3 * ss, 6 * ss, 1.5 * ss)
        bat_border = aa_stroke(np.minimum(d_bat, d_nub), 1.3 * ss, feather=0.9)
        canvas = over(canvas, premul_layer((175, 195, 215) if is_on else (105, 112, 125), bat_border))

        # 4 LED charge bars inside battery
        for k in range(4):
            lx = bx - 21 * ss + k * 14 * ss
            d_led = sdf_rounded_box(xx, yy, lx, by, 5.2 * ss, 7.8 * ss, 1.5 * ss)
            led_mask = aa_fill(d_led, feather=1.0)
            if is_on:
                canvas = over(canvas, gaussian_shadow_layer(led_mask, 0, 0, 2.0 * ss, CYAN_GLOW, 0.55))
                canvas = over(canvas, premul_layer((92, 224, 255), led_mask))
            else:
                canvas = over(canvas, premul_layer((66, 72, 82), led_mask))

        # Player P1 dot indicator on left
        d_dot = sdf_circle(xx, yy, cx - 72 * ss, cy, 6.0 * ss)
        dot_mask = aa_fill(d_dot, feather=1.0)
        if is_on:
            canvas = over(canvas, gaussian_shadow_layer(dot_mask, 0, 0, 2.0 * ss, CYAN_GLOW, 0.7))
            canvas = over(canvas, premul_layer((80, 215, 255), dot_mask))
        else:
            canvas = over(canvas, premul_layer((75, 82, 92), dot_mask))

        sizes[name] = save_asset(name, to_image(canvas, target_size=(w, h)))
    return sizes


def gen_warning_triangle():
    w, h, ss = 48, 48, 4
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)

    # Rounded yellow warning triangle
    p0 = (24.0 * ss, 7.5 * ss)
    p1 = (41.5 * ss, 39.0 * ss)
    p2 = (6.5 * ss, 39.0 * ss)
    d_tri = sdf_triangle(xx, yy, p0, p1, p2) - 3.2 * ss
    tri_mask = aa_fill(d_tri, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(tri_mask, 0, 1.5 * ss, 1.8 * ss, (80, 60, 10), 0.32))

    ny = np.clip((yy - 5.0 * ss) / (36.0 * ss), 0.0, 1.0)
    y_top = np.array([255, 232, 72], dtype=np.float32)
    y_bot = np.array([245, 178, 18], dtype=np.float32)
    col = y_top * (1 - ny[..., None]) + y_bot * ny[..., None]
    canvas = over(canvas, premul_layer(col, tri_mask))

    # Crisp amber-gold rim
    canvas = over(canvas, premul_layer((210, 138, 12), aa_stroke(d_tri + 0.8 * ss, 0.8 * ss, feather=0.9)))

    # Crisp dark `!` exclamation mark inside
    d_bar = sdf_segment(xx, yy, 24.0 * ss, 17.5 * ss, 24.0 * ss, 28.0 * ss) - 2.1 * ss
    d_dot = sdf_circle(xx, yy, 24.0 * ss, 34.0 * ss, 2.2 * ss)
    excl_mask = aa_fill(np.minimum(d_bar, d_dot), feather=1.0)
    canvas = over(canvas, premul_layer((64, 46, 12), excl_mask))

    return save_asset("warning_triangle.png", to_image(canvas, target_size=(w, h)))


def gen_panel_and_settings():
    sizes = {}
    # 1) panel_card.png (1180x568 RGBA): glossy white container + blue glossy header strip
    w, h, ss = 1180, 568, 2
    W, H = w * ss, h * ss
    xx, yy = make_grid(W, H)
    cx, cy = W * 0.5, H * 0.5
    hw, hh, r = 576.0 * ss, 270.0 * ss, 20.0 * ss
    d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
    body_mask = aa_fill(d, feather=1.0)

    canvas = np.zeros((H, W, 4), dtype=np.float32)
    canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 4.0 * ss, 6.0 * ss, (112, 124, 144), 0.28))

    ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
    card_col = np.array([255, 255, 255], dtype=np.float32) * (1 - 0.5 * ny[..., None]) + np.array([240, 244, 250], dtype=np.float32) * (0.5 * ny[..., None])
    canvas = over(canvas, premul_layer(card_col, body_mask))

    # Glossy Wii blue header strip (top 64px of card)
    hdr_bottom = (cy - hh) + 64.0 * ss
    hdr_mask = body_mask * (1.0 - smoothstep(hdr_bottom - 1.0 * ss, hdr_bottom + 1.0 * ss, yy))
    h_ny = np.clip((yy - (cy - hh)) / (64.0 * ss), 0.0, 1.0)
    h_top = np.array([96, 206, 255], dtype=np.float32)
    h_bot = np.array([30, 158, 240], dtype=np.float32)
    hdr_col = h_top * (1 - h_ny[..., None]) + h_bot * h_ny[..., None]
    # Header top glass dome
    hdr_dome = (1.0 - smoothstep((cy - hh) + 28 * ss, (cy - hh) + 32 * ss, yy)) * 0.38
    hdr_col = np.clip(hdr_col + hdr_dome[..., None] * 255.0, 0.0, 255.0)
    canvas = over(canvas, premul_layer(hdr_col, hdr_mask))

    # Cyan separator under header & crisp card border
    sep = aa_stroke(yy - hdr_bottom, 1.0 * ss, feather=0.9) * body_mask
    canvas = over(canvas, premul_layer(CYAN_RIM, sep))
    canvas = over(canvas, premul_layer((175, 194, 218), aa_stroke(d + 1.0 * ss, 1.0 * ss, feather=0.9)))
    sizes["panel_card.png"] = save_asset("panel_card.png", to_image(canvas, target_size=(w, h)))

    # 2) settings_tile.png & settings_tile_hover.png (508x182 RGBA)
    for hover, name in [(False, "settings_tile.png"), (True, "settings_tile_hover.png")]:
        w, h, ss = 508, 182, 2
        W, H = w * ss, h * ss
        xx, yy = make_grid(W, H)
        cx, cy = W * 0.5, H * 0.5
        hw, hh, r = 242.0 * ss, 79.0 * ss, 18.0 * ss
        d = sdf_rounded_box(xx, yy, cx, cy, hw, hh, r)
        body_mask = aa_fill(d, feather=1.0)

        canvas = np.zeros((H, W, 4), dtype=np.float32)
        if hover:
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 0, 5.2 * ss, CYAN_GLOW, 0.58))
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 2.5 * ss, 3.5 * ss, (110, 145, 185), 0.20))
        else:
            canvas = over(canvas, gaussian_shadow_layer(body_mask, 0, 3.0 * ss, 4.0 * ss, (124, 134, 150), 0.25))

        ny = np.clip((yy - (cy - hh)) / (2.0 * hh), 0.0, 1.0)
        c_top = np.array([255, 255, 255], dtype=np.float32)
        c_bot = np.array([224, 240, 252] if hover else [232, 237, 244], dtype=np.float32)
        col = c_top * (1 - ny[..., None]) + c_bot * ny[..., None]
        canvas = over(canvas, premul_layer(col, body_mask))

        # Top glass highlight
        hi = (1.0 - smoothstep(cy - 4.0 * ss, cy + 4.0 * ss, yy)) * (1.0 - ny)
        canvas = over(canvas, premul_layer((255, 255, 255), aa_fill(d + 2.5 * ss, feather=1.0) * hi * 0.62))

        rim_col = CYAN_GLOW if hover else (172, 184, 202)
        rim_w = 2.2 * ss if hover else 1.2 * ss
        canvas = over(canvas, premul_layer(rim_col, aa_stroke(d + rim_w * 0.4, rim_w * 0.5, feather=0.9)))
        sizes[name] = save_asset(name, to_image(canvas, target_size=(w, h)))

    return sizes


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    t0 = time.time()
    generated = {}

    generated["bg_wii_pinstripe.png"] = gen_bg_wii_pinstripe()
    generated["dock_bottom_bar.png"] = gen_dock_bottom_bar()
    generated.update(gen_tile_frames())

    generated["pill_white.png"] = save_asset("pill_white.png", render_pill(480, 120, ss=4, style="white"))
    generated["pill_blue.png"] = save_asset("pill_blue.png", render_pill(480, 120, ss=4, style="blue"))
    generated["pill_hover.png"] = save_asset("pill_hover.png", render_pill(480, 120, ss=4, style="hover"))
    generated["tooltip_pill.png"] = save_asset("tooltip_pill.png", render_pill(240, 48, ss=4, style="tooltip"))
    generated["btn_home_pill.png"] = save_asset("btn_home_pill.png", render_pill(120, 64, ss=4, style="home"))
    generated["btn_home_pill_hover.png"] = save_asset("btn_home_pill_hover.png", render_pill(120, 64, ss=4, style="home_hover"))

    generated.update(gen_sd_buttons())

    generated["bubble_data_mgmt.png"] = save_asset("bubble_data_mgmt.png", render_sphere_bubble(320, "data_mgmt", ss=4))
    generated["bubble_wii_settings.png"] = save_asset("bubble_wii_settings.png", render_sphere_bubble(320, "wii_settings", ss=4))

    generated["preview_tv_frame.png"] = gen_preview_tv_frame()
    generated.update(gen_discs())
    generated.update(gen_message_board_assets())
    generated.update(gen_home_menu_assets())
    generated["warning_triangle.png"] = gen_warning_triangle()
    generated.update(gen_panel_and_settings())

    elapsed = time.time() - t0
    total_kb = sum(generated.values()) / 1024.0
    print(f"Generated {len(generated)} Wii UI assets in {elapsed:.2f}s ({total_kb:.1f} KB):")
    for k in sorted(generated):
        print(f"  {k:28s} {generated[k]/1024.0:7.1f} KB")


if __name__ == "__main__":
    main()
