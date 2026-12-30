"""Run in Blender's Text Editor on a saved copy of Flux.blend."""
import struct
import sys
from pathlib import Path

import bpy
from mathutils import Vector


def point(p):
    x, y, z = p
    return round(x*1000), round(z*1000), round(-y*1000)


def check(points, label, moving=False):
    x, y, z = zip(*points)
    w, h, d = (max(axis)-min(axis) for axis in (x, y, z))
    print(f"{label} W/H/D in mm = {w}/{h}/{d}")
    if not (300 <= w <= 1200 and 150 <= d <= (1900 if moving else 900)
            and (1400 if moving else 1600) <= h <= 2200):
        raise ValueError(f"{label} size {w}/{h}/{d} mm outside limits. See CharacterKit.txt")
    if (max(map(abs, x)) > 650 or max(map(abs, z)) > (1050 if moving else 500)
            or not -30 <= min(y) <= (300 if moving else 30) or max(y) > 2300):
        raise ValueError(f"{label} off centre. Keep feet near the origin and animate in place.")


def export(path):
    scene = bpy.context.scene
    bpy.context.view_layer.update()
    objects = []
    rest, joints, faces = [], [], []
    for obj in scene.objects:
        if obj.type != 'MESH' or obj.hide_render:
            continue
        # Earlier kits used the same joint properties with a different prefix.
        prefixes = [k[:-6] for k in obj.parent.keys() if k.endswith('_index')
                    and k[:-6] + '_rest' in obj.parent] if obj.parent else []
        if 'flux' in prefixes:
            prefixes = ['flux']
        if len(prefixes) != 1 or obj.modifiers:
            raise ValueError(f"{obj.name} needs a Flux joint parent and applied modifiers")
        joint = obj.parent[prefixes[0] + '_index']
        pivot = Vector(obj.parent[prefixes[0] + '_rest'])
        mesh = obj.data
        mesh.calc_loop_triangles()
        base = len(rest)
        used = {}
        for tri in mesh.loop_triangles:
            indices = []
            for i in tri.vertices:
                if i not in used:
                    used[i] = len(rest)
                    rest.append(point(obj.matrix_local @ mesh.vertices[i].co + pivot))
                    joints.append(joint)
                indices.append(used[i])
            mat = obj.material_slots[tri.material_index].material if obj.material_slots else None
            color = mat.diffuse_color if mat else (.5, .5, .5)
            rgb = bytes(round(min(1, max(0, v))**(1/2.2)*255) for v in color[:3])
            faces.append((*indices, rgb))
        if len(rest) > 16000 or len(faces) > 30000:
            raise ValueError("Reduce to 16,000 vertices and 30,000 triangles")
        if len(rest) > base:
            objects.append((obj, [mesh.vertices[i].co.copy() for i in used]))
    if not set(range(12)).issubset(joints):
        raise ValueError("Keep visible body parts on all twelve body joints")
    check(rest, "Rest")
    frames = 48 if scene.frame_end >= 48 else 24
    data = bytearray(struct.pack('<4sIII', b'MWC1', len(rest), len(faces), frames))
    for p, j in zip(rest, joints):
        data.extend(struct.pack('<hhhB', *p, j))
    for face in faces:
        data.extend(struct.pack('<HHH3s', *face))
    original = scene.frame_current
    try:
        for frame in range(1, frames+1):
            scene.frame_set(frame)
            points = [point(obj.matrix_world @ v) for obj, verts in objects for v in verts]
            check(points, f"Frame {frame}", True)
            for p in points:
                data.extend(struct.pack('<hhh', *p))
    finally:
        scene.frame_set(original)
    path.write_bytes(data)
    print("Exported", path)


if not bpy.data.filepath:
    raise ValueError("Save your .blend file first")
output = Path(bpy.data.filepath).with_suffix('.mwc')
if bpy.app.background and '--' in sys.argv:
    output = Path(sys.argv[sys.argv.index('--')+1])
export(output)
