"""
新しいルール用のモデルを作る(警備員の見ている範囲の扇形・非常ベルのスイッチ)

使い方 : blender.exe --background --factory-startup --python tools/Blender/make_rule_models.py
  → Game/Assets/modelData/Guard/GuardSight.tkm
     Game/Assets/modelData/Alarm/EmergencyBell.tkm(箱)・EmergencyBellButton.tkm(押すボタン)
     tools/Blender/work/GuardSight.blend・EmergencyBell.blend

決まりごと
  - 前は Blender の -Y(ゲームの +Z)、上は Z
  - ゲームは左手系なので、Blender の形は左右が逆に映る。文字が裏返らないように、
    「ゲームで見た時の形」で作ってから、オブジェクトの X の大きさを -1 にしている
    (そのため、Blender の画面では文字が逆に見える。書き出すと正しくなる)
  - UV の縦は、ゲームに合わせて上が 0(Blender の画面では、上下も逆に見える)
"""
import math
import os
import sys
import bmesh
import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import tkm_export

MODEL_DIR = os.path.abspath(os.path.join(HERE, '..', '..', 'Game', 'Assets', 'modelData'))

# ---- 扇形(半径 100 で作る。ゲームでは「見える距離 / 100」を大きさにする)
SIGHT_RADIUS = 100.0
SIGHT_ANGLE_DEG = 90.0      # 開いている角度(左右を合わせて)。大きさでは変えられないので、変える時はここを直して作り直す
SIGHT_STEP_DEG = 3.0        # 円の細かさ
SIGHT_EDGE = 1.6            # ふちの線の太さ
SIGHT_START = 8.0           # 警備員の足元は空ける
SIGHT_BAND = 3.0            # 帯の太さ
SIGHT_GAP = 5.0             # 帯と帯の間(ここから床が見える)

# ---- 非常ベル(原点は、箱の裏の真ん中 = 壁に付く所)
BELL_W, BELL_H, BELL_D = 36.0, 48.0, 9.0
BUTTON_Z = BELL_H / 2 - BELL_H * 288 / 512      # テクスチャのくぼみの中心に合わせる
SWATCH_RED, SWATCH_DARK, SWATCH_GRAY, SWATCH_WHITE = ((0.875, (i + 0.5) / 4) for i in range(4))


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def to_object(bm, name, texture):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    material = bpy.data.materials.new(name)
    material['tkm_albedo'] = texture + '.tga'
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name, mesh)
    obj.scale.x = -1.0
    bpy.context.scene.collection.objects.link(obj)
    return obj


def set_uv(face, layer, uv_of):
    for loop in face.loops:
        loop[layer].uv = uv_of(loop.vert.co)


# ------------------------------------------------------------------ 扇形
def make_sight():
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new('UVMap')
    half = math.radians(SIGHT_ANGLE_DEG / 2)
    count = round(SIGHT_ANGLE_DEG / SIGHT_STEP_DEG)
    edge_uv, band_uv = (0.75, 0.5), (0.25, 0.5)

    def point(radius, angle):
        return (math.sin(angle) * radius, -math.cos(angle) * radius, 0.0)

    def add(points, uv):
        face = bm.faces.new([bm.verts.new(p) for p in points])
        face.normal_update()
        if face.normal.z < 0:
            face.normal_flip()
        set_uv(face, layer, lambda _: uv)

    def arc(inner, outer, uv, margin):
        """margin : 左右のふちの線に重ならないように空ける長さ"""
        inner_half, outer_half = half - margin / inner, half - margin / outer
        for i in range(count):
            t0, t1 = -1 + 2 * i / count, -1 + 2 * (i + 1) / count
            add([point(inner, inner_half * t0), point(inner, inner_half * t1),
                 point(outer, outer_half * t1), point(outer, outer_half * t0)], uv)

    # 帯(警備員から遠い方へ、波のように並べる)
    radius = SIGHT_START + SIGHT_GAP
    while radius + SIGHT_BAND < SIGHT_RADIUS - SIGHT_EDGE - 1.0:
        arc(radius, radius + SIGHT_BAND, band_uv, SIGHT_EDGE)
        radius += SIGHT_BAND + SIGHT_GAP
    # 外側のふち
    arc(SIGHT_RADIUS - SIGHT_EDGE, SIGHT_RADIUS, edge_uv, 0.0)
    # 左右のふち
    for side in (-1, 1):
        a = half * side
        outer = SIGHT_RADIUS - SIGHT_EDGE
        add([point(SIGHT_START, a), point(outer, a),
             point(outer, a - side * SIGHT_EDGE / outer), point(SIGHT_START, a - side * SIGHT_EDGE / SIGHT_START)], edge_uv)
    return to_object(bm, 'GuardSight', 'GuardSight')


