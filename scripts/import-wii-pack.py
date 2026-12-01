#!/usr/bin/env python3
"""
Surgically imports curated HD assets from Alan Burcet's Wii System Menu texture pack
(/Volumes/MUFO2/CafeOS/0000000100000002) into /Volumes/MUFO2/CafeOS/shell/assets/ui/
for 1-to-1 Nintendo Wii Menu, Preview, Options, Settings, Pointer, and HOME Menu fidelity.
"""
import os
import glob
import numpy as np
from PIL import Image, ImageFilter, ImageDraw, ImageFont

ROOT = "/Volumes/MUFO2/CafeOS"
PACK = os.path.join(ROOT, "0000000100000002")
UI_DIR = os.path.join(ROOT, "shell/assets/ui")

FONT_CANDIDATES_BOLD = [
    "/System/Library/Fonts/Supplemental/Arial Rounded Bold.ttf",
    "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
]
FONT_CANDIDATES_REG = [
    "/System/Library/Fonts/Supplemental/Arial Rounded Bold.ttf",
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
]


def load_font(size: int, bold: bool = True) -> ImageFont.FreeTypeFont:
    cands = FONT_CANDIDATES_BOLD if bold else FONT_CANDIDATES_REG
    for p in cands:
        if os.path.isfile(p):
            try:
                return ImageFont.truetype(p, size)
            except Exception:
                pass
    return ImageFont.load_default()


def load_crt_mask(w: int, h: int) -> Image.Image:
    """Extract exact bulging curved-CRT alpha silhouette from Wii Menu channel mask."""
    mask_path = os.path.join(PACK, "Wii Menu", "tex1_168x96_049e8c28ab2edef7_3.png")
    im = Image.open(mask_path).convert("RGBA")
    arr = np.array(im.split()[3], dtype=np.float32)
    arr = np.clip((arr - 40.0) * 1.4, 0.0, 255.0).astype(np.uint8)
    return Image.fromarray(arr, mode="L").resize((w, h), Image.Resampling.LANCZOS)


def dilate_mask(mask: Image.Image, px: int) -> Image.Image:
    return mask.filter(ImageFilter.MaxFilter(size=px * 2 + 1))


def tint_alpha(im: Image.Image, rgb: tuple[int, int, int]) -> Image.Image:
    rgba = im.convert("RGBA")
    arr = np.array(rgba, dtype=np.uint8)
    out = np.zeros_like(arr)
    out[..., 0] = rgb[0]
    out[..., 1] = rgb[1]
    out[..., 2] = rgb[2]
    out[..., 3] = arr[..., 3]
    return Image.fromarray(out, mode="RGBA")


def make_crt_frames():
    """Build tile_frame_idle, tile_frame_hover, and 4 real animated Wii static frames (tile_empty_0..3)."""
    W, H = 276, 156
    iw, ih = 248, 128
    ox, oy = (W - iw) // 2, (H - ih) // 2

    inner_mask = Image.new("L", (W, H), 0)
    crt_inner = load_crt_mask(iw, ih)
    inner_mask.paste(crt_inner, (ox, oy))

    outer_mask = dilate_mask(inner_mask, 4).filter(ImageFilter.GaussianBlur(0.8))

    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sh_a = np.array(outer_mask, dtype=np.float32) * 0.30
    sh_img = Image.new("RGBA", (W, H), (35, 45, 62, 255))
    sh_img.putalpha(Image.fromarray(sh_a.astype(np.uint8), mode="L"))
    shadow.alpha_composite(sh_img.filter(ImageFilter.GaussianBlur(4.0)), (1, 3))
    # Punch out inner curved-CRT area completely so banner brightness is 100% untouched!
    sh_arr = np.array(shadow, dtype=np.float32)
    sh_arr[..., 3] *= (1.0 - np.array(inner_mask, dtype=np.float32) / 255.0)
    shadow = Image.fromarray(sh_arr.astype(np.uint8), mode="RGBA")

    grad = np.zeros((H, W, 4), dtype=np.uint8)
    yy = np.linspace(236, 178, H)[:, None]
    grad[..., 0] = yy
    grad[..., 1] = np.clip(yy + 3, 0, 255)
    grad[..., 2] = np.clip(yy + 8, 0, 255)
    ring_a = np.clip(
        np.array(outer_mask, dtype=np.float32) - np.array(inner_mask, dtype=np.float32),
        0, 255
    ).astype(np.uint8)
    grad[..., 3] = ring_a
    bezel = Image.fromarray(grad, mode="RGBA")

    lip_mask = dilate_mask(inner_mask, 1)
    lip_a = np.clip(
        (np.array(lip_mask, dtype=np.float32) - np.array(inner_mask, dtype=np.float32)) * 0.80,
        0, 255
    ).astype(np.uint8)
    lip = Image.new("RGBA", (W, H), (255, 255, 255, 255))
    lip.putalpha(Image.fromarray(lip_a, mode="L"))

    out_idle = Image.alpha_composite(shadow, bezel)
    out_idle = Image.alpha_composite(out_idle, lip)
    out_idle.save(os.path.join(UI_DIR, "tile_frame_idle.png"), optimize=True)

    # Hover glow frame (284x164 around 248x128 inner)
    W, H = 284, 164
    ox, oy = (W - iw) // 2, (H - ih) // 2
    inner_mask = Image.new("L", (W, H), 0)
    inner_mask.paste(crt_inner, (ox, oy))

    aura_mask = dilate_mask(inner_mask, 9)
    aura = Image.new("RGBA", (W, H), (44, 194, 255, 255))
    aura_a = np.clip(
        np.array(aura_mask, dtype=np.float32) - np.array(inner_mask, dtype=np.float32),
        0, 255
    ).astype(np.uint8)
    aura.putalpha(Image.fromarray(aura_a, mode="L"))
    aura = aura.filter(ImageFilter.GaussianBlur(4.2))

    rim_mask = dilate_mask(inner_mask, 4).filter(ImageFilter.GaussianBlur(0.5))
    rim_a = np.clip(
        np.array(rim_mask, dtype=np.float32) - np.array(inner_mask, dtype=np.float32),
        0, 255
    ).astype(np.uint8)
    rim = Image.new("RGBA", (W, H), (54, 204, 255, 255))
    rim.putalpha(Image.fromarray(rim_a, mode="L"))
    Image.alpha_composite(aura, rim).save(os.path.join(UI_DIR, "tile_frame_hover.png"), optimize=True)

    # 4-frame animated empty Wii TV static channels (264x144)
    static_names = [
        "tex1_128x96_131e0a5952953ee2_2.png",
        "tex1_128x96_1cb50192dde67d02_2.png",
        "tex1_128x96_2fc74973d74865fb_2.png",
        "tex1_128x96_876aa5e9f63b9995_2.png",
    ]
    W, H = 264, 144
    ox, oy = (W - iw) // 2, (H - ih) // 2
    sh_m = Image.new("L", (W, H), 0)
    sh_m.paste(crt_inner, (ox, oy))

    yg = np.linspace(1.0, 0.0, ih)[:, None]
    glass = np.clip((yg - 0.50) / 0.50, 0.0, 1.0) * 24.0
    base_silver = np.full((ih, iw, 4), (238, 241, 246, 255), dtype=np.float32)

    for idx, fname in enumerate(static_names):
        st_im = Image.open(os.path.join(PACK, "Wii Menu", fname)).convert("RGBA").resize(
            (iw, ih), Image.Resampling.LANCZOS
        )
        st_arr = np.array(st_im, dtype=np.float32)
        blended = np.clip(base_silver * 0.80 + st_arr * 0.20, 0, 255)
        blended[..., :3] = np.clip(blended[..., :3] + glass[..., None], 0, 255)
        crt_body = Image.fromarray(blended.astype(np.uint8), mode="RGBA")
        crt_body.putalpha(crt_inner)

        canvas = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        sh = Image.new("RGBA", (W, H), (40, 50, 68, 255))
        sh.putalpha(Image.fromarray((np.array(sh_m, dtype=np.float32) * 0.24).astype(np.uint8), mode="L"))
        canvas.alpha_composite(sh.filter(ImageFilter.GaussianBlur(3.2)), (1, 3))
        canvas.alpha_composite(crt_body, (ox, oy))

        bdr_m = dilate_mask(sh_m, 1)
        bdr_a = np.clip((np.array(bdr_m, dtype=np.float32) - np.array(sh_m, dtype=np.float32)) * 0.75, 0, 255).astype(np.uint8)
        bdr = Image.new("RGBA", (W, H), (186, 194, 206, 255))
        bdr.putalpha(Image.fromarray(bdr_a, mode="L"))
        canvas = Image.alpha_composite(canvas, bdr)

        out_path = os.path.join(UI_DIR, f"tile_empty_{idx}.png")
        canvas.save(out_path, optimize=True)
        if idx == 0:
            canvas.save(os.path.join(UI_DIR, "tile_empty_crt.png"), optimize=True)
    print("Built CRT tile frames & 4 animated static frames")


