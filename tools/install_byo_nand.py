#!/usr/bin/env python3
"""
Clean-room BYO-NAND & Dolphin 4K Texture Pack staging tool for CafeOS.

Assembles a spec-compliant Nintendo Wii NAND directory tree from user-supplied
decrypted NUSGet title directories and deduplicates a Dolphin custom texture
pack without committing any Nintendo binaries into the CafeOS repository.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import glob
import hashlib
import os
import re
import shutil
import struct
import sys


SYSTEM_MENU_TID = 0x0000000100000002
REGION_PROFILES = {
    514: {
        "label": "4.3E (PAL/EUR English)",
        "area": b"EUR",
        "model": b"RVL-001(EUR)",
        "code": b"LEH",
        "video": b"PAL",
        "game": b"EU",
        "sadr": 0x6E,
        "lng": 1,
    },
    513: {
        "label": "4.3U (USA/NTSC English)",
        "area": b"USA",
        "model": b"RVL-001(USA)",
        "code": b"LU",
        "video": b"NTSC",
        "game": b"US",
        "sadr": 0x31,
        "lng": 1,
    },
    518: {
        "label": "4.3K (KOR/NTSC Korean)",
        "area": b"KOR",
        "model": b"RVL-001(KOR)",
        "code": b"LKM",
        "video": b"NTSC",
        "game": b"KR",
        "sadr": 0x88,
        "lng": 9,
    },
}


def encode_setting_txt(profile: dict) -> bytes:
    """Encode and XOR-obfuscate 256-byte Wii setting.txt using Nintendo's PRNG."""
    plaintext = (
        b"AREA=" + profile["area"] + b"\r\n"
        b"MODEL=" + profile["model"] + b"\r\n"
        b"DVD=0\r\n"
        b"MPCH=0x7FFE\r\n"
        b"CODE=" + profile["code"] + b"\r\n"
        b"SERNO=123456789\r\n"
        b"VIDEO=" + profile["video"] + b"\r\n"
        b"GAME=" + profile["game"] + b"\r\n"
    )
    if len(plaintext) >= 256:
        raise ValueError(f"setting.txt plaintext too long: {len(plaintext)} bytes")
    buf = bytearray(plaintext.ljust(256, b"\x00"))
    key = 0x73B5DBFA
    for i in range(256):
        buf[i] ^= key & 0xFF
        key = ((key << 1) | (key >> 31)) & 0xFFFFFFFF
    return bytes(buf)


