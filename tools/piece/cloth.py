# 망토와 어깨 덮개: 블렌더의 천 시뮬레이션으로 주름을 만든다.
# 좌표는 게임과 같다 (x 오른쪽, y 위, z 앞). 블렌더로 넘길 때만 (x, -z, y) * SCALE 로 바꾼다.
import bpy
import numpy as np

SCALE = 1.6  # 천이 사람 크기의 옷감처럼 접히도록 키워서 계산한다


def to_b(p):
    p = np.asarray(p, float)
    return np.stack([p[..., 0], -p[..., 2], p[..., 1]], -1) * SCALE


def from_b(p):
    p = np.asarray(p, float) / SCALE
    return np.stack([p[..., 0], p[..., 2], -p[..., 1]], -1)


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def grid_faces(nu, nv, wrap=False, flip=False):
    i, j = np.meshgrid(np.arange(nu if wrap else nu - 1), np.arange(nv - 1))
    a = j * nu + i
    b = j * nu + (i + 1) % nu
    f = np.stack([a, b, b + nu, a + nu], -1).reshape(-1, 4)
    return f[:, ::-1] if flip else f


def add_mesh(name, verts, faces):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], [tuple(int(k) for k in f) for f in faces])
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def lathe_body(name, prof, squash=(1.0, 0.95), seg=72):
    """옆모습 [(반지름, 높이)] 를 돌린 몸통 (천이 걸리는 틀)"""
    a = np.linspace(0, 2 * np.pi, seg, endpoint=False)
    p = np.array(prof, float)
    v = np.stack([np.sin(a)[None] * p[:, :1] * squash[0], np.repeat(p[:, 1:], seg, 1), np.cos(a)[None] * p[:, :1] * squash[1]], -1)
    ob = add_mesh(name, to_b(v.reshape(-1, 3)), grid_faces(seg, len(p), True, True))
    m = ob.modifiers.new('Collision', 'COLLISION')
    ob.collision.thickness_outer = 0.006 * SCALE
    ob.collision.cloth_friction = 12
    return ob


def drape(name, start, pin, frames, *, mass=0.25, tension=18, bend=0.6, gravity=1.0, self_hit=True, steps=9, damp=4, wrap=False, grow=0.0):
    """start: [nv, nu, 3] 처음 모양. pin: [nv, nu] 0..1 붙들린 정도. 다 떨어진 뒤의 모양을 돌려준다"""
    nv, nu, _ = start.shape
    ob = add_mesh(name, to_b(start.reshape(-1, 3)), grid_faces(nu, nv, wrap))
    vg = ob.vertex_groups.new(name='pin')
    w = pin.reshape(-1)
    for i in np.nonzero(w > 0.001)[0]:
        vg.add([int(i)], float(w[i]), 'REPLACE')
    m = ob.modifiers.new('Cloth', 'CLOTH')
    s = m.settings
    s.quality = steps
    s.mass = mass
    s.tension_stiffness = s.compression_stiffness = tension
    s.shear_stiffness = tension * 0.5
    s.bending_stiffness = bend
    s.tension_damping = s.compression_damping = damp
    s.bending_damping = 0.6
    s.air_damping = 2.5
    s.vertex_group_mass = 'pin'
    s.pin_stiffness = 1.0
    s.shrink_min = -grow
    s.effector_weights.gravity = gravity
    c = m.collision_settings
    c.collision_quality = 3
    c.distance_min = 0.006 * SCALE
    c.use_self_collision = self_hit
    c.self_distance_min = 0.005 * SCALE
    m.point_cache.frame_start, m.point_cache.frame_end = 1, frames
    sc = bpy.context.scene
    sc.frame_start, sc.frame_end = 1, frames
    for f in range(1, frames + 1):
        sc.frame_set(f)
    dg = bpy.context.evaluated_depsgraph_get()
    me = ob.evaluated_get(dg).to_mesh()
    co = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get('co', co)
    return from_b(co.reshape(nv, nu, 3))


