#!/usr/bin/env python3
"""Sinh các ảnh UI phong cách gỗ + đồng cho WorldBox (chạy: python3 tools/make_ui_assets.py).
Kết quả ghi vào assets/sources/: ui_button.png, ui_topbar.png, ui_window.png, ui_nameplate.png, ui_icons.png, agent_marker.png"""
import math, os, random
from PIL import Image, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(__file__), "..", "assets", "sources")
SS = 4  # siêu lấy mẫu để nét mịn

WOOD_D, WOOD_M, WOOD_L = (58, 40, 26), (92, 64, 38), (128, 92, 54)
BRONZE_D, BRONZE_M, BRONZE_L = (110, 72, 32), (176, 128, 64), (232, 190, 110)
STONE_D, STONE_M = (30, 26, 22), (48, 42, 35)
GOLD = (255, 214, 120)
random.seed(7)


def lerp(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def wood_fill(w, h, base_top, base_bot, grain=0.10):
    """Nền gỗ có vân ngang."""
    im = Image.new("RGBA", (w, h))
    px = im.load()
    for y in range(h):
        row = lerp(base_top, base_bot, y / max(1, h - 1))
        wob = math.sin(y * 0.9) * 4 + (random.random() - 0.5) * 10
        for x in range(w):
            g = math.sin(x * 0.11 + y * 0.35) * 5 + wob
            px[x, y] = tuple(max(0, min(255, int(c + g * grain * 10))) for c in row) + (255,)
    return im


def rounded_mask(w, h, r):
    m = Image.new("L", (w * SS, h * SS), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w * SS - 1, h * SS - 1], r * SS, fill=255)
    return m.resize((w, h), Image.LANCZOS)


def border(im, r, thick, colors=(BRONZE_L, BRONZE_M, BRONZE_D), rivets=True):
    w, h = im.size
    big = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    for i, c in enumerate(colors):
        t = i * thick / len(colors)
        d.rounded_rectangle([t * SS, t * SS, (w - 1 - t) * SS, (h - 1 - t) * SS], max(1, (r - t)) * SS,
                            outline=c + (255,), width=int(thick / len(colors) * SS) + 1)
    if rivets:
        rr = max(2, thick * 0.55)
        for cx, cy in ((thick, thick), (w - 1 - thick, thick), (thick, h - 1 - thick), (w - 1 - thick, h - 1 - thick)):
            d.ellipse([(cx - rr) * SS, (cy - rr) * SS, (cx + rr) * SS, (cy + rr) * SS], fill=BRONZE_D + (255,))
            d.ellipse([(cx - rr * 0.7) * SS, (cy - rr * 0.7) * SS, (cx + rr * 0.55) * SS, (cy + rr * 0.55) * SS], fill=BRONZE_L + (255,))
    big = big.resize((w, h), Image.LANCZOS)
    im.alpha_composite(big)
    return im


