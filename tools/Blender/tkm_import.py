"""
tkm_import.py : k2Engine の .tkm を Blender に読み込む

使い方(どちらか)
  A. Blender の「スクリプト作成」タブでこのファイルを開いて ▶(スクリプト実行)
     → 「ファイル > インポート > k2Engine tkm (.tkm)」が増える
  B. コマンドラインから
     blender.exe --background --python tkm_import.py -- 入力.tkm [保存する.blend]

決まりごと(tkm の中身。k2EngineLow/tkFile/TkmFile.cpp の読み込みと同じ)
  - 大きさはそのまま(Blender の 1 = ゲームの 1。壁の板は 400)。上は Z(3ds Max と同じ)
  - 三角形の番号は 1 から始まる(3ds Max の名残。エンジンが読む時に 1 引く)
  - 面の表は反時計回り(Blender と同じ)
  - UV はそのまま
  - テクスチャはモデルと同じフォルダの .dds
  - マテリアルには、tkm のテクスチャ名 5 つをカスタムプロパティ(tkm_albedo など)で残す。
    tkm_export.py はこれを見て、同じ名前で書き出す
"""

import os
import struct
import sys

import bmesh
import bpy

bl_info = {
    "name": "k2Engine tkm Import",
    "blender": (4, 0, 0),
    "category": "Import-Export",
}

# 読み込める版
TKM_VERSION = 100
# 頂点 1 つの形: 位置 3・法線 3・UV 2・スキンの重み 4(float)、骨の番号 4(int16)
VERTEX_FORMAT = "<3f3f2f4f4h"
VERTEX_SIZE = struct.calcsize(VERTEX_FORMAT)  # 56
# マテリアルが持つテクスチャの名前(この順で 5 つ並んでいる)
TEXTURE_KEY_LIST = ("tkm_albedo", "tkm_normal", "tkm_specular", "tkm_reflection", "tkm_refraction")


def read_string(f):
    """長さ(uint32) + 文字 + 終わりの 0。長さ 0 の時は文字も 0 も無い"""
    (length,) = struct.unpack("<I", f.read(4))
    if length == 0:
        return ""
    return f.read(length + 1)[:-1].decode("ascii", "replace")


def read_tkm(path):
    """tkm を読んで、メッシュパーツの一覧を返す"""
    part_list = []
    with open(path, "rb") as f:
        version, _is_flat, part_count = struct.unpack("<BBH", f.read(4))
        if version != TKM_VERSION:
            raise ValueError("tkm の版がちがいます: %d (読めるのは %d)" % (version, TKM_VERSION))

        for _ in range(part_count):
            material_count, vertex_count, index_size = struct.unpack("<IIB3x", f.read(12))

            material_list = [[read_string(f) for _ in TEXTURE_KEY_LIST] for _ in range(material_count)]

            vertex_list = []
            for _ in range(vertex_count):
                value = struct.unpack(VERTEX_FORMAT, f.read(VERTEX_SIZE))
                vertex_list.append((value[0:3], value[3:6], value[6:8]))

            # マテリアルごとの三角形の番号
            index_code = "H" if index_size == 2 else "I"
            index_list_per_material = []
            for _ in range(material_count):
                (polygon_count,) = struct.unpack("<i", f.read(4))
                count = polygon_count * 3
                index_list = struct.unpack("<%d%s" % (count, index_code), f.read(count * index_size))
                # 1 から始まるので 0 からに直す
                index_list_per_material.append([i - 1 for i in index_list])

            part_list.append((material_list, vertex_list, index_list_per_material))
    return part_list


def load_image(folder, file_name):
    """モデルと同じフォルダの .dds を読む。無い・読めない時は None"""
    if not file_name:
        return None
    path = os.path.join(folder, os.path.splitext(file_name)[0] + ".dds")
    if not os.path.exists(path):
        return None
    try:
        return bpy.data.images.load(path, check_existing=True)
    except RuntimeError:
        return None


