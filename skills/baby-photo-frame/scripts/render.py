# /// script
# requires-python = ">=3.10"
# dependencies = [
#   "pillow>=10.0.0",
#   "numpy>=1.26.0",
#   "lunar-python>=1.3.0",
# ]
# ///
"""Render a baby photo with playful caption and a blank sidebar for device overlays
for 7.3" (800x480) or 13.3" (1600x1200) E Ink Spectra 6 frames."""

from __future__ import annotations

import argparse
import datetime as dt
import json
import math
import os
import urllib.request
from pathlib import Path

import numpy as np
from lunar_python import Solar
from PIL import Image, ImageDraw, ImageEnhance, ImageFont, ImageOps

# Real-world Spectra 6 six-color palette (closer to physical paper reflectance)
E6_PALETTE = np.array(
    [
        (28, 28, 32),     # Black
        (236, 236, 228),  # White
        (232, 210, 40),   # Yellow
        (180, 30, 30),    # Red
        (40, 80, 170),    # Blue
        (50, 110, 60),    # Green
    ],
    dtype=np.float32,
)

BG = (248, 247, 242)
INK = (25, 25, 25)
RED = (196, 36, 36)
BLUE = (40, 86, 175)
GREEN = (36, 116, 60)
YELLOW = (232, 210, 40)
GRAY = (55, 55, 55)
WHITE = (255, 255, 255)

WEEKDAYS = [
    ("星期一", "MON"),
    ("星期二", "TUE"),
    ("星期三", "WED"),
    ("星期四", "THU"),
    ("星期五", "FRI"),
    ("星期六", "SAT"),
    ("星期日", "SUN"),
]

FONT_CANDIDATES_SERIF = [
    ("/System/Library/Fonts/Supplemental/Songti.ttc", 0),  # Songti SC Black
    ("/System/Library/Fonts/STHeiti Medium.ttc", 0),
    ("/System/Library/Fonts/Hiragino Sans GB.ttc", 0),
]
FONT_CANDIDATES_SANS = [
    ("/System/Library/Fonts/Hiragino Sans GB.ttc", 0),
    ("/System/Library/Fonts/STHeiti Medium.ttc", 0),
    ("/System/Library/Fonts/Supplemental/Songti.ttc", 0),
]


