"""Check the two static GLB exports using only the Python standard library."""
from hashlib import sha256
import json
from math import isfinite
from pathlib import Path
import struct


ASSETS = Path(__file__).resolve().parents[1] / "assets"
# SHA-256 of Prune/assets/Prune.glb inside Prune-rollback-before-bean.zip.
ORIGINAL_PRUNE = "952ccdfbc27a592552fc4f1dea781f3b598db12ef834b65e22e20d8ccc7fc6f2"


def read_glb(data):
    magic, version, size, length, kind = struct.unpack_from("<4sIII4s", data)
    assert (magic, version, size, kind) == (b"glTF", 2, len(data), b"JSON")
    doc = json.loads(data[20:20 + length])
    size, kind = struct.unpack_from("<I4s", data, 20 + length)
    payload = memoryview(data)[28 + length:]
    assert kind == b"BIN\0" and size == len(payload) and size % 4 == length % 4 == 0
    assert doc["buffers"] == [{"byteLength": size}]
    assert doc["asset"]["version"] == "2.0" and not doc.get("animations")

    # export.py emits densely packed float vectors and unsigned short indices.
    def read(index, indices=False):
        a = doc["accessors"][index]
        v = doc["bufferViews"][a["bufferView"]]
        assert v["buffer"] == 0 and "byteStride" not in v and "sparse" not in a
        fmt, kind, component = ("<3H", "SCALAR", 5123) if indices else ("<3f", "VEC3", 5126)
        assert (a["type"], a["componentType"]) == (kind, component)
        start = v.get("byteOffset", 0)
        offset = start + a.get("byteOffset", 0)
        end = offset + a["count"] * (2 if indices else 12)
        assert 0 <= start <= offset < end <= start + v["byteLength"] <= size
        return list(struct.iter_unpack(fmt, payload[offset:end]))

    return doc, read


def connected(edges, n):
    adjacent = {}
    for i, j in edges:
        adjacent.setdefault(i, []).append(j)
        adjacent.setdefault(j, []).append(i)
    seen, todo = set(), [next(iter(adjacent))]
    while todo:
        i = todo.pop()
        if i not in seen:
            seen.add(i)
            todo.extend(adjacent[i])
    return len(seen) == n


def check_mesh(mesh, read, expected):
    name = mesh["name"]
    parts = mesh["primitives"]
    attr = parts[0]["attributes"]
    vertices, normals = read(attr["POSITION"]), read(attr["NORMAL"])
    n = len(vertices)
    assert len(set(vertices)) == n == len(normals), name
    assert all(isfinite(v) for point in vertices for v in point), name
    assert all(abs(sum(v*v for v in normal) - 1) < 1e-5 for normal in normals), name
    # Combine the plum and berry material groups before testing the shared seam.
    edges = set()
    faces = 0
    for part in parts:
        assert part["attributes"] == attr and part.get("mode", 4) == 4, name
        for a, b, c in read(part["indices"], indices=True):
            assert max(a, b, c) < n and len({a, b, c}) == 3, name
            x, y, z = (v-u for u, v in zip(vertices[a], vertices[b]))
            i, j, k = (v-u for u, v in zip(vertices[a], vertices[c]))
            assert any((y*k-z*j, z*i-x*k, x*j-y*i)), (name, "zero area")
            edges.update(((a, b), (b, c), (c, a)))
            faces += 1
    assert len(edges) == 3 * faces, (name, "duplicate directed edge")
    assert connected(edges, n), (name, "disconnected mesh or unused vertex")
    rim = [(i, j) for i, j in edges if (j, i) not in edges]
    counts = n, faces, len(rim)
    assert counts == expected, (name, counts, expected)
    # Eyes are open surface patches with exactly one rim. Solids have none.
    if rim:
        assert len({i for i, j in rim}) == len({j for i, j in rim}) == len(rim)
        assert connected(rim, len(rim)), (name, "split rim")
    assert n - (len(edges) + len(rim)) // 2 + faces == (1 if rim else 2), name
    print(f"  {name}: {n} vertices, {faces} faces, 1 component, {len(rim)} boundary edges")


def check_asset(name, expected, materials):
    data = (ASSETS / (name + ".glb")).read_bytes()
    digest = sha256(data).hexdigest()
    print(f"{name}.glb  SHA-256 {digest}")
    if name == "Prune":
        assert digest == ORIGINAL_PRUNE, "Prune.glb differs from the pre-bean original"
        print("  Original Prune.glb hash matches the pre-bean release")
    doc, read = read_glb(data)
    assert [m["name"] for m in doc["materials"]] == materials
    assert [m["name"] for m in doc["meshes"]] == list(expected)
    root, *nodes = doc["nodes"]
    assert doc["scenes"][doc["scene"]]["nodes"] == [0] and root["name"] == name
    assert root["children"] == list(range(1, len(expected) + 1)) and len(nodes) == len(expected)
    for i, mesh in enumerate(doc["meshes"]):
        assert nodes[i]["mesh"] == i and nodes[i]["name"] == mesh["name"]
        check_mesh(mesh, read, expected[mesh["name"]])
    print(f"  {sum(v for v, f, e in expected.values())} vertices, "
          f"{sum(f for v, f, e in expected.values())} faces, materials: {', '.join(materials)}")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run without -O so asset assertions are enabled")
    check_asset("Prune", {"Body": (8728, 17452, 0), "Eye.Left": (385, 720, 48),
                          "Eye.Right": (385, 720, 48), "Orb": (758, 1512, 0)},
                ["Plum", "Berry", "Cream", "Lime"])
    check_asset("zy", {"Bean": (12618, 25232, 0), "Eye.Left": (241, 440, 40),
                       "Eye.Right": (241, 440, 40)}, ["Petal pink", "Plum ink"])
    print("PASS: both static GLBs have connected, closed bodies and two single-rim eye caps.")