def noise1(x, seed, n=64):
    """주기 1 의 부드러운 난수 곡선"""
    r = np.random.default_rng(seed).random(n)
    t = (np.asarray(x) % 1) * n
    i = np.floor(t).astype(int)
    f = t - i
    f = f * f * (3 - 2 * f)
    return r[i % n] * (1 - f) + r[(i + 1) % n] * f


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


SHOULDERS = [(0.02, 0.74), (0.13, 0.715), (0.20, 0.665), (0.235, 0.60), (0.285, 0.545), (0.325, 0.49), (0.33, 0.44)]


def cloak(nu=141, nv=44, frames=34):
    """바깥 망토: 어깨에 걸려 종 모양으로 퍼지고, 앞이 벌어져 있다"""
    lathe_body('body', [(0.02, 0.72), (0.15, 0.69), (0.205, 0.63), (0.218, 0.56), (0.235, 0.48), (0.265, 0.38), (0.305, 0.27), (0.345, 0.17), (0.355, 0.12), (0.355, 0.05)])
    lathe_body('base', [(0.01, 0.1), (0.36, 0.1), (0.40, 0.085), (0.42, 0.05), (0.42, 0.0)], (1, 1))
    u = np.linspace(0, 1, nu)[None].repeat(nv, 0)
    v = np.linspace(0, 1, nv)[:, None].repeat(nu, 1)
    gap = 0.22 + (0.46 - 0.22) * v ** 0.8
    a = gap + u * (2 * np.pi - 2 * gap)
    # 처음부터 넉넉히 주름 잡힌 천에서 시작한다: 간격과 깊이가 고르지 않은 주름
    ph = u * 11.5 + 0.9 * noise1(u * 0.9 + 0.1, 5, 9)
    fold = np.abs(np.sin(np.pi * ph)) ** 0.8 * 2 - 1
    depth = (0.35 + 0.9 * noise1(u, 11, 13)) * v ** 1.15
    r = 0.185 + 0.05 * smooth(0, 0.18, v) + 0.255 * v ** 1.25 + 0.046 * fold * depth
    tip = np.exp(-((np.minimum(u, 1 - u)) / 0.06) ** 2)  # 앞자락 끝은 조금 길고 뾰족하다
    y = 0.675 - v * (0.538 + 0.022 * tip)
    p = np.stack([np.sin(a) * r * 1.04, y, np.cos(a) * r * 0.97], -1)
    return drape('cloak', p, np.where(v < 0.02, 1.0, 0), frames, tension=22, bend=1.3, mass=0.22, steps=5, self_hit=True)


def cape(nu=113, nv=18, frames=30):
    """어깨 덮개: 앞깃과 옆, 등이 뾰족하게 내려온다"""
    lathe_body('body', SHOULDERS)
    u = np.linspace(0, 1, nu)[None].repeat(nv, 0)
    v = np.linspace(0, 1, nv)[:, None].repeat(nu, 1)
    gap = 0.13 + 0.25 * v
    a = gap + u * (2 * np.pi - 2 * gap)
    s = np.minimum(a, 2 * np.pi - a)  # 앞 = 0, 등 = pi
    point = lambda c, w: np.exp(-np.abs((s - c) / w) ** 1.5)
    L = 0.185 + 0.062 * point(0.36, 0.30) + 0.026 * point(1.62, 0.34) + 0.040 * point(np.pi, 0.30)
    ph = u * 13 + 0.8 * noise1(u + 0.3, 21, 9)
    fold = (np.abs(np.sin(np.pi * ph)) ** 0.9 * 2 - 1) * (0.3 + noise1(u, 23, 15)) * v ** 1.4
    r = 0.125 + 0.245 * v ** 0.72 + 0.016 * fold
    p = np.stack([np.sin(a) * r * 1.03, 0.738 - L * v ** 1.45, np.cos(a) * r * 0.95], -1)
    return drape('cape', p, np.where(v < 0.07, 1.0, 0), frames, tension=26, bend=1.6, mass=0.22, steps=6, self_hit=False)


