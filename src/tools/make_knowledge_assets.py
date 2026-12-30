#!/usr/bin/env python3
"""Sinh ảnh cho bảng 'Tri thức': ui_node.png (3 trạng thái ô), ui_domains.png (8 icon lĩnh vực), ui_pips.png (viên bậc).
Chạy: python3 tools/make_knowledge_assets.py   (cần make_ui_assets.py cùng thư mục)"""
import math, os, sys
sys.path.insert(0, os.path.dirname(__file__))
from PIL import Image, ImageDraw, ImageFilter
import make_ui_assets as base
from make_ui_assets import SS, S, GOLD, BRONZE_L, BRONZE_M, BRONZE_D, WOOD_L, lerp

OUT = base.OUT


def node_state(w, h, top, bot, edge, glow=None):
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    if glow:  # quầng sáng
        g = Image.new("RGBA", (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(g)
        d.rounded_rectangle([1, 1, w - 2, h - 2], 10, outline=glow + (150,), width=3)
        im.alpha_composite(g.filter(ImageFilter.GaussianBlur(2)))
    body = Image.new("RGBA", (w, h))
    px = body.load()
    for y in range(h):
        c = lerp(top, bot, y / (h - 1))
        for x in range(w):
            n = ((x * 7 + y * 13) % 9 - 4)
            px[x, y] = tuple(max(0, min(255, v + n)) for v in c) + (255,)
    body.putalpha(base.rounded_mask(w, h, 9))
    inner = Image.new("RGBA", (w, h), (0, 0, 0, 0)); inner.paste(body.crop((3, 3, w - 3, h - 3)), (3, 3))
    im.alpha_composite(inner)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([2, 2, w - 3, h - 3], 9, outline=edge + (255,), width=2)
    d.rounded_rectangle([4, 4, w - 5, h - 5], 7, outline=lerp(edge, (255, 255, 255), .25) + (120,), width=1)
    return im


def make_nodes():
    w, h = 140, 60
    sheet = Image.new("RGBA", (w * 3, h), (0, 0, 0, 0))
    sheet.alpha_composite(node_state(w, h, (42, 92, 48), (26, 56, 30), (110, 220, 110), (90, 255, 110)), (0, 0))      # đã mở
    sheet.alpha_composite(node_state(w, h, (92, 70, 28), (52, 38, 16), (240, 190, 80), (255, 200, 80)), (w, 0))        # sắp mở
    sheet.alpha_composite(node_state(w, h, (58, 54, 50), (36, 33, 30), (120, 114, 106)), (w * 2, 0))                   # khoá
    sheet.save(os.path.join(OUT, "ui_node.png"))


def ic_wood():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    for (x, y, c) in ((6, 30, WOOD_L), (6, 22, (140, 96, 52)), (16, 26, (120, 82, 44))):
        d.rounded_rectangle([S(x), S(y), S(x + 30), S(y + 9)], S(4), fill=c + (255,), outline=(60, 38, 20, 255), width=S(1))
        d.ellipse([S(x + 24), S(y + 1), S(x + 31), S(y + 8)], fill=(210, 170, 110, 255), outline=(60, 38, 20, 255), width=S(1))
    d.polygon([(S(30), S(6)), (S(40), S(10)), (S(26), S(24)), (S(22), S(20))], fill=(170, 175, 185, 255), outline=(70, 70, 80, 255))
    d.line([S(24), S(22), S(10), S(36)], fill=WOOD_L + (255,), width=S(3))
    return base.finish(im)


def ic_stone():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    d.polygon([(S(6), S(40)), (S(14), S(22)), (S(26), S(18)), (S(36), S(26)), (S(42), S(40))], fill=(150, 150, 160, 255), outline=(70, 70, 80, 255))
    d.polygon([(S(14), S(22)), (S(26), S(18)), (S(24), S(30))], fill=(190, 190, 200, 255))
    d.line([S(30), S(8), S(18), S(30)], fill=WOOD_L + (255,), width=S(3))
    d.arc([S(22), S(3), S(42), S(21)], 200, 330, fill=(200, 205, 215, 255), width=S(4))
    return base.finish(im)


def ic_metal():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    d.polygon([(S(6), S(16)), (S(40), S(16)), (S(44), S(22)), (S(32), S(24)), (S(30), S(32)), (S(36), S(40)), (S(12), S(40)), (S(18), S(32)), (S(16), S(24)), (S(6), S(22))],
              fill=(110, 115, 130, 255), outline=(40, 42, 52, 255))
    d.rectangle([S(7), S(16), S(40), S(19)], fill=(170, 175, 190, 255))
    d.ellipse([S(30), S(4), S(40), S(12)], fill=(255, 150, 50, 255)); d.ellipse([S(33), S(6), S(38), S(10)], fill=(255, 230, 120, 255))
    return base.finish(im)


def ic_farming():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    for k, x in enumerate((14, 24, 34)):
        d.line([S(x), S(42), S(x), S(14)], fill=(110, 140, 50, 255), width=S(2))
        for j in range(4):
            y = 14 + j * 6
            d.ellipse([S(x - 5), S(y - 1), S(x), S(y + 4)], fill=(240, 200, 80, 255), outline=(150, 110, 30, 255))
            d.ellipse([S(x), S(y + 1), S(x + 5), S(y + 6)], fill=(240, 200, 80, 255), outline=(150, 110, 30, 255))
    d.rectangle([S(6), S(42), S(42), S(44)], fill=(100, 70, 40, 255))
    return base.finish(im)


def ic_maritime():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    d.polygon([(S(6), S(32)), (S(42), S(32)), (S(36), S(41)), (S(12), S(41))], fill=(140, 90, 50, 255), outline=(60, 38, 20, 255))
    d.line([S(24), S(8), S(24), S(32)], fill=(70, 45, 25, 255), width=S(2))
    d.polygon([(S(25), S(9)), (S(40), S(28)), (S(25), S(28))], fill=(240, 235, 220, 255), outline=(150, 140, 120, 255))
    d.polygon([(S(23), S(12)), (S(11), S(28)), (S(23), S(28))], fill=(225, 215, 195, 255), outline=(150, 140, 120, 255))
    for x in range(6, 44, 8): d.arc([S(x), S(40), S(x + 8), S(46)], 180, 360, fill=(110, 190, 240, 255), width=S(2))
    return base.finish(im)


def ic_military():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    for sgn in (1, -1):
        x0, x1 = (8, 38) if sgn == 1 else (40, 10)
        d.line([S(x0), S(8), S(x1), S(38)], fill=(200, 205, 215, 255), width=S(4))
        d.line([S(x0 + (0 if sgn == 1 else 0)), S(8), S(x1), S(38)], fill=(120, 125, 140, 255), width=S(1))
        d.line([S(x1 - sgn * 6), S(34), S(x1 + sgn * 4), S(30)], fill=GOLD + (255,), width=S(3))
        d.ellipse([S(x1 - 3), S(36), S(x1 + 3), S(42)], fill=(140, 90, 50, 255))
    return base.finish(im)


def ic_trade():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    d.ellipse([S(6), S(22), S(26), S(42)], fill=GOLD + (255,), outline=BRONZE_D + (255,), width=S(2))
    d.ellipse([S(10), S(26), S(22), S(38)], outline=BRONZE_M + (255,), width=S(2))
    d.ellipse([S(22), S(12), S(42), S(32)], fill=(255, 230, 140, 255), outline=BRONZE_D + (255,), width=S(2))
    d.line([S(32), S(17), S(32), S(27)], fill=BRONZE_D + (255,), width=S(3))
    return base.finish(im)


def ic_scholar():
    im = base.icon_canvas(); d = ImageDraw.Draw(im)
    d.polygon([(S(24), S(12)), (S(6), S(10)), (S(6), S(38)), (S(24), S(40))], fill=(236, 216, 170, 255), outline=BRONZE_D + (255,))
    d.polygon([(S(24), S(12)), (S(42), S(10)), (S(42), S(38)), (S(24), S(40))], fill=(222, 198, 150, 255), outline=BRONZE_D + (255,))
    for y in (18, 24, 30):
        d.line([S(10), S(y), S(21), S(y + 1)], fill=BRONZE_M + (255,), width=S(1))
        d.line([S(27), S(y + 1), S(38), S(y)], fill=BRONZE_M + (255,), width=S(1))
    d.polygon([(S(36), S(4)), (S(41), S(9)), (S(31), S(11))], fill=(120, 200, 255, 255))
    return base.finish(im)


def make_domains():
    fns = [ic_wood, ic_stone, ic_metal, ic_farming, ic_maritime, ic_military, ic_trade, ic_scholar]
    sheet = Image.new("RGBA", (48 * len(fns), 48), (0, 0, 0, 0))
    for i, f in enumerate(fns): sheet.alpha_composite(f(), (i * 48, 0))
    sheet.save(os.path.join(OUT, "ui_domains.png"))


def make_pips():
    big = Image.new("RGBA", (32 * SS, 16 * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(big)
    d.polygon([(S(8), S(1)), (S(14), S(8)), (S(8), S(15)), (S(2), S(8))], fill=GOLD + (255,), outline=BRONZE_D + (255,))
    d.polygon([(S(8), S(3)), (S(11), S(8)), (S(8), S(9)), (S(5), S(8))], fill=(255, 245, 200, 200))
    d.polygon([(S(24), S(1)), (S(30), S(8)), (S(24), S(15)), (S(18), S(8))], fill=(30, 26, 22, 255), outline=(110, 90, 60, 255))
    big.resize((32, 16), Image.LANCZOS).save(os.path.join(OUT, "ui_pips.png"))


if __name__ == "__main__":
    make_nodes(); make_domains(); make_pips()
    print("Đã sinh ui_node.png, ui_domains.png, ui_pips.png vào", os.path.abspath(OUT))
