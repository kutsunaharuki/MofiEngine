"""
新しいルール用の UI の絵を作る(評価ポイントのゲージ・ポラロイド・パトカーのバー)

使い方 : python tools/Sprite/make_ui_sprites.py <出力先(spriteData/UI)> [確認用の PNG を出すフォルダ]
※ 4 倍の大きさで描いてから縮めて、ふちをなめらかにする
※ 形式はほかの UI と同じ、圧縮しない 32 ビット(BGRA)の DDS
"""
import os
import random
import struct
import sys
from PIL import Image, ImageDraw, ImageFilter

S = 4                               # 何倍で描くか
OUTLINE = (28, 20, 14, 255)         # 黒ふち(タイトルのカメラ・矢印と同じ感じの黒)
DARK = (20, 20, 26, 217)            # UIStyle.json の mainColor
LIGHT = (242, 237, 224, 255)        # UIStyle.json の subColor


def canvas(w, h):
    return Image.new('RGBA', (w * S, h * S), (0, 0, 0, 0))


def sc(points):
    return [tuple(v * S for v in p) for p in points]


def gradient(size, top, bottom):
    """上から下へ色が変わる絵"""
    w, h = size
    line = Image.new('RGBA', (1, h))
    for y in range(h):
        t = y / max(1, h - 1)
        line.putpixel((0, y), tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)))
    return line.resize((w, h))


def fill(img, draw_shape, top, bottom=None):
    """draw_shape で描いた形の中を、グラデーションで塗る"""
    mask = Image.new('L', img.size, 0)
    draw_shape(ImageDraw.Draw(mask))
    box = mask.getbbox()
    if box is None:
        return
    layer = Image.new('RGBA', img.size, (0, 0, 0, 0))
    layer.paste(gradient((box[2] - box[0], box[3] - box[1]), top, bottom or top), box[:2])
    layer.putalpha(Image.composite(layer.getchannel('A'), Image.new('L', img.size, 0), mask))
    img.alpha_composite(layer)


def poly(points):
    return lambda d: d.polygon(sc(points), fill=255)


def rect(x0, y0, x1, y1, r=0):
    return lambda d: d.rounded_rectangle([x0 * S, y0 * S, x1 * S - 1, y1 * S - 1], r * S, fill=255)


def circle(cx, cy, r):
    return lambda d: d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S], fill=255)


def outlined(img, shapes, width):
    """形の集まりの外側に、黒ふちを付ける"""
    mask = Image.new('L', img.size, 0)
    for shape in shapes:
        shape(ImageDraw.Draw(mask))
    # 丸い筆で太らせる(ぼかしてから、はっきりさせる)
    n = width * S
    grown = mask
    while n > 0:
        step = min(n, 4)
        grown = grown.filter(ImageFilter.MaxFilter(step * 2 + 1))
        n -= step
    grown = grown.filter(ImageFilter.GaussianBlur(S * 1.5)).point(lambda v: max(0, min(255, (v - 96) * 4)))
    img.paste(Image.new('RGBA', img.size, OUTLINE), (0, 0), grown)


