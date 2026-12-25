#!/usr/bin/env python3
"""
Конвертер моделей та сцен glTF 2.0 (.glb) із Blender / Blockbench у формати Pixeler 3D:
  - .p3m  : компактний бінарний меш (Pixeler 3D Mesh)
  - .p3s  : компактна бінарна сцена (Pixeler 3D Scene)
  - .bmp  : 16-бітні RGB565 текстури (потрібен Pillow: pip install pillow)
  - .h    : (опціонально --header) C++ масиви вершин/індексів для Flash

Приклад запуску:
  python3 glb_to_pixeler.py level.glb out_dir/ --tex-size 64
  python3 glb_to_pixeler.py car.glb out_dir/ --header
"""

import argparse
import io
import json
import math
import os
import struct
import sys

try:
    from PIL import Image
    HAS_PIL = True
except ImportError:
    HAS_PIL = False

COMPONENT_FORMATS = {
    5120: ("b", 1),  # BYTE
    5121: ("B", 1),  # UNSIGNED_BYTE
    5122: ("h", 2),  # SHORT
    5123: ("H", 2),  # UNSIGNED_SHORT
    5125: ("I", 4),  # UNSIGNED_INT
    5126: ("f", 4),  # FLOAT
}

TYPE_COUNTS = {
    "SCALAR": 1,
    "VEC2": 2,
    "VEC3": 3,
    "VEC4": 4,
    "MAT4": 16,
}


def rgb_float_to_565(r, g, b):
    r5 = max(0, min(31, int(r * 31.0 + 0.5)))
    g6 = max(0, min(63, int(g * 63.0 + 0.5)))
    b5 = max(0, min(31, int(b * 31.0 + 0.5)))
    return (r5 << 11) | (g6 << 5) | b5


def quat_to_euler_yxz_deg(q):
    """Перетворює кватерніон glTF [x, y, z, w] у кути Ейлера (pitch, yaw, roll) у градусах (YXZ)."""
    x, y, z, w = q
    r00 = 1.0 - 2.0 * (y * y + z * z)
    r01 = 2.0 * (x * y - z * w)
    r02 = 2.0 * (x * z + y * w)
    r10 = 2.0 * (x * y + z * w)
    r11 = 1.0 - 2.0 * (x * x + z * z)
    r12 = 2.0 * (y * z - x * w)
    r20 = 2.0 * (x * z - y * w)
    r21 = 2.0 * (y * z + x * w)
    r22 = 1.0 - 2.0 * (x * x + y * y)

    sin_x = max(-1.0, min(1.0, -r12))
    pitch = math.asin(sin_x)
    if abs(sin_x) < 0.99999:
        yaw = math.atan2(r02, r22)
        roll = math.atan2(r10, r11)
    else:
        yaw = math.atan2(-r20, r00)
        roll = 0.0

    return (math.degrees(pitch), math.degrees(yaw), math.degrees(roll))


def read_glb(path):
    with open(path, "rb") as f:
        data = f.read()

    magic, version, length = struct.unpack_from("<4sII", data, 0)
    if magic != b"glTF" or version != 2:
        raise ValueError(f"Файл {path} не є коректним glTF 2.0 (.glb)")

    offset = 12
    gltf_json = None
    bin_chunk = b""

    while offset < len(data):
        chunk_len, chunk_type = struct.unpack_from("<II", data, offset)
        offset += 8
        chunk_data = data[offset:offset + chunk_len]
        offset += chunk_len
        if chunk_type == 0x4E4F534A:  # JSON
            gltf_json = json.loads(chunk_data.decode("utf-8"))
        elif chunk_type == 0x004E4942:  # BIN
            bin_chunk = chunk_data

    if gltf_json is None:
        raise ValueError("У .glb відсутній JSON-блок")

    return gltf_json, bin_chunk


