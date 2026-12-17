"""
新しいルール用のモデル(扇形・非常ベル)のテクスチャを作る

使い方 : python tools/Blender/make_rule_textures.py
  → Game/Assets/modelData/Guard/GuardSight.dds、Game/Assets/modelData/Alarm/EmergencyBell.dds
※ 先にこれを動かしてから、make_rule_models.py(Blender)でモデルを作る
※ 文字のフォントは BIZ UDゴシック(SIL Open Font License)
"""
import os
import subprocess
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


if __name__ == '__main__':
    save(sight(), 'Guard', 'GuardSight')
    save(bell(), 'Alarm', 'EmergencyBell')
    print('OK')