def robe(nu=97, nv=30, frames=30):
    """안쪽 옷: 앞 벌어진 사이로 보이는 주름치마 (뒤쪽은 망토에 가려 만들지 않는다)"""
    lathe_body('legs', [(0.01, 0.68), (0.11, 0.66), (0.125, 0.50), (0.155, 0.34), (0.20, 0.18), (0.215, 0.10), (0.215, 0.04)])
    lathe_body('base', [(0.01, 0.095), (0.36, 0.095), (0.42, 0.05), (0.42, 0.0)], (1, 1))
    u = np.linspace(0, 1, nu)[None].repeat(nv, 0)
    v = np.linspace(0, 1, nv)[:, None].repeat(nu, 1)
    a = -2.15 + u * 4.3
    ph = u * 12.5 + 0.7 * noise1(u + 0.5, 31, 9)
    fold = (np.abs(np.sin(np.pi * ph)) ** 0.75 * 2 - 1) * (0.55 + 0.7 * noise1(u, 33, 15)) * v ** 0.9
    r = 0.125 + 0.135 * v ** 1.2 + 0.030 * fold
    p = np.stack([np.sin(a) * r, 0.665 - 0.556 * v, np.cos(a) * r * 0.97], -1)
    return drape('robe', p, np.where(v < 0.03, 1.0, 0), frames, tension=22, bend=0.7, mass=0.22, steps=6, self_hit=False)


# 두건의 고리: 얼굴 쪽 테두리에서 뒤통수의 솔기까지. 고리마다 위 꼭짓점 -> 오른쪽 -> 턱 밑 (왼쪽은 거울)
HOOD = [
    [(0, 1.052, .300), (.078, 1.004, .282), (.168, .905, .246), (.258, .775, .200), (.212, .700, .196), (.105, .664, .204), (0, .650, .210)],
    [(0, 1.150, .190), (.094, 1.085, .172), (.204, .960, .138), (.292, .790, .096), (.232, .688, .098), (.114, .652, .108), (0, .640, .114)],
    [(0, 1.222, .040), (.104, 1.135, .025), (.216, .985, .002), (.292, .800, -.030), (.222, .684, -.034), (.108, .650, -.026), (0, .640, -.018)],
    [(0, 1.236, -.100), (.088, 1.140, -.105), (.186, .985, -.118), (.254, .815, -.130), (.194, .695, -.126), (.095, .664, -.112), (0, .654, -.104)],
    [(0, 1.196, -.215), (.050, 1.100, -.222), (.112, .965, -.226), (.160, .835, -.222), (.122, .735, -.204), (.060, .702, -.188), (0, .692, -.180)],
    [(0, 1.140, -.290), (0, 1.060, -.284), (0, .960, -.276), (0, .870, -.266), (0, .790, -.250), (0, .752, -.236), (0, .735, -.226)],
]


def hood_rest(nu, nv):
    """[nv, nu] 두건의 바탕 모양. u = 0 이 턱 밑, .5 가 정수리 (첫 열과 끝 열이 같다)"""
    from shape import tilt
    R = np.array(HOOD, float)

    def ring(k, t):  # t: 0 위, .5 아래, 1 위
        left = t > 0.5
        s = np.where(left, 1 - t, t) * 12
        i = np.minimum(s.astype(int), 5)
        f = (s - i)[:, None]

        def at(j):
            m = np.ones_like(j)
            m = np.where((j < 0) | (j > 6), -1, m)
            j = np.where(j < 0, -j, np.where(j > 6, 12 - j, j))
            return R[k][j] * np.stack([m, np.ones_like(m), np.ones_like(m)], -1)

        a, b, c, d = at(i - 1), at(i), at(i + 1), at(i + 2)
        p = 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f ** 2 + (3 * b - a - 3 * c + d) * f ** 3)
        p[left, 0] *= -1
        return p

    t = (np.linspace(0, 1, nu) + 0.5) % 1
    K = len(HOOD) - 1
    rings = [ring(k, t) for k in range(K + 1)]
    rings = [2 * rings[0] - rings[1]] + rings + [rings[K - 1] * [-1, 1, 1]]  # 솔기를 넘어 반대쪽으로 이어지게: 뒤통수가 둥글다
    out = []
    for v in np.linspace(0, 1, nv):
        w = v * K
        k = min(int(w), K - 1)
        f = w - k
        a, b, c, d = rings[k], rings[k + 1], rings[k + 2], rings[k + 3]
        out.append(0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f ** 2 + (3 * b - a - 3 * c + d) * f ** 3))
    return tilt(np.array(out))