# ------------------------------------------------------------------ 非常ベル
def add_lathe(bm, layer, profile, uv, segments=32):
    """断面(半径, 前への距離)を、ボタンの中心の前後の軸で 1 周させる"""
    rings = []
    for radius, depth in profile:
        if radius == 0.0:
            rings.append([bm.verts.new((0.0, -depth, BUTTON_Z))])
        else:
            rings.append([bm.verts.new((math.cos(2 * math.pi * i / segments) * radius, -depth,
                                        BUTTON_Z + math.sin(2 * math.pi * i / segments) * radius)) for i in range(segments)])
    face_list = []
    for a, b in zip(rings, rings[1:]):
        for i in range(segments):
            j = (i + 1) % segments
            points = [a[i], a[j], b[j], b[i]] if len(b) > 1 else [a[i], a[j], b[0]]
            face_list.append(bm.faces.new(points))
    for face in face_list:
        set_uv(face, layer, lambda _: uv)
        face.smooth = True
    return face_list


def make_bell():
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new('UVMap')
    w, h, bevel = BELL_W / 2, BELL_H / 2, 1.5
    # 奥・正面の手前・正面(角を落とす)
    ring_list = []
    for x, z, depth in ((w, h, 0.0), (w, h, BELL_D - bevel), (w - bevel, h - bevel, BELL_D)):
        ring_list.append([bm.verts.new(p) for p in ((-x, -depth, -z), (x, -depth, -z), (x, -depth, z), (-x, -depth, z))])
    for a, b in zip(ring_list, ring_list[1:]):
        for i in range(4):
            j = (i + 1) % 4
            set_uv(bm.faces.new([a[i], a[j], b[j], b[i]]), layer, lambda _: SWATCH_RED)
    front = bm.faces.new(ring_list[2])
    set_uv(front, layer, lambda p: ((p.x + w) / BELL_W * 0.75, (h - p.z) / BELL_H))
    # 裏は壁に付くので、面を作らない
    # ボタンの周りの輪
    ring = [(11.0, BELL_D - 0.2), (11.0, BELL_D + 2.2), (10.4, BELL_D + 2.8), (9.0, BELL_D + 2.8), (8.4, BELL_D + 2.2), (8.4, BELL_D - 0.2)]
    add_lathe(bm, layer, ring, SWATCH_GRAY)
    for face in bm.faces:
        face.normal_update()
    return to_object(bm, 'EmergencyBell', 'EmergencyBell')


def make_button():
    """箱と同じ原点。押す時は、奥(ゲームの -Z)へ 3 くらい動かす"""
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new('UVMap')
    front = BELL_D + 5.0
    add_lathe(bm, layer, [(7.8, BELL_D - 3.2), (7.8, front - 1.4), (7.2, front - 0.4), (5.6, front), (0.0, front + 0.5)], SWATCH_WHITE)
    for face in bm.faces:
        face.normal_update()
    return to_object(bm, 'EmergencyBellButton', 'EmergencyBell')


def export(obj, *path):
    # 角(30 度より急な所)で法線を分ける
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    obj.data.set_sharp_from_angle(angle=math.radians(30))
    bpy.context.view_layer.update()
    for name, vertex_count, triangle_count in tkm_export.export_tkm(os.path.join(MODEL_DIR, *path), [obj]):
        print('RESULT %s vertex %d triangle %d' % (name, vertex_count, triangle_count))


reset()
export(make_sight(), 'Guard', 'GuardSight.tkm')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'work', 'GuardSight.blend'))
reset()
export(make_bell(), 'Alarm', 'EmergencyBell.tkm')
export(make_button(), 'Alarm', 'EmergencyBellButton.tkm')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'work', 'EmergencyBell.blend'))
