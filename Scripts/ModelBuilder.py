# Small helper for building low-detail 3D models out of boxes, cylinders and
# blobs, and saving them as Unreal static meshes. Used by CreateArt.py.
#
# Colours are 0-255. What a face does is stored next to its colour:
#   PLAIN  keeps its colour
#   TINT   is multiplied by the colour the game gives each copy
#   GLOW   shines
#   NEON   shines in the colour the game gives each copy
import math
import random

import unreal

PLAIN, TINT, NEON, GLOW = 1.0, 0.5, 0.25, 0.0


def add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def scale(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(a):
    length = math.sqrt(dot(a, a)) or 1.0
    return scale(a, 1.0 / length)


def to_linear(value):
    value /= 255.0
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


class Model:
    def __init__(self):
        self.slots = {}

    def face(self, points, colour=(255, 255, 255), kind=PLAIN, out=None, uvs=None, uv1=(0.0, 0.0), slot=0, shades=None, normals=None):
        """Adds one flat polygon. `out` is any direction pointing away from the inside."""
        normal = unit(cross(sub(points[2], points[0]), sub(points[1], points[0])))
        order = list(range(len(points)))
        if out is not None and dot(normal, out) < 0:
            order.reverse()
            normal = scale(normal, -1)
        part = self.slots.setdefault(slot, {"v": [], "n": [], "c": [], "uv0": [], "uv1": [], "t": []})
        first = len(part["v"])
        for i in order:
            shade = shades[i] if shades else 1.0
            part["v"].append(unreal.Vector(*points[i]))
            part["n"].append(unreal.Vector(*(normals[i] if normals else normal)))
            part["c"].append(unreal.LinearColor(*[min(1.0, to_linear(c) * shade) for c in colour], kind))
            part["uv0"].append(unreal.Vector2D(*(uvs[i] if uvs else (0.0, 0.0))))
            part["uv1"].append(unreal.Vector2D(*uv1))
        for i in range(1, len(points) - 1):
            part["t"].append(unreal.IntVector(first, first + i, first + i + 1))

    def box(self, centre, size, colour, kind=PLAIN, top=(1.0, 1.0), shift=(0.0, 0.0), bottom=False, colours=None, slot=0):
        """`top` shrinks the top face and `shift` moves it, for sloping sides."""
        x, y, z = centre
        a, b, c = size[0] / 2, size[1] / 2, size[2] / 2
        low = [(x - a, y - b, z - c), (x + a, y - b, z - c), (x + a, y + b, z - c), (x - a, y + b, z - c)]
        ta, tb = a * top[0], b * top[1]
        tx, ty = x + shift[0], y + shift[1]
        high = [(tx - ta, ty - tb, z + c), (tx + ta, ty - tb, z + c), (tx + ta, ty + tb, z + c), (tx - ta, ty + tb, z + c)]
        colours = colours or {}
        uv = [(0, 0), (1, 0), (1, 1), (0, 1)]
        self.face(high, *colours.get("top", (colour, kind)), out=(0, 0, 1), uvs=uv, slot=slot)
        if bottom:
            self.face(low, *colours.get("bottom", (colour, kind)), out=(0, 0, -1), uvs=uv, slot=slot)
        for i, (name, out) in enumerate((("left", (0, -1, 0)), ("front", (1, 0, 0)), ("right", (0, 1, 0)), ("back", (-1, 0, 0)))):
            j = (i + 1) % 4
            self.face([low[i], low[j], high[j], high[i]], *colours.get(name, (colour, kind)), out=out, uvs=uv, slot=slot)

    def tube(self, base, top, radius0, radius1, colour, kind=PLAIN, sides=8, cap=True, smooth=True, slot=0):
        """A cylinder or cone from the point `base` to the point `top`."""
        axis = unit(sub(top, base))
        side = unit(cross(axis, (0, 0, 1) if abs(axis[2]) < 0.9 else (1, 0, 0)))
        other = cross(axis, side)
        around = []
        for i in range(sides):
            angle = 2 * math.pi * i / sides
            around.append(add(scale(side, math.cos(angle)), scale(other, math.sin(angle))))
        for i in range(sides):
            j = (i + 1) % sides
            a, b = around[i], around[j]
            points = [add(base, scale(a, radius0)), add(base, scale(b, radius0)), add(top, scale(b, radius1)), add(top, scale(a, radius1))]
            if radius1 < 0.01:
                points = points[:3]
            uvs = [(i / sides, 0), ((i + 1) / sides, 0), ((i + 1) / sides, 1), (i / sides, 1)][:len(points)]
            normals = [a, b, b, a][:len(points)] if smooth else None
            self.face(points, colour, kind, out=add(a, b), uvs=uvs, slot=slot, normals=normals)
        if cap and radius1 >= 0.01:
            self.face([add(top, scale(a, radius1)) for a in around], colour, kind, out=axis, slot=slot)

    def blob(self, centre, size, colour, kind=PLAIN, detail=1, rough=0.16, seed=0, low=0.45):
        """A lumpy ball, darker underneath. Good for leaves."""
        t = (1 + math.sqrt(5)) / 2
        points = [unit(p) for p in ((-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t),
                                    (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1))]
        faces = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
                 (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
        for _ in range(detail):
            middles = {}

            def middle(a, b):
                key = (min(a, b), max(a, b))
                if key not in middles:
                    middles[key] = len(points)
                    points.append(unit(add(points[a], points[b])))
                return middles[key]

            smaller = []
            for a, b, c in faces:
                ab, bc, ca = middle(a, b), middle(b, c), middle(c, a)
                smaller += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
            faces = smaller
        rng = random.Random(seed)
        lumps = [1 + rng.uniform(-rough, rough) for _ in points]
        placed = [add(centre, (p[0] * size[0] * k, p[1] * size[1] * k, p[2] * size[2] * k)) for p, k in zip(points, lumps)]
        for corners in faces:
            # Between flat and smooth shading: facets stay visible but soft.
            flat = unit(add(add(points[corners[0]], points[corners[1]]), points[corners[2]]))
            self.face([placed[i] for i in corners], colour, kind, out=flat,
                      shades=[low + (1 - low) * (points[i][2] * 0.5 + 0.5) for i in corners],
                      normals=[unit(add(scale(flat, 1.2), points[i])) for i in corners])

    def save(self, path, materials):
        mesh = unreal.DynamicMesh()
        for index, slot in enumerate(sorted(self.slots)):
            part = self.slots[slot]
            buffers = unreal.GeometryScriptSimpleMeshBuffers()
            buffers.set_editor_property("vertices", part["v"])
            buffers.set_editor_property("normals", part["n"])
            buffers.set_editor_property("vertex_colors", part["c"])
            buffers.set_editor_property("uv0", part["uv0"])
            buffers.set_editor_property("uv1", part["uv1"])
            buffers.set_editor_property("triangles", part["t"])
            unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers, material_id=index)
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.set_editor_property("enable_recompute_normals", False)
        options.set_editor_property("enable_recompute_tangents", True)
        options.set_editor_property("enable_collision", False)
        options.set_editor_property("enable_nanite", False)
        asset, _ = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, path, options)
        asset.set_editor_property("static_materials", [
            unreal.StaticMaterial(material_interface=materials[slot], material_slot_name="Slot%d" % slot) for slot in sorted(self.slots)])
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
        return sum(len(part["t"]) for part in self.slots.values())
