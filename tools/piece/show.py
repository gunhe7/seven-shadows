# 구운 말을 블렌더에서 찍어 본다 (프로세서만 쓴다): blender -b --factory-startup -P tools/piece/show.py -- <작업 폴더> <저장할 이름> <단계 0|1|2> <blue|red> <자리...>
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
from mathutils import Vector
import cloth

WORK, NAME, Q, TEAM = sys.argv[sys.argv.index('--') + 1:][:4]
VIEWS = sys.argv[sys.argv.index('--') + 5:]
CAMS = {  # 눈, 보는 곳, 렌즈
    'front': ((0.55, 1.55, 3.3), (0, .70, 0), 78), 'back': ((-.7, 1.9, -3.1), (0, .70, 0), 78), 'side': ((3.3, 1.2, .5), (0, .70, 0), 78), 'board': ((0, 3.6, 2.6), (0, .55, 0), 90), 'boardback': ((0, 3.6, -2.6), (0, .55, 0), 90),
    'face': ((.35, 1.75, 1.9), (0, .86, .12), 110), 'chest': ((.3, 1.25, 1.9), (0, .60, .2), 120), 'hood': ((-.5, 2.2, -1.7), (0, .86, -.12), 100), 'hem': ((1.2, .8, 1.7), (.16, .18, .2), 110), 'hemback': ((-1.0, 1.0, -1.8), (-.05, .25, -.2), 110), 'crown': ((.5, 1.9, 1.5), (0, 1.36, 0), 150),
}
D = np.load(os.path.join(WORK, 'piece.npz'))
P, N, T, uv, mat, F = (D[k + Q] for k in ('P', 'N', 'T', 'uv', 'mat', 'F'))
cloth.clear()
me = bpy.data.meshes.new('piece')
me.from_pydata([tuple(p) for p in cloth.to_b(P)], [], [tuple(int(i) for i in f) for f in F])
ob = bpy.data.objects.new('piece', me)
bpy.context.scene.collection.objects.link(ob)
me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
turn = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], -1)
Nb = turn(N)
me.normals_split_custom_set_from_vertices([tuple(n) for n in Nb])
for name, val in (('T', turn(T)), ('B', turn(np.cross(N, T))), ('M', turn(N))):
    at = me.attributes.new(name, 'FLOAT_VECTOR', 'POINT')
    at.data.foreach_set('vector', val.astype(np.float32).ravel())