def import_clock_digits():
    """Import real HD Wii 7-segment LCD digital clock sprites."""
    lcd_rgb = (114, 124, 140)
    digits = {
        "clock_0.png": ("tex1_48x48_d53f4c49d94b24a1_0.png", (42, 42)),
        "clock_1.png": ("tex1_48x48_b8878cb7e60e1115_0.png", (42, 42)),
        "clock_2.png": ("tex1_48x48_79bde8e7c9db5007_0.png", (42, 42)),
        "clock_3.png": ("tex1_48x48_3b4cbca1bd2dc28e_0.png", (42, 42)),
        "clock_4.png": ("tex1_48x48_64667c6c007ca64d_0.png", (42, 42)),
        "clock_5.png": ("tex1_48x48_2ea3533c48646ce4_0.png", (42, 42)),
        "clock_6.png": ("tex1_48x48_2e5294d073a7d800_0.png", (42, 42)),
        "clock_7.png": ("tex1_48x48_eb0ca4b1c67ba860_0.png", (42, 42)),
        "clock_8.png": ("tex1_48x48_5e347a17f49124b5_0.png", (42, 42)),
        "clock_9.png": ("tex1_48x48_14de30293ac6be84_0.png", (42, 42)),
        "clock_colon.png": ("tex1_48x48_7b618ecdce916307_0.png", (30, 42)),
        "clock_am.png": ("tex1_48x32_8eb1aba7c9360720_0.png", (42, 28)),
        "clock_pm.png": ("tex1_48x32_279f65e0c72ed734_0.png", (42, 28)),
    }
    for out_name, (src_name, sz) in digits.items():
        p = os.path.join(PACK, "Wii Menu", src_name)
        im = Image.open(p).convert("RGBA").resize(sz, Image.Resampling.LANCZOS)
        tint_alpha(im, lcd_rgb).save(os.path.join(UI_DIR, out_name), optimize=True)
    print("Imported real Wii 7-segment clock digits + AM/PM")


def import_grab_cursor():
    """Create 85x126 grabbed-fist cursor matching cursor_p1_shadow.png geometry."""
    fist_src = os.path.join(PACK, "Pointer", "tex1_64x64_739a84aef89eb236_2.png")
    badge_src = os.path.join(PACK, "Pointer", "tex1_64x64_2ece13b26442de5a_0.png")
    fist = Image.open(fist_src).convert("RGBA").resize((72, 72), Image.Resampling.LANCZOS)

    # Extract cyan/blue '1' badge cleanly from existing cursor_p1_hd or draw matching '1'
    W, H = 85, 126
    base = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    fx, fy = 6, 18
    base.alpha_composite(fist, (fx, fy))

    # Draw crisp blue '1' emblem on palm matching open pointer style
    dr = ImageDraw.Draw(base)
    dr.rectangle([40, 51, 46, 70], fill=(22, 152, 255, 255))
    dr.polygon([(35, 55), (43, 49), (43, 56), (35, 59)], fill=(22, 152, 255, 255))
    dr.rectangle([35, 67, 50, 71], fill=(22, 152, 255, 255))

    # Add soft drop shadow matching cursor_p1_shadow.png
    sh = Image.new("RGBA", (W, H), (24, 34, 48, 255))
    sh.putalpha(Image.fromarray((np.array(base.split()[3], dtype=np.float32) * 0.36).astype(np.uint8), mode="L"))
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    out.alpha_composite(sh.filter(ImageFilter.GaussianBlur(2.5)), (3, 4))
    out.alpha_composite(base, (0, 0))
    out.save(os.path.join(UI_DIR, "cursor_p1_grab.png"), optimize=True)
    print("Built authentic Wii grabbed-fist cursor cursor_p1_grab.png")


def three_slice_capsule(left_path: str, mid_path: str, right_path: str,
                        out_w: int, out_h: int,
                        tint_rgb=None, glow_rgb=None, pad: int = 8) -> Image.Image:
    """Assemble an authentic Wii pill directly from real 3-slice HD pack textures."""
    lc = Image.open(left_path).convert("RGBA")
    mc = Image.open(mid_path).convert("RGBA")
    rc = Image.open(right_path).convert("RGBA")

    ih = out_h - pad * 2
    lw = max(1, int(round(lc.width * (ih / lc.height))))
    rw = max(1, int(round(rc.width * (ih / rc.height))))
    iw = out_w - pad * 2
    mw = max(1, iw - lw - rw)

    lc_s = lc.resize((lw, ih), Image.Resampling.LANCZOS)
    mc_s = mc.resize((mw, ih), Image.Resampling.BILINEAR)
    rc_s = rc.resize((rw, ih), Image.Resampling.LANCZOS)

    pill = Image.new("RGBA", (iw, ih), (0, 0, 0, 0))
    pill.paste(lc_s, (0, 0))
    pill.paste(mc_s, (lw, 0))
    pill.paste(rc_s, (lw + mw, 0))

    if tint_rgb is not None:
        arr = np.array(pill, dtype=np.float32)
        # Brighten & subtly shift grayscale Wii pack cap toward target ice-white/blue tint
        luma = (0.299 * arr[..., 0] + 0.587 * arr[..., 1] + 0.114 * arr[..., 2]) / 255.0
        bright = 0.72 + 0.28 * luma
        for c in range(3):
            arr[..., c] = np.clip(tint_rgb[c] * bright, 0, 255)
        pill = Image.fromarray(arr.astype(np.uint8), mode="RGBA")

    canvas = Image.new("RGBA", (out_w, out_h), (0, 0, 0, 0))
    a_mask = pill.split()[3]
    if glow_rgb is not None:
        gm = dilate_mask(a_mask, max(2, pad - 2))
        g = Image.new("RGBA", (out_w, out_h), (*glow_rgb, 255))
        g_m = Image.new("L", (out_w, out_h), 0)
        g_m.paste(gm, (pad, pad))
        g.putalpha(Image.fromarray((np.array(g_m, dtype=np.float32) * 0.72).astype(np.uint8), mode="L"))
        canvas.alpha_composite(g.filter(ImageFilter.GaussianBlur(4.0)))

    sh = Image.new("RGBA", pill.size, (18, 24, 34, 255))
    sh.putalpha(Image.fromarray((np.array(a_mask, dtype=np.float32) * 0.42).astype(np.uint8), mode="L"))
    canvas.alpha_composite(sh.filter(ImageFilter.GaussianBlur(3.2)), (pad, pad + 3))
    canvas.alpha_composite(pill, (pad, pad))
    return canvas