def encode_sysconf(profile: dict) -> bytes:
    """Build a valid 16KB SCv0 SYSCONF configured for the selected Wii region + 16:9 480p."""
    entries = []

    def add_entry(name: str, ptype: int, payload: bytes):
        nb = name.encode("ascii")
        hdr = bytes([(ptype << 5) | (len(nb) - 1)]) + nb
        if ptype == 1:  # big array
            body = struct.pack(">H", len(payload) - 1) + payload
        elif ptype == 2:  # small array
            body = bytes([len(payload) - 1]) + payload
        else:
            body = payload
        entries.append(hdr + body)

    # BT.DINF: 4 dummy paired Wii Remotes + 1 Balance Board slot (0x461 bytes)
    bt_dinf = bytearray(0x461)
    bt_dinf[0] = 4
    for i in range(4):
        base = 1 + i * 70
        bt_dinf[base : base + 6] = bytes([0x00, 0x00, 0x79, 0x19, 0x02, i])
        bt_dinf[base + 6 : base + 23] = b"Nintendo RVL-CNT-01"
    add_entry("BT.DINF", 1, bytes(bt_dinf))
    add_entry("BT.SENS", 5, struct.pack(">I", 2))

    # IPL.NIK: 22-byte small array (10 UTF-16BE chars + uint16_be length)
    nick = "CafeOS".encode("utf-16-be")
    ipl_nik = nick.ljust(20, b"\x00") + struct.pack(">H", 6)
    add_entry("IPL.NIK", 2, ipl_nik)

    add_entry("IPL.AR", 3, b"\x01")   # 1 = 16:9 Widescreen
    add_entry("BT.BAR", 3, b"\x00")   # 0 = Below TV / Above TV default
    add_entry("IPL.SSV", 3, b"\x01")  # 1 = Screen burn-in reduction ON
    add_entry("IPL.LNG", 3, bytes([profile["lng"]]))
    add_entry("IPL.E60", 3, b"\x01")  # 1 = 60Hz PAL60
    add_entry("IPL.PGS", 3, b"\x01")  # 1 = Progressive 480p

    # IPL.IDL: 2-byte small array (standby off, slot light dim)
    add_entry("IPL.IDL", 2, b"\x00\x01")

    # IPL.SADR: 4104-byte big array (first byte = Wii country code)
    ipl_sadr = bytearray(0x1008)
    ipl_sadr[0] = profile["sadr"]
    add_entry("IPL.SADR", 1, bytes(ipl_sadr))

    add_entry("IPL.CB", 5, struct.pack(">I", 0))
    add_entry("BT.SPKV", 3, b"\x58")
    add_entry("IPL.PC", 2, b"\x00" * 0x4A)
    add_entry("NET.CTPC", 5, struct.pack(">I", 0))
    add_entry("WWW.RST", 7, b"\x00")
    add_entry("BT.CDIF", 1, b"\x00" * 0x201)
    add_entry("IPL.INC", 5, struct.pack(">I", 5))
    add_entry("IPL.FRC", 5, struct.pack(">I", 0x2B))
    add_entry("IPL.CD", 7, b"\x01")
    add_entry("IPL.CD2", 7, b"\x01")
    add_entry("IPL.EULA", 7, b"\x01")

    cnt = len(entries)
    cur_off = 6 + 2 * (cnt + 1)
    offsets = []
    blob = bytearray()
    for ent in entries:
        offsets.append(cur_off)
        blob.extend(ent)
        cur_off += len(ent)
    offsets.append(cur_off)  # end sentinel

    out = bytearray(0x4000)
    out[0:4] = b"SCv0"
    struct.pack_into(">H", out, 4, cnt)
    for i, off in enumerate(offsets):
        struct.pack_into(">H", out, 6 + 2 * i, off)
    data_start = 6 + 2 * (cnt + 1)
    if data_start + len(blob) > 0x3FFC:
        raise ValueError("SYSCONF overflow")
    out[data_start : data_start + len(blob)] = blob
    out[0x3FFC:0x4000] = b"SCed"
    return bytes(out)


def find_title_dirs(nus_dir: str):
    """Discover decrypted NUSGet <tid>/<ver> directories, selecting one best version per TID."""
    if not os.path.isdir(nus_dir):
        raise FileNotFoundError(f"NUSGet directory not found: {nus_dir}")

    by_tid = {}
    for tid_name in sorted(os.listdir(nus_dir)):
        tdir = os.path.join(nus_dir, tid_name)
        if not os.path.isdir(tdir):
            continue
        for ver_name in sorted(os.listdir(tdir)):
            vdir = os.path.join(tdir, ver_name)
            if not os.path.isdir(vdir):
                continue
            tmds = sorted(glob.glob(os.path.join(vdir, "tmd.*")))
            tik = os.path.join(vdir, "tik")
            if not tmds or not os.path.isfile(tik):
                continue
            tmd_path = tmds[0]
            with open(tmd_path, "rb") as fp:
                tmd_data = fp.read()
            with open(tik, "rb") as fp:
                tik_data = fp.read()
            if len(tmd_data) < 0x1E4:
                raise ValueError(f"Invalid/truncated TMD: {tmd_path}")
            tid = struct.unpack(">Q", tmd_data[0x18C:0x194])[0]
            tver = struct.unpack(">H", tmd_data[0x1DC:0x1DE])[0]
            by_tid.setdefault(tid, []).append((tver, tid, tmd_data, tik_data, vdir, None))
    return by_tid