def load_font(candidates: list[tuple[str, int]], size: int) -> ImageFont.FreeTypeFont:
    size = max(8, int(round(size)))
    portable = [(os.environ.get("PHOTO_ALBUM_FONT", ""), 0), (str(Path(__file__).resolve().parents[1] / "fonts/NotoSansSC.ttf"), 0), ("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 0), ("C:/Windows/Fonts/msyh.ttc", 0)]
    for path, idx in portable + candidates:
        if path and Path(path).is_file():
            try:
                font = ImageFont.truetype(path, size, index=idx)
                try:
                    axes = font.get_variation_axes()
                    font.set_variation_by_axes([600 if axis["name"] in (b"Weight", "Weight") else axis["default"] for axis in axes])
                except (OSError, AttributeError):
                    pass
                return font
            except OSError:
                continue
    raise RuntimeError("Chinese font missing: use --font or PHOTO_ALBUM_FONT, or install bundled Noto Sans SC")


def parse_size(s: str) -> tuple[int, int]:
    parts = s.lower().split("x")
    if len(parts) != 2:
        raise argparse.ArgumentTypeError(f"Invalid --size '{s}', expected WxH e.g. 800x480")
    try:
        width, height = int(parts[0]), int(parts[1])
    except ValueError as exc:
        raise argparse.ArgumentTypeError("Resolution must be positive integers") from exc
    if width < 320 or height < 240 or width > 4096 or height > 4096:
        raise argparse.ArgumentTypeError("Supported canvas range: 320x240 through 4096x4096")
    return width, height


def parse_box(s: str) -> tuple[float, float, float, float]:
    vals = [float(x.strip()) for x in s.split(",")]
    if len(vals) != 4:
        raise argparse.ArgumentTypeError("--subject-box must be x0,y0,x1,y1")
    x0, y0, x1, y1 = vals
    x0, x1 = sorted((max(0.0, min(1.0, x0)), max(0.0, min(1.0, x1))))
    y0, y1 = sorted((max(0.0, min(1.0, y0)), max(0.0, min(1.0, y1))))
    if x1 <= x0 or y1 <= y0:
        raise argparse.ArgumentTypeError("--subject-box has zero area")
    return x0, y0, x1, y1


def parse_focus(s: str) -> tuple[float, float]:
    vals = [float(x.strip()) for x in s.split(",")]
    if len(vals) != 2:
        raise argparse.ArgumentTypeError("--focus must be x,y")
    return max(0.0, min(1.0, vals[0])), max(0.0, min(1.0, vals[1]))


def detect_shot_date(img: Image.Image, path: Path) -> str:
    try:
        exif = img.getexif()
        if exif:
            exif_ifd = exif.get_ifd(0x8769)
            raw = exif_ifd.get(36867) or exif_ifd.get(36868) or exif.get(306)
            if isinstance(raw, bytes):
                raw = raw.decode("utf-8", errors="ignore")
            if isinstance(raw, str) and len(raw) >= 10:
                ymd = raw[:10].replace(":", ".").replace("-", ".")
                if len(ymd.split(".")) == 3:
                    return ymd
    except Exception:
        pass
    # A copied/downloaded file's mtime is not its capture date.
    return ""


def crop_bounds(
    img: Image.Image,
    target_w: int,
    target_h: int,
    subject_box: tuple[float, float, float, float] | None,
    focus: tuple[float, float],
) -> tuple[int, int, int, int]:
    sw, sh = img.size
    target_ar = target_w / target_h
    max_ch = min(float(sh), sw / target_ar)
    max_cw = max_ch * target_ar

    if subject_box is not None:
        bx0, by0, bx1, by1 = subject_box
        x0, y0, x1, y1 = bx0 * sw, by0 * sh, bx1 * sw, by1 * sh
        bw, bh = x1 - x0, y1 - y0
        cx, cy = (x0 + x1) / 2.0, (y0 + y1) / 2.0
        # Preserve the whole annotated subject, with a little breathing room.
        desired_ch = max(bh / 0.90, bw / (0.90 * target_ar), float(target_h))
        ch = min(max_ch, desired_ch)
        cw = ch * target_ar
    else:
        cx, cy = focus[0] * sw, focus[1] * sh
        ch, cw = max_ch, max_cw

    left = max(0.0, min(sw - cw, cx - cw / 2.0))
    top = max(0.0, min(sh - ch, cy - ch / 2.0))
    if subject_box is not None:
        if bw <= cw:
            left = max(max(0.0, x1 - cw), min(left, min(x0, sw - cw)))
        if bh <= ch:
            top = max(max(0.0, y1 - ch), min(top, min(y0, sh - ch)))
    box = (int(round(left)), int(round(top)), int(round(left + cw)), int(round(top + ch)))
    return box


def smart_crop(img, target_w, target_h, subject_box, focus) -> Image.Image:
    box = crop_bounds(img, target_w, target_h, subject_box, focus)
    return img.crop(box).resize((target_w, target_h), Image.Resampling.LANCZOS)


def draw_portrait_text(d, args, x, y, width, height, shot_date, scale):
    """Upright Chinese columns or a narrow horizontal caption; metadata stays horizontal."""
    meta_font = load_font(FONT_CANDIDATES_SANS, 13 * scale)
    meta_lines = (["拍摄日期", "未公开"] if args.date_unknown else ["拍摄于", shot_date] if shot_date else [])
    if args.signature:
        current = ""
        for char in args.signature:
            if current and d.textlength(current + char, font=meta_font) > width:
                meta_lines.append(current)
                current = ""
            current += char
        if current:
            meta_lines.append(current)
    meta_step = int(round(20 * scale))
    meta_y = y + height - len(meta_lines) * meta_step
    caption_top = y + int(round(32 * scale))
    caption_bottom = meta_y - int(round(28 * scale))
    text = args.caption.replace("|", "").strip().strip("“”")
    if args.caption_flow == "vertical":
        for size in range(int(round(22 * scale)), int(round(17 * scale)) - 1, -1):
            step = size + int(round(5 * scale))
            rows = max(1, (caption_bottom - caption_top) // step)
            columns = math.ceil(len(text) / rows)
            col_step = size + int(round(10 * scale))
            if columns * col_step <= width:
                break
        else:
            raise ValueError("Portrait caption is too long; shorten it instead of clipping text")
        font = load_font(FONT_CANDIDATES_SERIF, size)
        start_x = x + (width + (columns - 1) * col_step) / 2
        for i, char in enumerate(text):
            col, row = divmod(i, rows)
            bb = d.textbbox((0, 0), char, font=font)
            cx = start_x - col * col_step
            d.text((cx - (bb[2] - bb[0]) / 2 - bb[0], caption_top + row * step - bb[1]), char, font=font, fill=INK)
    else:
        font = load_font(FONT_CANDIDATES_SERIF, 20 * scale)
        lines, current = [], ""
        for char in text:
            if current and d.textlength(current + char, font=font) > width:
                lines.append(current)
                current = ""
            current += char
        if current:
            lines.append(current)
        step = int(round(29 * scale))
        if len(lines) * step > caption_bottom - caption_top:
            raise ValueError("Portrait caption is too long; shorten it instead of clipping text")
        start_y = caption_top + (caption_bottom - caption_top - len(lines) * step) / 2
        for i, line in enumerate(lines):
            bb = d.textbbox((0, 0), line, font=font)
            d.text((x, start_y + i * step - bb[1]), line, font=font, fill=INK)
    d.line((x, y + 12 * scale, x + min(width, 34 * scale), y + 12 * scale), fill=RED, width=max(2, int(round(3 * scale))))
    for i, line in enumerate(meta_lines):
        bb = d.textbbox((0, 0), line, font=meta_font)
        d.text((x, meta_y + i * meta_step - bb[1]), line, font=meta_font, fill=GRAY)


def map_wmo_weather(code: int) -> tuple[str, str]:
    if code == 0:
        return "晴朗", "sun"
    if code in (1, 2):
        return "多云转晴", "partly-cloudy"
    if code == 3:
        return "阴天", "cloud"
    if code in (45, 48):
        return "有雾", "fog"
    if code in (51, 53, 55, 56, 57):
        return "小雨", "rain"
    if code in (61, 63, 65, 66, 67, 80, 81, 82):
        return "有雨", "rain"
    if code in (71, 73, 75, 77, 85, 86):
        return "降雪", "snow"
    if code in (95, 96, 99):
        return "雷阵雨", "thunder"
    return "多云", "partly-cloudy"


def guess_icon_from_text(text: str) -> str:
    if any(k in text for k in ("雷", "暴")):
        return "thunder"
    if "雪" in text:
        return "snow"
    if "雨" in text:
        return "rain"
    if any(k in text for k in ("雾", "霾")):
        return "fog"
    if "多云" in text or "转晴" in text:
        return "partly-cloudy"
    if "阴" in text:
        return "cloud"
    if "晴" in text:
        return "sun"
    return "partly-cloudy"


def fetch_weather(lat: float, lon: float) -> dict | None:
    url = (
        "https://api.open-meteo.com/v1/forecast"
        f"?latitude={lat}&longitude={lon}"
        "&daily=weather_code,temperature_2m_max,temperature_2m_min,relative_humidity_2m_mean"
        "&timezone=Asia/Shanghai&forecast_days=1"
    )
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "baby-photo-frame/1.0"})
        with urllib.request.urlopen(req, timeout=5) as resp:
            data = json.loads(resp.read().decode("utf-8"))
        daily = data["daily"]
        code = int(daily["weather_code"][0])
        hi = int(round(float(daily["temperature_2m_max"][0])))
        lo = int(round(float(daily["temperature_2m_min"][0])))
        hum = daily.get("relative_humidity_2m_mean", [None])[0]
        label, icon = map_wmo_weather(code)
        return {
            "label": label,
            "icon": icon,
            "lo": lo,
            "hi": hi,
            "humidity": f"{int(round(float(hum)))}%" if hum is not None else None,
            "rain": icon in ("rain", "thunder"),
        }
    except Exception:
        return None


def auto_tip(temp_hi: int | None, is_rain: bool) -> tuple[str, str]:
    if is_rain:
        return "出门带上小雨伞", "踩水坑要穿雨靴"
    if temp_hi is None:
        return "今天也要元气满满", "开心玩耍每一刻！"
    if temp_hi < 5:
        return "羽绒服裹成小粽子", "手套帽子都戴好"
    if temp_hi < 14:
        return "出门记得穿小马甲", "今天适合晒太阳！"
    if temp_hi < 21:
        return "薄外套刚刚好", "去公园跑两圈吧"
    if temp_hi < 28:
        return "短袖出发啦", "记得多喝水哦"
    return "防晒帽戴起来", "躲开大太阳哦"


def wrap_caption(
    draw: ImageDraw.ImageDraw,
    text: str,
    max_width: int,
    base_size: int,
    min_size: int,
) -> tuple[list[str], ImageFont.FreeTypeFont]:
    text = text.strip()
    explicit = [seg.strip() for seg in text.split("|") if seg.strip()] if "|" in text else None

    for size in range(base_size, min_size - 1, -1):
        font = load_font(FONT_CANDIDATES_SERIF, size)
        if explicit is not None:
            lines = explicit[:2]
            if all(draw.textlength(line, font=font) <= max_width for line in lines):
                return lines, font
        else:
            if draw.textlength(text, font=font) <= max_width:
                return [text], font
            # Try balanced 2-line split, preferring natural punctuation near midpoint
            best = None
            mid = len(text) // 2
            for idx in range(1, len(text)):
                l1, l2 = text[:idx].strip(), text[idx:].strip()
                if not l1 or not l2:
                    continue
                if l2[0] in "，。！？、；：”’》）——":
                    continue
                w1, w2 = draw.textlength(l1, font=font), draw.textlength(l2, font=font)
                if w1 <= max_width and w2 <= max_width:
                    punct_bonus = -100 if l1[-1] in "，。！？—；：" else 0
                    score = abs(w1 - w2) + abs(idx - mid) * 3 + punct_bonus
                    if best is None or score < best[0]:
                        best = (score, [l1, l2])
            if best is not None:
                return best[1], font

    # Fallback at min_size
    font = load_font(FONT_CANDIDATES_SERIF, min_size)
    if explicit is not None:
        return explicit[:2], font
    mid = (len(text) + 1) // 2
    return [text[:mid], text[mid:]], font


def draw_cloud(d: ImageDraw.ImageDraw, cx: float, cy: float, s: float, fill=WHITE) -> None:
    w = max(1, int(round(2 * s)))
    boxes = [
        (cx - 28 * s, cy - 2 * s, cx + 2 * s, cy + 22 * s),
        (cx - 15 * s, cy - 14 * s, cx + 16 * s, cy + 16 * s),
        (cx - 2 * s, cy - 1 * s, cx + 26 * s, cy + 22 * s),
    ]
    for b in boxes:
        d.ellipse(b, fill=fill, outline=INK, width=w)
    d.rectangle((cx - 24 * s, cy + 7 * s, cx + 22 * s, cy + 20 * s), fill=fill)
    d.line((cx - 20 * s, cy + 21 * s, cx + 18 * s, cy + 21 * s), fill=INK, width=w)


def draw_weather_icon(d: ImageDraw.ImageDraw, icon: str, cx: float, cy: float, s: float) -> None:
    lw = max(1, int(round(2 * s)))
    if icon == "sun":
        r = 14 * s
        for a in range(0, 360, 45):
            rad = math.radians(a)
            d.line(
                (
                    cx + math.cos(rad) * (r + 4 * s),
                    cy + math.sin(rad) * (r + 4 * s),
                    cx + math.cos(rad) * (r + 10 * s),
                    cy + math.sin(rad) * (r + 10 * s),
                ),
                fill=INK,
                width=lw,
            )
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=YELLOW, outline=INK, width=lw)
    elif icon == "partly-cloudy":
        sx, sy, r = cx + 13 * s, cy - 7 * s, 13 * s
        for a in range(0, 360, 45):
            rad = math.radians(a)
            d.line(
                (
                    sx + math.cos(rad) * (r + 3 * s),
                    sy + math.sin(rad) * (r + 3 * s),
                    sx + math.cos(rad) * (r + 8 * s),
                    sy + math.sin(rad) * (r + 8 * s),
                ),
                fill=INK,
                width=lw,
            )
        d.ellipse((sx - r, sy - r, sx + r, sy + r), fill=YELLOW, outline=INK, width=max(1, int(round(1.5 * s))))
        draw_cloud(d, cx - 3 * s, cy + 1 * s, s * 0.95)
    elif icon == "cloud":
        draw_cloud(d, cx, cy, s)
    elif icon == "rain":
        draw_cloud(d, cx, cy - 5 * s, s * 0.9)
        for dx in (-14, -2, 10):
            d.line((cx + dx * s, cy + 16 * s, cx + (dx - 4) * s, cy + 25 * s), fill=BLUE, width=lw)
    elif icon == "snow":
        draw_cloud(d, cx, cy - 5 * s, s * 0.9)
        for dx in (-14, 0, 14):
            r = 2.8 * s
            d.ellipse((cx + dx * s - r, cy + 19 * s - r, cx + dx * s + r, cy + 19 * s + r), fill=BLUE)
    elif icon == "thunder":
        draw_cloud(d, cx, cy - 6 * s, s * 0.9)
        pts = [
            (cx + 2 * s, cy + 12 * s),
            (cx - 5 * s, cy + 21 * s),
            (cx + 1 * s, cy + 21 * s),
            (cx - 4 * s, cy + 30 * s),
        ]
        d.line(pts, fill=RED, width=max(2, int(round(2.5 * s))))
    elif icon == "fog":
        draw_cloud(d, cx, cy - 6 * s, s * 0.85)
        for dy in (16, 22):
            d.line((cx - 20 * s, cy + dy * s, cx + 20 * s, cy + dy * s), fill=INK, width=lw)