def finish(img, bleed=OUTLINE):
    """元の大きさに縮めて、すけている所の色を決める(拡大・縮小した時に、ふちに変な色が出ないように)"""
    small = img.resize((img.width // S, img.height // S), Image.LANCZOS)
    back = Image.new('RGBA', small.size, bleed[:3] + (0,))
    clear = small.getchannel('A').point(lambda v: 255 if v == 0 else 0)
    small.paste(back, (0, 0), clear)
    return small


def save_dds(img, path):
    w, h = img.size
    header = struct.pack('<4s7I44x', b'DDS ', 124, 0x100F, h, w, w * 4, 0, 0)
    header += struct.pack('<2I4s5I', 32, 0x41, b'\0\0\0\0', 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000)
    header += struct.pack('<5I', 0x1000, 0, 0, 0, 0)
    assert len(header) == 128
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(header + img.tobytes('raw', 'BGRA'))


# ---------------------------------------------------------------- 評価ポイントのゲージ
# 重ねる順 : Back → Fill(左端を基準に、横の大きさを 0 ~ 1 にする) → Line → Frame
GAUGE_W, GAUGE_H, GAUGE_EDGE = 640, 64, 12


def gauge_back():
    img = canvas(GAUGE_W, GAUGE_H)
    fill(img, rect(4, 4, GAUGE_W - 4, GAUGE_H - 4, 16), DARK)
    return finish(img)


def gauge_fill():
    # 横に縮めても崩れないように、横には何も変化を付けない
    w, h = GAUGE_W - GAUGE_EDGE * 2, GAUGE_H - GAUGE_EDGE * 2
    img = canvas(w, h)
    fill(img, rect(0, 0, w, h), (255, 222, 92, 255), (240, 160, 24, 255))
    fill(img, rect(0, 5, w, 12), (255, 246, 190, 170))
    return finish(img, (240, 160, 24))


def gauge_frame():
    img = canvas(GAUGE_W, GAUGE_H)
    d = ImageDraw.Draw(img)
    box = lambda m: [m * S, m * S, (GAUGE_W - m) * S - 1, (GAUGE_H - m) * S - 1]
    d.rounded_rectangle(box(0), 20 * S, fill=OUTLINE)
    d.rounded_rectangle(box(4), 16 * S, fill=LIGHT)
    d.rounded_rectangle(box(9), 11 * S, fill=OUTLINE)
    d.rounded_rectangle(box(GAUGE_EDGE), 8 * S, fill=(0, 0, 0, 0))
    return finish(img)


def gauge_line():
    """合格の線。上の三角の先と線の真ん中が、合格点の位置"""
    img = canvas(40, 96)
    shapes = [poly([(6, 6), (34, 6), (20, 26)]), rect(17, 20, 23, 90, 2)]
    outlined(img, shapes, 3)
    fill(img, shapes[0], (255, 92, 92, 255), (214, 40, 48, 255))
    fill(img, shapes[1], (255, 255, 255, 255))
    return finish(img)


# ---------------------------------------------------------------- ポラロイド
# 重ねる順 : 写真(640 x 360) → Undeveloped(だんだん透明にする) → Frame
PHOTO_W, PHOTO_H = 640, 360
FRAME_SIDE, FRAME_TOP, FRAME_BOTTOM = 32, 32, 112


def polaroid_frame():
    w, h = PHOTO_W + FRAME_SIDE * 2, PHOTO_H + FRAME_TOP + FRAME_BOTTOM
    img = canvas(w, h)
    fill(img, rect(0, 0, w, h, 7), (252, 250, 244, 255), (234, 229, 217, 255))
    d = ImageDraw.Draw(img)
    x0, y0, x1, y1 = FRAME_SIDE, FRAME_TOP, FRAME_SIDE + PHOTO_W, FRAME_TOP + PHOTO_H
    # 写真の周りの段差(上と左は影、下と右は光)
    d.rectangle([(x0 - 3) * S, (y0 - 3) * S, (x1 + 3) * S - 1, (y1 + 3) * S - 1], fill=(255, 255, 255, 255))
    d.polygon(sc([(x0 - 3, y1 + 3), (x0 - 3, y0 - 3), (x1 + 3, y0 - 3), (x1, y0), (x0, y0), (x0, y1)]), fill=(186, 178, 164, 255))
    small = finish(img, (240, 236, 226))
    # 写真の窓は、きっちり 640 x 360 で開ける
    small.paste((240, 236, 226, 0), (x0, y0, x1, y1))
    return small


def polaroid_undeveloped():
    """まだ何も見えていない写真の面(青みのある灰色に、薬のむら)"""
    rnd = random.Random(7)
    base = gradient((PHOTO_W, PHOTO_H), (92, 106, 112, 255), (58, 68, 76, 255))
    noise = Image.new('L', (16, 9))
    noise.putdata([rnd.randrange(256) for _ in range(16 * 9)])
    noise = noise.resize((PHOTO_W, PHOTO_H), Image.BICUBIC).point(lambda v: v * 46 // 255)
    img = Image.composite(Image.new('RGBA', base.size, (150, 160, 150, 255)), base, noise)
    return img


# ---------------------------------------------------------------- パトカーのバー
# 重ねる順 : RouteBar → Museum(右端) → PoliceCar → Lamp(赤と青を、交互に出す)
CAR_W, CAR_H = 224, 128
LAMP_RED = [(92, 16), (113, 16), (113, 31), (88, 31)]
LAMP_BLUE = [(113, 16), (134, 16), (138, 31), (113, 31)]


def police_car():
    img = canvas(CAR_W, CAR_H)
    cabin = [(58, 66), (78, 33), (142, 33), (170, 66)]
    body = rect(12, 62, 212, 100, 13)
    hood = [(160, 62), (196, 66), (212, 80), (160, 84)]
    wheels = [(56, 100), (168, 100)]
    shapes = [poly(cabin), body, poly(hood), poly(LAMP_RED), poly(LAMP_BLUE)] + [circle(x, y, 18) for x, y in wheels]
    outlined(img, shapes, 5)
    # 上は白、下は黒
    fill(img, poly(cabin), (255, 255, 255, 255), (214, 220, 232, 255))
    fill(img, body, (74, 78, 92, 255), (34, 36, 46, 255))
    fill(img, rect(12, 62, 212, 76, 10), (255, 255, 255, 255), (222, 227, 238, 255))
    # 窓
    fill(img, poly([(70, 62), (84, 39), (108, 39), (108, 62)]), (126, 172, 204, 255), (58, 92, 124, 255))
    fill(img, poly([(115, 62), (115, 39), (138, 39), (157, 62)]), (126, 172, 204, 255), (58, 92, 124, 255))
    # ドアの線・取っ手・ライト
    fill(img, rect(110, 64, 113, 96), OUTLINE)
    fill(img, rect(92, 80, 104, 84, 2), (200, 206, 218, 255))
    fill(img, rect(134, 80, 146, 84, 2), (200, 206, 218, 255))
    fill(img, rect(200, 74, 212, 86, 4), (255, 240, 160, 255), (250, 200, 70, 255))
    fill(img, rect(12, 72, 20, 84, 3), (240, 80, 80, 255), (190, 30, 36, 255))
    # 赤と青のランプ(消えている時の色)
    fill(img, poly(LAMP_RED), (196, 52, 58, 255), (140, 24, 30, 255))
    fill(img, poly(LAMP_BLUE), (58, 92, 196, 255), (28, 48, 140, 255))
    for x, y in wheels:
        fill(img, circle(x, y, 18), OUTLINE)
        fill(img, circle(x, y, 10), (226, 230, 238, 255), (150, 156, 170, 255))
        fill(img, circle(x, y, 4), OUTLINE)
    return finish(img)


def police_lamp(points, color):
    """光っているランプ(パトカーと同じ大きさなので、同じ位置に重ねる)"""
    img = canvas(CAR_W, CAR_H)
    cx = sum(p[0] for p in points) / 4
    glow = Image.new('L', img.size, 0)
    ImageDraw.Draw(glow).ellipse([(cx - 22) * S, 3 * S, (cx + 22) * S, 43 * S], fill=190)
    glow = glow.filter(ImageFilter.GaussianBlur(7 * S))
    layer = Image.new('RGBA', img.size, color + (255,))
    layer.putalpha(glow)
    img.alpha_composite(layer)
    fill(img, poly(points), tuple(min(255, c + 130) for c in color) + (255,), color + (255,))
    return finish(img, color)


def museum():
    img = canvas(128, 128)
    roof = [(10, 46), (64, 12), (118, 46)]
    steps = [rect(14, 100, 114, 109, 1), rect(8, 109, 120, 119, 1)]
    beam = rect(16, 46, 112, 57, 1)
    wall = rect(22, 56, 106, 101)
    outlined(img, [poly(roof), beam, wall] + steps, 5)
    stone, shade = (255, 252, 242, 255), (222, 211, 188, 255)
    fill(img, wall, (120, 100, 88, 255), (82, 66, 60, 255))
    fill(img, poly(roof), stone, shade)
    fill(img, poly([(30, 41), (64, 20), (98, 41)]), (186, 60, 66, 255), (150, 34, 44, 255))
    fill(img, beam, stone, shade)
    fill(img, rect(16, 55, 112, 58), OUTLINE)
    for x in (24, 43, 73, 92):
        fill(img, rect(x, 58, x + 12, 100), stone, shade)
        fill(img, rect(x + 8, 58, x + 12, 100), (190, 176, 152, 255))
    fill(img, rect(57, 74, 71, 100, 3), (52, 38, 36, 255))
    for step in steps:
        fill(img, step, stone, shade)
    fill(img, rect(14, 107, 114, 109), (170, 156, 134, 255))
    return finish(img)


def route_bar():
    """道。左端が出発、右端が美術館"""
    w, h = 960, 40
    img = canvas(w, h)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, w * S - 1, h * S - 1], 20 * S, fill=OUTLINE)
    fill(img, rect(4, 4, w - 4, h - 4, 16), (98, 98, 108, 255), (70, 70, 80, 255))
    for x in range(30, w - 50, 60):
        fill(img, rect(x, 17, x + 34, 23, 2), LIGHT)
    return finish(img)


SPRITES = {
    'Score/ScoreGaugeBack.DDS': gauge_back,
    'Score/ScoreGaugeFill.DDS': gauge_fill,
    'Score/ScoreGaugeLine.DDS': gauge_line,
    'Score/ScoreGaugeFrame.DDS': gauge_frame,
    'Polaroid/PolaroidFrame.DDS': polaroid_frame,
    'Polaroid/PolaroidUndeveloped.DDS': polaroid_undeveloped,
    'PoliceCar/RouteBar.DDS': route_bar,
    'PoliceCar/Museum.DDS': museum,
    'PoliceCar/PoliceCar.DDS': police_car,
    'PoliceCar/PoliceCarLampRed.DDS': lambda: police_lamp(LAMP_RED, (255, 48, 48)),
    'PoliceCar/PoliceCarLampBlue.DDS': lambda: police_lamp(LAMP_BLUE, (56, 112, 255)),
}


def main():
    out_dir = sys.argv[1]
    png_dir = sys.argv[2] if len(sys.argv) > 2 else None
    for name, make in SPRITES.items():
        img = make()
        save_dds(img, os.path.join(out_dir, name))
        if png_dir:
            os.makedirs(png_dir, exist_ok=True)
            img.save(os.path.join(png_dir, os.path.basename(name).replace('.DDS', '.png')))
        print(name, img.size)


if __name__ == '__main__':
    main()