def read_accessor(gltf, bin_data, acc_idx):
    acc = gltf["accessors"][acc_idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    comp_fmt, comp_size = COMPONENT_FORMATS[acc["componentType"]]
    num_comp = TYPE_COUNTS[acc["type"]]

    base_off = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = bv.get("byteStride", comp_size * num_comp)
    count = acc["count"]
    fmt = "<" + comp_fmt * num_comp

    out = []
    for i in range(count):
        vals = struct.unpack_from(fmt, bin_data, base_off + i * stride)
        out.append(vals[0] if num_comp == 1 else vals)
    return out


def save_rgb565_bmp(img_bytes, out_path, tex_size):
    if not HAS_PIL:
        print(f"[WARN] Pillow не встановлено, текстуру {out_path} пропущено (pip install pillow)")
        return False

    img = Image.open(io.BytesIO(img_bytes)).convert("RGB")
    if tex_size > 0:
        img = img.resize((tex_size, tex_size), Image.Resampling.NEAREST)

    w, h = img.size
    pixels = img.load()

    # BMP 16-bit RGB565 (BI_BITFIELDS, top-down або bottom-up: пишемо стандартний bottom-up)
    row_bytes = w * 2
    pad = (4 - (row_bytes % 4)) % 4
    pixel_data_size = (row_bytes + pad) * h
    header_size = 14 + 40 + 12  # FileHeader + InfoHeader + 3 RGB565 masks
    file_size = header_size + pixel_data_size

    with open(out_path, "wb") as f:
        # BITMAPFILEHEADER (14 bytes)
        f.write(struct.pack("<2sIHHI", b"BM", file_size, 0, 0, header_size))
        # BITMAPINFOHEADER (40 bytes), compression = 3 (BI_BITFIELDS)
        f.write(struct.pack("<IiiHHIIiiII", 40, w, h, 1, 16, 3, pixel_data_size, 2835, 2835, 0, 0))
        # RGB565 bit masks
        f.write(struct.pack("<III", 0xF800, 0x07E0, 0x001F))

        for y in range(h - 1, -1, -1):
            for x in range(w):
                r, g, b = pixels[x, y]
                c565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
                f.write(struct.pack("<H", c565))
            if pad:
                f.write(b"\x00" * pad)

    return True


def write_p3m(path, vertices, indices):
    with open(path, "wb") as f:
        f.write(struct.pack("<4sHH", b"P3M1", len(vertices), len(indices)))
        for pos, nrm, uv in vertices:
            f.write(struct.pack("<8f", pos[0], pos[1], pos[2], nrm[0], nrm[1], nrm[2], uv[0], uv[1]))
        for idx in indices:
            f.write(struct.pack("<H", idx))


def write_header(path, var_name, vertices, indices):
    with open(path, "w", encoding="utf-8") as f:
        f.write("#pragma once\n#include \"game/3D/mesh/Vertex3D.h\"\n\n")
        f.write(f"static constexpr uint16_t {var_name}_VERT_COUNT = {len(vertices)};\n")
        f.write(f"static constexpr uint16_t {var_name}_IND_COUNT = {len(indices)};\n\n")
        f.write(f"static const pixeler::Vertex3D {var_name}_VERTS[{len(vertices)}] = {{\n")
        for pos, nrm, uv in vertices:
            f.write(
                f"    {{{{{pos[0]:.4f}f, {pos[1]:.4f}f, {pos[2]:.4f}f}}, "
                f"{{{nrm[0]:.4f}f, {nrm[1]:.4f}f, {nrm[2]:.4f}f}}, "
                f"{{{uv[0]:.4f}f, {uv[1]:.4f}f}}}},\n"
            )
        f.write("};\n\n")
        f.write(f"static const uint16_t {var_name}_INDS[{len(indices)}] = {{\n    ")
        for i, idx in enumerate(indices):
            f.write(f"{idx}, ")
            if (i + 1) % 12 == 0:
                f.write("\n    ")
        f.write("\n};\n")


def convert_glb(glb_path, out_dir, tex_size, emit_header):
    os.makedirs(out_dir, exist_ok=True)
    gltf, bin_data = read_glb(glb_path)
    base_name = os.path.splitext(os.path.basename(glb_path))[0]

    # 1. Експорт текстур із точною таблицею відповідності індексів
    valid_tex = []
    img_to_tex_idx = {}
    images = gltf.get("images", [])
    for idx, img_info in enumerate(images):
        if "bufferView" in img_info:
            bv = gltf["bufferViews"][img_info["bufferView"]]
            off = bv.get("byteOffset", 0)
            length = bv["byteLength"]
            raw_img = bin_data[off:off + length]
            tex_name = f"tex_{idx}.bmp"
            if save_rgb565_bmp(raw_img, os.path.join(out_dir, tex_name), tex_size):
                img_to_tex_idx[idx] = len(valid_tex)
                valid_tex.append(tex_name)

    # 2. Експорт мешів (підтримка багатоматеріальних об'єктів Blender: усі primitives)
    mesh_files = []
    mesh_materials = []
    gltf_mesh_to_submeshes = []  # gltf mesh_idx -> list of exported sub-mesh indices
    meshes = gltf.get("meshes", [])
    for m_idx, mesh in enumerate(meshes):
        sub_indices = []
        for p_idx, prim in enumerate(mesh.get("primitives", [])):
            attrs = prim["attributes"]
            if "POSITION" not in attrs:
                continue

            positions = read_accessor(gltf, bin_data, attrs["POSITION"])
            normals = read_accessor(gltf, bin_data, attrs["NORMAL"]) if "NORMAL" in attrs else [(0.0, 1.0, 0.0)] * len(positions)
            uvs = read_accessor(gltf, bin_data, attrs["TEXCOORD_0"]) if "TEXCOORD_0" in attrs else [(0.0, 0.0)] * len(positions)

            if "indices" in prim:
                indices = read_accessor(gltf, bin_data, prim["indices"])
            else:
                indices = list(range(len(positions)))

            verts = list(zip(positions, normals, uvs))
            sub_idx = len(mesh_files)
            mesh_name = f"mesh_{sub_idx}.p3m"
            write_p3m(os.path.join(out_dir, mesh_name), verts, indices)
            mesh_files.append(mesh_name)
            sub_indices.append(sub_idx)

            if emit_header:
                hdr_name = f"{base_name}_mesh_{sub_idx}.h"
                var_name = f"{base_name.upper()}_MESH_{sub_idx}"
                write_header(os.path.join(out_dir, hdr_name), var_name, verts, indices)

            # Матеріал примітива
            color_565 = 0xFFFF
            tex_idx = 0xFFFF
            double_sided = False
            if "material" in prim:
                mat = gltf["materials"][prim["material"]]
                double_sided = mat.get("doubleSided", False)
                pbr = mat.get("pbrMetallicRoughness", {})
                if "baseColorFactor" in pbr:
                    c = pbr["baseColorFactor"]
                    color_565 = rgb_float_to_565(c[0], c[1], c[2])
                if "baseColorTexture" in pbr:
                    t_ref = gltf["textures"][pbr["baseColorTexture"]["index"]]
                    src_idx = t_ref.get("source", 0xFFFF)
                    if src_idx in img_to_tex_idx:
                        tex_idx = img_to_tex_idx[src_idx]

            mesh_materials.append((color_565, tex_idx, double_sided))
        gltf_mesh_to_submeshes.append(sub_indices)

    # 3. Збір об'єктів, камери та світла (KHR_lights_punctual) зі сцени
    cam_pos = (0.0, 2.0, 5.0)
    cam_rot = (0.0, 0.0, 0.0)
    cam_fov = 60.0
    light_dir = (-0.4, -0.8, -0.4)
    point_lights = []
    punctual_lights = gltf.get("extensions", {}).get("KHR_lights_punctual", {}).get("lights", [])
    objects = []

    for node in gltf.get("nodes", []):
        pos = tuple(node.get("translation", [0.0, 0.0, 0.0]))
        rot = quat_to_euler_yxz_deg(node["rotation"]) if "rotation" in node else (0.0, 0.0, 0.0)
        scl = tuple(node.get("scale", [1.0, 1.0, 1.0]))
        extras = node.get("extras", {})

        if "camera" in node:
            cam_pos = pos
            cam_rot = rot
            cam_def = gltf.get("cameras", [])[node["camera"]]
            if "perspective" in cam_def and "yfov" in cam_def["perspective"]:
                cam_fov = math.degrees(cam_def["perspective"]["yfov"])
            continue

        light_ext = node.get("extensions", {}).get("KHR_lights_punctual")
        if light_ext is not None and "light" in light_ext:
            l_idx = light_ext["light"]
            if 0 <= l_idx < len(punctual_lights):
                l_def = punctual_lights[l_idx]
                l_type = l_def.get("type", "point")
                # Поворот базового напрямку -Z кватерніоном glTF
                if "rotation" in node:
                    qx, qy, qz, qw = node["rotation"]
                    dir_vec = (
                        -2.0 * (qx * qz + qw * qy),
                        -2.0 * (qy * qz - qw * qx),
                        -(1.0 - 2.0 * (qx * qx + qy * qy)),
                    )
                else:
                    dir_vec = (0.0, 0.0, -1.0)

                if l_type == "directional":
                    light_dir = dir_vec
                elif l_type in ("point", "spot") and len(point_lights) < 4:
                    radius = float(l_def.get("range", extras.get("radius", 16.0)))
                    raw_int = float(l_def.get("intensity", 1.0))
                    # Blender експортує інтенсивність у канделях/ватах; нормалізуємо до розумного [0.2..2.0]
                    intensity = min(2.0, max(0.2, raw_int / 100.0)) if raw_int > 4.0 else max(0.1, raw_int)
                    c = l_def.get("color", [1.0, 1.0, 1.0])
                    color_565 = rgb_float_to_565(c[0], c[1], c[2])

                    if l_type == "spot":
                        spot = l_def.get("spot", {})
                        inner_deg = math.degrees(float(spot.get("innerConeAngle", 0.0)))
                        outer_deg = math.degrees(float(spot.get("outerConeAngle", math.pi / 4.0)))
                    else:
                        inner_deg = 0.0
                        outer_deg = 0.0

                    point_lights.append((
                        pos[0], pos[1], pos[2],
                        dir_vec[0], dir_vec[1], dir_vec[2],
                        radius, intensity, inner_deg, outer_deg, color_565,
                    ))
            continue

        type_id = int(extras.get("type_id", 0))
        trigger_id = int(extras.get("trigger_id", 0))
        is_rigid = bool(extras.get("is_rigid", False))
        has_transp = bool(extras.get("has_transparency", False))

        gltf_m_idx = node.get("mesh", 0xFFFF)
        if gltf_m_idx != 0xFFFF and gltf_m_idx < len(gltf_mesh_to_submeshes):
            for sub_idx in gltf_mesh_to_submeshes[gltf_m_idx]:
                color_565, tex_idx, double_sided = mesh_materials[sub_idx]
                default_mode = 4 if tex_idx != 0xFFFF else 2  # RENDER_TEXTURED_FLAT / RENDER_FLAT_SHADED
                render_mode = int(extras.get("render_mode", default_mode))
                if "double_sided" in extras:
                    double_sided = bool(extras["double_sided"])

                flags = (1 if is_rigid else 0) | (2 if double_sided else 0) | (4 if has_transp else 0)
                objects.append((type_id, sub_idx, tex_idx, color_565, trigger_id, render_mode, flags, pos, rot, scl))
        else:
            render_mode = int(extras.get("render_mode", 2))
            double_sided = bool(extras.get("double_sided", False))
            flags = (1 if is_rigid else 0) | (2 if double_sided else 0) | (4 if has_transp else 0)
            objects.append((type_id, 0xFFFF, 0xFFFF, 0xFFFF, trigger_id, render_mode, flags, pos, rot, scl))

    # 4. Запис .p3s (версія P3S3 з підтримкою до 4 точкових/направлених джерел світла з кольором та конусом)
    p3s_path = os.path.join(out_dir, f"{base_name}.p3s")
    with open(p3s_path, "wb") as f:
        f.write(struct.pack(
            "<4sHHHBB3f3ff3fffHHHffBB",
            b"P3S3",
            len(mesh_files),
            len(valid_tex),
            len(objects),
            len(point_lights),
            0,
            cam_pos[0], cam_pos[1], cam_pos[2],
            cam_rot[0], cam_rot[1], cam_rot[2],
            cam_fov,
            light_dir[0], light_dir[1], light_dir[2],
            0.30, 0.70,
            0x44BF, 0xBDF7, 0xBDF7,
            35.0, 100.0,
            0, 1,
        ))
        for i in range(4):
            if i < len(point_lights):
                f.write(struct.pack("<10fH", *point_lights[i]))
            else:
                f.write(struct.pack("<10fH", 0.0, 0.0, 0.0, 0.0, 0.0, -1.0, 0.0, 0.0, 0.0, 0.0, 0xFFFF))

        for mf in mesh_files:
            b = mf.encode("utf-8")
            f.write(struct.pack("<B", len(b)) + b)

        for tf in valid_tex:
            b = tf.encode("utf-8")
            f.write(struct.pack("<B", len(b)) + b)

        for obj in objects:
            type_id, m_idx, tex_idx, color_565, trigger_id, render_mode, flags, pos, rot, scl = obj
            f.write(struct.pack(
                "<HHHHHBB3f3f3f",
                type_id, m_idx, tex_idx, color_565, trigger_id, render_mode, flags,
                pos[0], pos[1], pos[2],
                rot[0], rot[1], rot[2],
                scl[0], scl[1], scl[2],
            ))

    print(f"[OK] Конвертовано {glb_path}: {len(mesh_files)} мешів, {len(valid_tex)} текстур, {len(objects)} об'єктів, {len(point_lights)} точкових ламп -> {p3s_path}")


def main():
    parser = argparse.ArgumentParser(description="Конвертер .glb (Blender/Blockbench) -> Pixeler 3D (.p3m/.p3s/.bmp)")
    parser.add_argument("input_glb", help="Вхідний файл .glb")
    parser.add_argument("out_dir", help="Каталог для вихідних файлів")
    parser.add_argument("--tex-size", type=int, default=64, help="Розмір текстур (степінь 2, напр. 32, 64, 128)")
    parser.add_argument("--header", action="store_true", help="Додатково згенерувати .h-файли для Flash")
    args = parser.parse_args()

    convert_glb(args.input_glb, args.out_dir, args.tex_size, args.header)


if __name__ == "__main__":
    main()