def fs_dither_e6(im: Image.Image) -> np.ndarray:
    a = np.asarray(im, dtype=np.float32).copy()
    h, w, _ = a.shape
    pal = E6_PALETTE
    out = np.zeros((h, w), dtype=np.uint8)
    for y in range(h):
        row = a[y]
        next_row = a[y + 1] if y + 1 < h else None
        for x in range(w):
            old = row[x]
            r = 0.0 if old[0] < 0.0 else (255.0 if old[0] > 255.0 else old[0])
            g = 0.0 if old[1] < 0.0 else (255.0 if old[1] > 255.0 else old[1])
            b = 0.0 if old[2] < 0.0 else (255.0 if old[2] > 255.0 else old[2])
            # Nearest E6 color (inline loop is faster than creating numpy arrays per pixel)
            best_i = 0
            best_d = 1e18
            for i in range(6):
                dr = r - pal[i, 0]
                dg = g - pal[i, 1]
                db = b - pal[i, 2]
                dd = dr * dr + dg * dg + db * db
                if dd < best_d:
                    best_d = dd
                    best_i = i
            out[y, x] = best_i
            er = r - pal[best_i, 0]
            eg = g - pal[best_i, 1]
            eb = b - pal[best_i, 2]
            if x + 1 < w:
                row[x + 1, 0] += er * 0.4375
                row[x + 1, 1] += eg * 0.4375
                row[x + 1, 2] += eb * 0.4375
            if next_row is not None:
                if x > 0:
                    next_row[x - 1, 0] += er * 0.1875
                    next_row[x - 1, 1] += eg * 0.1875
                    next_row[x - 1, 2] += eb * 0.1875
                next_row[x, 0] += er * 0.3125
                next_row[x, 1] += eg * 0.3125
                next_row[x, 2] += eb * 0.3125
                if x + 1 < w:
                    next_row[x + 1, 0] += er * 0.0625
                    next_row[x + 1, 1] += eg * 0.0625
                    next_row[x + 1, 2] += eb * 0.0625
    return pal[out].astype(np.uint8)