def make_material(name, texture_name_list, folder):
    """tkm のテクスチャ名から、見た目を確かめるためのマテリアルを作る"""
    material = bpy.data.materials.new(name)
    for key, texture_name in zip(TEXTURE_KEY_LIST, texture_name_list):
        material[key] = texture_name

    material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    bsdf = nodes.get("Principled BSDF")

    albedo = load_image(folder, texture_name_list[0])
    if albedo is not None and bsdf is not None:
        node = nodes.new("ShaderNodeTexImage")
        node.image = albedo
        node.location = (-400, 300)
        links.new(node.outputs["Color"], bsdf.inputs["Base Color"])

    normal = load_image(folder, texture_name_list[1])
    if normal is not None and bsdf is not None:
        normal.colorspace_settings.name = "Non-Color"
        node = nodes.new("ShaderNodeTexImage")
        node.image = normal
        node.location = (-600, -100)
        normal_map = nodes.new("ShaderNodeNormalMap")
        normal_map.location = (-250, -100)
        links.new(node.outputs["Color"], normal_map.inputs["Color"])
        links.new(normal_map.outputs["Normal"], bsdf.inputs["Normal"])
    return material


def import_tkm(path):
    """tkm を読んで、メッシュパーツごとに 1 つのオブジェクトを作る。作ったオブジェクトを返す"""
    folder = os.path.dirname(path)
    base_name = os.path.splitext(os.path.basename(path))[0]
    object_list = []

    for part_no, (material_list, vertex_list, index_list_per_material) in enumerate(read_tkm(path)):
        position_list = [v[0] for v in vertex_list]
        face_list = []
        face_material_list = []
        for material_no, index_list in enumerate(index_list_per_material):
            for i in range(0, len(index_list), 3):
                face_list.append(index_list[i:i + 3])
                face_material_list.append(material_no)

        name = base_name if part_no == 0 else "%s_%d" % (base_name, part_no)
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(position_list, [], face_list)

        # UV は頂点ごとに持っているので、面の角ごとに入れ直す
        uv_layer = mesh.uv_layers.new(name="UVMap")
        for loop in mesh.loops:
            uv_layer.data[loop.index].uv = vertex_list[loop.vertex_index][2]

        for material_no, texture_name_list in enumerate(material_list):
            mesh.materials.append(make_material("%s_mat%d" % (name, material_no), texture_name_list, folder))
        for polygon, material_no in zip(mesh.polygons, face_material_list):
            polygon.material_index = material_no

        # 同じ位置の頂点をまとめる(tkm は UV・法線ごとに頂点を分けているため。形を直しやすくする)
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()

        obj = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(obj)
        object_list.append(obj)
    return object_list


class ImportTkm(bpy.types.Operator):
    """k2Engine の .tkm を読み込む"""
    bl_idname = "import_scene.k2_tkm"
    bl_label = "Import tkm"
    bl_options = {"REGISTER", "UNDO"}

    filepath: bpy.props.StringProperty(subtype="FILE_PATH")
    filter_glob: bpy.props.StringProperty(default="*.tkm", options={"HIDDEN"})

    def execute(self, context):
        try:
            object_list = import_tkm(self.filepath)
        except (OSError, ValueError, struct.error) as error:
            self.report({"ERROR"}, "読み込めませんでした: %s" % error)
            return {"CANCELLED"}
        self.report({"INFO"}, "%d 個のオブジェクトを読み込みました" % len(object_list))
        return {"FINISHED"}

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {"RUNNING_MODAL"}


def menu_func(self, context):
    self.layout.operator(ImportTkm.bl_idname, text="k2Engine tkm (.tkm)")


def register():
    bpy.utils.register_class(ImportTkm)
    bpy.types.TOPBAR_MT_file_import.append(menu_func)


def unregister():
    bpy.types.TOPBAR_MT_file_import.remove(menu_func)
    bpy.utils.unregister_class(ImportTkm)


def main_from_command_line():
    """blender.exe --background --python tkm_import.py -- 入力.tkm [保存する.blend]"""
    argument_list = sys.argv[sys.argv.index("--") + 1:]
    object_list = import_tkm(os.path.abspath(argument_list[0]))
    for obj in object_list:
        mesh = obj.data
        print("tkm_import: %s 頂点 %d 面 %d マテリアル %d" % (
            obj.name, len(mesh.vertices), len(mesh.polygons), len(mesh.materials)))
    if len(argument_list) >= 2:
        bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(argument_list[1]))


if __name__ == "__main__":
    if "--" in sys.argv:
        main_from_command_line()
    else:
        register()
