#!/usr/bin/env python3
"""
Конвертер моделей, сцен та анімацій glTF 2.0 (.glb) із Blender / Blockbench у формати Pixeler 3D:
  - .p3m  : компактний бінарний меш (Pixeler 3D Mesh)
  - .p3a  : компактна бінарна анімація вершин (Pixeler 3D Animation, запечена зі скелета/ключів Blender)
  - .p3s  : компактна бінарна сцена (Pixeler 3D Scene)
  - .bmp  : 16-бітні RGB565 текстури (потрібен Pillow: pip install pillow)
  - .h    : (опціонально --header) C++ масиви вершин/індексів для Flash

Приклад запуску:
  python3 glb_to_pixeler.py level.glb out_dir/ --tex-size 64
  python3 glb_to_pixeler.py character.glb out_dir/ --anim-fps 12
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


def linear_to_srgb(c):
    c = max(0.0, min(1.0, float(c)))
    return 12.92 * c if c <= 0.0031308 else 1.055 * (c ** (1.0 / 2.4)) - 0.055


def rgb_float_to_565(r, g, b, from_linear=True):
    if from_linear:
        r = linear_to_srgb(r)
        g = linear_to_srgb(g)
        b = linear_to_srgb(b)
    r5 = max(0, min(31, int(r * 31.0 + 0.5)))
    g6 = max(0, min(63, int(g * 63.0 + 0.5)))
    b5 = max(0, min(31, int(b * 31.0 + 0.5)))
    return (r5 << 11) | (g6 << 5) | b5


def rot_matrix_to_euler_yxz_deg(r00, r01, r02, r10, r11, r12, r20, r21, r22):
    """Витягує кути Ейлера (pitch, yaw, roll) у градусах для порядку Ry(yaw) * Rx(pitch) * Rz(roll)."""
    sin_x = max(-1.0, min(1.0, -r12))
    pitch = math.asin(sin_x)
    if abs(sin_x) < 0.99999:
        yaw = math.atan2(r02, r22)
        roll = math.atan2(r10, r11)
    else:
        yaw = math.atan2(-r20, r00)
        roll = 0.0

    return (math.degrees(pitch), math.degrees(yaw), math.degrees(roll))


def node_local_matrix(nd):
    if "matrix" in nd and len(nd["matrix"]) == 16:
        return [float(v) for v in nd["matrix"]]
    tr = nd.get("translation", [0.0, 0.0, 0.0])
    rt = nd.get("rotation", [0.0, 0.0, 0.0, 1.0])
    sc = nd.get("scale", [1.0, 1.0, 1.0])
    return mat4_trs(tr, rt, sc)


def decompose_mat4_yxz(m):
    """Розкладає світову матрицю 4x4 (column-major) на (pos, rot_yxz_deg, scale, forward_dir)."""
    pos = (m[12], m[13], m[14])
    sx = math.sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2])
    sy = math.sqrt(m[4] * m[4] + m[5] * m[5] + m[6] * m[6])
    sz = math.sqrt(m[8] * m[8] + m[9] * m[9] + m[10] * m[10])

    det = (
        m[0] * (m[5] * m[10] - m[6] * m[9])
        - m[4] * (m[1] * m[10] - m[2] * m[9])
        + m[8] * (m[1] * m[6] - m[2] * m[5])
    )
    if det < 0.0:
        sx = -sx

    r00, r10, r20 = (m[0] / sx, m[1] / sx, m[2] / sx) if abs(sx) > 1e-8 else (1.0, 0.0, 0.0)
    r01, r11, r21 = (m[4] / sy, m[5] / sy, m[6] / sy) if abs(sy) > 1e-8 else (0.0, 1.0, 0.0)
    r02, r12, r22 = (m[8] / sz, m[9] / sz, m[10] / sz) if abs(sz) > 1e-8 else (0.0, 0.0, 1.0)

    rot = rot_matrix_to_euler_yxz_deg(r00, r01, r02, r10, r11, r12, r20, r21, r22)
    fwd = (-r02, -r12, -r22)
    return pos, rot, (sx, sy, sz), fwd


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
    comp_type = acc["componentType"]
    comp_fmt, comp_size = COMPONENT_FORMATS[comp_type]
    num_comp = TYPE_COUNTS[acc["type"]]
    count = acc["count"]

    if "bufferView" not in acc:
        zero = 0.0 if comp_type == 5126 else 0
        item = zero if num_comp == 1 else tuple([zero] * num_comp)
        return [item] * count

    bv = gltf["bufferViews"][acc["bufferView"]]
    base_off = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = bv.get("byteStride", comp_size * num_comp)
    fmt = "<" + comp_fmt * num_comp
    normalized = bool(acc.get("normalized", False))

    def norm_val(v):
        if comp_type == 5120:  # BYTE
            return max(v / 127.0, -1.0)
        if comp_type == 5121:  # UNSIGNED_BYTE
            return v / 255.0
        if comp_type == 5122:  # SHORT
            return max(v / 32767.0, -1.0)
        if comp_type == 5123:  # UNSIGNED_SHORT
            return v / 65535.0
        return float(v)

    out = []
    for i in range(count):
        vals = struct.unpack_from(fmt, bin_data, base_off + i * stride)
        if normalized:
            vals = tuple(norm_val(v) for v in vals)
        out.append(vals[0] if num_comp == 1 else vals)
    return out


def compute_vertex_normals(positions, indices):
    nrms = [[0.0, 0.0, 0.0] for _ in range(len(positions))]
    for i in range(0, len(indices) - 2, 3):
        i0, i1, i2 = indices[i], indices[i + 1], indices[i + 2]
        if i0 >= len(positions) or i1 >= len(positions) or i2 >= len(positions):
            continue
        p0, p1, p2 = positions[i0], positions[i1], positions[i2]
        e1x, e1y, e1z = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        e2x, e2y, e2z = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
        nx = e1y * e2z - e1z * e2y
        ny = e1z * e2x - e1x * e2z
        nz = e1x * e2y - e1y * e2x
        for idx in (i0, i1, i2):
            nrms[idx][0] += nx
            nrms[idx][1] += ny
            nrms[idx][2] += nz

    out = []
    for nx, ny, nz in nrms:
        ln = math.sqrt(nx * nx + ny * ny + nz * nz)
        out.append((nx / ln, ny / ln, nz / ln) if ln > 1e-6 else (0.0, 1.0, 0.0))
    return out


def save_rgb565_bmp(img_bytes, out_path, tex_size, alpha_cutout=False):
    if not HAS_PIL:
        print(f"[WARN] Pillow не встановлено, текстуру {out_path} пропущено (pip install pillow)")
        return False

    src = Image.open(io.BytesIO(img_bytes))
    has_alpha = alpha_cutout or (src.mode in ("RGBA", "LA") or ("transparency" in src.info))
    img = src.convert("RGBA" if has_alpha else "RGB")
    if tex_size > 0:
        img = img.resize((tex_size, tex_size), Image.Resampling.NEAREST)

    w, h = img.size
    pixels = img.load()

    # BMP 16-bit RGB565 (BI_BITFIELDS, стандартний bottom-up)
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
                if has_alpha:
                    r, g, b, a = pixels[x, y]
                    if a < 128:
                        c565 = 0xF81F  # COLOR_TRANSPARENT
                    else:
                        c565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
                        if c565 == 0xF81F:
                            c565 = 0xF81E
                else:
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


def mat4_identity():
    return [
        1.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0,
    ]


def mat4_mul(a, b):
    out = [0.0] * 16
    for col in range(4):
        for row in range(4):
            out[col * 4 + row] = (
                a[0 * 4 + row] * b[col * 4 + 0]
                + a[1 * 4 + row] * b[col * 4 + 1]
                + a[2 * 4 + row] * b[col * 4 + 2]
                + a[3 * 4 + row] * b[col * 4 + 3]
            )
    return out


def mat4_trs(t, q, s):
    x, y, z, w = q
    sx, sy, sz = s
    xx, yy, zz = x * x, y * y, z * z
    xy, xz, yz = x * y, x * z, y * z
    wx, wy, wz = w * x, w * y, w * z
    return [
        (1.0 - 2.0 * (yy + zz)) * sx, (2.0 * (xy + wz)) * sx, (2.0 * (xz - wy)) * sx, 0.0,
        (2.0 * (xy - wz)) * sy, (1.0 - 2.0 * (xx + zz)) * sy, (2.0 * (yz + wx)) * sy, 0.0,
        (2.0 * (xz + wy)) * sz, (2.0 * (yz - wx)) * sz, (1.0 - 2.0 * (xx + yy)) * sz, 0.0,
        t[0], t[1], t[2], 1.0,
    ]


def mat4_transform_point(m, p):
    px, py, pz = p
    return (
        m[0] * px + m[4] * py + m[8] * pz + m[12],
        m[1] * px + m[5] * py + m[9] * pz + m[13],
        m[2] * px + m[6] * py + m[10] * pz + m[14],
    )


def mat4_transform_dir(m, d):
    dx, dy, dz = d
    return (
        m[0] * dx + m[4] * dy + m[8] * dz,
        m[1] * dx + m[5] * dy + m[9] * dz,
        m[2] * dx + m[6] * dy + m[10] * dz,
    )


def mat4_inverse(m):
    """Обернена матриця 4x4 (column-major) методом Гауса-Жордана."""
    a = [[m[col * 4 + row] for col in range(4)] + [1.0 if row == c else 0.0 for c in range(4)] for row in range(4)]
    for col in range(4):
        pivot = max(range(col, 4), key=lambda r: abs(a[r][col]))
        if abs(a[pivot][col]) < 1e-12:
            return mat4_identity()
        if pivot != col:
            a[col], a[pivot] = a[pivot], a[col]
        inv_p = 1.0 / a[col][col]
        for j in range(8):
            a[col][j] *= inv_p
        for r in range(4):
            if r != col:
                f = a[r][col]
                if f != 0.0:
                    for j in range(8):
                        a[r][j] -= f * a[col][j]
    return [a[row][4 + col] for col in range(4) for row in range(4)]


def mat4_normal_matrix(m):
    """Матриця нормалей (inverse-transpose верхнього блоку 3x3) у column-major."""
    a00, a10, a20 = m[0], m[1], m[2]
    a01, a11, a21 = m[4], m[5], m[6]
    a02, a12, a22 = m[8], m[9], m[10]

    c00 = a11 * a22 - a12 * a21
    c01 = -(a10 * a22 - a12 * a20)
    c02 = a10 * a21 - a11 * a20

    c10 = -(a01 * a22 - a02 * a21)
    c11 = a00 * a22 - a02 * a20
    c12 = -(a00 * a21 - a01 * a20)

    c20 = a01 * a12 - a02 * a11
    c21 = -(a00 * a12 - a02 * a10)
    c22 = a00 * a11 - a01 * a10

    det = a00 * c00 + a01 * c01 + a02 * c02
    if abs(det) < 1e-12:
        return (1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0)
    inv_d = 1.0 / det
    # Cofactor matrix / det вже є inverse-transpose (у column-major: col0=(c00,c10,c20), ...)
    return (
        c00 * inv_d, c10 * inv_d, c20 * inv_d,
        c01 * inv_d, c11 * inv_d, c21 * inv_d,
        c02 * inv_d, c12 * inv_d, c22 * inv_d,
    )


def mat3_transform_vec(m3, v):
    vx, vy, vz = v
    return (
        m3[0] * vx + m3[3] * vy + m3[6] * vz,
        m3[1] * vx + m3[4] * vy + m3[7] * vz,
        m3[2] * vx + m3[5] * vy + m3[8] * vz,
    )


def quat_slerp(q0, q1, t):
    x0, y0, z0, w0 = q0
    x1, y1, z1, w1 = q1
    dot = x0 * x1 + y0 * y1 + z0 * z1 + w0 * w1
    if dot < 0.0:
        dot = -dot
        x1, y1, z1, w1 = -x1, -y1, -z1, -w1
    if dot > 0.9995:
        rx = x0 + (x1 - x0) * t
        ry = y0 + (y1 - y0) * t
        rz = z0 + (z1 - z0) * t
        rw = w0 + (w1 - w0) * t
    else:
        theta = math.acos(max(-1.0, min(1.0, dot)))
        sin_t = math.sin(theta)
        s0 = math.sin((1.0 - t) * theta) / sin_t
        s1 = math.sin(t * theta) / sin_t
        rx = x0 * s0 + x1 * s1
        ry = y0 * s0 + y1 * s1
        rz = z0 * s0 + z1 * s1
        rw = w0 * s0 + w1 * s1
    norm = math.sqrt(rx * rx + ry * ry + rz * rz + rw * rw)
    return (rx / norm, ry / norm, rz / norm, rw / norm) if norm > 1e-8 else (0.0, 0.0, 0.0, 1.0)


def sample_anim_channel(times, values, t, is_quat, interp="LINEAR"):
    is_cubic = (interp == "CUBICSPLINE")
    stride = 3 if is_cubic else 1
    val_off = 1 if is_cubic else 0

    if not times:
        return values[val_off]
    if t <= times[0]:
        return values[val_off]
    if t >= times[-1]:
        return values[(len(times) - 1) * stride + val_off]

    for i in range(len(times) - 1):
        t0, t1 = times[i], times[i + 1]
        if t0 <= t <= t1:
            if interp == "STEP":
                return values[i * stride + val_off]

            dt = t1 - t0
            alpha = (t - t0) / dt if dt > 1e-6 else 0.0

            if is_cubic:
                v0 = values[i * 3 + 1]
                out_t = values[i * 3 + 2]
                in_t = values[(i + 1) * 3 + 0]
                v1 = values[(i + 1) * 3 + 1]
                s2 = alpha * alpha
                s3 = s2 * alpha
                h00 = 2.0 * s3 - 3.0 * s2 + 1.0
                h10 = s3 - 2.0 * s2 + alpha
                h01 = -2.0 * s3 + 3.0 * s2
                h11 = s3 - s2
                res = tuple(
                    h00 * v0[k] + h10 * dt * out_t[k] + h01 * v1[k] + h11 * dt * in_t[k]
                    for k in range(len(v0))
                )
                if is_quat:
                    norm = math.sqrt(sum(c * c for c in res))
                    return tuple(c / norm for c in res) if norm > 1e-8 else (0.0, 0.0, 0.0, 1.0)
                return res

            if is_quat:
                return quat_slerp(values[i], values[i + 1], alpha)
            v0, v1 = values[i], values[i + 1]
            return tuple(v0[k] + (v1[k] - v0[k]) * alpha for k in range(len(v0)))
    return values[(len(times) - 1) * stride + val_off]


def write_p3a(path, uvs, indices, clips, frames):
    """Записує бінарний файл анімації .p3a (формат P3A1)."""
    with open(path, "wb") as f:
        f.write(struct.pack("<4sHHHH", b"P3A1", len(uvs), len(indices), len(frames), len(clips)))
        for name, start_f, f_cnt, fps in clips:
            raw_name = name.encode("ascii", errors="ignore")[:15]
            raw_name = raw_name + b"\x00" * (16 - len(raw_name))
            f.write(struct.pack("<16sHHf", raw_name, start_f, f_cnt, fps))
        for uv in uvs:
            f.write(struct.pack("<2f", uv[0], uv[1]))
        for idx in indices:
            f.write(struct.pack("<H", idx))
        for frame in frames:
            for pos, nrm in frame:
                f.write(struct.pack("<6f", pos[0], pos[1], pos[2], nrm[0], nrm[1], nrm[2]))


def export_animations_p3a(gltf, bin_data, out_dir, base_name, anim_fps):
    """Запікає скелетні та вузлові анімації glTF (.glb) у файли .p3a (P3A1)."""
    animations = gltf.get("animations", [])
    if not animations:
        return

    nodes = gltf.get("nodes", [])
    skins = gltf.get("skins", [])
    meshes = gltf.get("meshes", [])
    parent_map = {}
    for n_idx, n in enumerate(nodes):
        for ch in n.get("children", []):
            parent_map[ch] = n_idx

    # Попередньо читаємо дані каналів усіх анімацій
    parsed_anims = []
    for a_idx, anim in enumerate(animations):
        name = anim.get("name", f"Clip_{a_idx}")
        samplers = anim.get("samplers", [])
        channels = []
        duration = 0.0
        for ch in anim.get("channels", []):
            tgt = ch.get("target", {})
            if "node" not in tgt or tgt.get("path") not in ("translation", "rotation", "scale"):
                continue
            samp = samplers[ch["sampler"]]
            times = read_accessor(gltf, bin_data, samp["input"])
            vals = read_accessor(gltf, bin_data, samp["output"])
            interp = samp.get("interpolation", "LINEAR")
            if times:
                duration = max(duration, float(times[-1]))
            channels.append((tgt["node"], tgt["path"], times, vals, interp))
        parsed_anims.append((name, max(duration, 1.0 / anim_fps), channels))

    exported = 0
    for n_idx, node in enumerate(nodes):
        if "mesh" not in node:
            continue
        skin_idx = node.get("skin")
        has_node_anim = any(any(c[0] == n_idx for c in a[2]) for a in parsed_anims)
        if skin_idx is None and not has_node_anim:
            continue

        mesh = meshes[node["mesh"]]
        skin = skins[skin_idx] if skin_idx is not None else None
        joints = skin["joints"] if skin else []
        inv_binds = read_accessor(gltf, bin_data, skin["inverseBindMatrices"]) if (skin and "inverseBindMatrices" in skin) else [mat4_identity()] * len(joints)

        for p_idx, prim in enumerate(mesh.get("primitives", [])):
            if prim.get("mode", 4) != 4:
                continue
            attrs = prim["attributes"]
            if "POSITION" not in attrs:
                continue

            positions = read_accessor(gltf, bin_data, attrs["POSITION"])
            indices = read_accessor(gltf, bin_data, prim["indices"]) if "indices" in prim else list(range(len(positions)))
            if len(positions) > 65535 or len(indices) > 65535:
                print(f"[WARN] Пропущено анімацію примітива {n_idx}:{p_idx} — перевищено ліміт 65535 вершин/індексів")
                continue
            normals = read_accessor(gltf, bin_data, attrs["NORMAL"]) if "NORMAL" in attrs else compute_vertex_normals(positions, indices)
            uvs = read_accessor(gltf, bin_data, attrs["TEXCOORD_0"]) if "TEXCOORD_0" in attrs else [(0.0, 0.0)] * len(positions)
            v_joints = read_accessor(gltf, bin_data, attrs["JOINTS_0"]) if (skin and "JOINTS_0" in attrs) else None
            v_weights = read_accessor(gltf, bin_data, attrs["WEIGHTS_0"]) if (skin and "WEIGHTS_0" in attrs) else None

            clips = []
            all_frames = []
            for anim_name, duration, channels in parsed_anims:
                f_cnt = max(2, int(round(duration * anim_fps)))
                start_f = len(all_frames)
                clips.append((anim_name, start_f, f_cnt, float(anim_fps)))

                for f_i in range(f_cnt):
                    t_sec = (f_i / float(f_cnt)) * duration
                    local_trs = []
                    for i, nd in enumerate(nodes):
                        tr = tuple(nd.get("translation", [0.0, 0.0, 0.0]))
                        rt = tuple(nd.get("rotation", [0.0, 0.0, 0.0, 1.0]))
                        sc = tuple(nd.get("scale", [1.0, 1.0, 1.0]))
                        local_trs.append([tr, rt, sc])

                    for ch_node, ch_path, ch_times, ch_vals, ch_interp in channels:
                        val = sample_anim_channel(ch_times, ch_vals, t_sec, ch_path == "rotation", ch_interp)
                        if ch_path == "translation":
                            local_trs[ch_node][0] = val
                        elif ch_path == "rotation":
                            local_trs[ch_node][1] = val
                        elif ch_path == "scale":
                            local_trs[ch_node][2] = val

                    world_mats = [None] * len(nodes)

                    def get_world(idx):
                        if world_mats[idx] is not None:
                            return world_mats[idx]
                        nd = nodes[idx]
                        if "matrix" in nd and len(nd["matrix"]) == 16 and not any(c[0] == idx for c in channels):
                            m = [float(v) for v in nd["matrix"]]
                        else:
                            m = mat4_trs(*local_trs[idx])
                        if idx in parent_map:
                            m = mat4_mul(get_world(parent_map[idx]), m)
                        world_mats[idx] = m
                        return m

                    frame_verts = []
                    if skin and v_joints and v_weights:
                        inv_mesh_world = mat4_inverse(get_world(n_idx))
                        joint_mats = [mat4_mul(inv_mesh_world, mat4_mul(get_world(j), inv_binds[k])) for k, j in enumerate(joints)]
                        joint_nrm_mats = [mat4_normal_matrix(jm) for jm in joint_mats]
                        for vi in range(len(positions)):
                            js = v_joints[vi]
                            ws = v_weights[vi]
                            w_sum = ws[0] + ws[1] + ws[2] + ws[3]
                            inv_w_sum = (1.0 / w_sum) if w_sum > 1e-6 else 1.0
                            px = py = pz = nx = ny = nz = 0.0
                            for k in range(4):
                                w = ws[k] * inv_w_sum
                                if w <= 1e-5:
                                    continue
                                ji = js[k]
                                tp = mat4_transform_point(joint_mats[ji], positions[vi])
                                tn = mat3_transform_vec(joint_nrm_mats[ji], normals[vi])
                                px += tp[0] * w
                                py += tp[1] * w
                                pz += tp[2] * w
                                nx += tn[0] * w
                                ny += tn[1] * w
                                nz += tn[2] * w
                            n_len = math.sqrt(nx * nx + ny * ny + nz * nz)
                            nrm = (nx / n_len, ny / n_len, nz / n_len) if n_len > 1e-6 else (0.0, 1.0, 0.0)
                            frame_verts.append(((px, py, pz), nrm))
                    else:
                        wm = get_world(n_idx)
                        nm = mat4_normal_matrix(wm)
                        for vi in range(len(positions)):
                            tp = mat4_transform_point(wm, positions[vi])
                            tn = mat3_transform_vec(nm, normals[vi])
                            n_len = math.sqrt(tn[0] * tn[0] + tn[1] * tn[1] + tn[2] * tn[2])
                            nrm = (tn[0] / n_len, tn[1] / n_len, tn[2] / n_len) if n_len > 1e-6 else (0.0, 1.0, 0.0)
                            frame_verts.append((tp, nrm))

                    all_frames.append(frame_verts)

            if len(all_frames) > 65535 or len(clips) > 65535:
                print(f"[WARN] Пропущено анімацію примітива {n_idx}:{p_idx} — перевищено ліміт 65535 кадрів/кліпів")
                continue

            p3a_name = f"{base_name}_anim_{exported}.p3a"
            p3a_path = os.path.join(out_dir, p3a_name)
            write_p3a(p3a_path, uvs, indices, clips, all_frames)
            print(f"[OK] Анімація {p3a_name}: {len(positions)} вершин, {len(clips)} кліпів, {len(all_frames)} кадрів ({anim_fps} FPS)")
            exported += 1


def convert_glb(glb_path, out_dir, tex_size, emit_header, anim_fps):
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
            if prim.get("mode", 4) != 4:
                print(f"[WARN] Пропущено нетрикутний примітив {m_idx}:{p_idx} (mode={prim.get('mode')})")
                continue
            attrs = prim["attributes"]
            if "POSITION" not in attrs:
                continue

            positions = read_accessor(gltf, bin_data, attrs["POSITION"])
            if "indices" in prim:
                indices = read_accessor(gltf, bin_data, prim["indices"])
            else:
                indices = list(range(len(positions)))

            if len(positions) > 65535 or len(indices) > 65535:
                print(f"[WARN] Пропущено примітив {m_idx}:{p_idx} — перевищено ліміт 65535 вершин/індексів")
                continue

            normals = read_accessor(gltf, bin_data, attrs["NORMAL"]) if "NORMAL" in attrs else compute_vertex_normals(positions, indices)
            uvs = read_accessor(gltf, bin_data, attrs["TEXCOORD_0"]) if "TEXCOORD_0" in attrs else [(0.0, 0.0)] * len(positions)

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
            is_translucent = False
            mat_has_transp = False
            if "material" in prim:
                mat = gltf["materials"][prim["material"]]
                double_sided = mat.get("doubleSided", False)
                alpha_mode = mat.get("alphaMode", "OPAQUE")
                if alpha_mode == "BLEND":
                    is_translucent = True
                elif alpha_mode == "MASK":
                    mat_has_transp = True
                pbr = mat.get("pbrMetallicRoughness", {})
                if "baseColorFactor" in pbr:
                    c = pbr["baseColorFactor"]
                    color_565 = rgb_float_to_565(c[0], c[1], c[2])
                    if len(c) >= 4 and c[3] < 0.99 and alpha_mode != "MASK":
                        is_translucent = True
                if "baseColorTexture" in pbr:
                    t_ref = gltf["textures"][pbr["baseColorTexture"]["index"]]
                    src_idx = t_ref.get("source", 0xFFFF)
                    if src_idx in img_to_tex_idx:
                        tex_idx = img_to_tex_idx[src_idx]

            mesh_materials.append((color_565, tex_idx, double_sided, is_translucent, mat_has_transp))
        gltf_mesh_to_submeshes.append(sub_indices)

    # 3. Збір об'єктів, камери та світла (KHR_lights_punctual) зі сцени
    cam_pos = (0.0, 2.0, 5.0)
    cam_rot = (0.0, 0.0, 0.0)
    cam_fov = 60.0
    light_dir = (-0.4, -0.8, -0.4)
    point_lights = []
    sound_files = []
    sound_file_to_idx = {}
    sound_sources = []
    punctual_lights = gltf.get("extensions", {}).get("KHR_lights_punctual", {}).get("lights", [])
    objects = []

    nodes = gltf.get("nodes", [])
    parent_map = {}
    for n_idx, nd in enumerate(nodes):
        for ch in nd.get("children", []):
            parent_map[ch] = n_idx

    skin_joints = set()
    for sk in gltf.get("skins", []):
        for j in sk.get("joints", []):
            skin_joints.add(j)

    scene_world_mats = [None] * len(nodes)

    def get_scene_world(idx):
        if scene_world_mats[idx] is not None:
            return scene_world_mats[idx]
        m = node_local_matrix(nodes[idx])
        if idx in parent_map:
            m = mat4_mul(get_scene_world(parent_map[idx]), m)
        scene_world_mats[idx] = m
        return m

    for n_idx, node in enumerate(nodes):
        pos, rot, scl, dir_vec = decompose_mat4_yxz(get_scene_world(n_idx))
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

                    light_flags = 1 if bool(extras.get("cast_shadows", False)) else 0
                    point_lights.append((
                        pos[0], pos[1], pos[2],
                        dir_vec[0], dir_vec[1], dir_vec[2],
                        radius, intensity, inner_deg, outer_deg, color_565, light_flags,
                    ))
            continue

        type_id = int(extras.get("type_id", 0))
        trigger_id = int(extras.get("trigger_id", 0))
        is_rigid = bool(extras.get("is_rigid", False))
        has_transp = bool(extras.get("has_transparency", False))
        collider_radius = float(extras.get("collider_radius", 0.0))

        # Просторові 3D-джерела звуку з Blender (Custom Property: sound = "water.wav")
        if "sound" in extras and len(sound_sources) < 8:
            snd_file = str(extras["sound"]).strip()
            if snd_file:
                if snd_file not in sound_file_to_idx:
                    sound_file_to_idx[snd_file] = len(sound_files)
                    sound_files.append(snd_file)
                snd_idx = sound_file_to_idx[snd_file]
                snd_min = float(extras.get("sound_min_dist", 2.0))
                snd_max = float(extras.get("sound_radius", 24.0))
                snd_vol = max(0, min(100, int(extras.get("sound_volume", 80))))
                snd_loop = bool(extras.get("sound_loop", True))
                snd_pan = bool(extras.get("sound_pan", True))
                snd_flags = (1 if snd_loop else 0) | (2 if snd_pan else 0)
                sound_sources.append((pos[0], pos[1], pos[2], snd_min, snd_max, snd_idx, snd_vol, snd_flags))

        gltf_m_idx = node.get("mesh", 0xFFFF)
        if gltf_m_idx != 0xFFFF and gltf_m_idx < len(gltf_mesh_to_submeshes):
            for sub_idx in gltf_mesh_to_submeshes[gltf_m_idx]:
                color_565, tex_idx, double_sided, is_translucent, mat_has_transp = mesh_materials[sub_idx]
                default_mode = 4 if tex_idx != 0xFFFF else (5 if bool(extras.get("gouraud", False)) else 2)
                render_mode = int(extras.get("render_mode", default_mode))
                if "double_sided" in extras:
                    double_sided = bool(extras["double_sided"])
                if "is_translucent" in extras:
                    is_translucent = bool(extras["is_translucent"])
                eff_transp = has_transp or mat_has_transp

                flags = (1 if is_rigid else 0) | (2 if double_sided else 0) | (4 if eff_transp else 0) | (8 if is_translucent else 0)
                objects.append((type_id, sub_idx, tex_idx, color_565, trigger_id, render_mode, flags, pos, rot, scl, collider_radius))
        elif n_idx not in skin_joints and (type_id != 0 or trigger_id != 0):
            render_mode = int(extras.get("render_mode", 5 if bool(extras.get("gouraud", False)) else 2))
            double_sided = bool(extras.get("double_sided", False))
            is_translucent = bool(extras.get("is_translucent", False))
            flags = (1 if is_rigid else 0) | (2 if double_sided else 0) | (4 if has_transp else 0) | (8 if is_translucent else 0)
            objects.append((type_id, 0xFFFF, 0xFFFF, 0xFFFF, trigger_id, render_mode, flags, pos, rot, scl, collider_radius))

    # 4. Запис .p3s (версія P3S4 з підтримкою до 4 джерел світла та до 8 просторових 3D-джерел звуку)
    p3s_path = os.path.join(out_dir, f"{base_name}.p3s")
    with open(p3s_path, "wb") as f:
        f.write(struct.pack(
            "<4sHHHHBB3f3ff3fffHHHffBB",
            b"P3S4",
            len(mesh_files),
            len(valid_tex),
            len(sound_files),
            len(objects),
            len(point_lights),
            len(sound_sources),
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
                f.write(struct.pack("<10fHB", *point_lights[i]))
            else:
                f.write(struct.pack("<10fHB", 0.0, 0.0, 0.0, 0.0, 0.0, -1.0, 0.0, 0.0, 0.0, 0.0, 0xFFFF, 0))

        for i in range(8):
            if i < len(sound_sources):
                f.write(struct.pack("<5fHBB", *sound_sources[i]))
            else:
                f.write(struct.pack("<5fHBB", 0.0, 0.0, 0.0, 2.0, 24.0, 0xFFFF, 0, 0))

        for mf in mesh_files:
            b = mf.encode("utf-8")
            f.write(struct.pack("<B", len(b)) + b)

        for tf in valid_tex:
            b = tf.encode("utf-8")
            f.write(struct.pack("<B", len(b)) + b)

        for sf in sound_files:
            b = sf.encode("utf-8")
            f.write(struct.pack("<B", len(b)) + b)

        for obj in objects:
            type_id, m_idx, tex_idx, color_565, trigger_id, render_mode, flags, pos, rot, scl, col_r = obj
            f.write(struct.pack(
                "<HHHHHBB3f3f3ff",
                type_id, m_idx, tex_idx, color_565, trigger_id, render_mode, flags,
                pos[0], pos[1], pos[2],
                rot[0], rot[1], rot[2],
                scl[0], scl[1], scl[2],
                col_r,
            ))

    print(f"[OK] Конвертовано {glb_path}: {len(mesh_files)} мешів, {len(valid_tex)} текстур, {len(objects)} об'єктів, {len(point_lights)} ламп, {len(sound_sources)} 3D-звуків -> {p3s_path}")
    export_animations_p3a(gltf, bin_data, out_dir, base_name, anim_fps)


def main():
    parser = argparse.ArgumentParser(description="Конвертер .glb (Blender/Blockbench) -> Pixeler 3D (.p3m/.p3a/.p3s/.bmp)")
    parser.add_argument("input_glb", help="Вхідний файл .glb")
    parser.add_argument("out_dir", help="Каталог для вихідних файлів")
    parser.add_argument("--tex-size", type=int, default=64, help="Розмір текстур (степінь 2, напр. 32, 64, 128)")
    parser.add_argument("--anim-fps", type=int, default=12, help="Частота запікання ключових кадрів анімації .p3a")
    parser.add_argument("--header", action="store_true", help="Додатково згенерувати .h-файли для Flash")
    args = parser.parse_args()

    convert_glb(args.input_glb, args.out_dir, args.tex_size, args.header, args.anim_fps)


if __name__ == "__main__":
    main()