def load_wad_title(wad_path: str):
    """Decrypt a user-supplied Wii WAD cleanly using libWiiPy without storing keys in repo."""
    if not os.path.isfile(wad_path):
        raise FileNotFoundError(f"WAD file not found: {wad_path}")
    try:
        import libWiiPy  # type: ignore
    except ImportError as exc:
        raise RuntimeError(
            f"libWiiPy is required to unpack {wad_path}. Run inside a venv with `pip install libWiiPy`."
        ) from exc

    with open(wad_path, "rb") as fp:
        wad_bytes = fp.read()

    t = libWiiPy.title.Title()
    t.load_wad(wad_bytes)
    tmd_data = t.tmd.dump()
    tik_data = t.ticket.dump()
    cert_data = t.wad.get_cert_data() if hasattr(t, "wad") else b""
    tid = struct.unpack(">Q", tmd_data[0x18C:0x194])[0]
    tver = struct.unpack(">H", tmd_data[0x1DC:0x1DE])[0]
    num_contents = struct.unpack(">H", tmd_data[0x1DE:0x1E0])[0]
    dec_contents = {}
    for i in range(num_contents):
        off = 0x1E4 + i * 36
        cid, _idx, _ctype, size = struct.unpack(">IHHQ", tmd_data[off : off + 16])
        raw = t.get_content_by_index(i)[:size]
        dec_contents[cid] = raw
    return (tver, tid, tmd_data, tik_data, None, dec_contents), cert_data


def select_titles(nus_dir: str, wad_paths: list):
    """Merge NUSGet and WAD titles and select one version per TID."""
    by_tid = find_title_dirs(nus_dir)
    cert_chain = b""

    for wad_path in wad_paths or []:
        entry, wad_cert = load_wad_title(wad_path)
        if len(wad_cert) >= 2560 and not cert_chain:
            cert_chain = wad_cert[:2560]
        by_tid.setdefault(entry[1], []).append(entry)

    found = []
    for tid, candidates in by_tid.items():
        if tid == SYSTEM_MENU_TID:
            # Prefer English 4.3E (v514), then English 4.3U (v513), else highest version
            def sm_rank(c):
                ver = c[0]
                if ver == 514:
                    return (2, ver)
                if ver == 513:
                    return (1, ver)
                return (0, ver)
            chosen = max(candidates, key=sm_rank)
        else:
            chosen = max(candidates, key=lambda c: c[0])
        found.append(chosen)

    # Sort so System Menu 0000000100000002 is always first (UID 0x00001000)
    found.sort(key=lambda item: (0 if item[1] == SYSTEM_MENU_TID else 1, item[1]))
    return found, cert_chain


def find_app_file(vdir: str, cid: int) -> str:
    """Locate <CID>.app (case-insensitive hex) inside a NUSGet title directory."""
    for name in (f"{cid:08X}.app", f"{cid:08x}.app"):
        candidate = os.path.join(vdir, name)
        if os.path.isfile(candidate):
            return candidate
    raise FileNotFoundError(f"Missing content {cid:08X}.app in {vdir}")


