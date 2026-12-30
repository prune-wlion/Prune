"""Package studio.cpp's rest mesh and RGBA icon renders. Python 3, stdlib only."""

import json
import math
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
BUILD, ASSETS = ROOT / "build", ROOT / "assets"


def read_mesh(stream, material_ids=None):
    nv, ni = struct.unpack("<2I", stream.read(8))
    vertices = []
    for x, y, z, nx, ny, nz, mat in struct.iter_unpack("<7f", stream.read(28 * nv)):
        vertices.append((x, y, z, nx, ny, nz))
        if material_ids is not None:
            material_ids.append(mat)
    if ni % 3 or len(vertices) != nv:
        raise ValueError("Invalid rest mesh")
    faces = list(struct.iter_unpack("<3H", stream.read(2 * ni)))
    if len(faces) * 3 != ni or any(max(t) >= nv for t in faces):
        raise ValueError("Invalid rest mesh indices")
    return vertices, faces


def split_body(vertices, faces, plane):
    """Clip on the same local-space signed distance as prune.hlsl.

    Both materials and adjacent triangles reference the same new edge vertices.
    The seam therefore stays welded, including when smooth shaded.
    """
    a, b, c, d = plane
    dist = [a * v[0] + b * v[1] + c * v[2] + d for v in vertices]
    edges = {}
    groups = [[], []]
    for face in faces:
        polygons = [[], []]
        for i, j in zip(face, face[1:] + face[:1]):
            if dist[i] >= 0:
                polygons[0].append(i)
            if dist[i] <= 0:
                polygons[1].append(i)
            if dist[i] * dist[j] < 0:
                key = min(i, j), max(i, j)
                if key not in edges:
                    t = dist[i] / (dist[i] - dist[j])
                    edges[key] = len(vertices)
                    vertices.append(tuple(x + t * (y - x)
                                          for x, y in zip(vertices[i], vertices[j])))
                for polygon in polygons:
                    polygon.append(edges[key])
        for group, polygon in zip(groups, polygons):
            for i in range(2, len(polygon)):
                group.extend((polygon[0], polygon[i - 1], polygon[i]))
    return groups


def material(name, rgb, roughness):
    # glTF stores baseColorFactor in linear RGB, whereas the references use sRGB.
    def linear(value):
        c = value / 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

    return {"name": name, "pbrMetallicRoughness": {
        "baseColorFactor": [linear(v) for v in bytes.fromhex(rgb)] + [1.0],
        "metallicFactor": 0.0, "roughnessFactor": roughness}}