def hood(nu=121, nv=42, frames=26):
    """두건: 테두리와 솔기를 붙들고 천을 조금 늘려, 목과 뒤통수에 주름이 잡히게 한다"""
    from shape import tilt
    lathe_body('shoulders', [(r, y - 0.075) for r, y in SHOULDERS])
    a, t = np.meshgrid(np.linspace(0, 2 * np.pi, 48, endpoint=False), np.linspace(0.02, np.pi - 0.02, 24))
    head = tilt(np.stack([np.sin(t) * np.sin(a) * 0.222, np.cos(t) * 0.225 + 0.86, np.sin(t) * np.cos(a) * 0.185 + 0.0], -1))
    ob = add_mesh('head', to_b(head.reshape(-1, 3)), grid_faces(48, 24, True, True))
    ob.modifiers.new('Collision', 'COLLISION')
    ob.collision.thickness_outer = 0.006 * SCALE
    P = hood_rest(nu, nv)
    u = np.linspace(0, 1, nu)[None].repeat(nv, 0)
    v = np.linspace(0, 1, nv)[:, None].repeat(nu, 1)
    crest = np.exp(-((u - 0.5) / 0.03) ** 2)
    chin = smooth(0.13, 0.05, np.minimum(u, 1 - u)) * smooth(0.75, 0.5, v)  # 턱 밑은 가려지는 곳이라 붙들어 둔다
    pin = np.maximum.reduce([np.where(v < 0.05, 1.0, 0), np.where(v > 0.985, 1.0, 0), 0.5 * crest, chin])
    Q = drape('hood', P[:, :-1], pin[:, :-1], frames, wrap=True, grow=0.055, tension=20, bend=0.45, mass=0.2, steps=6, self_hit=False)
    return np.concatenate([Q, Q[:, :1]], 1)

def preview(parts, path, cams, size=520, samples=24):
    """찰흙 느낌으로 찍어 보기 (프로세서만 쓴다)"""
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.device = 'CPU'
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.render.threads_mode = 'FIXED'
    sc.render.threads = 6
    sc.render.resolution_x, sc.render.resolution_y = size, int(size * 1.15)
    sc.view_settings.view_transform = 'Standard'
    w = bpy.data.worlds.new('w')
    sc.world = w
    w.use_nodes = True
    w.node_tree.nodes['Background'].inputs[0].default_value = (0.12, 0.12, 0.16, 1)
    for name, loc, e in (('key', (-3, -3.2, 4.5), 260), ('rim', (3, 3, 3.5), 220), ('fill', (4, -3, 1.5), 50)):
        l = bpy.data.lights.new(name, 'AREA')
        l.energy, l.size = e, 1.4
        o = bpy.data.objects.new(name, l)
        o.location = loc
        sc.collection.objects.link(o)
        from mathutils import Vector
        o.rotation_euler = (Vector((0, 0, 0.9)) - o.location).to_track_quat('-Z', 'Y').to_euler()
    mats = {}
    for name, (verts, faces, col, rough, metal) in parts.items():
        ob = add_mesh('show_' + name, to_b(verts), faces)
        ob.data.polygons.foreach_set('use_smooth', [True] * len(ob.data.polygons))
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        b = m.node_tree.nodes['Principled BSDF']
        b.inputs['Base Color'].default_value = (*col, 1)
        b.inputs['Roughness'].default_value, b.inputs['Metallic'].default_value = rough, metal
        ob.data.materials.append(m)
    cam = bpy.data.cameras.new('cam')
    co = bpy.data.objects.new('cam', cam)
    sc.collection.objects.link(co)
    sc.camera = co
    for i, (eye, at, lens) in enumerate(cams):
        from mathutils import Vector
        e, t = Vector(to_b(eye)), Vector(to_b(at))
        co.location = e
        co.rotation_euler = (t - e).to_track_quat('-Z', 'Y').to_euler()
        cam.lens = lens
        sc.render.filepath = f'{path}-{i}.png'
        bpy.ops.render.render(write_still=True)