def render(args: argparse.Namespace) -> dict:
    in_path = Path(args.input).expanduser().resolve()
    out_dir = Path(args.out_dir).expanduser().resolve() if args.out_dir else in_path.parent
    out_dir.mkdir(parents=True, exist_ok=True)

    W, H = args.size
    sx = W / 800.0
    sy = H / 480.0
    s = min(sx, sy)

    raw_src = Image.open(in_path)
    shot_date = args.shot_date or detect_shot_date(raw_src, in_path)
    src = ImageOps.exif_transpose(raw_src).convert("RGB")
    if args.brightness != 1.0:
        src = ImageEnhance.Brightness(src).enhance(args.brightness)
    if args.contrast != 1.0:
        src = ImageEnhance.Contrast(src).enhance(args.contrast)
    if args.color != 1.0:
        src = ImageEnhance.Color(src).enhance(args.color)

    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)

    border = max(2, int(round(4 * s)))
    bw_px = max(1, int(round(2 * s)))
    d.rectangle([border, border, W - border - 1, H - border - 1], outline=INK, width=bw_px)

    pad = int(round(16 * s))
    if args.layout == "frame":
        sidebar_w = int(round(234 * sx))
        rx0 = W - border - sidebar_w - int(round(6 * sx))
        rx1 = W - border - int(round(6 * sx))
        px = pad
        py = pad
        pw = rx0 - int(round(14 * sx)) - px
    else:
        rx0 = rx1 = W
        px = pad
        py = pad
        pw = W - 2 * pad

    composition = args.composition
    if composition == "auto":
        portrait_subject = False
        if args.subject_box:
            bx0, by0, bx1, by1 = args.subject_box
            portrait_subject = (bx1 - bx0) * src.width < (by1 - by0) * src.height * 0.85
        composition = "portrait" if src.width < src.height or portrait_subject else "landscape"

    # Compute tight caption + footer vertical geometry from bottom up
    cap_base = int(round(22 * s))
    cap_min = int(round(17 * s))
    bar_w = max(3, int(round(4 * s)))
    cap_indent = int(round(14 * s))
    cap_lines, cap_font = wrap_caption(d, args.caption, pw - cap_indent, cap_base, cap_min)

    foot_font = load_font(FONT_CANDIDATES_SANS, int(round(13 * s)))
    foot_text = " · ".join(part for part in ("拍摄日期未公开" if args.date_unknown else f"拍摄于 {shot_date}" if shot_date else "", args.signature) if part)
    foot_bbox = d.textbbox((0, 0), foot_text, font=foot_font)
    foot_h = foot_bbox[3] - foot_bbox[1]

    bottom_margin = int(round(12 * sy))
    foot_y = H - border - bottom_margin - foot_h

    line_gap = int(round(6 * sy))
    sample_bbox = d.textbbox((0, 0), "测试中文", font=cap_font)
    line_h = sample_bbox[3] - sample_bbox[1]
    cap_block_h = len(cap_lines) * line_h + max(0, len(cap_lines) - 1) * line_gap

    gap_cap_foot = int(round(10 * sy))
    gap_photo_cap = int(round(11 * sy))
    cap_top = foot_y - gap_cap_foot - cap_block_h
    photo_bottom = cap_top - gap_photo_cap
    ph = photo_bottom - py

    if composition == "portrait":
        photo_right = px + pw
        text_x = px
        portrait_h = H - 2 * pad
        gap = int(round(14 * s))
        portrait_w = min(pw - int(round(118 * s)) - gap, int(round(portrait_h * 0.88)))
        if portrait_w <= 0:
            raise ValueError("Canvas too narrow for portrait composition")
        if args.composition == "auto" and args.subject_box:
            bx0, by0, bx1, by1 = args.subject_box
            # Very tall subjects need a narrower photo window, rather than padding
            # inside a fixed window or cutting away feet. Use the widest feasible
            # portrait window to keep the subject as large as possible.
            max_aspect = src.width / ((by1 - by0) * src.height)
            if portrait_w / portrait_h > max_aspect:
                portrait_w = max(1, int(round(portrait_h * max_aspect)))
            candidate = crop_bounds(src, portrait_w, portrait_h, args.subject_box, args.focus)
            if not (candidate[0] <= bx0 * src.width + 1 and candidate[1] <= by0 * src.height + 1
                    and candidate[2] >= bx1 * src.width - 1 and candidate[3] >= by1 * src.height - 1):
                composition = "landscape"
        if composition == "portrait":
            ph, pw = portrait_h, portrait_w
            px = photo_right - pw
            draw_portrait_text(d, args, text_x, pad, px - gap - text_x, ph, shot_date, s)

    crop_box = crop_bounds(src, pw, ph, args.subject_box, args.focus)
    subject_retained = True
    if args.subject_box:
        bx0, by0, bx1, by1 = args.subject_box
        subject_retained = (crop_box[0] <= bx0 * src.width + 1 and crop_box[1] <= by0 * src.height + 1
                            and crop_box[2] >= bx1 * src.width - 1 and crop_box[3] >= by1 * src.height - 1)
        if not subject_retained and args.composition == "auto":
            raise ValueError("Auto composition cannot preserve the full subject box; inspect the image and select another composition or refine the subject box")

    # Crop & paste photo
    photo = smart_crop(src, pw, ph, args.subject_box, args.focus)
    img.paste(photo, (px, py))
    photo_stroke = max(1, int(round(s)))
    d.rectangle([px - photo_stroke, py - photo_stroke, px + pw + photo_stroke - 1, py + ph + photo_stroke - 1], outline=INK, width=photo_stroke)

    if composition == "landscape":
        # Draw caption + red accent bar
        d.rectangle([px, cap_top + int(round(2 * sy)), px + bar_w, cap_top + cap_block_h - int(round(1 * sy))], fill=RED)
        for i, line in enumerate(cap_lines):
            ly = cap_top + i * (line_h + line_gap) - sample_bbox[1]
            d.text((px + cap_indent, ly), line, font=cap_font, fill=INK)

        # Draw footer right-aligned under photo
        tw = d.textlength(foot_text, font=foot_font)
        d.text((px + pw - tw, foot_y - foot_bbox[1]), foot_text, font=foot_font, fill=GRAY)

    # ---------- Right sidebar (wider, bigger fonts, zero tiny footer) ----------
    if args.layout == "frame":
        d.line([rx0, pad, rx0, H - pad], fill=INK, width=max(1, int(round(1 * s))))

    if args.layout == "frame" and args.sidebar == "live":
        cx = (rx0 + rx1) / 2.0
        sw_side = rx1 - rx0

        def ctext(y_top: float, text: str, font: ImageFont.FreeTypeFont, fill) -> float:
            bb = d.textbbox((0, 0), text, font=font)
            w_t = bb[2] - bb[0]
            h_t = bb[3] - bb[1]
            d.text((cx - w_t / 2.0 - bb[0], y_top - bb[1]), text, font=font, fill=fill)
            return y_top + h_t

        today = dt.date.fromisoformat(args.today) if args.today else dt.date.today()
        solar = Solar.fromYmd(today.year, today.month, today.day)
        lunar = solar.getLunar()
        lunar_str = f"{lunar.getYearInGanZhi()}年 {lunar.getMonthInChinese()}月{lunar.getDayInChinese()}"
        jieqi = lunar.getJieQi() or lunar.getPrevJieQi(True).getName()
        wk_cn, wk_en = WEEKDAYS[today.weekday()]

        # Date header
        y = 16 * sy
        y = ctext(y, f"{today.year} · {today.month:02d}", load_font(FONT_CANDIDATES_SANS, 19 * s), INK)
        y += 7 * sy
        d.line([cx - 66 * sx, y, cx + 66 * sx, y], fill=INK, width=max(1, int(round(1 * s))))
        y += 8 * sy
        y = ctext(y, f"{today.day:02d}", load_font(FONT_CANDIDATES_SANS, 84 * s), RED)
        y += 10 * sy

        # Weekday pill badge
        wk_str = f"{wk_cn} · {wk_en}"
        wk_font = load_font(FONT_CANDIDATES_SANS, 16 * s)
        wbb = d.textbbox((0, 0), wk_str, font=wk_font)
        wb_w = wbb[2] - wbb[0]
        wb_h = wbb[3] - wbb[1]
        pill_px = 14 * sx
        pill_py = 6 * sy
        d.rounded_rectangle(
            [cx - wb_w / 2.0 - pill_px, y, cx + wb_w / 2.0 + pill_px, y + wb_h + 2 * pill_py],
            radius=int(round(6 * s)),
            fill=RED,
        )
        d.text((cx - wb_w / 2.0 - wbb[0], y + pill_py - wbb[1]), wk_str, font=wk_font, fill=WHITE)
        y += wb_h + 2 * pill_py + 12 * sy

        # Lunar & solar term
        y = ctext(y, lunar_str, load_font(FONT_CANDIDATES_SANS, 17 * s), INK)
        y += 7 * sy
        y = ctext(y, f"{jieqi} · 宜开心玩耍", load_font(FONT_CANDIDATES_SANS, 15 * s), BLUE)
        y += 10 * sy
        d.line([rx0 + 18 * sx, y, rx1 - 12 * sx, y], fill=INK, width=max(1, int(round(1 * s))))
        y += 10 * sy

        # Weather section
        y = ctext(y, f"今日天气 · {args.city}", load_font(FONT_CANDIDATES_SANS, 15 * s), INK)

        w_info = None
        if args.weather is not None:
            w_info = {
                "label": args.weather,
                "icon": guess_icon_from_text(args.weather),
                "lo": args.temp_lo,
                "hi": args.temp_hi,
                "humidity": args.humidity,
                "rain": any(k in args.weather for k in ("雨", "雷")),
            }
        else:
            w_info = fetch_weather(args.lat, args.lon)
            if w_info and args.humidity:
                w_info["humidity"] = args.humidity

        if w_info is not None:
            icon_cy = y + 36 * sy
            draw_weather_icon(d, w_info["icon"], cx, icon_cy, s * 1.05)
            y = icon_cy + 27 * sy
            y = ctext(y, w_info["label"], load_font(FONT_CANDIDATES_SANS, 20 * s), INK)
            y += 6 * sy
            if w_info["lo"] is not None and w_info["hi"] is not None:
                y = ctext(y, f"{w_info['lo']}° ~ {w_info['hi']}°", load_font(FONT_CANDIDATES_SANS, 26 * s), BLUE)
            else:
                y += 22 * sy
        else:
            y += 28 * sy
            y = ctext(y, "天气离线", load_font(FONT_CANDIDATES_SANS, 20 * s), GRAY)
            y += 30 * sy

        # Bottom tip box anchored to bottom of sidebar
        tip_h = int(round(50 * sy))
        tip_y1 = H - border - int(round(12 * sy))
        tip_y0 = tip_y1 - tip_h
        tip_x0 = rx0 + int(round(14 * sx))
        tip_x1 = rx1 - int(round(8 * sx))

        # Divider + environment info centered between temp and tip box
        div_y = y + 7 * sy
        d.line([rx0 + 28 * sx, div_y, rx1 - 22 * sx, div_y], fill=INK, width=max(1, int(round(1 * s))))

        env_lines: list[tuple[str, tuple[int, int, int]]] = []
        hum_val = args.humidity or (w_info["humidity"] if w_info else None)
        if hum_val:
            env_lines.append((f"空气 优 · 湿度 {hum_val}", GREEN))
        if args.indoor:
            env_lines.append((args.indoor, INK))

        if env_lines:
            avail_top = div_y + 4 * sy
            avail_bot = tip_y0 - 4 * sy
            env_font = load_font(FONT_CANDIDATES_SANS, (14 if len(env_lines) == 2 else 15) * s)
            eb = d.textbbox((0, 0), "测试12%", font=env_font)
            eh = eb[3] - eb[1]
            egap = 6 * sy
            total_eh = len(env_lines) * eh + (len(env_lines) - 1) * egap
            ey = avail_top + max(0.0, (avail_bot - avail_top - total_eh) / 2.0)
            for txt_e, col_e in env_lines:
                ey = ctext(ey, txt_e, env_font, col_e) + egap

        # Yellow tip card
        if args.tip:
            tparts = [p.strip() for p in args.tip.split("|") if p.strip()]
            t1, t2 = (tparts[0], tparts[1]) if len(tparts) >= 2 else (tparts[0], "")
        else:
            t1, t2 = auto_tip(w_info["hi"] if w_info else None, bool(w_info and w_info["rain"]))

        d.rounded_rectangle(
            [tip_x0, tip_y0, tip_x1, tip_y1],
            radius=int(round(7 * s)),
            fill=YELLOW,
            outline=INK,
            width=max(1, int(round(1 * s))),
        )
        tip_font = load_font(FONT_CANDIDATES_SANS, 14 * s)
        t_lines = [t for t in (t1, t2) if t]
        tb = d.textbbox((0, 0), "出门穿衣", font=tip_font)
        th = tb[3] - tb[1]
        tgap = 5 * sy
        total_th = len(t_lines) * th + max(0, len(t_lines) - 1) * tgap
        ty = tip_y0 + (tip_h - total_th) / 2.0
        for tl in t_lines:
            ty = ctext(ty, tl, tip_font, INK) + tgap

    sidebar_box = None
    if args.layout == "frame":
        # Half-open coordinates; exclude divider and outer border. Keep this region
        # uniform so firmware can replace it before the single full-screen refresh.
        sidebar_box = (rx0 + max(1, int(round(s))), pad, rx1, H - pad)
        if args.sidebar == "blank":
            img.paste(WHITE, sidebar_box)

    stem = f"{in_path.stem}_{args.layout}"
    if args.display_mode == "mono":
        img = ImageOps.grayscale(img).convert("RGB")
    hd_path = out_dir / f"{stem}_hd.png"
    img.save(hd_path)
    outputs = {"hd_png": str(hd_path), "shot_date": shot_date, "size": f"{W}x{H}", "layout": args.layout,
               "composition": composition, "subject_retained": subject_retained,
               "photo_region": {"x": px, "y": py, "width": pw, "height": ph}, "crop_box": crop_box}
    if sidebar_box is not None:
        x0, y0, x1, y1 = sidebar_box
        outputs.update({"sidebar": args.sidebar, "sidebar_region": {"x": x0, "y": y0, "width": x1 - x0, "height": y1 - y0}})

    outputs["display_mode"] = args.display_mode
    if args.display_mode == "mono" and not args.no_dither:
        mono = ImageOps.grayscale(img).convert("1", dither=Image.Dither.FLOYDSTEINBERG).convert("RGB")
        if sidebar_box is not None and args.sidebar == "blank":
            mono.paste(WHITE, sidebar_box)
        for key, suffix, image in [("mono_png", "mono.png", mono), ("mono_bmp", "mono.bmp", mono), ("mono_x2_png", "mono_x2.png", mono.resize((W * 2, H * 2), Image.Resampling.NEAREST))]:
            path = out_dir / f"{stem}_{suffix}"
            image.save(path)
            outputs[key] = str(path)
    if args.display_mode == "color" and not args.no_dither:
        ui = np.asarray(img, dtype=np.float32)
        dist = ((ui[:, :, None, :] - E6_PALETTE[None, None]) ** 2).sum(axis=-1)
        e6 = E6_PALETTE[dist.argmin(axis=-1)].astype(np.uint8)

        ph_img = ImageEnhance.Color(photo).enhance(1.1)
        ph_img = ImageEnhance.Contrast(ph_img).enhance(1.05)
        e6[py : py + ph, px : px + pw] = fs_dither_e6(ph_img)
        if sidebar_box is not None and args.sidebar == "blank":
            x0, y0, x1, y1 = sidebar_box
            e6[y0:y1, x0:x1] = E6_PALETTE[1].astype(np.uint8)

        e6_img = Image.fromarray(e6)
        e6_png = out_dir / f"{stem}_e6.png"
        e6_bmp = out_dir / f"{stem}_e6.bmp"
        e6_x2 = out_dir / f"{stem}_e6_x2.png"
        e6_img.save(e6_png)
        e6_img.save(e6_bmp, format="BMP")
        e6_img.resize((W * 2, H * 2), Image.Resampling.NEAREST).save(e6_x2)
        outputs.update({"e6_png": str(e6_png), "e6_bmp": str(e6_bmp), "e6_x2_png": str(e6_x2)})

    return outputs


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="Render baby photo with caption for E Ink Spectra 6.")
    p.add_argument("--input", required=True, help="Source photo path")
    p.add_argument("--caption", required=True, help="Caption text (use '|' to force line break)")
    p.add_argument("--out-dir", default=None, help="Output directory (defaults to input dir)")
    p.add_argument("--size", type=parse_size, default=(800, 480), help="Canvas size WxH (default: 800x480)")
    p.add_argument("--display-mode", choices=["color", "mono"], default="color", help="E6 color or monochrome dithering")
    p.add_argument("--font", type=Path, help="Chinese font override")
    p.add_argument("--layout", choices=["frame", "photo"], default="frame", help="frame (with sidebar) or photo")
    p.add_argument("--composition", choices=["auto", "landscape", "portrait"], default="auto", help="auto chooses portrait with side caption for vertical images; landscape uses bottom caption")
    p.add_argument("--caption-flow", choices=["vertical", "horizontal"], default="vertical", help="Portrait caption reading direction; date remains horizontal")
    p.add_argument("--sidebar", choices=["blank", "live"], default="blank", help="blank: reserve sidebar for device overlays (default, offline); live: render calendar/weather preview")
    p.add_argument("--subject-box", type=parse_box, default=None, help="Normalized subject box x0,y0,x1,y1")
    p.add_argument("--focus", type=parse_focus, default=(0.5, 0.4), help="Normalized focus x,y if no subject-box")
    p.add_argument("--shot-date", default=None, help="Override shot date e.g. 2026.11.28")
    p.add_argument("--date-unknown", action="store_true", help="Explicit unknown-date label, for public examples or user-authorized cases only")
    p.add_argument("--signature", default="小小冒险家成长记录", help="Footer signature text")
    p.add_argument("--today", default=None, help="Sidebar date YYYY-MM-DD (default: today)")
    p.add_argument("--city", default="北京", help="City label")
    p.add_argument("--lat", type=float, default=39.9, help="Latitude for Open-Meteo")
    p.add_argument("--lon", type=float, default=116.4, help="Longitude for Open-Meteo")
    p.add_argument("--weather", default=None, help="Override weather text e.g. 多云转晴")
    p.add_argument("--temp-lo", type=int, default=None, help="Override low temp")
    p.add_argument("--temp-hi", type=int, default=None, help="Override high temp")
    p.add_argument("--humidity", default=None, help="Override humidity e.g. 42%%")
    p.add_argument("--indoor", default=None, help="Optional indoor line e.g. '室内 23°C · 45%%'")
    p.add_argument("--tip", default=None, help="Override yellow tip box 'line1|line2'")
    p.add_argument("--brightness", type=float, default=1.0, help="Photo brightness factor")
    p.add_argument("--contrast", type=float, default=1.0, help="Photo contrast factor")
    p.add_argument("--color", type=float, default=1.0, help="Photo saturation factor")
    p.add_argument("--no-dither", action="store_true", help="Skip E6 dithering & BMP export")
    return p


if __name__ == "__main__":
    args = build_parser().parse_args()
    if args.font:
        if not args.font.is_file():
            raise SystemExit("Font file not found")
        os.environ["PHOTO_ALBUM_FONT"] = str(args.font)
    result = render(args)
    print(json.dumps(result, ensure_ascii=False, indent=2))