def build_nand(nus_dir: str, out_nand: str, wad_paths: list = None) -> None:
    """Assemble clean Wii NAND filesystem tree in out_nand."""
    if os.path.exists(out_nand):
        shutil.rmtree(out_nand)

    required_dirs = [
        "import",
        "meta",
        "shared1",
        os.path.join("shared2", "ec"),
        os.path.join("shared2", "menu", "FaceLib"),
        os.path.join("shared2", "sys", "net", "02"),
        os.path.join("shared2", "title"),
        os.path.join("shared2", "wc24", "mbox"),
        "sys",
        "ticket",
        "title",
        "tmp",
    ]
    for rel in required_dirs:
        os.makedirs(os.path.join(out_nand, rel), exist_ok=True)

    titles, cert_chain = select_titles(nus_dir, wad_paths or [])
    sm_matches = [t for t in titles if t[1] == SYSTEM_MENU_TID]
    if not sm_matches:
        raise RuntimeError(
            f"System Menu ({SYSTEM_MENU_TID:016x}) not found in {nus_dir}"
        )
    sm_ver = sm_matches[0][0]
    profile = REGION_PROFILES.get(sm_ver, REGION_PROFILES[514])
    print(f"[BYO-NAND] Selected System Menu v{sm_ver}: {profile['label']}")
    if sm_ver == 518:
        print(
            "[BYO-NAND] NOTE: System Menu v518 (4.3K Korean) selected; "
            "download v514 (4.3E) or v513 (4.3U) in NUSGet for English."
        )

    if cert_chain:
        with open(os.path.join(out_nand, "sys", "cert.sys"), "wb") as fp:
            fp.write(cert_chain)
        print(f"[BYO-NAND] Installed sys/cert.sys ({len(cert_chain)} bytes)")

    shared_by_sha = {}
    shared_entries = []  # list of (name_str, sha_bytes)
    uid_entries = []  # list of (tid_int, uid_int)
    next_uid = 0x00001000
    private_count = 0
    total_bytes = 0

    for tver, tid, tmd_data, tik_data, vdir, mem_contents in titles:
        src_tag = "WAD" if mem_contents is not None else "NUS"
        print(f"  + {tid:016x} v{tver} ({src_tag})")
        tid_hi = f"{(tid >> 32):08x}"
        tid_lo = f"{(tid & 0xFFFFFFFF):08x}"
        num_contents = struct.unpack(">H", tmd_data[0x1DE:0x1E0])[0]
        expected_min_len = 0x1E4 + num_contents * 36
        if len(tmd_data) < expected_min_len:
            raise ValueError(f"Truncated TMD records for {tid:016x}")

        content_dir = os.path.join(out_nand, "title", tid_hi, tid_lo, "content")
        data_dir = os.path.join(out_nand, "title", tid_hi, tid_lo, "data")
        ticket_dir = os.path.join(out_nand, "ticket", tid_hi)
        os.makedirs(content_dir, exist_ok=True)
        os.makedirs(data_dir, exist_ok=True)
        os.makedirs(ticket_dir, exist_ok=True)

        with open(os.path.join(content_dir, "title.tmd"), "wb") as fp:
            fp.write(tmd_data)
        with open(os.path.join(ticket_dir, f"{tid_lo}.tik"), "wb") as fp:
            fp.write(tik_data)

        for i in range(num_contents):
            off = 0x1E4 + i * 36
            cid, _idx, ctype, size = struct.unpack(">IHHQ", tmd_data[off : off + 16])
            sha = tmd_data[off + 16 : off + 36]
            if mem_contents is not None:
                raw = mem_contents[cid]
                app_label = f"WAD:{tid:016x}/{cid:08x}"
            else:
                app_path = find_app_file(vdir, cid)
                with open(app_path, "rb") as fp:
                    raw = fp.read()
                app_label = app_path
            if len(raw) < size:
                raise ValueError(
                    f"Short content {app_label}: got {len(raw)} bytes, expected >= {size}"
                )
            content = raw[:size]
            actual_sha = hashlib.sha1(content).digest()
            if actual_sha != sha:
                raise ValueError(
                    f"SHA-1 mismatch for {app_label} (expected {sha.hex()}, got {actual_sha.hex()})"
                )

            if (ctype & 0x8000) != 0:
                if sha not in shared_by_sha:
                    shared_name = f"{len(shared_entries):08x}"
                    shared_by_sha[sha] = shared_name
                    shared_entries.append((shared_name, sha))
                    out_app = os.path.join(out_nand, "shared1", f"{shared_name}.app")
                    with open(out_app, "wb") as out_fp:
                        out_fp.write(content)
                    total_bytes += len(content)
            else:
                out_app = os.path.join(content_dir, f"{cid:08x}.app")
                with open(out_app, "wb") as out_fp:
                    out_fp.write(content)
                private_count += 1
                total_bytes += len(content)

        uid_entries.append((tid, next_uid))
        next_uid += 1

    # /shared1/content.map: 28-byte entries (8-byte ASCII hex ID + 20-byte SHA-1)
    content_map_path = os.path.join(out_nand, "shared1", "content.map")
    with open(content_map_path, "wb") as fp:
        for shared_name, sha in shared_entries:
            fp.write(shared_name.encode("ascii") + sha)

    # /sys/uid.sys: 12-byte big-endian entries (uint64 title_id + uint32 uid)
    uid_sys_path = os.path.join(out_nand, "sys", "uid.sys")
    with open(uid_sys_path, "wb") as fp:
        for tid, uid in uid_entries:
            fp.write(struct.pack(">QI", tid, uid))

    # /title/00000001/00000002/data/setting.txt: XOR-encrypted console metadata
    setting_path = os.path.join(
        out_nand, "title", "00000001", "00000002", "data", "setting.txt"
    )
    with open(setting_path, "wb") as fp:
        fp.write(encode_setting_txt(profile))

    # /shared2/sys/SYSCONF: 16KB SCv0 region-matched / 16:9 / 480p / 60Hz config
    sysconf_path = os.path.join(out_nand, "shared2", "sys", "SYSCONF")
    with open(sysconf_path, "wb") as fp:
        fp.write(encode_sysconf(profile))

    print(
        f"[BYO-NAND] Installed {len(titles)} titles | "
        f"private={private_count} shared={len(shared_entries)} | "
        f"size={total_bytes / (1024 * 1024):.1f} MB -> {out_nand}"
    )


