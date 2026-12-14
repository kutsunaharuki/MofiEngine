"""
tkm_export.py : Blender のメッシュを k2Engine の .tkm に書き出す

使い方(どちらか)
  A. Blender の「スクリプト作成」タブでこのファイルを開いて ▶(スクリプト実行)
     → 「ファイル > エクスポート > k2Engine tkm (.tkm)」が増える
     書き出したいオブジェクトを選んでから使う(何も選んでいない時は、見えているメッシュ全部)
  B. コマンドラインから
     blender.exe --background 作ったもの.blend --python tkm_export.py -- 出力.tkm [オブジェクト名 ...]

決まりごと(tkm_import.py と同じ)
  - 大きさはそのまま(Blender の 1 = ゲームの 1)。上は Z
  - オブジェクトの位置・回転・大きさは、そのまま形に焼き込む。
    → Blender の原点(0,0,0)が、ゲームで置いた時の位置になる
  - モディファイア(ブーリアンなど)は、かけた後の形で書き出す
  - 1 つのオブジェクト = 1 つのメッシュパーツ。マテリアルのスロットごとに三角形を分ける
  - テクスチャの名前は、マテリアルのカスタムプロパティ tkm_albedo などを使う。
    無い時は、ノードの画像(Base Color につないだ画像、Normal Map につないだ画像)のファイル名を使う
  - テクスチャ(.dds)は、書き出した .tkm と同じフォルダに置く(エンジンは同じフォルダから読む)
"""

import os
import struct
import sys

import bpy

bl_info = {
    "name": "k2Engine tkm Export",
    "blender": (4, 1, 0),
    "category": "Import-Export",
}

# 書き出す版(エンジンが読めるのはこれだけ)
TKM_VERSION = 100
# 頂点 1 つの形: 位置 3・法線 3・UV 2・スキンの重み 4(float)、骨の番号 4(int16)
VERTEX_FORMAT = "<3f3f2f4f4h"
# 骨を使わない時の重みと番号(3ds Max の書き出しと同じ)
NO_SKIN = (0.0, 0.0, 0.0, 0.0, -1, -1, -1, -1)
# マテリアルが持つテクスチャの名前(この順で 5 つ書く)
TEXTURE_KEY_LIST = ("tkm_albedo", "tkm_normal", "tkm_specular", "tkm_reflection", "tkm_refraction")
# 16 ビットの番号で足りる頂点の数(番号は 1 から始まるので、65535 まで)
MAX_VERTEX_COUNT_16BIT = 65535
# 同じ頂点とみなす細かさ(小数点以下の桁)
KEY_DIGITS = 5


def find_image_name(material, socket_name):
    """BSDF の入力(Base Color / Normal)にたどり着く画像ノードのファイル名。無ければ空"""
    if material is None or not material.use_nodes:
        return ""
    for node in material.node_tree.nodes:
        if node.type != "BSDF_PRINCIPLED":
            continue
        socket = node.inputs.get(socket_name)
        if socket is None or not socket.is_linked:
            return ""
        from_node = socket.links[0].from_node
        # 法線は Normal Map ノードを 1 つはさむ
        if from_node.type == "NORMAL_MAP":
            color = from_node.inputs.get("Color")
            if color is None or not color.is_linked:
                return ""
            from_node = color.links[0].from_node
        if from_node.type == "TEX_IMAGE" and from_node.image is not None:
            return os.path.basename(bpy.path.abspath(from_node.image.filepath))
        return ""
    return ""


def get_texture_name_list(material):
    """マテリアルのテクスチャの名前 5 つ"""
    name_list = []
    for key in TEXTURE_KEY_LIST:
        name = ""
        if material is not None and key in material:
            name = str(material[key])
        name_list.append(name)
    # カスタムプロパティが無い時は、ノードの画像から取る
    if not name_list[0]:
        name_list[0] = find_image_name(material, "Base Color")
    if not name_list[1]:
        name_list[1] = find_image_name(material, "Normal")
    return name_list


def build_mesh_part(obj, depsgraph):
    """1 つのオブジェクトから、マテリアル・頂点・マテリアルごとの三角形を作る"""
    evaluated = obj.evaluated_get(depsgraph)
    mesh = evaluated.to_mesh()
    try:
        mesh.transform(obj.matrix_world)
        # 鏡に映すような大きさ(マイナス)の時は、面の表裏をそろえ直す
        if obj.matrix_world.determinant() < 0.0:
            mesh.flip_normals()
        mesh.calc_loop_triangles()

        uv_layer = mesh.uv_layers.active
        corner_normal_list = mesh.corner_normals

        material_list = list(mesh.materials) if len(mesh.materials) > 0 else [None]
        triangle_list_per_material = [[] for _ in material_list]

        vertex_list = []
        vertex_index_map = {}
        for triangle in mesh.loop_triangles:
            corner_list = []
            for loop_index in triangle.loops:
                position = mesh.vertices[mesh.loops[loop_index].vertex_index].co
                normal = corner_normal_list[loop_index].vector
                uv = uv_layer.data[loop_index].uv if uv_layer is not None else (0.0, 0.0)
                vertex = (tuple(position), tuple(normal), (uv[0], uv[1]))
                # 位置・法線・UV が同じなら、同じ頂点を使い回す
                # ※ エンジンは読む時に、同じ頂点を使う面の向きを平均して法線を作り直す(TkmFile.cpp の Load)。
                #    角(かど)で頂点を分けないと、正面と横の面の向きが混ざって、正面が斜めに光る(白っぽくなる)ため、
                #    法線がちがう頂点は分けておく
                key = tuple(round(value, KEY_DIGITS) for value in (*vertex[0], *vertex[1], *vertex[2]))
                index = vertex_index_map.get(key)
                if index is None:
                    index = len(vertex_list)
                    vertex_index_map[key] = index
                    vertex_list.append(vertex)
                corner_list.append(index)
            material_no = min(triangle.material_index, len(material_list) - 1)
            triangle_list_per_material[material_no].append(corner_list)
    finally:
        evaluated.to_mesh_clear()

    # 三角形の無いマテリアルは書き出さない
    used_list = [(m, t) for m, t in zip(material_list, triangle_list_per_material) if len(t) > 0]
    return [m for m, _ in used_list], vertex_list, [t for _, t in used_list]


