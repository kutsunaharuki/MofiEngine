"""
主人公の「両手でカメラを持ったまま動く」アニメーションを作る

使い方 : python tools/Animation/make_hold_camera_anim.py
  読む物 : Game/Assets/animData/Boy/ の HoldCamera.tka(腕の形)と、Idle・Walk・Run・CrouchHide・CrouchWalk.tka(土台)
  作る物 : 同じフォルダの Idle_Hold.tka など 5 つ
  ※ 読む物を作り直したら、もう一度実行する(自動では変わらない)

しくみ
  - 足・腰・背中・頭は土台のまま、両肩から先の骨だけを HoldCamera の最初のフレームの形に置きかえる
  - tka の行列は「親の骨から見た」ものなので、そのままコピーすれば、腕は土台の胸の動きについていく
"""
import os
import struct

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
ANIMATION_FOLDER = os.path.join(ROOT, "Game", "Assets", "animData", "Boy")
SKELETON_PATH = os.path.join(ROOT, "Game", "Assets", "modelData", "Boy", "Boy.tks")

# 腕の形を取るアニメーション
HOLD_NAME = "HoldCamera"
# 土台にするアニメーション
BASE_NAME_LIST = ("Idle", "Walk", "Run", "CrouchHide", "CrouchWalk")
# この骨から先を全部置きかえる
ARM_ROOT_LIST = ("mixamorig:LeftShoulder", "mixamorig:RightShoulder")

# ファイルの先頭: キーの数・イベントの数 / キー 1 つ: 骨の番号・時間・行列(4 行 3 列)
HEADER = struct.Struct("<II")
KEY = struct.Struct("<If48s")


def read_skeleton(path):
    """tks を読んで、骨の名前と親の番号の一覧を返す"""
    with open(path, "rb") as f:
        data = f.read()
    (count,), offset = struct.unpack_from("<i", data, 0), 4
    bone_list = []
    for _ in range(count):
        length = data[offset]
        name = data[offset + 1:offset + 1 + length].decode("ascii")
        offset += length + 2
        (parent,) = struct.unpack_from("<i", data, offset)
        offset += 4 + 96  # 親の番号 + バインドポーズと、その逆
        bone_list.append((name, parent))
    return bone_list


def read_tka(path):
    """tka を読んで、キー(骨の番号, 時間, 行列)の一覧を返す"""
    with open(path, "rb") as f:
        data = f.read()
    key_count, event_count = HEADER.unpack_from(data, 0)
    if event_count != 0 or len(data) != HEADER.size + KEY.size * key_count:
        raise ValueError("イベントの入った tka には対応していません: " + path)
    return [KEY.unpack_from(data, HEADER.size + KEY.size * i) for i in range(key_count)]


def find_arm_bones(bone_list):
    """両肩と、その先の骨の番号を全部集める"""
    arm_set = set()
    for no in range(len(bone_list)):
        current = no
        while current >= 0:
            if bone_list[current][0] in ARM_ROOT_LIST:
                arm_set.add(no)
                break
            current = bone_list[current][1]
    return arm_set


def main():
    arm_set = find_arm_bones(read_skeleton(SKELETON_PATH))

    # 腕の形(骨の番号 → 最初のフレームの行列)
    hold_pose = {}
    for bone_no, _, matrix in read_tka(os.path.join(ANIMATION_FOLDER, HOLD_NAME + ".tka")):
        hold_pose.setdefault(bone_no, matrix)
    if not arm_set or not arm_set <= hold_pose.keys():
        raise ValueError("腕の骨がそろっていません")

    for base_name in BASE_NAME_LIST:
        key_list = read_tka(os.path.join(ANIMATION_FOLDER, base_name + ".tka"))
        out_path = os.path.join(ANIMATION_FOLDER, base_name + "_Hold.tka")
        with open(out_path, "wb") as f:
            f.write(HEADER.pack(len(key_list), 0))
            for bone_no, time, matrix in key_list:
                f.write(KEY.pack(bone_no, time, hold_pose[bone_no] if bone_no in arm_set else matrix))
        print("%s : キー %d・入れ替えた骨 %d" % (os.path.basename(out_path), len(key_list), len(arm_set)))


if __name__ == "__main__":
    main()