ul = me.uv_layers.new(name='uv')
lv = np.empty(len(me.loops), int)
me.loops.foreach_get('vertex_index', lv)
ul.data.foreach_set('uv', np.stack([uv[lv, 0], uv[lv, 1]], -1).astype(np.float32).ravel())
img = bpy.data.images.load(os.path.join(WORK, 'relief.png'))
img.colorspace_settings.name = 'Non-Color'
blue = TEAM == 'blue'
team = (.030, .085, .42) if blue else (.38, .018, .022)
COL = {0: (.022, .020, .034), 1: tuple(c * .30 for c in team), 2: (1, .62, .25), 3: team, 4: (.002, .002, .004), 5: (.5, .8, 1) if blue else (1, .45, .3), 6: team, 7: team, 8: (1, .62, .25), 12: team, 13: (.03, .03, .04), 19: team}
ROUGH = {0: .62, 1: .6, 2: .28, 3: .08, 4: 1, 5: 1, 6: .5, 7: 1, 8: .25, 12: .55, 13: .42, 19: .08}
slots = {}
for m in sorted(set(mat.astype(int))):
    M = bpy.data.materials.new(f'm{m}')
    M.use_nodes = True
    nt, L = M.node_tree, M.node_tree.links
    b = nt.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*COL[m], 1)
    b.inputs['Roughness'].default_value = ROUGH[m]
    b.inputs['Metallic'].default_value = 1.0 if m in (2, 8) else .6 if m == 13 else 0

    def node(kind, op=None, *ins):
        n = nt.nodes.new(kind)
        if op:
            n.operation = op
        for i, x in enumerate(ins):
            if x is None:
                continue
            if isinstance(x, (int, float, tuple)):
                n.inputs[i].default_value = x
            else:
                L.new(x, n.inputs[i])
        return n

    sep = node('ShaderNodeSeparateXYZ', None, node('ShaderNodeUVMap').outputs[0])
    fu = node('ShaderNodeMath', 'FRACT', sep.outputs[0]).outputs[0]

    def sample(ox, oy):
        x = node('ShaderNodeMath', 'MULTIPLY_ADD', fu, .5, ox * .5).outputs[0]
        y = node('ShaderNodeMath', 'MULTIPLY_ADD', sep.outputs[1], -.5, 1 - oy * .5).outputs[0]
        t = nt.nodes.new('ShaderNodeTexImage')
        t.image = img
        L.new(node('ShaderNodeCombineXYZ', None, x, y).outputs[0], t.inputs[0])
        return node('ShaderNodeSeparateColor', None, t.outputs[0]).outputs[0]

    def decode(s):
        c = node('ShaderNodeMath', 'MULTIPLY_ADD', s, 2.0, -1.0).outputs[0]
        return node('ShaderNodeMath', 'MULTIPLY', c, node('ShaderNodeMath', 'ABSOLUTE', c).outputs[0]).outputs[0]

    attr = lambda k: (lambda a: (setattr(a, 'attribute_name', k), a.outputs['Vector'])[1])(nt.nodes.new('ShaderNodeAttribute'))
    scale = lambda v, s: (lambda n: (L.new(v, n.inputs[0]), L.new(s, n.inputs['Scale']) if not isinstance(s, float) else setattr(n.inputs['Scale'], 'default_value', s), n.outputs[0])[2])(node('ShaderNodeVectorMath', 'SCALE'))
    nx, ny = decode(sample(0, 0)), decode(sample(1, 0))
    s = node('ShaderNodeVectorMath', 'ADD', scale(attr('T'), nx), scale(attr('B'), ny)).outputs[0]
    s = node('ShaderNodeVectorMath', 'NORMALIZE', node('ShaderNodeVectorMath', 'ADD', s, attr('M')).outputs[0]).outputs[0]
    back = node('ShaderNodeMath', 'MULTIPLY_ADD', node('ShaderNodeNewGeometry').outputs['Backfacing'], -2.0, 1.0).outputs[0]
    if m not in (4, 5):
        L.new(scale(s, back), b.inputs['Normal'])
    if m in (0, 1, 12):
        gold = node('ShaderNodeMath', 'MULTIPLY_ADD', sample(1, 1), 1.43, -.43)
        gold.use_clamp = True
        gold = gold.outputs[0]
        mix = nt.nodes.new('ShaderNodeMix')
        mix.data_type = 'RGBA'
        L.new(gold, mix.inputs['Factor'])
        mix.inputs['A'].default_value, mix.inputs['B'].default_value = (*COL[m], 1), (1, .62, .25, 1)
        L.new(mix.outputs['Result'], b.inputs['Base Color'])
        L.new(gold, b.inputs['Metallic'])
    if m in (5, 7):
        b.inputs['Emission Color'].default_value, b.inputs['Emission Strength'].default_value = (*COL[m], 1), 3
    me.materials.append(M)
    slots[m] = len(slots)
me.polygons.foreach_set('material_index', [slots[int(mat[f[0]])] for f in F])
cloth.preview({}, os.path.join(WORK, 'tmp'), [], 520, 20)
sc = bpy.context.scene
cam = sc.camera
for v in VIEWS:
    eye, at, lens = CAMS[v]
    e, t = Vector(cloth.to_b(np.array(eye))), Vector(cloth.to_b(np.array(at)))
    cam.location, cam.rotation_euler, cam.data.lens = e, (t - e).to_track_quat('-Z', 'Y').to_euler(), lens
    sc.render.filepath = f'{NAME}-{v}.png'
    bpy.ops.render.render(write_still=True)