def write_string(f, text):
    """長さ(uint32) + 文字 + 終わりの 0。空の時は長さ 0 だけ"""
    data = text.encode("ascii", "replace")
    f.write(struct.pack("<I", len(data)))
    if len(data) > 0:
        f.write(data + b"\0")


def export_tkm(path, object_list):
    """オブジェクトを tkm に書き出す。書き出した (オブジェクト名, 頂点数, 三角形の数) の一覧を返す"""
    depsgraph = bpy.context.evaluated_depsgraph_get()
    part_list = []
    for obj in object_list:
        part = build_mesh_part(obj, depsgraph)
        if len(part[2]) == 0:
            continue
        part_list.append((obj.name, part))
    if len(part_list) == 0:
        raise ValueError("書き出せる三角形がありません")

    result_list = []
    missing_texture_set = set()
    folder = os.path.dirname(path)
    with open(path, "wb") as f:
        f.write(struct.pack("<BBH", TKM_VERSION, 0, len(part_list)))
        for name, (material_list, vertex_list, triangle_list_per_material) in part_list:
            index_size = 2 if len(vertex_list) <= MAX_VERTEX_COUNT_16BIT else 4
            f.write(struct.pack("<IIB3x", len(material_list), len(vertex_list), index_size))

            for material in material_list:
                for texture_name in get_texture_name_list(material):
                    write_string(f, texture_name)
                    if texture_name:
                        dds_name = os.path.splitext(texture_name)[0] + ".dds"
                        if not os.path.exists(os.path.join(folder, dds_name)):
                            missing_texture_set.add(dds_name)

            for position, normal, uv in vertex_list:
                f.write(struct.pack(VERTEX_FORMAT, *position, *normal, *uv, *NO_SKIN))

            index_code = "H" if index_size == 2 else "I"
            triangle_count = 0
            for triangle_list in triangle_list_per_material:
                f.write(struct.pack("<i", len(triangle_list)))
                # 番号は 1 から始める(エンジンが読む時に 1 引く)
                index_list = [index + 1 for triangle in triangle_list for index in triangle]
                f.write(struct.pack("<%d%s" % (len(index_list), index_code), *index_list))
                triangle_count += len(triangle_list)
            result_list.append((name, len(vertex_list), triangle_count))

    for dds_name in sorted(missing_texture_set):
        print("tkm_export: 注意 %s が書き出し先のフォルダにありません" % dds_name)
    return result_list


def get_target_object_list(context):
    """選んでいるメッシュ。何も選んでいない時は、見えているメッシュ全部"""
    selected_list = [o for o in context.selected_objects if o.type == "MESH"]
    if len(selected_list) > 0:
        return selected_list
    return [o for o in context.visible_objects if o.type == "MESH"]


class ExportTkm(bpy.types.Operator):
    """k2Engine の .tkm に書き出す"""
    bl_idname = "export_scene.k2_tkm"
    bl_label = "Export tkm"

    filepath: bpy.props.StringProperty(subtype="FILE_PATH")
    filter_glob: bpy.props.StringProperty(default="*.tkm", options={"HIDDEN"})

    def execute(self, context):
        path = bpy.path.ensure_ext(self.filepath, ".tkm")
        try:
            result_list = export_tkm(path, get_target_object_list(context))
        except (OSError, ValueError) as error:
            self.report({"ERROR"}, "書き出せませんでした: %s" % error)
            return {"CANCELLED"}
        self.report({"INFO"}, "%s に %d 個のパーツを書き出しました" % (os.path.basename(path), len(result_list)))
        return {"FINISHED"}

    def invoke(self, context, event):
        if not self.filepath:
            self.filepath = bpy.path.ensure_ext(bpy.path.basename(bpy.data.filepath) or "untitled", ".tkm")
        context.window_manager.fileselect_add(self)
        return {"RUNNING_MODAL"}


def menu_func(self, context):
    self.layout.operator(ExportTkm.bl_idname, text="k2Engine tkm (.tkm)")


def register():
    bpy.utils.register_class(ExportTkm)
    bpy.types.TOPBAR_MT_file_export.append(menu_func)


def unregister():
    bpy.types.TOPBAR_MT_file_export.remove(menu_func)
    bpy.utils.unregister_class(ExportTkm)


def main_from_command_line():
    """blender.exe --background 作ったもの.blend --python tkm_export.py -- 出力.tkm [オブジェクト名 ...]"""
    argument_list = sys.argv[sys.argv.index("--") + 1:]
    path = os.path.abspath(argument_list[0])
    if len(argument_list) >= 2:
        object_list = [bpy.data.objects[name] for name in argument_list[1:]]
    else:
        object_list = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    for name, vertex_count, triangle_count in export_tkm(path, object_list):
        print("tkm_export: %s 頂点 %d 三角形 %d" % (name, vertex_count, triangle_count))


if __name__ == "__main__":
    if "--" in sys.argv:
        main_from_command_line()
    else:
        register()
