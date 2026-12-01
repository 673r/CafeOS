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
    glass = np.clip((yg - 0.52) / 0.48, 0.0, 1.0) * 26.0
    base_silver = np.full((ih, iw, 4), (222, 226, 234, 255), dtype=np.float32)

    for idx, fname in enumerate(static_names):
        st_im = Image.open(os.path.join(PACK, "Wii Menu", fname)).convert("RGBA").resize(
            (iw, ih), Image.Resampling.LANCZOS
        )
        st_arr = np.array(st_im, dtype=np.float32)
        blended = np.clip(base_silver * 0.68 + st_arr * 0.32, 0, 255)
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


def make_glossy_capsule(w: int, h: int, top_rgb, mid_rgb, bot_rgb, border_rgb,
                        shadow_offset=(0, 5), glow_rgb=None) -> Image.Image:
    """2x supersampled puffy Frutiger Aero Wii HOME Menu capsule."""
    S = 2
    W, H = w * S, h * S
    pad = 16 * S
    cw, ch = W - pad * 2, H - pad * 2
    r = ch // 2

    mask = Image.new("L", (W, H), 0)
    md = ImageDraw.Draw(mask)
    md.rounded_rectangle([pad, pad, pad + cw - 1, pad + ch - 1], radius=r, fill=255)

    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))

    if glow_rgb is not None:
        gm = dilate_mask(mask, 8)
        g_img = Image.new("RGBA", (W, H), (*glow_rgb, 255))
        g_img.putalpha(Image.fromarray((np.array(gm, dtype=np.float32) * 0.85).astype(np.uint8), mode="L"))
        out.alpha_composite(g_img.filter(ImageFilter.GaussianBlur(7.0)))

    # Drop shadow
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    sh.putalpha(Image.fromarray((np.array(mask, dtype=np.float32) * 0.55).astype(np.uint8), mode="L"))
    out.alpha_composite(sh.filter(ImageFilter.GaussianBlur(5.0)), (shadow_offset[0] * S, shadow_offset[1] * S))

    # Body vertical gradient (ice-white top -> pale periwinkle-blue bottom)
    body_arr = np.zeros((H, W, 4), dtype=np.float32)
    for y in range(pad, pad + ch):
        t = (y - pad) / max(1, ch - 1)
        if t < 0.45:
            u = t / 0.45
            col = [top_rgb[i] * (1 - u) + mid_rgb[i] * u for i in range(3)]
        else:
            u = (t - 0.45) / 0.55
            col = [mid_rgb[i] * (1 - u) + bot_rgb[i] * u for i in range(3)]
        body_arr[y, :, 0] = col[0]
        body_arr[y, :, 1] = col[1]
        body_arr[y, :, 2] = col[2]
        body_arr[y, :, 3] = 255.0
    body = Image.fromarray(body_arr.astype(np.uint8), mode="RGBA")
    body.putalpha(mask)

    # Top puffy specular dome highlight (upper 44% of pill)
    hi_mask = Image.new("L", (W, H), 0)
    hd = ImageDraw.Draw(hi_mask)
    inset = 8 * S
    hd.rounded_rectangle(
        [pad + inset, pad + 3 * S, pad + cw - inset - 1, pad + int(ch * 0.46)],
        radius=(int(ch * 0.46) - 3 * S) // 2,
        fill=255,
    )
    hi_arr = np.zeros((H, W, 4), dtype=np.uint8)
    hi_arr[..., 0] = 255
    hi_arr[..., 1] = 255
    hi_arr[..., 2] = 255
    y_norm = np.clip(1.0 - (np.arange(H)[:, None] - (pad + 3 * S)) / max(1.0, ch * 0.43), 0.0, 1.0)
    hi_a = (np.array(hi_mask, dtype=np.float32) * (0.35 + 0.45 * y_norm)).astype(np.uint8)
    hi_arr[..., 3] = hi_a
    hi_img = Image.fromarray(hi_arr, mode="RGBA").filter(ImageFilter.GaussianBlur(1.5))

    body = Image.alpha_composite(body, hi_img)

    # Crisp outer rim stroke
    b_outer = dilate_mask(mask, 2)
    b_a = np.clip(np.array(b_outer, dtype=np.float32) - np.array(mask, dtype=np.float32), 0, 255).astype(np.uint8)
    rim = Image.new("RGBA", (W, H), (*border_rgb, 255))
    rim.putalpha(Image.fromarray(b_a, mode="L"))

    out = Image.alpha_composite(out, body)
    out = Image.alpha_composite(out, rim)
    return out.resize((w, h), Image.Resampling.LANCZOS)