def _process_one_texture(task):
    src, dst, fname, max_scale, max_dim, raw_textures = task
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    orig_disk = os.path.getsize(src)
    if raw_textures:
        shutil.copy2(src, dst)
        return orig_disk, orig_disk, 0, 0, False

    from PIL import Image  # type: ignore

    m = re.match(r"tex1_(\d+)x(\d+)_", fname)
    with Image.open(src) as im:
        w, h = im.size
        orig_rgba = w * h * 4
        if m:
            nw, nh = int(m.group(1)), int(m.group(2))
            tw = min(w, nw * max_scale)
            th = min(h, nh * max_scale)
            cap = 1024 if max(nw, nh) >= 512 else max_dim
        else:
            tw, th = w, h
            cap = 1024 if max(w, h) >= 2048 else max_dim
        if max(tw, th) > cap:
            ratio = float(cap) / float(max(tw, th))
            tw = max(1, int(round(tw * ratio)))
            th = max(1, int(round(th * ratio)))

        if tw < w or th < h:
            if im.mode not in ("RGBA", "RGB", "LA", "L"):
                im = im.convert("RGBA")
            resized = im.resize((tw, th), Image.Resampling.LANCZOS)
            resized.save(dst, format="PNG", compress_level=1)
            opt_rgba = tw * th * 4
            opt_disk = os.path.getsize(dst)
            return orig_disk, opt_disk, orig_rgba, opt_rgba, True
        else:
            shutil.copy2(src, dst)
            return orig_disk, orig_disk, orig_rgba, orig_rgba, False