def export_glb():
    with (BUILD / "rest.bin").open("rb") as stream:
        angle, x, y, *plane = struct.unpack("<7f", stream.read(28))
        body, triangles = read_mesh(stream)
        eyes, eye_faces = read_mesh(stream)
        orb, orb_faces = read_mesh(stream)
        if stream.read(1):
            raise ValueError("Unexpected bytes after the orb")
    groups = split_body(body, triangles, plane)
    # The renderer uses right-handed +Y up, +Z forward. At rest it rotates
    # both the local origin offset and the model by the same tilt angle.
    co, si = math.cos(angle), math.sin(angle)
    root = {"name": "Prune", "children": [],
            "rotation": [0, 0, math.sin(angle / 2), math.cos(angle / 2)],
            "translation": [co * x - si * y, si * x + co * y, 0]}
    materials = [material("Plum", "63205F", 0.72),
                 material("Berry", "81236C", 0.72),
                 material("Cream", "F3EBD5", 0.65),
                 material("Lime", "91AC17", 0.71)]
    meshes = [("Body", body, enumerate(groups), (0, 0, 0))]
    half = len(eyes) // 2
    if len(eyes) % 2 or any(min(f) < half <= max(f) for f in eye_faces):
        raise ValueError("Expected two separate eye caps")
    for name, start in (("Eye.Left", 0), ("Eye.Right", half)):
        indices = [i - start for f in eye_faces if start <= f[0] < start + half for i in f]
        meshes.append((name, eyes[start:start + half], [(2, indices)], eyes[start][:3]))
    pivot = tuple((a+b)/2 for a,b in zip(orb[0][:3],orb[-1][:3]))
    meshes.append(("Orb", orb, [(3,[i for f in orb_faces for i in f])], pivot))
    write_glb(root, materials, meshes)
    print("Prune.glb: %d body faces, %d eye faces" %
          (sum(map(len, groups)) // 3, len(eye_faces)))


def crown_colors(vertices):
    # The runtime reads the same crown distances in the pixel shader. Use
    # glTF linear vertex colours so the original 3 editable parts stay intact.
    lines = (ASSETS / "zy-spots.inc").read_text("ascii").splitlines()
    spots = [tuple(map(float, line.strip().rstrip(",")[7:-1].split(","))) for line in lines]
    colors = []
    for vertex in vertices:
        edge = 1.
        for x, y, z, r in spots:
            d = math.dist(vertex[:3], (x, y, z)) - r
            blend = max(0., 1 - abs(edge - d) / .032)
            edge = min(edge, d) - .008 * blend ** 2
        t = max(0., min(1., .5 - edge / .032))
        alpha = t * t * (3 - 2 * t)
        colors.extend(1 + (c**2.2 - 1) * alpha for c in (.925, .703, .766))
    return colors


def export_zy():
    ids = []
    with (BUILD / "zy.bin").open("rb") as stream:
        vertices, faces = read_mesh(stream, ids)
        if stream.read(1):
            raise ValueError("Unexpected bytes after zy")
    # Keep each connected component editable without hard-coding ring counts.
    # octopus.cpp appends each new component's vertices and triangles together.
    palette = {
        3: material("Petal pink", "F8B3B7", 0.83),
        5: material("Plum ink", "6A3B57", 0.81),
    }
    names = ["Bean", "Eye.Left", "Eye.Right"]
    # Split at boundaries that no triangle spans, preserving original winding.
    furthest = list(range(len(vertices)))
    for face in faces:
        start = min(face)
        furthest[start] = max(furthest[start], max(face))
    meshes = []
    start = end = cursor = 0
    for vertex, limit in enumerate(furthest):
        end = max(end, limit)
        if vertex != end:
            continue
        indices = []
        while cursor < len(faces) and faces[cursor][0] <= end:
            indices.extend(i - start for i in faces[cursor])
            cursor += 1
        mat = ids[start]
        if (not indices or min(indices) < 0 or max(indices) > end - start
                or any(code != mat for code in ids[start:end + 1])):
            raise ValueError("Invalid zy component")
        part = vertices[start:end + 1]
        pivot = part[0][:3]
        if mat == 3:
            pivot = (0, 0, 0)
        colors = crown_colors(part) if mat == 3 else None
        meshes.append((names[len(meshes)], part, [(list(palette).index(mat), indices)], pivot, colors))
        start = end + 1
    if len(meshes) != len(names) or cursor != len(faces):
        raise ValueError("Unexpected zy topology")
    write_glb({"name": "zy", "children": []}, list(palette.values()), meshes)
    print("zy.glb: %d meshes, %d triangles" % (len(meshes), len(faces)))


def write_glb(root, materials, meshes):
    gltf = {
        "asset": {"version": "2.0", "generator": "Prune / tools/export.py"},
        "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [root], "meshes": [],
        "materials": materials,
        "accessors": [], "bufferViews": [],
    }
    data = bytearray()

    def accessor(values, kind):
        indices = kind == "indices"
        # Indices are ordinary unsigned shorts. If the mesh grows beyond
        # glTF's 16-bit limit, switch to 32-bit without using restart indices.
        scalar = "H" if indices and max(values) < 65535 else "I" if indices else "f"
        fmt = "<" + str(len(values)) + scalar
        raw = struct.pack(fmt, *values)
        view = {"buffer": 0, "byteOffset": len(data), "byteLength": len(raw),
                "target": 34963 if indices else 34962}
        data.extend(raw)
        data.extend(b"\0" * (-len(data) % 4))
        info = {"bufferView": len(gltf["bufferViews"]),
                "componentType": {"H": 5123, "I": 5125, "f": 5126}[scalar],
                "type": "SCALAR" if indices else "VEC3",
                "count": len(values) if indices else len(values) // 3}
        if kind == "POSITION":
            # Report the actual float32 bounds, including any rounding.
            axes = list(zip(*struct.iter_unpack("<3f", raw)))
            info.update(min=list(map(min, axes)), max=list(map(max, axes)))
        gltf["bufferViews"].append(view)
        gltf["accessors"].append(info)
        return len(gltf["accessors"]) - 1

    def add_mesh(name, vertices, primitives, pivot=(0, 0, 0), colors=None):
        positions, normals = [], []
        for vertex in vertices:
            positions.extend(p - origin for p, origin in zip(vertex[:3], pivot))
            length = math.sqrt(sum(n * n for n in vertex[3:]))
            normals.extend(n / length for n in vertex[3:])
        attr = {"POSITION": accessor(positions, "POSITION"),
                "NORMAL": accessor(normals, "NORMAL")}
        if colors is not None:
            attr["COLOR_0"] = accessor(colors, "COLOR_0")
        parts = [{"attributes": attr, "indices": accessor(indices, "indices"),
                  "material": index} for index, indices in primitives]
        root["children"].append(len(gltf["nodes"]))
        gltf["nodes"].append({"name": name, "mesh": len(gltf["meshes"]), "translation": pivot})
        gltf["meshes"].append({"name": name, "primitives": parts})

    for mesh in meshes:
        add_mesh(*mesh)
    gltf["buffers"] = [{"byteLength": len(data)}]
    meta = json.dumps(gltf, allow_nan=False, separators=(",", ":")).encode("utf-8")
    meta += b" " * (-len(meta) % 4)
    glb = (struct.pack("<4sII", b"glTF", 2, 28 + len(meta) + len(data))
           + struct.pack("<I4s", len(meta), b"JSON") + meta
           + struct.pack("<I4s", len(data), b"BIN\0") + data)
    (ASSETS / (root["name"] + ".glb")).write_bytes(glb)


def export_ico():
    sizes = (16, 24, 32, 48, 64, 128, 256)
    header = struct.pack("<3H", 0, 1, len(sizes))
    payload = bytearray()
    for size in sizes:
        png = (BUILD / ("icon%d.png" % size)).read_bytes()
        if (png[:8] != b"\x89PNG\r\n\x1a\n"
                or struct.unpack_from(">4sIIBB", png, 12) != (b"IHDR", size, size, 8, 6)):
            raise ValueError("Expected a square 8-bit RGBA icon, size %d" % size)
        offset = 6 + 16 * len(sizes) + len(payload)
        header += struct.pack("<4B2H2I", size % 256, size % 256, 0, 0, 1, 32, len(png), offset)
        payload.extend(png)
    (ASSETS / "Prune.ico").write_bytes(header + payload)
    print("Prune.ico: %d native PNG sizes" % len(sizes))


if __name__ == "__main__":
    export_glb()
    export_zy()
    # Preserve the original artwork across devices and driver-specific rounding.
    if not (ASSETS / "Prune.ico").exists():
        export_ico()