def import_home_menu_assets():
    """Build 100% authentic Wii HOME Menu assets matching user's screenshot."""
    # 1. Dim scanline overlay (1280x720)
    scan = np.zeros((720, 1280, 4), dtype=np.uint8)
    scan[..., 0] = 10
    scan[..., 1] = 12
    scan[..., 2] = 16
    # Subtle 3px scanlines just like Wii HOME Menu
    row_alpha = np.where((np.arange(720) % 4) < 2, 224, 198).astype(np.uint8)[:, None]
    scan[..., 3] = row_alpha
    Image.fromarray(scan, mode="RGBA").save(os.path.join(UI_DIR, "home_bg_scanlines.png"), optimize=True)

    # 2. Puffy white/ice-blue big HOME capsules (430x144 incl glow padding -> drawn at 430x144)
    big_idle = make_glossy_capsule(
        430, 144,
        top_rgb=(250, 253, 255),
        mid_rgb=(226, 236, 250),
        bot_rgb=(204, 220, 244),
        border_rgb=(172, 186, 210),
        glow_rgb=None,
    )
    big_hover = make_glossy_capsule(
        430, 144,
        top_rgb=(255, 255, 255),
        mid_rgb=(234, 245, 255),
        bot_rgb=(210, 232, 255),
        border_rgb=(64, 198, 255),
        glow_rgb=(54, 196, 255),
    )
    big_idle.save(os.path.join(UI_DIR, "home_btn_big.png"), optimize=True)
    big_hover.save(os.path.join(UI_DIR, "home_btn_big_hover.png"), optimize=True)

    # 3. Close pill with blue circular House icon on left (260x84 incl glow padding)
    house_icon = Image.open(os.path.join(PACK, "Home Menu", "tex1_56x56_703bcc22f2ba7b2a_5.png")).convert("RGBA")
    house_icon = house_icon.resize((46, 46), Image.Resampling.LANCZOS)

    close_idle = make_glossy_capsule(
        260, 84,
        top_rgb=(252, 254, 255),
        mid_rgb=(234, 240, 248),
        bot_rgb=(212, 222, 236),
        border_rgb=(176, 186, 204),
        shadow_offset=(0, 3),
        glow_rgb=None,
    )
    close_idle.alpha_composite(house_icon, (20, (84 - 46) // 2))
    close_idle.save(os.path.join(UI_DIR, "home_btn_close.png"), optimize=True)

    close_hover = make_glossy_capsule(
        260, 84,
        top_rgb=(255, 255, 255),
        mid_rgb=(238, 246, 255),
        bot_rgb=(214, 234, 255),
        border_rgb=(64, 198, 255),
        shadow_offset=(0, 3),
        glow_rgb=(54, 196, 255),
    )
    close_hover.alpha_composite(house_icon, (20, (84 - 46) // 2))
    close_hover.save(os.path.join(UI_DIR, "home_btn_close_hover.png"), optimize=True)

    # 4. Real HD Wii Remote composited (body + buttons) cropped cleanly for bottom-left HOME dock
    wm_body = Image.open(os.path.join(PACK, "Home Menu", "tex1_96x328_ee403ba69fd45406_3.png")).convert("RGBA")
    wm_btns = Image.open(os.path.join(PACK, "Home Menu", "tex1_96x328_c301ccbd274cdf02_2.png")).convert("RGBA")
    wm_full = Image.alpha_composite(wm_body, wm_btns)
    # Crop top 58% showing Power button, D-pad, A button (looks identical to Wii HOME Menu)
    crop_h = int(wm_full.height * 0.54)
    wm_crop = wm_full.crop((0, 0, wm_full.width, crop_h)).resize((104, 210), Image.Resampling.LANCZOS)
    wm_crop.save(os.path.join(UI_DIR, "home_wiimote.png"), optimize=True)

    # 5. Battery outline & single battery pip
    bat_out = Image.open(os.path.join(PACK, "Home Menu", "tex1_48x24_dcbb9bc58922846d_0.png")).convert("RGBA")
    bat_out = tint_alpha(bat_out, (195, 206, 224)).resize((54, 26), Image.Resampling.LANCZOS)
    bat_out.save(os.path.join(UI_DIR, "home_bat_outline.png"), optimize=True)

    bat_pip = Image.open(os.path.join(PACK, "Home Menu", "tex1_16x16_405e40c23c32e007_0.png")).convert("RGBA")
    bat_pip = tint_alpha(bat_pip, (230, 244, 255)).resize((8, 16), Image.Resampling.LANCZOS)
    bat_pip.save(os.path.join(UI_DIR, "home_bat_pip.png"), optimize=True)
    print("Built 1:1 authentic Wii HOME Menu assets")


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
    """Import real HD Wii Options glossy square cards: Data Management & Wii Settings."""
    pairs = [
        ("Settings/tex1_256x200_23ed8b3add6249b4_5.png", "opt_data_mgmt.png", "Data Management"),
        ("Settings/tex1_256x200_3494014ede6cfb3a_5.png", "opt_wii_settings.png", "Wii Settings"),
    ]
    W, H = 340, 266
    font = load_font(38, bold=True)
    for rel, out_name, label in pairs:
        src = Image.open(os.path.join(PACK, rel)).convert("RGBA").resize((324, 252), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (W * 2, H * 2), (0, 0, 0, 0))
        src2 = src.resize((648, 504), Image.Resampling.LANCZOS)
        sh = Image.new("RGBA", src2.size, (26, 36, 52, 255))
        sh.putalpha(Image.fromarray((np.array(src2.split()[3], dtype=np.float32) * 0.30).astype(np.uint8), mode="L"))
        canvas.alpha_composite(sh.filter(ImageFilter.GaussianBlur(7.0)), (16, 20))
        canvas.alpha_composite(src2, (16, 10))
        # Draw clean Wii label in the bottom white strip (around y=84% of card)
        dr = ImageDraw.Draw(canvas)
        bbox = dr.textbbox((0, 0), label, font=font)
        tw = bbox[2] - bbox[0]
        dr.text(((W * 2 - tw) // 2, 424), label, font=font, fill=(92, 102, 118, 255))
        canvas.resize((W, H), Image.Resampling.LANCZOS).save(os.path.join(UI_DIR, out_name), optimize=True)
    print("Imported real Wii Options square cards")


def import_mail_cards():
    """Import real HD Wii Memo Card (420x440)."""
    memo_src = os.path.join(PACK, "Mail/tex1_192x176_8c43bc2b16473_0.png")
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
    print("Imported real HD msg_memo_card.png")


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
    import_mail_cards()
    build_clean_banners_and_sprites()
    total = sum(os.path.getsize(os.path.join(UI_DIR, f)) for f in os.listdir(UI_DIR) if f.endswith(".png"))
    count = sum(1 for f in os.listdir(UI_DIR) if f.endswith(".png"))
    print(f"Done! {count} PNGs in shell/assets/ui/ ({total / (1024*1024):.2f} MB)")


if __name__ == "__main__":
    main()