def stage_textures(
    textures_dir: str,
    out_textures: str,
    max_scale: int = 3,
    max_dim: int = 768,
    raw_textures: bool = False,
) -> None:
    """Deduplicate and VRAM/decode-optimize Dolphin HD texture pack (EUROPE first, then USA)."""
    if not os.path.isdir(textures_dir):
        print(f"[BYO-NAND] Texture pack not found, skipping: {textures_dir}")
        return

    if not raw_textures:
        try:
            import PIL  # noqa: F401
        except ImportError:
            print("[BYO-NAND] WARN: Pillow not found; falling back to raw texture copies.")
            raw_textures = True

    if os.path.exists(out_textures):
        shutil.rmtree(out_textures)
    os.makedirs(out_textures, exist_ok=True)

    seen_names = set()
    skipped_dups = 0
    tasks = []

    for region in ("EUROPE", "USA"):
        region_dir = os.path.join(textures_dir, region)
        if not os.path.isdir(region_dir):
            continue
        for root, dirs, files in os.walk(region_dir):
            # Prune non-English localization subfolders
            dirs[:] = sorted(d for d in dirs if d != "Languages")
            for fname in sorted(files):
                if not fname.lower().endswith(".png"):
                    continue
                if fname in seen_names:
                    skipped_dups += 1
                    continue
                seen_names.add(fname)
                src = os.path.join(root, fname)
                rel = os.path.relpath(src, region_dir)
                dst = os.path.join(out_textures, rel)
                tasks.append((src, dst, fname, max_scale, max_dim, raw_textures))

    orig_disk = opt_disk = orig_rgba = opt_rgba = resized = 0
    workers = min(12, max(2, (os.cpu_count() or 4)))
    with ThreadPoolExecutor(max_workers=workers) as pool:
        for od, nd, orgba, nrgba, was_resized in pool.map(_process_one_texture, tasks):
            orig_disk += od
            opt_disk += nd
            orig_rgba += orgba
            opt_rgba += nrgba
            if was_resized:
                resized += 1

    if raw_textures:
        print(
            f"[BYO-NAND] Staged {len(tasks)} raw textures (skipped {skipped_dups} dup/lang) | "
            f"Disk: {opt_disk / (1024 * 1024):.1f} MB -> {out_textures}"
        )
    else:
        ratio = orig_rgba / max(1, opt_rgba)
        print(
            f"[BYO-NAND] Staged {len(tasks)} HD textures ({resized} optimized to <= {max_scale}x / {max_dim}px, "
            f"skipped {skipped_dups} dup/lang) | VRAM RGBA: {orig_rgba / (1024 * 1024):.1f} -> "
            f"{opt_rgba / (1024 * 1024):.1f} MB ({ratio:.1f}x reduction) | Disk: {opt_disk / (1024 * 1024):.1f} MB"
        )


REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Assemble CafeOS Wii BYO-NAND, install user WADs, and optimize 4K HD texture pack."
    )
    parser.add_argument(
        "--nus-dir",
        default=os.path.expanduser("~/Downloads/NUSGet Downloads"),
        help="Path to decrypted NUSGet Downloads directory",
    )
    parser.add_argument(
        "--wad",
        action="append",
        default=[],
        help="Path to a user-supplied Wii WAD to install into NAND (repeatable)",
    )
    parser.add_argument(
        "--textures-dir",
        default=os.path.join(REPO_ROOT, "0000000100000002-2", "0000000100000002"),
        help="Path to Dolphin 0000000100000002 texture pack directory",
    )
    parser.add_argument(
        "--out-nand",
        default=os.path.join(REPO_ROOT, "build", "nand_stage", "nand"),
        help="Output staging directory for assembled Wii NAND",
    )
    parser.add_argument(
        "--out-textures",
        default=os.path.join(REPO_ROOT, "build", "nand_stage", "textures", "0000000100000002"),
        help="Output staging directory for deduplicated HD textures",
    )
    parser.add_argument(
        "--max-tex-scale",
        type=int,
        default=3,
        help="Maximum texture multiplier relative to native Wii dimensions (default: 3)",
    )
    parser.add_argument(
        "--max-tex-dim",
        type=int,
        default=768,
        help="Maximum longest edge in px for standard textures (default: 768; 1024 when native >= 512)",
    )
    parser.add_argument(
        "--raw-textures",
        action="store_true",
        help="Copy raw unoptimized 4K textures instead of resizing",
    )
    parser.add_argument(
        "--skip-textures",
        action="store_true",
        help="Only assemble the NAND tree without staging textures",
    )
    args = parser.parse_args()

    build_nand(args.nus_dir, args.out_nand, args.wad)
    if not args.skip_textures:
        stage_textures(
            args.textures_dir,
            args.out_textures,
            max_scale=args.max_tex_scale,
            max_dim=args.max_tex_dim,
            raw_textures=args.raw_textures,
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