def button_state(w, h, top, bot, pressed=False):
    base = wood_fill(w, h, top, bot)
    base.putalpha(rounded_mask(w, h, 9))
    if pressed:  # lõm xuống
        sh = Image.new("RGBA", (w, h), (0, 0, 0, 40)); sh.putalpha(rounded_mask(w, h, 9).point(lambda v: v // 2))
        base.alpha_composite(sh)
    border(base, 9, 8)
    # vệt sáng phía trên
    hl = Image.new("RGBA", (w, h), (255, 240, 200, 0)); d = ImageDraw.Draw(hl)
    d.rounded_rectangle([6, 5, w - 7, h // 2 - 1], 5, fill=(255, 240, 200, 26 if not pressed else 8))
    base.alpha_composite(hl)
    return base


def make_button():
    w, h = 96, 40
    sheet = Image.new("RGBA", (w * 3, h), (0, 0, 0, 0))
    sheet.alpha_composite(button_state(w, h, WOOD_L, WOOD_D), (0, 0))
    sheet.alpha_composite(button_state(w, h, lerp(WOOD_L, (255, 220, 160), .35), lerp(WOOD_M, (200, 140, 70), .25)), (w, 0))
    sheet.alpha_composite(button_state(w, h, lerp(WOOD_D, (20, 12, 6), .15), WOOD_D, True), (w * 2, 0))
    sheet.save(os.path.join(OUT, "ui_button.png"))


def make_topbar():
    w, h = 128, 48
    im = wood_fill(w, h, WOOD_M, WOOD_D, grain=0.14)
    d = ImageDraw.Draw(im)
    for x in range(0, w, 64):                       # mối ghép ván
        d.line([x, 0, x, h], fill=WOOD_D + (255,), width=1)
    d.rectangle([0, h - 6, w, h], fill=BRONZE_D + (255,))
    d.rectangle([0, h - 6, w, h - 5], fill=BRONZE_L + (255,))
    d.rectangle([0, h - 4, w, h - 3], fill=BRONZE_M + (255,))
    d.rectangle([0, 0, w, 1], fill=BRONZE_M + (255,))
    im.save(os.path.join(OUT, "ui_topbar.png"))


def make_window():
    w = h = 96
    im = Image.new("RGBA", (w, h), STONE_D + (245,))
    px = im.load()
    for y in range(h):
        for x in range(w):
            n = (random.random() - 0.5) * 10
            c = lerp(STONE_M, STONE_D, y / h)
            px[x, y] = tuple(max(0, min(255, int(v + n))) for v in c) + (245,)
    im.putalpha(rounded_mask(w, h, 12).point(lambda v: min(v, 245)))
    border(im, 12, 10)
    ImageDraw.Draw(im).rounded_rectangle([11, 11, w - 12, h - 12], 4, outline=(0, 0, 0, 90), width=1)
    im.save(os.path.join(OUT, "ui_window.png"))


def make_nameplate():
    w, h = 64, 24
    im = wood_fill(w, h, WOOD_L, WOOD_D)
    im.putalpha(rounded_mask(w, h, 6))
    border(im, 6, 4, rivets=False)
    im.save(os.path.join(OUT, "ui_nameplate.png"))


# ------------------------------------------------------------------ icon 48x48 (vẽ ở 4x rồi thu nhỏ)
def icon_canvas():
    return Image.new("RGBA", (48 * SS, 48 * SS), (0, 0, 0, 0))


def finish(im):
    out = im.resize((48, 48), Image.LANCZOS)
    shadow = Image.new("RGBA", (48, 48), (0, 0, 0, 0))
    a = out.split()[3].filter(ImageFilter.GaussianBlur(1.2)).point(lambda v: int(v * 0.7))
    shadow.putalpha(a)
    res = Image.new("RGBA", (48, 48), (0, 0, 0, 0))
    res.alpha_composite(shadow, (1, 1))
    res.alpha_composite(out)
    return res


def S(v): return v * SS


def ic_stats():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    for i, hgt in enumerate((14, 24, 34)):
        x = 8 + i * 12
        d.rectangle([S(x), S(42 - hgt), S(x + 8), S(42)], fill=GOLD + (255,), outline=BRONZE_D + (255,), width=S(1))
    d.line([S(5), S(42), S(44), S(42)], fill=BRONZE_L + (255,), width=S(2))
    return finish(im)


def ic_races():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    pts = [(24, 5), (41, 11), (39, 30), (24, 44), (9, 30), (7, 11)]
    d.polygon([(S(x), S(y)) for x, y in pts], fill=(170, 60, 50, 255), outline=GOLD + (255,))
    d.line([(S(x), S(y)) for x, y in pts + [pts[0]]], fill=GOLD + (255,), width=S(2))
    d.ellipse([S(18), S(14), S(30), S(26)], fill=GOLD + (255,))
    d.pieslice([S(13), S(24), S(35), S(44)], 180, 360, fill=GOLD + (255,))
    return finish(im)


def ic_agent():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    d.rounded_rectangle([S(10), S(14), S(38), S(38)], S(6), fill=(90, 150, 200, 255), outline=GOLD + (255,), width=S(2))
    d.line([S(24), S(14), S(24), S(7)], fill=GOLD + (255,), width=S(2))
    d.ellipse([S(21), S(3), S(27), S(9)], fill=(255, 120, 90, 255))
    for cx in (18, 30):
        d.ellipse([S(cx - 3), S(22), S(cx + 3), S(28)], fill=(255, 255, 255, 255))
        d.ellipse([S(cx - 1), S(24), S(cx + 1.5), S(27)], fill=(20, 30, 50, 255))
    d.line([S(17), S(33), S(31), S(33)], fill=GOLD + (255,), width=S(2))
    return finish(im)


def ic_save():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    d.rounded_rectangle([S(8), S(7), S(40), S(41)], S(4), fill=(70, 110, 170, 255), outline=GOLD + (255,), width=S(2))
    d.rectangle([S(14), S(7), S(34), S(19)], fill=(225, 225, 235, 255))
    d.rectangle([S(28), S(9), S(32), S(17)], fill=(70, 110, 170, 255))
    d.rectangle([S(13), S(26), S(35), S(41)], fill=(40, 60, 100, 255), outline=GOLD + (255,), width=S(1))
    return finish(im)


def ic_history():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    d.rounded_rectangle([S(10), S(6), S(38), S(42)], S(3), fill=(236, 216, 170, 255), outline=BRONZE_M + (255,), width=S(2))
    d.ellipse([S(6), S(3), S(16), S(13)], fill=(214, 186, 130, 255), outline=BRONZE_M + (255,), width=S(2))
    d.ellipse([S(32), S(35), S(42), S(45)], fill=(214, 186, 130, 255), outline=BRONZE_M + (255,), width=S(2))
    for y in (16, 22, 28, 34):
        d.line([S(16), S(y), S(33), S(y)], fill=BRONZE_D + (255,), width=S(2))
    return finish(im)


def ic_map():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    d.polygon([(S(6), S(12)), (S(18), S(8)), (S(30), S(12)), (S(42), S(8)), (S(42), S(36)), (S(30), S(40)), (S(18), S(36)), (S(6), S(40))],
              fill=(236, 216, 170, 255), outline=BRONZE_M + (255,))
    d.line([S(18), S(8), S(18), S(36)], fill=BRONZE_M + (255,), width=S(1))
    d.line([S(30), S(12), S(30), S(40)], fill=BRONZE_M + (255,), width=S(1))
    d.ellipse([S(22), S(18), S(28), S(24)], fill=(200, 60, 50, 255))
    d.line([S(8), S(30), S(15), S(24), S(20), S(30)], fill=(80, 140, 90, 255), width=S(2))
    return finish(im)


def ic_currents():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    for k, y0 in enumerate((14, 24, 34)):
        pts = [(S(6 + x), S(y0 + 4 * math.sin(x / 5 + k))) for x in range(0, 37)]
        d.line(pts, fill=(150, 215, 245, 255), width=S(3))
    d.polygon([(S(44), S(24)), (S(36), S(18)), (S(36), S(30))], fill=GOLD + (255,))
    return finish(im)


def ic_tools():
    im = icon_canvas(); d = ImageDraw.Draw(im)
    d.line([S(12), S(38), S(30), S(14)], fill=WOOD_L + (255,), width=S(5))
    d.rounded_rectangle([S(24), S(6), S(42), S(18)], S(3), fill=(170, 170, 180, 255), outline=(80, 80, 90, 255), width=S(2))
    d.polygon([(S(10), S(40)), (S(8), S(34)), (S(15), S(36))], fill=GOLD + (255,))
    return finish(im)


def make_icons():
    fns = [ic_tools, ic_stats, ic_races, ic_agent, ic_save, ic_history, ic_map, ic_currents]
    sheet = Image.new("RGBA", (48 * len(fns), 48), (0, 0, 0, 0))
    for i, f in enumerate(fns):
        sheet.alpha_composite(f(), (i * 48, 0))
    sheet.save(os.path.join(OUT, "ui_icons.png"))


def make_agent_marker():
    """Dấu hiệu agent-RL trên bản đồ: vòng sáng + mũi tên chỉ xuống."""
    n = 64
    big = Image.new("RGBA", (n * SS, n * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(big)
    for r, a in ((28, 60), (24, 110), (20, 230)):
        d.ellipse([S(32 - r), S(32 - r), S(32 + r), S(32 + r)], outline=GOLD + (a,), width=S(2))
    for k in range(8):
        ang = k * math.pi / 4
        d.line([S(32 + 22 * math.cos(ang)), S(32 + 22 * math.sin(ang)), S(32 + 28 * math.cos(ang)), S(32 + 28 * math.sin(ang))], fill=GOLD + (255,), width=S(2))
    big.resize((n, n), Image.LANCZOS).save(os.path.join(OUT, "agent_marker.png"))


if __name__ == "__main__":
    make_button(); make_topbar(); make_window(); make_nameplate(); make_icons(); make_agent_marker()
    print("Đã sinh ảnh UI vào", os.path.abspath(OUT))
