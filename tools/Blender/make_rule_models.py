"""
新しいルール用のモデルを作る(警備員の見ている範囲の扇形・非常ベルのスイッチ・ポラロイドカメラ)

使い方 : blender.exe --background --factory-startup --python tools/Blender/make_rule_models.py [-- 作る物の名前(無ければ全部)]
  → Game/Assets/modelData/Guard/GuardSight.tkm
     Game/Assets/modelData/Alarm/EmergencyBell.tkm(箱)・EmergencyBellButton.tkm(押すボタン)
     Game/Assets/modelData/Camera/PolaroidCamera.tkm
     tools/Blender/work/GuardSight.blend・EmergencyBell.blend・PolaroidCamera.blend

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
def add_lathe(bm, layer, profile, uv, segments=32, center=(0.0, BUTTON_Z)):
    """断面(半径, 前への距離)を、中心(横, 高さ)を通る前後の軸で 1 周させる"""
    rings = []
    for radius, depth in profile:
        if radius == 0.0:
            rings.append([bm.verts.new((center[0], -depth, center[1]))])
        else:
            rings.append([bm.verts.new((center[0] + math.cos(2 * math.pi * i / segments) * radius, -depth,
                                        center[1] + math.sin(2 * math.pi * i / segments) * radius)) for i in range(segments)])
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


# ------------------------------------------------------------------ ポラロイドカメラ
# 今の手持ちカメラ(Camera.tkm)と同じ決まり : 原点は底の真ん中、高さ 180、レンズが前。ゲームでは cameraScale で小さくする
CAMERA_COLOR = {name: ((i + 0.5) / 8, 1 / 16) for i, name in enumerate(
    ('cream', 'cream_dark', 'charcoal', 'black', 'silver', 'red', 'white'))}


def add_solid(bm, layer, points, faces, bevel, uv, picture=None, picture_side=-1):
    """
    角を丸めた立体を足す。picture = (左, 上, 右, 下) を渡すと、前(picture_side = -1)か後ろ(1)の面に、テクスチャのその範囲を貼る
    """
    part = bmesh.new()
    part_layer = part.loops.layers.uv.new('UVMap')
    verts = [part.verts.new(p) for p in points]
    for face in faces:
        part.faces.new([verts[i] for i in face])
    bmesh.ops.recalc_face_normals(part, faces=part.faces)
    if bevel > 0:
        bmesh.ops.bevel(part, geom=list(part.edges), offset=bevel, segments=2, profile=0.5, affect='EDGES', clamp_overlap=True)
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
    for face in part.faces:
        face.normal_update()
        set_uv(face, part_layer, lambda _: uv)
    if picture:
        face = max((f for f in part.faces if f.normal.y * picture_side > 0.99), key=lambda f: f.calc_area())
        xs, zs = [v.co.x for v in face.verts], [v.co.z for v in face.verts]
        left, top, right, bottom = (value / 512 for value in picture)
        set_uv(face, part_layer, lambda p: (left + (p.x - min(xs)) / (max(xs) - min(xs)) * (right - left),
                                            top + (max(zs) - p.z) / (max(zs) - min(zs)) * (bottom - top)))
    mesh = bpy.data.meshes.new('part')
    part.to_mesh(mesh)
    part.free()
    bm.from_mesh(mesh)
    bpy.data.meshes.remove(mesh)


def make_camera():
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new('UVMap')
    color = CAMERA_COLOR

    def prism(half_width, profile, bevel, uv):
        """横から見た形(前への距離, 高さ)を、左右に伸ばす"""
        n = len(profile)
        points = [(x, -depth, height) for x in (-half_width, half_width) for depth, height in profile]
        faces = [list(range(n)), list(range(n, 2 * n))] + [[i, (i + 1) % n, (i + 1) % n + n, i + n] for i in range(n)]
        add_solid(bm, layer, points, faces, bevel, uv)

    def box(x0, x1, z0, z1, d0, d1, bevel, uv, picture=None, side=-1):
        """x = 前から見て右、z = 高さ、d = 前への距離"""
        points = [(x, -d, z) for d in (d0, d1) for x, z in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))]
        faces = [[0, 1, 2, 3], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]
        add_solid(bm, layer, points, faces, bevel, uv, picture, side)

    # 本体(下は写真の出る台、上は後ろへかたむく箱)
    prism(115, [(-80, 0), (95, 0), (95, 50), (56, 62), (56, 168), (44, 180), (-18, 180), (-80, 80)], 6, color['cream'])
    # 正面の黒い板
    box(-104, 104, 70, 160, 50, 61, 4, color['charcoal'])
    # レンズ(外の輪・内の輪・ガラス)
    center = (0, 114)
    add_lathe(bm, layer, [(45, 58), (45, 70), (42, 73), (38, 73)], color['silver'], 40, center)
    add_lathe(bm, layer, [(38, 73), (38, 84), (35.5, 87), (31, 87), (29, 78)], color['black'], 40, center)
    glass = add_lathe(bm, layer, [(29, 78), (20, 80.5), (10, 82), (0, 82.5)], color['black'], 40, center)
    for face in glass:
        set_uv(face, layer, lambda p: ((96 + (p.x - center[0]) / 29 * 94) / 512, (160 - (p.z - center[1]) / 29 * 94) / 512))
    # フラッシュ(前から見て右上)・のぞき窓(左上。後ろまで続く)
    box(50, 100, 118, 154, 56, 68, 2.5, color['silver'], (192, 64, 320, 160))
    box(-100, -54, 122, 154, 56, 66, 2.5, color['black'], (336, 64, 464, 160))
    box(-100, -54, 122, 154, -66, 20, 4, color['charcoal'], (336, 64, 464, 160), 1)
    # シャッターボタン(赤)・明るさを測る目
    add_lathe(bm, layer, [(17, 59), (17, 64), (15, 66), (13.5, 66)], color['silver'], 28, (-77, 92))
    add_lathe(bm, layer, [(13.5, 62), (13.5, 71), (11.5, 73), (0, 74)], color['red'], 28, (-77, 92))
    add_lathe(bm, layer, [(11, 59), (11, 65), (9, 66.5), (7, 66.5), (6, 63)], color['silver'], 24, (75, 92))
    add_lathe(bm, layer, [(6, 63), (0, 64.5)], color['black'], 24, (75, 92))
    # 写真の出る口・赤い線・名札
    box(-96, 96, 8, 26, 90, 98, 2, color['charcoal'])
    box(-88, 88, 14, 20, 92, 98.6, 0, color['black'])
    box(-104, 40, 34, 39, 90, 96, 0.5, color['red'])
    box(46, 106, 30, 43, 90, 96.5, 0.6, color['charcoal'], (212, 177, 428, 224))
    # 上の明るさのつまみ・後ろのフィルムのふた・左右のひもの金具
    box(30, 88, 176, 182, 6, 24, 1.5, color['charcoal'])
    box(52, 64, 178, 186, 9, 21, 1.5, color['white'])
    box(-94, 94, 10, 66, -84, -74, 3, color['cream_dark'])
    box(-20, 20, 54, 61, -87, -80, 1.5, color['charcoal'])
    for side in (-1, 1):
        box(*sorted((side * 112, side * 121)), 138, 150, 4, 22, 2, color['silver'])
    for face in bm.faces:
        face.normal_update()
    return to_object(bm, 'PolaroidCamera', 'PolaroidCamera')


def export(obj, *path):
    # 角(30 度より急な所)で法線を分ける
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    obj.data.set_sharp_from_angle(angle=math.radians(30))
    bpy.context.view_layer.update()
    for name, vertex_count, triangle_count in tkm_export.export_tkm(os.path.join(MODEL_DIR, *path), [obj]):
        print('RESULT %s vertex %d triangle %d' % (name, vertex_count, triangle_count))


# .blend の名前 : [(作る関数, フォルダ, ファイルの名前)]
MODELS = {
    'GuardSight': [(make_sight, 'Guard', 'GuardSight.tkm')],
    'EmergencyBell': [(make_bell, 'Alarm', 'EmergencyBell.tkm'), (make_button, 'Alarm', 'EmergencyBellButton.tkm')],
    'PolaroidCamera': [(make_camera, 'Camera', 'PolaroidCamera.tkm')],
}
for blend_name in (sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else MODELS):
    reset()
    for make, folder, file_name in MODELS[blend_name]:
        export(make(), folder, file_name)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'work', blend_name + '.blend'))
