#!/usr/bin/env python3
"""Sinh icon PNG 64x64 cho các ô công cụ còn thiếu: cắt từ sprite sẵn có, phần còn lại vẽ bằng Pillow."""
from pathlib import Path
from PIL import Image, ImageDraw

SRC = Path(__file__).resolve().parents[1] / "src" / "assets" / "sources"
OUT = SRC / "icons"
OUT.mkdir(exist_ok=True)
B = Image.open(SRC / "buildings.png").convert("RGBA")
M = Image.open(SRC / "mining.png").convert("RGBA")
E = Image.open(SRC / "environment.png").convert("RGBA")

def fit(im):
    box = im.getchannel("A").point(lambda a: 255 if a > 20 else 0).getbbox()
    if box: im = im.crop(box)
    im.thumbnail((60, 60), Image.LANCZOS)
    out = Image.new("RGBA", (64, 64))
    out.alpha_composite(im, ((64 - im.width) // 2, (64 - im.height) // 2))
    return out

def cell(sheet, i, cols, rows):
    w, h = sheet.width / cols, sheet.height / rows
    x, y = i % cols, i // cols
    return fit(sheet.crop((int(x * w), int(y * h), int((x + 1) * w), int((y + 1) * h))))

def save(name, im): im.save(OUT / f"{name}.png")

# công trình (chỉ số sprite giống RenderSys)
for v, sprite in enumerate([7, 0, 4, 4, 12, 11, 6, 2, 3, 1, 2, 4, 9, 6, 7, 8]):
    save(f"place_building_{v}", cell(B, sprite, 5, 4))

def draw(fn):
    im = Image.new("RGBA", (32, 32))
    fn(ImageDraw.Draw(im))
    return im.resize((64, 64), Image.NEAREST)

INK, WOOD, GOLD, RED, BLUE, GREEN, WHITE, STEEL = "#2a1a10", "#9a6432", "#f2c14e", "#d24b3c", "#4a86d8", "#58a846", "#f4efe2", "#b9c2cc"

def sword(d, x0, y0, x1, y1):
    d.line((x0, y0, x1, y1), fill=INK, width=5); d.line((x0, y0, x1, y1), fill=STEEL, width=3)
    d.line((x0 - 3 if x0 < x1 else x0 + 3, y0 - 3, x0 + 3 if x0 < x1 else x0 - 3, y0 + 3), fill=GOLD, width=3)

for v, sprite in enumerate([13, 12, 11, 18, 17, 16]):
    save(f"place_special_building_{v}", cell(B, sprite, 5, 4))
save("place_special_building_6", draw(lambda d: (d.ellipse((3, 3, 29, 29), WHITE, INK), d.ellipse((8, 8, 24, 24), RED), d.ellipse((13, 13, 19, 19), GOLD), d.line((16, 16, 30, 4), WOOD, 2))))
save("place_special_building_7", draw(lambda d: (d.polygon((2, 14, 16, 3, 30, 14), RED, INK), d.rectangle((5, 14, 27, 29), WOOD, INK), d.rectangle((11, 18, 21, 29), INK), d.arc((12, 19, 20, 29), 160, 20, GOLD, 2))))
save("place_special_building_8", draw(lambda d: (d.ellipse((13, 2, 19, 8), None, GOLD, 2), d.line((16, 8, 16, 28), GOLD, 3), d.line((9, 12, 23, 12), GOLD, 3), d.arc((5, 12, 27, 29), 10, 170, GOLD, 3))))
save("place_special_building_9", draw(lambda d: (d.polygon((3, 21, 29, 21, 24, 29, 8, 29), WOOD, INK), d.line((16, 3, 16, 21), INK, 2), d.polygon((17, 4, 27, 18, 17, 18), WHITE, INK), d.polygon((15, 8, 7, 18, 15, 18), WHITE, INK))))

# địa hình: nước vẽ tay, còn lại cắt từ environment.png (lưới 10 cột x 8 hàng)
save("paint_0", draw(lambda d: (d.rectangle((2, 2, 29, 29), BLUE, INK), [d.arc((x, y, x + 9, y + 7), 200, 340, WHITE, 2) for x in (5, 17) for y in (7, 17)])))
for v, row in {1: 0, 2: 1, 3: 2, 4: 3, 5: 4, 6: 5}.items():
    save(f"paint_{v}", cell(E, row * 10, 10, 8))

# tài nguyên
for v, i in {1: 0, 2: 5, 3: 3, 4: 16, 5: 15, 6: 19, 10: 6, 11: 19}.items():
    save(f"place_resource_{v}", cell(M, i, 6, 4))
save("place_resource_0", draw(lambda d: [d.ellipse((x, y, x + 12, y + 12), "#e0b070", INK) or d.ellipse((x + 4, y + 4, x + 8, y + 8), None, WOOD) for x, y in ((3, 17), (17, 17), (10, 6))]))
save("place_resource_7", draw(lambda d: (d.ellipse((3, 8, 24, 27), RED, INK), d.ellipse((8, 12, 16, 20), "#f29a8a"), d.line((21, 11, 28, 4), WHITE, 4), d.ellipse((25, 2, 31, 8), WHITE, INK))))
save("place_resource_8", draw(lambda d: (d.polygon((11, 9, 21, 9, 25, 15, 25, 29, 7, 29, 7, 15), WHITE, INK), d.rectangle((11, 3, 21, 9), BLUE, INK), d.rectangle((9, 18, 23, 24), BLUE))))
save("place_resource_9", draw(lambda d: (d.line((8, 24, 24, 8), INK, 7), d.line((8, 24, 24, 8), WHITE, 5), [d.ellipse((x, y, x + 7, y + 7), WHITE, INK) for x, y in ((2, 21), (7, 26), (19, 0), (24, 5))])))
save("place_resource_11", draw(lambda d: (d.pieslice((1, 12, 31, 44), 180, 360, "#e8cf8a", INK), [d.point((x, y), WOOD) for x in range(6, 27, 4) for y in (20, 24, 27)])))
save("place_resource_12", draw(lambda d: [(d.line((x, 29, 16 + (x - 16) * 1.6, 9), GOLD, 2), d.ellipse((13 + (x - 16) * 1.6, 2, 19 + (x - 16) * 1.6, 13), GOLD, INK)) for x in (11, 16, 21)]))

# vùng lãnh thổ, ngoại giao
save("toggle_kingdom_territory", draw(lambda d: (d.polygon((3, 25, 3, 9, 10, 16, 16, 5, 22, 16, 29, 9, 29, 25), GOLD, INK), d.rectangle((3, 25, 29, 29), RED, INK))))
save("toggle_settlement_territories", draw(lambda d: [(d.polygon((x, y + 7, x + 7, y, x + 14, y + 7), RED, INK), d.rectangle((x + 2, y + 7, x + 12, y + 14), WHITE, INK)) for x, y in ((2, 3), (17, 7), (7, 17))]))
save("conflict", draw(lambda d: (sword(d, 6, 26, 27, 4), sword(d, 26, 26, 5, 4))))
save("alliance", draw(lambda d: (d.ellipse((3, 9, 20, 25), None, GOLD, 4), d.ellipse((13, 9, 30, 25), None, BLUE, 4))))
save("secession", draw(lambda d: (d.pieslice((2, 4, 27, 29), 100, 260, GREEN, INK), d.pieslice((7, 3, 31, 28), 280, 80, RED, INK))))

# sinh vật & agent
save("butcher", draw(lambda d: (d.polygon((4, 5, 24, 5, 24, 19, 4, 17), STEEL, INK), d.line((23, 17, 29, 28), WOOD, 4), d.ellipse((7, 8, 10, 11), INK))))
save("herd", draw(lambda d: (d.line((9, 30, 9, 8), WOOD, 3), d.arc((9, 2, 23, 16), 180, 30, WOOD, 3), d.ellipse((15, 19, 29, 28), WHITE, INK), d.ellipse((25, 15, 31, 22), INK))))
save("agent_target", draw(lambda d: (d.ellipse((4, 4, 27, 27), None, RED, 3), d.line((16, 0, 16, 11), RED, 2), d.line((16, 20, 16, 31), RED, 2), d.line((0, 16, 11, 16), RED, 2), d.line((20, 16, 31, 16), RED, 2))))

def hero(color, ears=False):
    def fn(d):
        d.polygon((9, 30, 11, 16, 21, 16, 23, 30), color, INK)
        d.ellipse((10, 4, 22, 16), "#8fbf6a" if color == GREEN else "#f0c49a", INK)
        if ears: d.polygon((10, 9, 4, 4, 11, 13), "#f0c49a", INK); d.polygon((22, 9, 28, 4, 21, 13), "#f0c49a", INK)
        d.line((26, 3, 26, 30), WOOD, 2); d.polygon((26, 3, 17, 6, 26, 10), GOLD)
    return fn
for v, (color, ears) in enumerate([(BLUE, False), ("#2f7d5a", True), (GREEN, False), (RED, False)]):
    save(f"place_agent_{v}", draw(hero(color, ears)))
save("random_agent", draw(lambda d: (d.rounded_rectangle((4, 4, 27, 27), 4, WHITE, INK), [d.ellipse((x, y, x + 4, y + 4), INK) for x, y in ((8, 8), (20, 8), (14, 14), (8, 20), (20, 20))])))
print(len(list(OUT.glob("*.png"))), "icon")