def import_home_menu_assets():
    """Build 100% authentic Wii HOME Menu assets using real 3-sliced pack textures."""
    # 1. Dim scanline overlay (1280x720)
    scan = np.zeros((720, 1280, 4), dtype=np.uint8)
    scan[..., 0] = 10
    scan[..., 1] = 12
    scan[..., 2] = 16
    row_alpha = np.where((np.arange(720) % 4) < 2, 224, 198).astype(np.uint8)[:, None]
    scan[..., 3] = row_alpha
    Image.fromarray(scan, mode="RGBA").save(os.path.join(UI_DIR, "home_bg_scanlines.png"), optimize=True)

    # 2. Big HOME Menu capsules (430x144) from real 3-slice Home Menu textures
    l_big = os.path.join(PACK, "Home Menu/tex1_56x112_103aab14c3f59084_3.png")
    m_big = os.path.join(PACK, "Home Menu/tex1_8x112_cd749b990680fa73_3.png")
    r_big = os.path.join(PACK, "Home Menu/tex1_56x112_12fc976d79129782_3.png")
    three_slice_capsule(l_big, m_big, r_big, 430, 144, tint_rgb=(234, 243, 255), glow_rgb=None, pad=10).save(
        os.path.join(UI_DIR, "home_btn_big.png"), optimize=True
    )
    three_slice_capsule(l_big, m_big, r_big, 430, 144, tint_rgb=(242, 249, 255), glow_rgb=(54, 196, 255), pad=10).save(
        os.path.join(UI_DIR, "home_btn_big_hover.png"), optimize=True
    )

    # 3. Close pill (260x84) from real 3-slice Close textures + real blue House icon
    l_cls = os.path.join(PACK, "Home Menu/tex1_32x80_5137256e1786ee66_3.png")
    m_cls = os.path.join(PACK, "Home Menu/tex1_8x80_dcbd62f76ed4f301_3.png")
    r_cls = os.path.join(PACK, "Home Menu/tex1_32x80_b1ec4bfa42e829cd_3.png")
    house_icon = Image.open(os.path.join(PACK, "Home Menu/tex1_56x56_703bcc22f2ba7b2a_5.png")).convert("RGBA").resize(
        (46, 46), Image.Resampling.LANCZOS
    )
    for out_name, glow in [("home_btn_close.png", None), ("home_btn_close_hover.png", (54, 196, 255))]:
        im = three_slice_capsule(l_cls, m_cls, r_cls, 260, 84, tint_rgb=(238, 244, 252), glow_rgb=glow, pad=8)
        im.alpha_composite(house_icon, (18, (84 - 46) // 2))
        im.save(os.path.join(UI_DIR, out_name), optimize=True)

    # 4. Real HD Wii Remote composited + red Power dot
    wm_body = Image.open(os.path.join(PACK, "Home Menu/tex1_96x328_ee403ba69fd45406_3.png")).convert("RGBA")
    wm_btns = Image.open(os.path.join(PACK, "Home Menu/tex1_96x328_c301ccbd274cdf02_2.png")).convert("RGBA")
    wm_full = Image.alpha_composite(wm_body, wm_btns)
    crop_h = int(wm_full.height * 0.54)
    wm_crop = wm_full.crop((0, 0, wm_full.width, crop_h)).resize((104, 210), Image.Resampling.LANCZOS)
    # Composite subtle real red indicator onto Power circle at top-left
    pwr_dot = Image.open(os.path.join(PACK, "Mail/tex1_32x32_b7bd3ca2f7b59682_5.png")).convert("RGBA").resize(
        (13, 13), Image.Resampling.LANCZOS
    )
    wm_crop.alpha_composite(pwr_dot, (15, 11))
    wm_crop.save(os.path.join(UI_DIR, "home_wiimote.png"), optimize=True)

    # 5. Real P1..P4 sprites, Battery outline, Battery pip, and Rounded P1-P4 strip background
    p_srcs = {
        "home_p1.png": "Home Menu/tex1_48x24_68804bef73aac12f_0.png",
        "home_p2.png": "Home Menu/tex1_48x24_fde325331170c432_0.png",
        "home_p3.png": "Home Menu/tex1_48x24_022be454ae7b49c0_0.png",
        "home_p4.png": "Home Menu/tex1_48x24_44ee03c9f3a5d9fa_0.png",
    }
    for out_name, rel in p_srcs.items():
        pim = Image.open(os.path.join(PACK, rel)).convert("RGBA").resize((52, 26), Image.Resampling.LANCZOS)
        pim.save(os.path.join(UI_DIR, out_name), optimize=True)

    bat_out = Image.open(os.path.join(PACK, "Home Menu/tex1_48x24_dcbb9bc58922846d_0.png")).convert("RGBA")
    tint_alpha(bat_out, (204, 214, 230)).resize((54, 26), Image.Resampling.LANCZOS).save(
        os.path.join(UI_DIR, "home_bat_outline.png"), optimize=True
    )
    bat_pip = Image.open(os.path.join(PACK, "Home Menu/tex1_16x16_405e40c23c32e007_0.png")).convert("RGBA")
    tint_alpha(bat_pip, (230, 244, 255)).resize((8, 16), Image.Resampling.LANCZOS).save(
        os.path.join(UI_DIR, "home_bat_pip.png"), optimize=True
    )

    # Rounded P1|P2|P3|P4 pill background (688x42) using Mail rounded mask tex1_16x16_253a73108d29235a_0 + thin rim
    bar_w, bar_h = 688, 42
    pbar = Image.new("RGBA", (bar_w, bar_h), (0, 0, 0, 0))
    p_fill = Image.new("L", (bar_w, bar_h), 0)
    c_tl = Image.open(os.path.join(PACK, "Mail/tex1_16x16_253a73108d29235a_0.png")).convert("RGBA").split()[3].resize(
        (20, 20), Image.Resampling.LANCZOS
    )
    p_fill_d = ImageDraw.Draw(p_fill)
    p_fill_d.rectangle([20, 1, bar_w - 21, bar_h - 2], fill=255)
    p_fill_d.rectangle([1, 20, bar_w - 2, bar_h - 21], fill=255)
    # Place 4 outward-facing rounded corners cleanly
    p_fill.paste(c_tl, (1, 1))
    p_fill.paste(c_tl.transpose(Image.Transpose.FLIP_LEFT_RIGHT), (bar_w - 21, 1))
    p_fill.paste(c_tl.transpose(Image.Transpose.FLIP_TOP_BOTTOM), (1, bar_h - 21))
    p_fill.paste(c_tl.transpose(Image.Transpose.FLIP_LEFT_RIGHT).transpose(Image.Transpose.FLIP_TOP_BOTTOM), (bar_w - 21, bar_h - 21))
    body_bg = Image.new("RGBA", (bar_w, bar_h), (14, 16, 22, 255))
    body_bg.putalpha(Image.fromarray((np.array(p_fill, dtype=np.float32) * 0.94).astype(np.uint8), mode="L"))
    pbar.alpha_composite(body_bg)
    p_rim_a = np.clip(np.array(dilate_mask(p_fill, 1), dtype=np.float32) - np.array(p_fill, dtype=np.float32), 0, 255).astype(np.uint8)
    rim_img = Image.new("RGBA", (bar_w, bar_h), (168, 178, 194, 255))
    rim_img.putalpha(Image.fromarray(p_rim_a, mode="L"))
    pbar.alpha_composite(rim_img)
    vline = tint_alpha(Image.open(os.path.join(PACK, "Mail/tex1_8x8_93c9a5a0806f8539_0.png")).convert("RGBA"), (140, 150, 166)).resize(
        (2, bar_h - 8), Image.Resampling.BILINEAR
    )
    for col_i in range(1, 4):
        pbar.alpha_composite(vline, (col_i * (bar_w // 4), 4))
    pbar.save(os.path.join(UI_DIR, "home_pbar_bg.png"), optimize=True)
    print("Built 100% real-asset 3-sliced Wii HOME Menu pack")


def import_preview_tv_frame():
    """Seamless pure-black curved-CRT TV surround (1280x552) with 1020x476 transparent cutout."""
    W, H = 1280, 552
    iw, ih = 1020, 476
    ox, oy = (W - iw) // 2, (H - ih) // 2

    crt_inner = load_crt_mask(iw, ih)
    full_inner = Image.new("L", (W, H), 0)
    full_inner.paste(crt_inner, (ox, oy))

    # Subtle glossy dark graphite CRT rim (6px around cutout)
    rim_outer = dilate_mask(full_inner, 6).filter(ImageFilter.GaussianBlur(1.0))
    rim_a = np.clip(np.array(rim_outer, dtype=np.float32) - np.array(full_inner, dtype=np.float32), 0, 255).astype(np.uint8)
    rim = Image.new("RGBA", (W, H), (36, 40, 48, 255))
    rim.putalpha(Image.fromarray(rim_a, mode="L"))

    # Outer pure black TV surround (transparent inside cutout)
    black_a = (255.0 - np.array(full_inner, dtype=np.float32)).clip(0, 255).astype(np.uint8)
    surround = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    surround.putalpha(Image.fromarray(black_a, mode="L"))

    out = Image.alpha_composite(surround, rim)
    out.save(os.path.join(UI_DIR, "preview_tv_frame.png"), optimize=True)
    print("Built seamless pure-black curved-CRT preview_tv_frame.png (1280x552)")


def import_discs():
    """Import real HD Wii and GameCube discs with transparent center holes."""
    wii_disc_src = os.path.join(PACK, "Channels/Disc Channel/tex1_256x256_3f349df511fe1703_5.png")
    gc_disc_src = os.path.join(PACK, "Channels/Disc Channel/tex1_168x168_1d1a4788977090b9_5.png")

    def cut_disc(src_path, size, hole_r, out_name):
        im = Image.open(src_path).convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
        arr = np.array(im, dtype=np.float32)
        yy, xx = np.mgrid[0:size, 0:size]
        cx = cy = (size - 1) / 2.0
        dist = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
        hole_alpha = np.clip((dist - hole_r) * 1.5, 0.0, 1.0)
        outer_alpha = np.clip(((size * 0.49) - dist) * 1.5, 0.0, 1.0)
        arr[..., 3] = arr[..., 3] * hole_alpha * outer_alpha
        ang = np.arctan2(yy - cy, xx - cx)
        sheen = np.exp(-((ang + 0.8) ** 2) / 0.35) * 20.0 * np.clip((dist - hole_r * 1.4) / 20.0, 0.0, 1.0)
        arr[..., :3] = np.clip(arr[..., :3] + sheen[..., None], 0, 255)
        Image.fromarray(arr.astype(np.uint8), mode="RGBA").save(os.path.join(UI_DIR, out_name), optimize=True)

    cut_disc(wii_disc_src, 256, 20.0, "disc_spinner.png")
    cut_disc(gc_disc_src, 112, 9.0, "disc_gc_mini.png")
    print("Imported HD Wii & GameCube discs")


def import_sd_buttons():
    """Import real HD SD Card dock buttons (80x72)."""
    sd_idle = os.path.join(PACK, "Wii Menu/tex1_38x48_891a9fc81547c1b9_5.png")
    sd_hov = os.path.join(PACK, "Wii Menu/tex1_38x48_4c49e8df50ca3343_5.png")
    for src, out_name in [(sd_idle, "btn_sd_card.png"), (sd_hov, "btn_sd_card_hover.png")]:
        if not os.path.isfile(src):
            continue
        im = Image.open(src).convert("RGBA")
        im.thumbnail((52, 62), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (80, 72), (0, 0, 0, 0))
        sh = Image.new("RGBA", im.size, (30, 42, 60, 255))
        sh.putalpha(Image.fromarray((np.array(im.split()[3], dtype=np.float32) * 0.32).astype(np.uint8), mode="L"))
        px, py = (80 - im.width) // 2, (72 - im.height) // 2
        canvas.alpha_composite(sh.filter(ImageFilter.GaussianBlur(2.5)), (px + 1, py + 2))
        canvas.alpha_composite(im, (px, py))
        canvas.save(os.path.join(UI_DIR, out_name), optimize=True)
    print("Imported real HD SD Card buttons")


def import_options_cards():
    """Import real HD Wii Options & Data Management square cards with 2x supersampled bottom labels."""
    cards = [
        ("Settings/tex1_256x200_23ed8b3add6249b4_5.png", "opt_data_mgmt.png", "Data Management", (340, 266)),
        ("Settings/tex1_256x200_3494014ede6cfb3a_5.png", "opt_wii_settings.png", "Wii Settings", (340, 266)),
        ("Settings/tex1_256x200_e5bee546436a556c_5.png", "dm_card_channels.png", "Channels / Games", (320, 250)),
        ("Settings/tex1_256x200_2417f8fb14fd6bc7_5.png", "dm_card_savedata.png", "Save Data & Mii", (320, 250)),
        ("Settings/tex1_256x200_fb26099f711540ce_5.png", "dm_card_nand.png", "BYO-NAND", (320, 250)),
    ]
    font = load_font(36, bold=True)
    for rel, out_name, label, (W, H) in cards:
        src2 = Image.open(os.path.join(PACK, rel)).convert("RGBA").resize(
            (W * 2 - 32, H * 2 - 28), Image.Resampling.LANCZOS
        )
        canvas = Image.new("RGBA", (W * 2, H * 2), (0, 0, 0, 0))
        sh = Image.new("RGBA", src2.size, (26, 36, 52, 255))
        sh.putalpha(Image.fromarray((np.array(src2.split()[3], dtype=np.float32) * 0.28).astype(np.uint8), mode="L"))
        canvas.alpha_composite(sh.filter(ImageFilter.GaussianBlur(7.0)), (16, 20))
        canvas.alpha_composite(src2, (16, 10))
        dr = ImageDraw.Draw(canvas)
        bbox = dr.textbbox((0, 0), label, font=font)
        tw = bbox[2] - bbox[0]
        dr.text(((W * 2 - tw) // 2, int(H * 2 * 0.79)), label, font=font, fill=(88, 98, 114, 255))
        canvas.resize((W, H), Image.Resampling.LANCZOS).save(os.path.join(UI_DIR, out_name), optimize=True)
    print("Imported real Wii Options & Data Management square cards")


def nine_slice_card(src_im: Image.Image, out_w: int, out_h: int,
                    border: int = 36) -> Image.Image:
    """Scale a rounded HD Wii card via 9-slice so corners stay sharp and uniform."""
    sw, sh = src_im.size
    b = min(border, sw // 3, sh // 3)
    out = Image.new("RGBA", (out_w, out_h), (0, 0, 0, 0))
    mw = max(1, out_w - 2 * b)
    mh = max(1, out_h - 2 * b)

    # 4 corners
    out.paste(src_im.crop((0, 0, b, b)), (0, 0))
    out.paste(src_im.crop((sw - b, 0, sw, b)), (out_w - b, 0))
    out.paste(src_im.crop((0, sh - b, b, sh)), (0, out_h - b))
    out.paste(src_im.crop((sw - b, sh - b, sw, sh)), (out_w - b, out_h - b))
    # 4 edges + center
    out.paste(src_im.crop((b, 0, sw - b, b)).resize((mw, b), Image.Resampling.BILINEAR), (b, 0))
    out.paste(src_im.crop((b, sh - b, sw - b, sh)).resize((mw, b), Image.Resampling.BILINEAR), (b, out_h - b))
    out.paste(src_im.crop((0, b, b, sh - b)).resize((b, mh), Image.Resampling.BILINEAR), (0, b))
    out.paste(src_im.crop((sw - b, b, sw, sh - b)).resize((b, mh), Image.Resampling.BILINEAR), (out_w - b, b))
    out.paste(src_im.crop((b, b, sw - b, sh - b)).resize((mw, mh), Image.Resampling.BILINEAR), (b, b))
    return out


def three_slice_horiz(src_im: Image.Image, out_w: int, out_h: int, cap_px: int = 36) -> Image.Image:
    """Resize src_im to out_h height first, then 3-slice horizontally to out_w so corners & bevel never distort."""
    sh = max(1, int(round(src_im.width * (out_h / src_im.height))))
    s = src_im.resize((sh, out_h), Image.Resampling.LANCZOS)
    c = min(cap_px, sh // 3)
    mw = max(1, out_w - 2 * c)
    out = Image.new("RGBA", (out_w, out_h), (0, 0, 0, 0))
    out.paste(s.crop((0, 0, c, out_h)), (0, 0))
    out.paste(s.crop((c, 0, sh - c, out_h)).resize((mw, out_h), Image.Resampling.BILINEAR), (c, 0))
    out.paste(s.crop((sh - c, 0, sh, out_h)), (c + mw, 0))
    return out


def build_wii_dialogs_and_pills():
    """Assemble ALL Wii system dialogs, pills, headers, and Settings chrome directly from real HD slices."""
    # 1. Authentic Wii pure-white dialog card (960x380) via 9-slicing Mail/tex1_144x96_63f0c7c0b49bcccf_5.png
    raw_card = Image.open(os.path.join(PACK, "Mail/tex1_144x96_63f0c7c0b49bcccf_5.png")).convert("RGBA")
    card_s = nine_slice_card(raw_card, 940, 360, border=42)
    mask_d = card_s.split()[3]
    rim_d = dilate_mask(mask_d, 2)
    rim_a = np.clip(np.array(rim_d, dtype=np.float32) - np.array(mask_d, dtype=np.float32), 0, 255).astype(np.uint8)
    cyan_rim = Image.new("RGBA", card_s.size, (72, 196, 250, 255))
    cyan_rim.putalpha(Image.fromarray(rim_a, mode="L"))
    dlg = Image.new("RGBA", (960, 380), (0, 0, 0, 0))
    sh_d = Image.new("RGBA", card_s.size, (26, 36, 54, 255))
    sh_d.putalpha(Image.fromarray((np.array(mask_d, dtype=np.float32) * 0.22).astype(np.uint8), mode="L"))
    dlg.alpha_composite(sh_d.filter(ImageFilter.GaussianBlur(4.0)), (10, 12))
    dlg.alpha_composite(card_s, (10, 8))
    dlg.alpha_composite(cyan_rim, (10, 8))
    dlg.save(os.path.join(UI_DIR, "wii_dialog_box.png"), optimize=True)

    # 2. Authentic Wii System Pills (pill_white, pill_hover, pill_blue -> 480x120)
    # Built from REAL Home Menu glossy 3-slice textures + real cyan Wii outline
    l_cls = os.path.join(PACK, "Home Menu/tex1_32x80_5137256e1786ee66_3.png")
    m_cls = os.path.join(PACK, "Home Menu/tex1_8x80_dcbd62f76ed4f301_3.png")
    r_cls = os.path.join(PACK, "Home Menu/tex1_32x80_b1ec4bfa42e829cd_3.png")
    for out_name, tint, border_col, glow in [
        ("pill_white.png", (244, 248, 254), (72, 196, 250), None),
        ("pill_blue.png",  (222, 240, 255), (54, 188, 248), None),
        ("pill_hover.png", (234, 246, 255), (58, 198, 255), (58, 194, 255)),
    ]:
        p_im = three_slice_capsule(l_cls, m_cls, r_cls, 480, 120, tint_rgb=tint, glow_rgb=glow, pad=10)
        # Apply crisp 2px Wii sky-blue rim along outer alpha silhouette
        am = p_im.split()[3]
        inner_am = am.filter(ImageFilter.MinFilter(5))
        rim_mask = np.clip(np.array(am, dtype=np.float32) - np.array(inner_am, dtype=np.float32), 0, 255).astype(np.uint8)
        rim_layer = Image.new("RGBA", (480, 120), (*border_col, 255))
        rim_layer.putalpha(Image.fromarray((rim_mask * 0.90).astype(np.uint8), mode="L"))
        Image.alpha_composite(p_im, rim_layer).save(os.path.join(UI_DIR, out_name), optimize=True)

    # 3. Real Wii Toast Capsule (480x58) from same real HD cyan-rimmed pill + blue Mail orb
    toast_pill = Image.open(os.path.join(UI_DIR, "pill_white.png")).convert("RGBA").resize((480, 58), Image.Resampling.LANCZOS)
    orb = Image.open(os.path.join(PACK, "Mail/tex1_32x32_b7bd3ca2f7b59682_5.png")).convert("RGBA").resize((18, 18), Image.Resampling.LANCZOS)
    o_arr = np.array(orb, dtype=np.float32)
    blue_orb = np.zeros_like(o_arr)
    blue_orb[..., 0] = np.clip(o_arr[..., 2] * 0.65 + 24, 0, 255)
    blue_orb[..., 1] = np.clip(o_arr[..., 0] * 0.72 + 12, 0, 255)
    blue_orb[..., 2] = np.clip(o_arr[..., 0] * 0.98 + 20, 0, 255)
    blue_orb[..., 3] = o_arr[..., 3]
    toast_pill.alpha_composite(Image.fromarray(blue_orb.astype(np.uint8), mode="RGBA"), (22, 20))
    toast_pill.save(os.path.join(UI_DIR, "wii_toast_box.png"), optimize=True)

    # 4. Real Wii Settings Horizontal Bars (800x92), Folder Tab (460x68), & Dark Header/Footer Chrome
    s_idle = Image.open(os.path.join(PACK, "Settings/tex1_168x56_5eb9f59f94b66ebc_5.png")).convert("RGBA")
    s_hov = Image.open(os.path.join(PACK, "Settings/tex1_168x56_7423d34892b943b3_5.png")).convert("RGBA")
    s_dark = Image.open(os.path.join(PACK, "Settings/tex1_168x56_ccde099313b733fb_5.png")).convert("RGBA")
    s_tab = Image.open(os.path.join(PACK, "Settings/tex1_280x40_4af6912fdbf3086b_5.png")).convert("RGBA")

    three_slice_horiz(s_idle, 800, 92, cap_px=42).save(os.path.join(UI_DIR, "settings_bar_idle.png"), optimize=True)
    three_slice_horiz(s_hov, 800, 92, cap_px=42).save(os.path.join(UI_DIR, "settings_bar_hover.png"), optimize=True)
    three_slice_horiz(s_tab, 460, 72, cap_px=72).save(os.path.join(UI_DIR, "settings_hdr_tab.png"), optimize=True)
    s_dark_hdr = s_dark.crop((32, 0, s_dark.width - 32, s_dark.height)).resize((1280, 88), Image.Resampling.BILINEAR)
    s_dark_ftr = s_dark_hdr.transpose(Image.Transpose.FLIP_TOP_BOTTOM).resize((1280, 132), Image.Resampling.BILINEAR)
    s_dark_hdr.save(os.path.join(UI_DIR, "settings_dark_hdr.png"), optimize=True)
    s_dark_ftr.save(os.path.join(UI_DIR, "settings_dark_ftr.png"), optimize=True)

    # 5. Real Metallic Wii Header (1280x96) & Footer (1280x136) for Wii Options & Subscreens
    cyan_line = Image.open(os.path.join(PACK, "Wii Menu/tex1_256x64_6de8f68a84c8d2e6_0.png")).convert("RGBA")
    # Extract bottom flat cyan rim slice for crisp horizontal Wii accent border
    flat_cyan = cyan_line.crop((cyan_line.width - 64, 460, cyan_line.width, 476)).resize((1280, 4), Image.Resampling.BILINEAR)
    hdr_grad = np.zeros((96, 1280, 4), dtype=np.uint8)
    hy = np.linspace(234, 218, 92)[:, None]
    hdr_grad[:92, :, 0] = hy
    hdr_grad[:92, :, 1] = np.clip(hy + 4, 0, 255)
    hdr_grad[:92, :, 2] = np.clip(hy + 10, 0, 255)
    hdr_grad[:92, :, 3] = 255
    hdr_im = Image.fromarray(hdr_grad, mode="RGBA")
    hdr_im.alpha_composite(flat_cyan, (0, 88))
    hdr_im.save(os.path.join(UI_DIR, "wii_header_bar.png"), optimize=True)

    ftr_grad = np.zeros((136, 1280, 4), dtype=np.uint8)
    fy = np.linspace(214, 198, 132)[:, None]
    ftr_grad[4:, :, 0] = fy
    ftr_grad[4:, :, 1] = np.clip(fy + 5, 0, 255)
    ftr_grad[4:, :, 2] = np.clip(fy + 12, 0, 255)
    ftr_grad[4:, :, 3] = 255
    ftr_im = Image.fromarray(ftr_grad, mode="RGBA")
    ftr_im.alpha_composite(flat_cyan, (0, 0))
    ftr_im.save(os.path.join(UI_DIR, "wii_footer_bar.png"), optimize=True)

    # 6. Volume +/- buttons from real Wii Menu textures
    Image.open(os.path.join(PACK, "Wii Menu/tex1_80x80_4055fe3dbcf49db8_5.png")).convert("RGBA").resize(
        (72, 72), Image.Resampling.LANCZOS
    ).save(os.path.join(UI_DIR, "btn_plus.png"), optimize=True)
    Image.open(os.path.join(PACK, "Wii Menu/tex1_80x80_e3e46a4910c71c68_5.png")).convert("RGBA").resize(
        (72, 72), Image.Resampling.LANCZOS
    ).save(os.path.join(UI_DIR, "btn_minus.png"), optimize=True)

    print("Built 100% real-asset Wii dialogs, pills, headers, and Settings chrome")


def import_mail_cards():
    """Import ALL real HD Mail Board cards, sealed envelope card, buttons, and corkboard pushpin."""
    memo_src = os.path.join(PACK, "Mail/tex1_192x176_8c43bc2b16473718_5.png")
    if not os.path.isfile(memo_src):
        cands = glob.glob(os.path.join(PACK, "Mail/tex1_192x176_*8c43*.png"))
        if cands:
            memo_src = cands[0]
    if os.path.isfile(memo_src):
        im = Image.open(memo_src).convert("RGBA").resize((404, 424), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (420, 440), (0, 0, 0, 0))
        sh = Image.new("RGBA", (404, 424), (30, 40, 58, 255))
        sh.putalpha(Image.fromarray((np.array(im.split()[3], dtype=np.float32) * 0.25).astype(np.uint8), mode="L"))
        canvas.alpha_composite(sh.filter(ImageFilter.GaussianBlur(4.0)), (9, 10))
        canvas.alpha_composite(im, (8, 6))
        canvas.save(os.path.join(UI_DIR, "msg_memo_card.png"), optimize=True)

    # Real Message Envelope Card (740x86): 3-slice scaled height-matched Mail card + real Wii sealed envelope on left
    card_bg = three_slice_horiz(
        Image.open(os.path.join(PACK, "Mail/tex1_144x96_63f0c7c0b49bcccf_5.png")).convert("RGBA"),
        740, 86, cap_px=28
    )
    env_icon = Image.open(os.path.join(PACK, "Mail/tex1_144x96_980a0386a8fdc5b7_14.png")).convert("RGBA").resize(
        (78, 52), Image.Resampling.LANCZOS
    )
    card_bg.alpha_composite(env_icon, (18, 17))
    card_bg.save(os.path.join(UI_DIR, "msg_envelope_card.png"), optimize=True)

    # Real circular Message Board action buttons & red pushpin
    Image.open(os.path.join(PACK, "Mail/tex1_80x80_14d6559a13b4b179_5.png")).convert("RGBA").resize(
        (96, 96), Image.Resampling.LANCZOS
    ).save(os.path.join(UI_DIR, "msg_btn_wii.png"), optimize=True)
    Image.open(os.path.join(PACK, "Mail/tex1_64x64_8f465a467d02ae05_5.png")).convert("RGBA").resize(
        (80, 80), Image.Resampling.LANCZOS
    ).save(os.path.join(UI_DIR, "msg_btn_cal.png"), optimize=True)
    Image.open(os.path.join(PACK, "Mail/tex1_64x64_0ed5018c3cc471dd_5.png")).convert("RGBA").resize(
        (80, 80), Image.Resampling.LANCZOS
    ).save(os.path.join(UI_DIR, "msg_btn_memo.png"), optimize=True)
    Image.open(os.path.join(PACK, "Mail/tex1_32x32_b7bd3ca2f7b59682_5.png")).convert("RGBA").resize(
        (26, 26), Image.Resampling.LANCZOS
    ).save(os.path.join(UI_DIR, "msg_pin_red.png"), optimize=True)
    print("Imported real HD Mail cards, envelope, pushpin, and circular dock buttons")


def build_clean_banners_and_sprites():
    """Rebuild all 6 channel banners (768x396, curved-CRT masked) using real Wii HD art with zero clutter."""
    W, H = 768, 396
    crt_mask = load_crt_mask(W, H)

    # ---- Export 3 real Mii face sprites + 1 Homebrew animated wave strip ----
    mii_files = [
        "Channels/Mii Channel/tex1_48x56_055a5fa475504cc8_14.png",
        "Channels/Mii Channel/tex1_48x56_087f686bff3fa907_14.png",
        "Channels/Mii Channel/tex1_48x56_4c9ee4ccf35849ca_14.png",
    ]
    for i, rel in enumerate(mii_files):
        im = Image.open(os.path.join(PACK, rel)).convert("RGBA")
        im.thumbnail((96, 112), Image.Resampling.LANCZOS)
        im.save(os.path.join(UI_DIR, f"mii_face_{i}.png"), optimize=True)

    wave_im = Image.open(os.path.join(PACK, "Channels/The Homebrew Channel/tex1_256x16_a411a3bc402803f6_6.png")).convert("RGBA")
    wave_im.resize((512, 48), Image.Resampling.LANCZOS).save(os.path.join(UI_DIR, "hbc_wave.png"), optimize=True)

    # Helper: soft diagonal sky/white background at 2x
    def sky_bg(c_top, c_bot):
        arr = np.zeros((H, W, 4), dtype=np.uint8)
        t = np.linspace(0.0, 1.0, H)[:, None]
        for c in range(3):
            arr[..., c] = np.clip(c_top[c] * (1.0 - t) + c_bot[c] * t, 0, 255).astype(np.uint8)
        arr[..., 3] = 255
        return Image.fromarray(arr, mode="RGBA")

    def glass_gloss(im: Image.Image) -> Image.Image:
        overlay = np.zeros((H, W, 4), dtype=np.uint8)
        yy = np.linspace(1.0, 0.0, H)[:, None]
        gloss = np.clip((yy - 0.56) / 0.44, 0.0, 1.0) * 52.0
        overlay[..., 0] = 255
        overlay[..., 1] = 255
        overlay[..., 2] = 255
        overlay[..., 3] = gloss.astype(np.uint8)
        return Image.alpha_composite(im, Image.fromarray(overlay, mode="RGBA"))

    # 1. banner_disc.png — Pure Wii Disc Channel (real subtle curved wave + clean Disc Channel logo on right)
    disc_bg = sky_bg((252, 254, 255), (224, 240, 252))
    wave_d = Image.open(os.path.join(PACK, "Channels/Disc Channel/tex1_128x64_ee13670872ab0467_2.png")).convert("RGBA")
    wave_d = tint_alpha(wave_d, (214, 232, 248)).resize((W, H // 2), Image.Resampling.LANCZOS)
    disc_bg.alpha_composite(wave_d, (0, 0))
    # Subtle Wii Disc Channel text on right half at 2x
    hi = Image.new("RGBA", (W * 2, H * 2), (0, 0, 0, 0))
    dr = ImageDraw.Draw(hi)
    f_big = load_font(84, bold=True)
    f_sub = load_font(40, bold=False)
    dr.text((770, 310), "Disc Channel", font=f_big, fill=(136, 146, 162, 255))
    dr.text((774, 418), "Wii / GameCube", font=f_sub, fill=(154, 166, 184, 255))
    disc_bg = Image.alpha_composite(disc_bg, hi.resize((W, H), Image.Resampling.LANCZOS))
    disc_bg = glass_gloss(disc_bg)
    disc_bg.putalpha(crt_mask)
    disc_bg.save(os.path.join(UI_DIR, "banner_disc.png"), optimize=True)

    # 2. banner_mii.png — Real Wii Mii Channel (clean sky floor + real HD 'Mii' white logo)
    mii_bg = sky_bg((236, 246, 255), (196, 224, 250))
    # White Mii wordmark with glossy blue outline from real Wii texture
    mii_logo = Image.open(os.path.join(PACK, "Channels/Mii Channel/tex1_72x48_6bb9a14da95a2c13_0.png")).convert("RGBA")
    mii_logo = mii_logo.resize((220, 146), Image.Resampling.LANCZOS)
    mii_sh = tint_alpha(mii_logo, (48, 126, 206)).filter(ImageFilter.GaussianBlur(4.0))
    mii_bg.alpha_composite(mii_sh, ((W - 220) // 2, 48))
    mii_bg.alpha_composite(mii_logo, ((W - 220) // 2, 44))
    mii_bg = glass_gloss(mii_bg)
    mii_bg.putalpha(crt_mask)
    mii_bg.save(os.path.join(UI_DIR, "banner_mii.png"), optimize=True)

    # 3. banner_photo.png — Real Wii Corkboard + 3 HD Polaroids + Real Photo Channel Title
    cork = Image.open(os.path.join(PACK, "Channels/Photo Channel/tex1_128x128_1942bb07223f61a8_14.png")).convert("RGBA").resize((256, 256))
    photo_bg = Image.new("RGBA", (W, H), (222, 188, 146, 255))
    for cy in range(0, H, 256):
        for cx in range(0, W, 256):
            photo_bg.alpha_composite(cork, (cx, cy))
    # Subtle warm brighten so corkboard looks warm and legible
    warm = Image.new("RGBA", (W, H), (255, 245, 228, 42))
    photo_bg = Image.alpha_composite(photo_bg, warm)

    p_paths = [
        ("Channels/Photo Channel/tex1_68x48_414bb8feb5965aa5_14.png", (210, 152), (48, 54)),
        ("Channels/Photo Channel/tex1_71x52_f83b51daa2cf7f8e_14.png", (210, 152), (510, 44)),
        ("Channels/Photo Channel/tex1_73x55_032a23652dba9006_14.png", (200, 150), (280, 212)),
    ]
    for rel, sz, pos in p_paths:
        pol = Image.open(os.path.join(PACK, rel)).convert("RGBA").resize(sz, Image.Resampling.LANCZOS)
        photo_bg.alpha_composite(pol, pos)

    # Real HD Photo Channel title logo centered across lower-middle with subtle dark shadow
    p_logo = Image.open(os.path.join(PACK, "Channels/Photo Channel/tex1_457x61_6b53b45ee2cd329e_2.png")).convert("RGBA")
    p_logo = p_logo.resize((540, 72), Image.Resampling.LANCZOS)
    p_sh = tint_alpha(p_logo, (32, 22, 10)).filter(ImageFilter.GaussianBlur(3.5))
    photo_bg.alpha_composite(p_sh, ((W - 540) // 2 + 2, 166))
    photo_bg.alpha_composite(p_logo, ((W - 540) // 2, 162))
    photo_bg = glass_gloss(photo_bg)
    photo_bg.putalpha(crt_mask)
    photo_bg.save(os.path.join(UI_DIR, "banner_photo.png"), optimize=True)

    # 4. banner_library.png — Authentic Aqua Wave Channel
    lib_bg = sky_bg((18, 92, 148), (12, 54, 104))
    w1 = Image.open(os.path.join(PACK, "Channels/The Homebrew Channel/tex1_256x16_c8132d2bdea471dc_6.png")).convert("RGBA").resize((W, 74), Image.Resampling.LANCZOS)
    w2 = Image.open(os.path.join(PACK, "Channels/The Homebrew Channel/tex1_256x16_a411a3bc402803f6_6.png")).convert("RGBA").resize((W, 64), Image.Resampling.LANCZOS)
    lib_bg.alpha_composite(w1, (0, 260))
    lib_bg.alpha_composite(w2, (0, 286))
    hi = Image.new("RGBA", (W * 2, H * 2), (0, 0, 0, 0))
    dr = ImageDraw.Draw(hi)
    f_lib = load_font(104, bold=True)
    f_lib_sub = load_font(44, bold=False)
    tw = dr.textbbox((0, 0), "Game Library", font=f_lib)[2]
    dr.text(((W * 2 - tw) // 2, 210), "Game Library", font=f_lib, fill=(255, 255, 255, 255))
    sw = dr.textbbox((0, 0), "Wii & GameCube Launcher", font=f_lib_sub)[2]
    dr.text(((W * 2 - sw) // 2, 342), "Wii & GameCube Launcher", font=f_lib_sub, fill=(178, 232, 255, 240))
    lib_bg = Image.alpha_composite(lib_bg, hi.resize((W, H), Image.Resampling.LANCZOS))
    lib_bg = glass_gloss(lib_bg)
    lib_bg.putalpha(crt_mask)
    lib_bg.save(os.path.join(UI_DIR, "banner_library.png"), optimize=True)

    # 5. banner_wiimote.png — Clean White/Blue Wii Remote & Sensor Bar Channel
    wm_bg = sky_bg((248, 251, 255), (218, 235, 252))
    wm_body = Image.open(os.path.join(PACK, "Home Menu", "tex1_96x328_ee403ba69fd45406_3.png")).convert("RGBA")
    wm_btns = Image.open(os.path.join(PACK, "Home Menu", "tex1_96x328_c301ccbd274cdf02_2.png")).convert("RGBA")
    wm_full = Image.alpha_composite(wm_body, wm_btns)
    wm_small = wm_full.resize((96, 328), Image.Resampling.LANCZOS).rotate(-16, resample=Image.Resampling.BICUBIC, expand=True)
    wm_bg.alpha_composite(wm_small, (92, 28))
    hi = Image.new("RGBA", (W * 2, H * 2), (0, 0, 0, 0))
    dr = ImageDraw.Draw(hi)
    f_wm = load_font(86, bold=True)
    f_wms = load_font(42, bold=False)
    dr.text((540, 290), "Wiimote & Sync", font=f_wm, fill=(44, 72, 118, 255))
    dr.text((544, 404), "Bluetooth / IR Pointer", font=f_wms, fill=(84, 118, 162, 255))
    wm_bg = Image.alpha_composite(wm_bg, hi.resize((W, H), Image.Resampling.LANCZOS))
    wm_bg = glass_gloss(wm_bg)
    wm_bg.putalpha(crt_mask)
    wm_bg.save(os.path.join(UI_DIR, "banner_wiimote.png"), optimize=True)

    # 6. banner_nand.png — Real HD Wii U Menu logo + CafeOS vWii badge
    nand_bg = sky_bg((248, 252, 255), (224, 238, 252))
    wiiu_logo = Image.open(os.path.join(PACK, "Channels/Wii U Menu Channel/tex1_320x128_6b8956604d86ea80_5.png")).convert("RGBA")
    wiiu_logo = wiiu_logo.resize((440, 176), Image.Resampling.LANCZOS)
    nand_bg.alpha_composite(wiiu_logo, ((W - 440) // 2, 76))
    hi = Image.new("RGBA", (W * 2, H * 2), (0, 0, 0, 0))
    dr = ImageDraw.Draw(hi)
    f_ns = load_font(44, bold=True)
    txt = "CafeOS  /  BYO-NAND"
    tw = dr.textbbox((0, 0), txt, font=f_ns)[2]
    dr.text(((W * 2 - tw) // 2, 540), txt, font=f_ns, fill=(64, 108, 164, 255))
    nand_bg = Image.alpha_composite(nand_bg, hi.resize((W, H), Image.Resampling.LANCZOS))
    nand_bg = glass_gloss(nand_bg)
    nand_bg.putalpha(crt_mask)
    nand_bg.save(os.path.join(UI_DIR, "banner_nand.png"), optimize=True)
    print("Built all 6 clean curved-CRT channel banners + live sprite layers")


def main():
    os.makedirs(UI_DIR, exist_ok=True)
    make_crt_frames()
    import_clock_digits()
    import_grab_cursor()
    import_home_menu_assets()
    import_preview_tv_frame()
    import_discs()
    import_sd_buttons()
    import_options_cards()
    build_wii_dialogs_and_pills()
    import_mail_cards()
    build_clean_banners_and_sprites()
    total = sum(os.path.getsize(os.path.join(UI_DIR, f)) for f in os.listdir(UI_DIR) if f.endswith(".png"))
    count = sum(1 for f in os.listdir(UI_DIR) if f.endswith(".png"))
    print(f"Done! {count} PNGs in shell/assets/ui/ ({total / (1024*1024):.2f} MB)")


if __name__ == "__main__":
    main()
