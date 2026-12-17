"""
新しいルール用のモデル(扇形・非常ベル・ポラロイドカメラ)のテクスチャを作る

使い方 : python tools/Blender/make_rule_textures.py [作る物の名前(無ければ全部)]
  → Game/Assets/modelData/Guard/GuardSight.dds、Game/Assets/modelData/Alarm/EmergencyBell.dds、
     Game/Assets/modelData/Camera/PolaroidCamera.dds
※ 先にこれを動かしてから、make_rule_models.py(Blender)でモデルを作る
※ 文字のフォントは BIZ UDゴシック(SIL Open Font License)
"""
import os
import subprocess
import sys
import tempfile
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
MODEL_DIR = os.path.join(ROOT, 'Game', 'Assets', 'modelData')
TEXCONV = os.path.join(ROOT, 'tools', '3dsMaxScripts', 'texconv.exe')
FONT = 'C:/Windows/Fonts/BIZ-UDGothicB.ttc'

RED, DARK_RED = (200, 30, 34), (126, 16, 22)
WHITE, GRAY, BLACK = (240, 238, 230), (176, 178, 184), (30, 28, 30)


def save(img, folder, name):
    """ミップマップ付きの DXT1 にする(遠くでちらつかないように)"""
    out_dir = os.path.join(MODEL_DIR, folder)
    os.makedirs(out_dir, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        png = os.path.join(temp, name + '.png')
        img.save(png)
        subprocess.run([TEXCONV, '-nologo', '-y', '-f', 'BC1_UNORM', '-o', out_dir, png],
                       check=True, stdout=subprocess.DEVNULL)
    # texconv は拡張子を大文字にすることがあるので、小文字にそろえる
    for file_name in os.listdir(out_dir):
        if file_name.lower() == (name + '.dds').lower() and file_name != name + '.dds':
            os.rename(os.path.join(out_dir, file_name), os.path.join(out_dir, name + '.dds'))


def sight():
    """左半分 = 面の帯、右半分 = ふちの線"""
    img = Image.new('RGB', (64, 64), (84, 190, 240))
    ImageDraw.Draw(img).rectangle([32, 0, 63, 63], fill=(214, 244, 255))
    return img


def bell():
    """左の 384 x 512 = 箱の正面、右の 128 x 512 = 無地の色(上から 128 ごとに 赤・暗い赤・灰色・白)"""
    s = 2
    img = Image.new('RGB', (512 * s, 512 * s), RED)
    d = ImageDraw.Draw(img)
    box = lambda x0, y0, x1, y1, r, c: d.rounded_rectangle([x0 * s, y0 * s, x1 * s, y1 * s], r * s, fill=c)
    # 上の名札
    box(34, 34, 350, 134, 12, DARK_RED)
    box(40, 40, 344, 128, 8, WHITE)
    d.text((192 * s, 85 * s), '非常ベル', font=ImageFont.truetype(FONT, 66 * s), fill=RED, anchor='mm')
    # ボタンの周りのくぼみ(ボタンの中心は、箱の真ん中より少し下)
    d.ellipse([(192 - 118) * s, (288 - 118) * s, (192 + 118) * s, (288 + 118) * s], fill=DARK_RED)
    # 下の文字
    box(72, 432, 312, 488, 8, DARK_RED)
    d.text((192 * s, 461 * s), '強く押す', font=ImageFont.truetype(FONT, 40 * s), fill=WHITE, anchor='mm')
    for i, color in enumerate((RED, DARK_RED, GRAY, WHITE)):
        d.rectangle([384 * s, i * 128 * s, 512 * s, (i + 1) * 128 * s], fill=color)
    return img.resize((512, 512), Image.LANCZOS)


def polaroid():
    """上の段 = 無地の色 8 つ(64 ごと)、その下 = レンズ・フラッシュ・のぞき窓・名札"""
    s = 4
    cream = (236, 228, 208)
    img = Image.new('RGB', (512 * s, 512 * s), cream)
    d = ImageDraw.Draw(img)
    rect = lambda x0, y0, x1, y1, c: d.rectangle([x0 * s, y0 * s, x1 * s - 1, y1 * s - 1], fill=c)
    ring = lambda x, y, r, c: d.ellipse([(x - r) * s, (y - r) * s, (x + r) * s, (y + r) * s], fill=c)
    # 生成り・こい生成り・炭・黒・銀・赤・白・予備(生成り)。make_rule_models.py の CAMERA_COLOR と同じ順
    for i, color in enumerate((cream, (196, 186, 164), (52, 52, 58), (16, 16, 20), (168, 170, 176), (217, 51, 64), WHITE, cream)):
        rect(i * 64, 0, (i + 1) * 64, 64, color)
    # レンズ(中心 96,160・半径 96)。奥へ行くほど暗く、左上に光
    rect(0, 64, 192, 256, (16, 16, 20))
    for r, color in ((96, (24, 24, 30)), (80, (44, 46, 56)), (74, (14, 16, 24)), (60, (26, 38, 66)), (44, (36, 54, 96)), (28, (12, 16, 30)), (14, (4, 4, 8))):
        ring(96, 160, r, color)
    ring(68, 130, 13, (196, 216, 240))
    ring(122, 190, 6, (110, 136, 184))
    # フラッシュ(縦のみぞ)
    rect(192, 64, 320, 160, (226, 234, 240))
    for x in range(196, 320, 12):
        rect(x, 64, x + 4, 160, (188, 200, 212))
    rect(248, 104, 264, 120, (255, 246, 214))
    # のぞき窓(ななめの光)
    rect(336, 64, 464, 160, (22, 28, 42))
    d.polygon([(352 * s, 160 * s), (392 * s, 64 * s), (416 * s, 64 * s), (376 * s, 160 * s)], fill=(70, 88, 122))
    # 名札
    rect(208, 172, 432, 228, (52, 52, 58))
    d.text((320 * s, 200 * s), 'INSTANT', font=ImageFont.truetype(FONT, 46 * s), fill=cream, anchor='mm')
    return img.resize((512, 512), Image.LANCZOS)


TEXTURES = {
    'GuardSight': (sight, 'Guard'),
    'EmergencyBell': (bell, 'Alarm'),
    'PolaroidCamera': (polaroid, 'Camera'),
}

if __name__ == '__main__':
    for name in sys.argv[1:] or TEXTURES:
        make, folder = TEXTURES[name]
        save(make(), folder, name)
    print('OK')
