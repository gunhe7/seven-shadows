# 말 하나를 깎아 게임용 파일로 굽는다.
#   blender -b --factory-startup -P tools/piece/build.py -- <작업 폴더> mesh
#   blender ... -- <작업 폴더> paint hood  /  paint cloak  /  paint cape robe stoles strips   (동시에 돌려도 된다)
#   blender ... -- <작업 폴더> merge hood cloak cape
# 먼저 drape.py 로 천(cloak, cape, robe, hood)을 계산해 두어야 한다.
# 나오는 것: src/piece.bin (세 단계 촘촘함의 도형), <작업 폴더>/relief.png (돋을새김 그림 네 장을 한 장에: 법선 x, y, 그늘, 금실)
import os
import struct
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np
from shape import *

args = sys.argv[sys.argv.index('--') + 1:]
WORK = args[0]
ROOT = os.path.dirname(os.path.dirname(HERE))
T0 = time.time()
say = lambda *a: print(f'{time.time() - T0:5.1f}', *a, flush=True)

# 재질 번호: cpp/mesh.hpp 의 Mat 과 같다
CLOTH, ROBE, GOLD, GEM, VOID, EYE, RIBBON, GROOVE, CROWN, STOLE, IRON, CROWNGEM = 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 13, 19
BODY, SWAY, STILL = 0.0, 0.5, 1.0  # 몸과 함께 / 천처럼 흔들림 / 받침처럼 멈춤

# ---------------------------------------------------------------- 돋을새김 그림의 자리 (px)
REGION = {
    'cloak': (6, 6, 2036, 496), 'hood': (6, 514, 1500, 556), 'front': (1518, 514, 244, 556), 'back': (1774, 514, 266, 556),
    'cape': (6, 1082, 1700, 246), 'ribbon': (1720, 1160, 320, 60), 'robe': (6, 1340, 1400, 400),
    'flat': (1724, 1084, 50, 50),
}
STRIP = {'trim': (1756, 124), 'cord': (1888, 32), 'rune': (1928, 64), 'band': (1998, 46)}  # 가로로 끝없이 이어지는 띠: y, 높이
NX = np.zeros((ATLAS, ATLAS), np.float32)
NY = np.zeros_like(NX)
AO = np.ones_like(NX)
GD = np.zeros_like(NX)


def region(name):
    x, y, w, h = REGION[name]
    return lambda u, v: np.stack([(x + np.asarray(u) * w) / ATLAS, (y + np.asarray(v) * h) / ATLAS], -1)


def strip(name, turns):
    """turns = 그림이 몇 번 되풀이되는가"""
    y, h = STRIP[name]
    return lambda s, v: np.stack([s * turns, (y + 1 + v * (h - 2)) / ATLAS], -1)


FLAT = np.array([(REGION['flat'][0] + 25) / ATLAS, (REGION['flat'][1] + 25) / ATLAS])
flat = lambda s, v: np.broadcast_to(FLAT, np.shape(s) + (2,))


def texels(name, pad=4):
    x, y, w, h = REGION[name]
    U, V = np.meshgrid((np.arange(-pad, w + pad) + 0.5) / w, (np.arange(-pad, h + pad) + 0.5) / h)
    return np.clip(U, 0, 1), np.clip(V, 0, 1), (slice(y - pad, y + h + pad), slice(x - pad, x + w + pad)), w, h


def encode(n):
    """작은 기울기를 촘촘히 담는다 (판의 돌과 같은 방식)"""
    return np.sign(n) * np.sqrt(np.abs(n))


def cavity(h, r, k):
    return np.clip(1 - np.maximum(blur(h, r) - h, 0) * k, 0.35, 1) * np.clip(1 + (h - blur(h, r)) * k * 0.25, 1, 1.0)


GRID = {'front': 'stole', 'back': 'stole'}


def basis(name, surf, U, V):
    """돋을새김이 기대는 법선과 결 방향. 판에서 쓰는 성긴 격자(1단계)의 값을 이어 쓰므로 어느 단계든 음영이 똑같다"""
    nu, nv = LOD[1][GRID.get(name, name)]
    gu, gv = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv))
    _, n, t, _ = surf.frame(gu, gv)
    if name == 'hood':  # 솔기: 양쪽이 만나는 뒤통수가 꺾이지 않게 가로 기울기를 없앤다
        n = norm(n * (1 - smooth(0.90, 1.0, gv)[..., None] * np.array([1, 0, 0])))
    t = norm(t)
    x, y = U * (nu - 1), V * (nv - 1)
    i, j = np.minimum(x.astype(int), nu - 2), np.minimum(y.astype(int), nv - 2)
    fx, fy = (x - i)[..., None], (y - j)[..., None]

    def mix(q):
        a, b, c, d = q[j, i], q[j, i + 1], q[j + 1, i], q[j + 1, i + 1]
        return np.where(fx >= fy, a * (1 - fx) + b * (fx - fy) + d * fy, a * (1 - fy) + d * fx + c * (fy - fx))

    return mix(n), mix(t)


def bake(name, surf, height, gold, tone=None):
    """촘촘한 곡면 + 높이 -> 게임 도형의 법선에 대한 차이"""
    U, V, at, w, h = texels(name)
    _, N, Pu, Pv = surf.frame(U, V)
    hu, hv = np.gradient(height, axis=1) * w, np.gradient(height, axis=0) * h
    E, F, G = (Pu * Pu).sum(-1), (Pu * Pv).sum(-1), (Pv * Pv).sum(-1)
    det = np.maximum(E * G - F * F, 1e-9)
    n = norm(N - ((G * hu - F * hv) / det)[..., None] * Pu - ((E * hv - F * hu) / det)[..., None] * Pv)
    N0, T0_ = basis(name, surf, U, V)
    N0 = norm(N0)
    T0_ = norm(T0_ - N0 * (T0_ * N0).sum(-1, keepdims=True))
    B0 = np.cross(N0, T0_)
    NX[at], NY[at] = encode((n * T0_).sum(-1)), encode((n * B0).sum(-1))
    AO[at] = cavity(height, 9, 150) * (1 if tone is None else tone)
    GD[at] = gold


def sheet(out, name, surf, nu, nv, mat, sway=SWAY):
    U, V = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv))
    N, T = basis(name, surf, U, V)
    out.add(surf.at(U, V), N, T, region(name)(U, V).reshape(-1, 2), mat, tris(nu, nv), sway, name)

def bake_strip(name, height, length, width, gold=0.0, wrap=True):
    """끝없이 이어지는 띠. height [h, 2048], length = 한 바퀴의 실제 길이, width = 둘레의 실제 길이"""
    y, h = STRIP[name]
    hs = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2 * ATLAS / length
    hv = np.gradient(height, axis=0) * h / width
    n = norm(np.stack([-hs, -hv, np.ones_like(hs)], -1))
    at = slice(y, y + h)
    NX[at], NY[at] = encode(n[..., 0]), encode(n[..., 1])
    AO[at] = cavity(height, 7, 190)
    GD[at] = gold


# ---------------------------------------------------------------- 금테: 천의 가장자리를 감싸는 단면. x = 바깥쪽(가장자리 밖이 +), y = 천 위로 솟은 높이
def trim_profile(w, q):
    lip = [(-w, -.001), (-w + .0006, .0052), (-w + .0032, .0074), (-w + .0062, .0060)]
    body = [(-w + .0072, .0052), (-w + .0105, .0094), (-w * .55, .0122), (-w * .25, .0112), (-.0030, .0080), (.0016, .0030), (.0022, -.0012), (.0006, -.0052), (-.0060, -.0072), (-w * .55, -.0070), (-w * .62, .0)]
    if q == 1:
        return [[(-w, -.001), (-w + .0026, .0072), (-w * .55, .0122), (-.0030, .0080), (.0020, -.0010), (-.0060, -.0072), (-w * .6, .0)]]
    if q == 2:
        return [[(-w, .002), (-w * .5, .012), (.002, .0), (-w * .5, -.006)]]
    return [lip, body]


def band(out, name, edge, surf, w, n, turns, q, sway=SWAY, kind='trim', runs=None, mat=GOLD):
    """edge(t, d) -> 가장자리에서 d 만큼 들어온 (u, v). t = 0..1"""
    pts, nrm, pos, cut = profile(runs or trim_profile(w, q))
    m = max(2, int(np.ceil(n)))
    t = np.linspace(0, 1, m)
    u0, v0 = edge(t, 0.0)
    u1, v1 = edge(t, 0.004)
    E0, Nn, _, _ = surf.frame(u0, v0)
    D = norm(E0 - surf.at(u1, v1))
    P, N = [], []
    for (x, y), (a, b) in zip(pts, nrm):
        if x < 0:
            u, v = edge(t, -x)
            p, nn, _, _ = surf.frame(u, v)
            u2, v2 = edge(t, -x + .004)
            d = norm(p - surf.at(u2, v2))
        else:
            p, nn, d = E0 + D * x, Nn, D
        P.append(p + nn * y), N.append(d * a + nn * b)
    P, N = np.array(P), np.array(N)
    if P.shape[1] > 2:
        T = np.gradient(P, axis=1)
    else:
        T = np.repeat((P[:, 1:] - P[:, :1]), 2, 1)
    if (N * np.cross(np.gradient(P, axis=0), T)).sum(-1).mean() < 0:
        N = -N
    mid = len(pts) // 3
    dv = P[min(mid + 1, len(pts) - 1)] - P[mid]
    sg = np.sign((np.cross(N[mid], T[mid]) * dv).sum(-1).mean())
    S = np.linspace(0, 1, m)
    if sg < 0:  # 새긴 무늬의 위아래가 뒤집히지 않도록 길의 방향을 맞춘다
        T, S = -T, 1 - S
    Sm, W = np.meshgrid(S, pos)
    uv = strip(kind, turns)(Sm, W)
    for a, b in cut:
        out.add(P[a:b], N[a:b], T[a:b], uv[a:b].reshape(-1, 2), mat, tris(m, b - a), sway, name + '-trim')
    return P


class Edge:
    """가장자리에서 안쪽으로 잰 거리를 (u, v) 로 바꾼다. 실제 길이를 쓰므로 주름이 져도 테의 폭이 고르다"""

    def __init__(self, s):
        self.s = s
        t = np.linspace(0, 1, 200)
        lu = lambda u: np.linalg.norm(s.frame(np.full(200, u), t)[2], axis=-1)
        lv = lambda v: np.linalg.norm(s.frame(t, np.full(200, v))[3], axis=-1)
        k = np.ones(9) / 9
        soft = lambda q: np.convolve(np.pad(q, 4, 'edge'), k, 'valid')
        self.t, self.L, self.R, self.H, self.B = t, soft(lu(0.0)), soft(lu(1.0)), lv(1.0), lv(0.0)

    def left(self, t, d):
        v = t * (1 - d / self.H[0])
        return d / np.interp(v, self.t, self.L), v

    def right(self, t, d):
        v = (1 - t) * (1 - d / self.H[-1])
        return 1 - d / np.interp(v, self.t, self.R), v

    def hem(self, a=0.0, b=1.0):
        def f(t, d):
            u0 = d / self.L[-1] if a == 0 else a
            u1 = 1 - d / self.R[-1] if b == 1 else b
            u = u0 + (u1 - u0) * t
            return u, 1 - d / np.interp(u, self.t, self.H)
        return f

    def brim(self, t, d):
        return t, d / np.interp(t, self.t, self.B)


def lengths(surf, U, V):
    """그림의 점마다: 가로로 잰 길이, 밑단까지, 옆 가장자리까지의 거리"""
    P = surf.at(U, V)
    du = np.linalg.norm(np.diff(P, axis=1), axis=-1)
    dv = np.linalg.norm(np.diff(P, axis=0), axis=-1)
    S = np.concatenate([np.zeros((len(P), 1)), np.cumsum(du, 1)], 1)
    H = np.concatenate([np.zeros((1, P.shape[1])), np.cumsum(dv, 0)], 0)
    return S, S[:, -1:] - S, H, H[-1:] - H


def threads(d, x, y, h=0.0034):
    """금실 자수: 도톰하게 솟고, 비스듬한 실 결이 보인다"""
    c = cover(d, 0.0028)
    dome = np.sqrt(np.clip(-d / 0.0042, 0, 1))
    return c, c * h * (0.45 + 0.55 * dome) * (1 + 0.16 * np.sin((x + y) * 1150))


def cloth_base(S, H, seed, amp=1.0):
    """옷감의 잔주름과 얼룩"""
    wr = fbm(S * 15 + 3 * fbm(S * 4, H * 3, seed + 9), H * 5.5, seed, 2) - 0.5
    fine = value_noise(S * 52, H * 15, seed + 5) - 0.5
    h = amp * (0.0080 * wr + 0.0009 * fine)
    return h, 0.84 + 0.30 * np.clip(fbm(S * 7, H * 7, seed + 20), 0, 1) - 0.06


def damask(S, H, p=0.066):
    """같은 색 실로 짠 바탕 무늬: 마름모 그물과 작은 별. 빛을 받으면 드러난다"""
    a, b = S / p, H / (p * 1.35)
    x, y = (a + b), (a - b)
    line = np.minimum(np.abs(x - np.round(x)), np.abs(y - np.round(y))) * p * 0.72
    i = np.floor(x) + np.floor(y)
    cx, cy = (np.floor(x) + 0.5 + np.floor(y) + 0.5) / 2 * p, (np.floor(x) - np.floor(y)) / 2 * p * 1.35
    star = astroid(S - cx, H - cy, p * 0.30)
    return np.maximum(cover(line - 0.0011, 0.0024), cover(star, 0.003))


def piping(D, a, b):
    """가는 금줄"""
    return np.abs(D - (a + b) / 2) - (b - a) / 2


# ---------------------------------------------------------------- 천 네 부위
def load(name, closed=False, inward=None):
    P = np.load(os.path.join(WORK, name + '.npy'))
    wide = {'cloak': .11, 'cape': .05}.get(name, 0)  # 판을 내려다볼 때 든든해 보이도록 자락을 조금 넓힌다
    P[..., [0, 2]] *= 1 + wide * np.linspace(0, 1, len(P))[:, None, None] ** 1.3
    if name == 'hood':  # 잔구김은 펴고 큰 주름만 남긴다. 위에서 내려다볼 때 둥글고 든든해 보이도록 바탕 모양도 섞는다
        from cloth import hood_rest
        for _ in range(3):
            Q = np.concatenate([P[:, -2:-1], P, P[:, 1:2]], 1)
            a = (Q[:, :-2] + Q[:, 2:]) / 2
            b = np.concatenate([P[:1], (P[:-2] + P[2:]) / 2, P[-1:]])
            P = P * .4 + a * .3 + b * .3
            P[0], P[-1] = b[0], b[-1]
        nv, nu = P.shape[:2]
        v = np.linspace(0, 1, nv)[:, None, None]
        P = P * .74 + hood_rest(nu, nv) * .26
        P[..., :1] *= 1 + .07 * smooth(.05, .45, v) * smooth(1, .8, v)
    s = Surf(P, closed)
    u, v = np.meshgrid(np.linspace(.1, .9, 9), np.linspace(.2, .8, 5))
    p, n, _, _ = s.frame(u, v)
    c = np.array([0, .88, -.02]) if name == 'hood' else p * [0, 1, 0]
    s.side = 1 if (n * (p - c)).sum() > 0 else -1
    return s


S_cloak, S_cape, S_robe, S_hood = load('cloak'), load('cape'), load('robe'), load('hood', True)
E_cloak, E_cape, E_hood = Edge(S_cloak), Edge(S_cape), Edge(S_hood)
W_CLOAK, W_CAPE, W_HOOD = .036, .031, .040
LOD = [  # 가로 x 세로 격자
    dict(cloak=(217, 58), cape=(169, 22), robe=(121, 22), hood=(157, 52), stole=(13, 25), ribbon=(3, 44)),
    dict(cloak=(73, 20), cape=(57, 8), robe=(41, 8), hood=(53, 18), stole=(5, 9), ribbon=(2, 16)),
    dict(cloak=(41, 8), cape=(29, 4), robe=(13, 3), hood=(25, 9), stole=(3, 4), ribbon=(2, 7)),
]


def paint_cloak():
    U, V, at, w, h = texels('cloak')
    A, B, _, H = lengths(S_cloak, U, V)
    side = np.minimum(A, B)
    D = np.minimum(H, side)
    Ltot = (A + B).mean()
    k = round(Ltot / 0.17)
    hgt, tone = cloth_base(A, H, 1, .8)
    x = U * Ltot
    near = smooth(.135, .150, side)
    d = np.minimum(piping(D, .0435, .0485), np.where(side > .118, piping(H, .1215, .1250), 9))
    d = np.minimum(d, np.where(side > .125, vine(x, H - .085, Ltot / k, .046, .0024), 9))
    for s in (A, B):  # 앞자락 모서리의 별
        d = np.minimum(d, astroid(s - .088, H - .088, .036))
        d = np.minimum(d, np.abs(np.hypot(s - .088, H - .088) - .030) - .0016)
    c, t = threads(d, A, H)
    f = damask(x, H + .03) * smooth(.140, .165, H) * smooth(.060, .075, side) * (1 - c)
    bake('cloak', S_cloak, hgt + t + .0007 * f, np.maximum(c, .20 * f), tone)


def paint_cape():
    U, V, at, w, h = texels('cape')
    A, B, _, H = lengths(S_cape, U, V)
    side = np.minimum(A, B)
    D = np.minimum(H, side)
    Ltot = (A + B)[-8].mean()
    k = round(Ltot / 0.135)
    hgt, tone = cloth_base(A, H, 41, .9)
    x = U * Ltot
    d = piping(D, .0380, .0425)
    d = np.minimum(d, np.where(side > .082, vine(x, H - .0685, Ltot / k, .036, .0021), 9))
    d = np.minimum(d, np.where(side > .050, piping(H, .0945, .0975), 9))
    c, t = threads(d, A, H)
    f = damask(x, H, .060) * smooth(.103, .118, H) * (1 - c)
    bake('cape', S_cape, hgt + t + .0006 * f, np.maximum(c, .20 * f), tone)


def paint_robe():
    U, V, at, w, h = texels('robe')
    A, B, _, H = lengths(S_robe, U, V)
    hgt, tone = cloth_base(A, H, 71, .8)
    d = np.minimum(piping(H, .016, .024), piping(H, .030, .0325))
    c, t = threads(d, A, H)
    bake('robe', S_robe, hgt + t, c, tone)


def paint_hood():
    U, V, at, w, h = texels('hood')
    A, B, F, K = lengths(S_hood, U, V)  # F = 얼굴 테두리에서, K = 뒤통수 솔기까지
    Lb = (A + B)[12].mean()
    k = 2 * round(Lb / 0.15 / 2)
    hgt, tone = cloth_base(A, F, 101, .30)
    x = (U - .5) * Lb
    d = piping(F, .0470, .0518)
    d = np.minimum(d, vine(x, F - .0800, Lb / k, .040, .0023))
    d = np.minimum(d, piping(F, .1085, .1118))
    # 정수리와 뒤통수의 금줄을 따라 양옆으로 흐르는 덩굴과 금줄
    seam = S_hood.at(np.linspace(0, 1, 600), np.ones(600))
    sy = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(seam, axis=0), axis=1))])
    y = np.interp(U, np.linspace(0, 1, 600), sy)
    y = np.minimum(y, sy[-1] - y)
    crest = np.abs(A - (A + B) / 2)
    R, along = np.where(crest < K, crest, K), np.where(crest < K, F, F + K + sy[300] - y)
    open_ = smooth(.118, .124, F)
    e = np.minimum(piping(R, .0250, .0285), piping(R, .0720, .0745))
    e = np.minimum(e, vine(along, R - .0500, .118, .034, .0020))
    d = np.minimum(d, np.where((open_ > .5) & (y > .05), e, 9))
    # 옆면을 두 폭으로 나누는 세로 띠: 얼굴 테두리에서 뒤통수의 보석 쪽으로 모인다
    rib = (np.abs(U - .5) - .128) * np.gradient(A, axis=1) * w
    e = np.minimum(piping(np.abs(rib), .0235, .0262), vine(F, rib, .118, .034, .0020))
    d = np.minimum(d, np.where((F > .1118) & (R > .0745), e, 9))
    # 그 사이에 흩뿌린 금별 (바탕 무늬의 별 자리를 하나 걸러. 띠에 걸리는 별은 뺀다)
    p = .064
    a, b = x / p, F / (p * 1.35)
    i, j = np.floor(a + b), np.floor(a - b)
    dx, dy = (i + j + 1) / 2 * p - x, (i - j) / 2 * p * 1.35 - F
    free = (F > .137) & (R > .096) & (np.abs(rib) > .046) & (y > .05)
    row, col = np.indices(U.shape)
    col = np.clip(np.rint(col + dx / Lb * w), 0, U.shape[1] - 1).astype(int)
    row = np.clip(np.rint(row + dy / np.maximum(np.gradient(F, axis=0), 1e-6)), 0, U.shape[0] - 1).astype(int)
    d = np.minimum(d, np.where(((i + j) % 2 == 0) & free[row, col], astroid(dx, dy, .021), 9))
    c, t = threads(d, A, F)
    f = damask(x, F, p) * smooth(.118, .135, F) * smooth(.080, .095, R) * smooth(.028, .036, np.abs(rib)) * (1 - c)
    bake('hood', S_hood, hgt + t + .0006 * f, np.maximum(c, .20 * f), tone)


# ---------------------------------------------------------------- 늘어진 띠: 옷의 주름 위에 걸치도록 바깥 윤곽을 재서 만든다
def panel(src, sign, y0, y1, w0, w1, tip, curve, gap):
    """sign = 1 앞, -1 뒤. 아래 끝이 뾰족한 띠"""
    u, v = np.meshgrid(np.linspace(0, 1, 700), np.linspace(0, 1, 260))
    p = src.at(u, v).reshape(-1, 3)
    p = p[(p[:, 2] * sign > 0) & (np.abs(p[:, 0]) < w1 + .012)]
    out = p[:, 2] * sign + p[:, 0] ** 2 / (2 * curve)
    ys = np.linspace(y1 - tip - .03, y0 + .03, 60)
    top = np.array([out[np.abs(p[:, 1] - y) < .016].max() if (np.abs(p[:, 1] - y) < .016).any() else np.nan for y in ys])
    ok = ~np.isnan(top)
    top = np.interp(ys, ys[ok], top[ok])
    top = np.array([top[max(0, i - 3):i + 4].max() for i in range(60)])
    for _ in range(3):
        top = np.convolve(np.pad(top, 3, 'edge'), np.ones(7) / 7, 'valid')
    X, V = np.meshgrid(np.linspace(-1, 1, 41), np.linspace(0, 1, 61))
    W = w0 + (w1 - w0) * V
    Y = y0 - V * ((y0 - y1) + tip * (1 - np.abs(X)))
    Z = np.interp(Y, ys, top) + gap - (X * W) ** 2 / (2 * curve)
    s = Surf(np.stack([X * W * sign, Y, Z * sign], -1))
    n = s.frame(np.array([.5]), np.array([.5]))[1][0]
    s.side = 1 if n[2] * sign > 0 else -1
    return s


S_front = panel(S_robe, 1, .575, .190, .046, .082, .062, .20, .010)
back_y = S_cape.at(np.array([.5]), np.array([1.0]))[0]
S_back = panel(S_cloak, -1, back_y[1] + .05, .215, .070, .108, .060, .36, .010)
E_front, E_back = Edge(S_front), Edge(S_back)


def paint_stoles():
    for name, S, E, wd in (('front', S_front, E_front, .082), ('back', S_back, E_back, .108)):
        U, V, at, w, h = texels(name)
        A, B, T, H = lengths(S, U, V)
        x = (A - B) / 2
        side = np.minimum(A, B)
        D = np.minimum(side, H * .82)
        hgt, tone = cloth_base(A, H, 131, .45)
        d = piping(D, .0165, .0195)
        L = T.max()
        if name == 'front':
            for c, r in ((.52, .026), (.72, .034)):
                d = np.minimum(d, astroid(x, T - L * c, r))
            d = np.minimum(d, np.abs(np.hypot(x, T - L * .72) - .027) - .0014)
            d = np.minimum(d, np.abs(np.abs(x) * 1.35 + np.abs(T - L * .52) - .034) * .6 - .0013)
            for sg in (1, -1):
                for c, tt in ((.41, 1), (.62, -1)):
                    d = np.minimum(d, spiral(x * sg, T - L * c, (.018, 0), .015, .004, 3.1, 1.25, tt) - .0017)
        else:
            d = np.minimum(d, np.abs(np.hypot(x, T - L * .44) - .060) - .0018)
            d = np.minimum(d, np.abs(np.hypot(x, T - L * .44) - .067) - .0010)
            for sg in (1, -1):
                for c, tt in ((.20, 1), (.68, -1)):
                    d = np.minimum(d, spiral(x * sg, T - L * c, (.030, 0), .024, .005, 3.1, 1.35, tt) - .0021)
                    d = np.minimum(d, leaf(x * sg, T - L * c, (.010, tt * .016), tt * 1.25, .040, .009))
            d = np.minimum(d, astroid(x, T - L * .86, .034))
        d = np.where(D > .0165, d, 9)
        c, t = threads(d, x, T, .0030)
        rib = np.sin(T * 900) * .00018 + np.sin(x * 760) * .00012  # 골지게 짠 결
        bake(name, S, hgt + t + rib, c, tone)
    U, V, at, w, h = texels('ribbon')
    hr = .0016 * np.sin(V * np.pi * 5) + .0035 * (fbm(U * 13, V * 2.4, 161) - .5)
    hs, hv = np.gradient(hr, axis=1) * w / .55, np.gradient(hr, axis=0) * h / .07
    n = norm(np.stack([-hs, -hv, np.ones_like(hs)], -1))
    NX[at], NY[at], AO[at] = encode(n[..., 0]), encode(n[..., 1]), .9 + .1 * np.cos((V - .5) * 2)


# ---------------------------------------------------------------- 금과 쇠에 새기는 띠 무늬
def paint_strips():
    X = (np.arange(ATLAS) + .5) / ATLAS
    # 금테: 안쪽 입술에는 구슬 줄, 가운데에는 마주 보는 잎과 그 사이의 마름모
    y, h = STRIP['trim']
    L, W = 1.0, .098
    s, v = np.meshgrid(X * L, (np.arange(h) + .5) / h * W)
    hg = np.zeros(s.shape)
    p = L / 64
    q = (s / p - np.round(s / p)) * p
    hg += .0022 * np.sqrt(np.clip(1 - (q / (p * .44)) ** 2 - ((v - .0058) / .0048) ** 2, 0, 1))
    p = L / 16
    c = np.round(s / p)
    q = (s / p - c) * p
    m = .0262
    d = np.minimum(astroid(q, (v - m) * 1.15, p * .30), 9)
    for sg in (1, -1):
        d = np.minimum(d, leaf(q * sg, v, (p * .47, m), np.pi + .62, p * .44, .0052))
        d = np.minimum(d, leaf(q * sg, v, (p * .47, m), np.pi - .62, p * .44, .0052))
    d = np.minimum(d, np.hypot(np.abs(q) - p * .5, v - m) - .0032)
    g = smooth(.0, -.0030, d)
    edge = smooth(.0125, .0150, v) * smooth(.0420, .0395, v)
    hg += (.0017 * g - .0008 * (1 - g)) * edge
    hg += -.0010 * np.exp(-((v - .0435) / .0009) ** 2)
    hg += .00035 * (fbm(s * 90, v * 90, 201) - .5)
    bake_strip('trim', hg, L, W)
    # 꼰 줄
    y, h = STRIP['cord']
    s, v = np.meshgrid(X, (np.arange(h) + .5) / h)
    bake_strip('cord', .0016 * np.abs(np.sin(np.pi * (s * 56 + v * 2))) ** .7, 1.0, .030)
    # 받침의 룬: 파인 글자는 팀 색으로 빛난다
    y, h = STRIP['rune']
    L, W = 1.22, .036
    s, v = np.meshgrid(X * L, ((np.arange(h) + .5) / h - .5) * W)
    n = 22
    p = L / n
    i = np.floor(s / p).astype(int)
    a, b = (s / p - i - .5) * p / W * 1.15, -v / W * 1.15
    d = np.full(s.shape, 9.0)
    r = np.random.default_rng(7)
    S4 = [((-.16, -.34), (-.16, .34)), ((-.16, .34), (.18, .10)), ((.18, .10), (-.16, -.06)), ((-.16, .02), (.20, -.34)), ((.18, .34), (.18, -.34)), ((-.16, .10), (.18, -.14)), ((0, .34), (0, -.34)), ((-.20, .14), (0, .34)), ((0, .34), (.20, .14)), ((-.20, -.14), (0, -.34)), ((0, -.34), (.20, -.14))]
    SETS = [(0, 1, 2), (0, 1, 2, 3), (0, 4, 5), (6, 7, 8), (6, 9, 10), (6, 7, 10), (0, 3), (0, 1, 3), (6, 7, 8, 9, 10), (4, 5, 0), (6, 8, 9)]
    for k in range(n):
        on = i == k
        if k % 11 == 5:
            d[on] = astroid(a[on], b[on], .40)
            continue
        for e in SETS[r.integers(len(SETS))]:
            d[on] = np.minimum(d[on], seg(a[on], b[on], *S4[e]) - .038)
    c = cover(d, .05)
    hg = -.0022 * smooth(.03, -.02, d) + .0005 * (fbm(s * 60, v * 60, 211) - .5)
    hg -= .0016 * (np.exp(-((v - W * .44) / .0010) ** 2) + np.exp(-((v + W * .44) / .0010) ** 2))
    bake_strip('rune', hg, L, W, c)
    # 왕관의 띠: 마름모와 구슬
    y, h = STRIP['band']
    L, W = .82, .05
    s, v = np.meshgrid(X * L, ((np.arange(h) + .5) / h - .5) * W)
    p = L / 30
    q = (s / p - np.round(s / p)) * p
    d = np.abs(q) / (p * .40) + np.abs(v) / .012 - 1
    hg = .0016 * np.clip(-d, 0, 1) + .0014 * np.sqrt(np.clip(1 - ((np.abs(q) - p / 2) / .0034) ** 2 - (v / .0034) ** 2, 0, 1))
    bake_strip('band', hg, L, W)


# ---------------------------------------------------------------- 단단한 장식
def place(c, pitch=0.0, yaw=0.0, roll=0.0):
    c = np.asarray(c, float)
    return lambda p: rot_y(rot_x(rot_z(p, roll), pitch), yaw) + c


def outline(pts):
    """다각형의 꼭짓점마다 바깥으로 1 만큼 평행하게 미는 방향"""
    p = np.asarray(pts, float)
    e = norm(np.roll(p, -1, 0) - p)
    n = np.stack([e[:, 1], -e[:, 0]], -1)
    if (n * p).sum() < 0:
        n = -n
    a, b = np.roll(n, 1, 0), n
    m = a + b
    return p, n, m / (1 + (a * b).sum(-1, keepdims=True))


def frame_poly(out, pts, runs, to, mat, e=BODY, name=None, uv=flat):
    """각진 테두리: 모서리가 칼같이 만난다"""
    p, n, m = outline(pts)
    k = len(p)
    o = to(np.zeros(3))
    z = to(np.array([0, 0, 1.0])) - o
    v3 = lambda q: np.concatenate([q, np.zeros(q.shape[:-1] + (1,))], -1)
    for i in range(k):
        j = (i + 1) % k
        C = to(v3(p[[i, j]]))
        X = to(v3(m[[i, j]])) - o
        nn = to(v3(n[i][None])) - o
        q, qn, qp, cut = profile(runs)
        P = C[None] + q[:, 0, None, None] * X[None] + q[:, 1, None, None] * z
        N = qn[:, 0, None, None] * nn[None] + qn[:, 1, None, None] * z
        N = -np.repeat(N, 2, 1)
        T = np.repeat(np.repeat((C[1] - C[0])[None, None], len(q), 0), 2, 1)
        for a, b in cut:
            out.add(P[a:b], N[a:b], T[a:b], FLAT, mat, tris(2, b - a), e, name)


def orient(polys, to):
    """면의 앞이 바깥(+z 쪽)을 보도록"""
    r = []
    for p in polys:
        p = np.asarray(p, float)
        if face_normal(p)[2] < 0:
            p = p[::-1]
        r.append(to(p))
    return r


def cut_gem(out, rx, ry, h, to, mat, e=BODY, k=8, q=0, name='gem'):
    """마름모 보석: 윗면, 별 면, 옆면으로 깎는다"""
    a = np.arange(k) * TAU / k
    girdle = np.stack([np.sin(a) * rx, np.cos(a) * ry], -1)
    if k == 8:  # 마름모: 대각선 꼭짓점은 변의 가운데로
        girdle[1::2] *= np.array([.5 / np.sin(TAU / 8)] * 2)
    mid = (girdle + np.roll(girdle, -1, 0)) / 2 * .74
    table = girdle * .46
    v = lambda p, z: np.array([p[0], p[1], z])
    P = []
    if q == 2:
        P = [[v(girdle[i], 0), v(girdle[(i + 2) % k], 0), v((0, 0), h)] for i in range(0, k, 2)]
    else:
        for i in range(k):
            j = (i + 1) % k
            P.append([v(girdle[i], 0), v(girdle[j], 0), v(mid[i], h * .62)])
            P.append([v(girdle[j], 0), v(mid[j], h * .62), v(table[j], h * .96), v(mid[i], h * .62)][::1])
            P.append([v(mid[i], h * .62), v(table[j], h * .96), v(table[i], h * .96)])
        P.append([v(t, h * .96) for t in table])
    facets(out, orient(P, to), mat, FLAT, e, name)


def star4(out, rx, ry, t, to, mat, e=BODY, curve=5, back=.006, waist=.20, name='star'):
    """네 갈래 별: 가지마다 날이 서고 옆선이 안으로 휜다"""
    tips = [(0, ry), (rx, 0), (0, -ry), (-rx, 0)]
    P, rim = [], []
    for i in range(4):
        a, b = np.array(tips[i]), np.array(tips[(i + 1) % 4])
        v = (a + b) * waist
        for s0, s1 in ((a, v), (v, b)):
            x = np.linspace(0, 1, curve + 1)[:, None]
            ctrl = v * 1.02 + (s0 + s1 - v) * .16
            rim.append((1 - x) ** 2 * s0 + 2 * x * (1 - x) * ctrl + x * x * s1)
    top = np.array([0, 0, t])
    for r in rim:
        tip, val = (r[0], r[-1]) if np.linalg.norm(r[0]) > np.linalg.norm(r[-1]) else (r[-1], r[0])
        for i in range(len(r) - 1):
            P.append([top, (*r[i], 0), (*r[i + 1], 0)])
            P.append([(*r[i], 0), (*r[i], -back), (*r[i + 1], -back), (*r[i + 1], 0)])
    front = orient([p for p in P if len(p) == 3], to)
    facets(out, front, mat, FLAT, e, name)
    c = to(np.zeros(3))
    side = []
    for p in P:
        if len(p) == 4:
            p = np.asarray(p, float)
            n = np.cross(p[1] - p[0], p[2] - p[0])
            if (n[:2] * p[0][:2]).sum() < 0:
                p = p[::-1]
            side.append(to(p))
    facets(out, side, mat, FLAT, e, name)


def scroll(out, pts, r, to, k, n, mat=GOLD, e=BODY, name='scroll'):
    """가늘어지며 말리는 덩굴 관"""
    C = spline([(*p, 0) if len(p) == 2 else p for p in pts], n)
    t = np.linspace(0, 1, n)
    R = r * (.35 + .65 * np.sin(np.pi * np.clip(t * .92 + .06, 0, 1)) ** .6)
    tube(out, to(C), R, k, mat, flat, e, up=(.3, .1, 1), name=name)


def jewel(out, to, rx, ry, q, wings=1.0, name='jewel'):
    """금 받침에 물린 마름모 보석 + 양옆의 덩굴 장식"""
    kite = lambda a, b: [(0, b), (a, 0), (0, -b), (-a, 0)]
    b = .017
    if q == 2:
        frame_poly(out, kite(rx - b, ry - b * 1.2), [[(0, .012), (b * .5, .016), (b, 0)]], to, GOLD, name=name)
    else:
        prof = [[(-.002, .004), (.0015, .0135)], [(.0015, .0135), (.0045, .0165), (.0080, .0160), (.0105, .0130)], [(.0105, .0130), (.0122, .0085)], [(.0122, .0085), (.0150, .0085), (b, .0050), (b + .0015, -.006)]]
        frame_poly(out, kite(rx - b, ry - b * 1.2), prof if q == 0 else [[(-.002, .004), (.003, .016), (.0105, .0130)], [(.0105, .0130), (b + .0015, -.006)]], to, GOLD, name=name)
    cut_gem(out, rx - b + .002, ry - b * 1.2 + .002, .040, lambda p: to(np.asarray(p) + [0, 0, .004]), GEM, q=q, name=name)
    if q == 2:
        return
    small = (8, 5) if q == 0 else (6, 4)
    for s in (1, -1):
        for t in (1, -1):  # 변의 가운데를 무는 발톱
            m = np.array([s * (rx - b) * .5, t * (ry - b * 1.2) * .5, .016])
            ball(out, to(m), (.0085, .0085, .0075), GOLD, FLAT, *small, name=name)
    for p, r in (((0, ry + .002), .0100), ((0, -ry - .002), .0100), ((rx + .002, 0), .0085), ((-rx - .002, 0), .0085)):
        ball(out, to(np.array([*p, .006])), r, GOLD, FLAT, *small, name=name)
    if wings and q == 0:
        for s in (1, -1):
            W = lambda pts: [(s * x * wings, y * wings, z) for x, y, z in pts]
            scroll(out, W([(rx * .62, ry * .52, .004), (rx * .95, ry * .66, .010), (rx * 1.30, ry * .55, .008), (rx * 1.34, ry * .30, .006), (rx * 1.14, ry * .24, .008), (rx * 1.10, ry * .38, .010)]), .0062, to, 6, 15)
            scroll(out, W([(rx * .62, -ry * .52, .004), (rx * .95, -ry * .64, .010), (rx * 1.26, -ry * .50, .008), (rx * 1.28, -ry * .27, .006), (rx * 1.10, -ry * .22, .008), (rx * 1.07, -ry * .34, .010)]), .0056, to, 6, 15)
            ball(out, to(np.array(W([(rx * 1.12, ry * .34, .010)])[0])), .0072, GOLD, FLAT, 7, 5)
            ball(out, to(np.array(W([(rx * 1.09, -ry * .31, .010)])[0])), .0066, GOLD, FLAT, 7, 5)


def chain(out, a, b, sag, n, q, r=.0085, wire=.0021):
    """두 점 사이에 늘어진 사슬"""
    a, b = np.asarray(a, float), np.asarray(b, float)
    t = np.linspace(0, 1, 60)[:, None]
    C = a + (b - a) * t
    C[:, 1] -= sag * 4 * (t * (1 - t))[:, 0]
    d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))])
    s = (np.arange(n) + .5) / n * d[-1]
    P = np.stack([np.interp(s, d, C[:, i]) for i in range(3)], -1)
    T = norm(np.stack([np.interp(s, d, np.gradient(C[:, i], d)) for i in range(3)], -1))
    L = d[-1] / n * .72
    for i in range(n):
        x = norm(np.cross(T[i], (0, .2, 1)))
        y = np.cross(T[i], x)
        k = 1 if i % 2 else 0
        side = x * np.cos(k * 1.25 + .2) + y * np.sin(k * 1.25 + .2)
        m, w = (11, 5) if q == 0 else (7, 3)
        th = np.linspace(0, TAU, m)
        c = P[i] + np.sin(th)[:, None] * T[i] * L + np.cos(th)[:, None] * side * r
        up = np.cross(T[i], side)
        rad = norm(np.sin(th)[:, None] * T[i] * r + np.cos(th)[:, None] * side * L)
        sweep(out, c, rad * wire, np.repeat(up[None], m, 0) * wire, ring(1, w), GOLD, flat, BODY, name='chain')


def base(out, q):
    """받침: 구슬 테, 룬을 새긴 띠, 빛나는 홈, 흑요석 윗면"""
    seg = (121, 57, 33)[q]
    a = np.linspace(0, TAU, seg)
    X = np.stack([np.sin(a), a * 0, np.cos(a)], -1)
    Y = np.repeat([[0, 1.0, 0]], seg, 0)
    C = np.zeros((seg, 3))
    go = lambda runs, mat, uv=flat: sweep(out, C, X, Y, runs, mat, uv, STILL, name='base')
    arc = lambda cx, cy, r, a0, a1, n: [(cx + r * np.cos(t), cy + r * np.sin(t)) for t in np.linspace(np.radians(a0), np.radians(a1), n)]
    if q == 2:
        go([[(.40, 0), (.42, .014)], [(.42, .014), (.385, .034)]], GOLD), go([[(.392, .034), (.380, .066)]], IRON), go([[(.386, .066), (.366, .084)]], GOLD), go([[(.352, .082), (.325, .082)]], GROOVE), go([[(.326, .092), (.001, .092)]], IRON)
        return
    n = 9 if q == 0 else 5
    go([[(.385, .0), (.405, .0)], arc(.405, .0135, .0135, -90, 100, n)], GOLD, strip('cord', 3))
    go([[(.4025, .0268), (.3965, .0300), (.3945, .0345)]], IRON)
    go([[(.3945, .0345), (.3830, .0635)]], IRON, strip('rune', 2))
    go([[(.3830, .0635), (.3880, .0650)], arc(.3800, .0735, .0092, -58, 120, n), [(.3754, .0815), (.3660, .0850), (.3590, .0850)]], GOLD, strip('cord', 3))
    go([[(.3590, .0850), (.3560, .0850)], [(.3560, .0850), (.3545, .0760)]], IRON)
    go([[(.3545, .0760), (.3290, .0760)]], GROOVE)
    go([[(.3290, .0760), (.3275, .0880)]], IRON)
    go([arc(.3225, .0890, .0055, -20, 200, 7 if q == 0 else 4)], GOLD)
    go([[(.3170, .0885), (.3100, .0925), (.2950, .0935)], [(.2950, .0935), (.0010, .0935)]], IRON)
    # 둘레의 보석 여섯: 금 발톱에 물려 있다 (앞은 명패 자리라 비운다)
    for i in range(6):
        t = np.pi + (i - 2.5) * .78
        to = place((np.sin(t) * .4005, .0440, np.cos(t) * .4005), -.38, t)
        if q == 0:
            tear = lambda s: [(np.sin(w) * .0190 * s, np.cos(w) * .0250 * s + .002) for w in np.arange(8) * TAU / 8]
            frame_poly(out, tear(1), [[(-.001, .004), (.0010, .0100), (.0040, .0108), (.0070, .0070), (.0085, -.006)]], to, GOLD, STILL, 'stud')
            cut_gem(out, .0185, .0245, .0160, lambda p: to(np.asarray(p) + [0, .002, .004]), GEM, STILL, name='stud')
            for s in (1, -1):
                ball(out, to(np.array([s * .0300, .0, .002])), .0062, GOLD, FLAT, 7, 5, STILL, name='stud')
        else:
            frame_poly(out, [(0, .034), (.026, 0), (0, -.030), (-.026, 0)], [[(-.003, .010), (0, -.006)]], to, GOLD, STILL, 'stud')
            cut_gem(out, .0230, .0290, .0170, lambda p: to(np.asarray(p) + [0, .002, .006]), GEM, STILL, q=2, name='stud')


def ribbons(out, q):
    """두건 양옆에서 흩날리는 리본: 한쪽에 길고 짧은 두 가닥, 끝은 제비 꼬리"""
    SETS = [
        (1, [(.235, .690, -.060), (.330, .668, -.085), (.415, .705, -.110), (.428, .785, -.135), (.395, .850, -.150), (.408, .925, -.165), (.452, .985, -.170)], .034, .2),
        (1, [(.230, .682, -.080), (.300, .640, -.120), (.372, .632, -.150), (.430, .668, -.170), (.470, .655, -.185)], .026, 1.7),
        (-1, [(.235, .690, -.060), (.322, .700, -.090), (.400, .672, -.115), (.440, .712, -.135), (.420, .778, -.150), (.442, .838, -.160)], .032, 3.1),
        (-1, [(.230, .682, -.080), (.292, .650, -.125), (.356, .610, -.150), (.418, .618, -.165), (.452, .585, -.180)], .026, 4.4),
    ]
    nu, nv = LOD[q]['ribbon']
    for k, (s, pts, w, ph) in enumerate(SETS):
        if q == 2 and k % 2:
            continue
        C = spline(np.array(pts) * [s, 1, 1], nv)
        t = np.linspace(0, 1, nv)
        T = norm(np.gradient(C, axis=0))
        tw = .55 * np.sin(t * 5.2 + ph) + .25 * np.sin(t * 9 + ph * 2)
        side = norm(np.cross(T, np.array([0, .25, 1.0])))
        nn = np.cross(side, T)
        side = side * np.cos(tw)[:, None] + nn * np.sin(tw)[:, None]
        nn = norm(np.cross(side, T))
        wd = w * (smooth(0, .10, t) * .6 + .4) * (1 - .18 * t)
        x = np.linspace(-1, 1, nu)
        fork = smooth(.80, 1, t)[None] * (1 - np.abs(x))[:, None] * .055 * (nu > 2)  # 가운데가 파인 꼬리
        P = C[None] + x[:, None, None] * (side * wd[:, None])[None] - fork[..., None] * T[None] + ((1 - x ** 2)[:, None] * .006)[..., None] * nn[None]
        N = nn[None] - (x[:, None, None] * .35) * side[None] * -1
        S, V = np.meshgrid(t, (x + 1) / 2)
        out.add(P, N, np.repeat(T[None], nu, 0), region('ribbon')(S, V).reshape(-1, 2), RIBBON, tris(nv, nu), np.clip(S, 0, 1).reshape(-1), 'ribbon')


def crown(out, q):
    """본체 위에 떠서 도는 금관"""
    seg = (61, 31, 21)[q]
    a = np.linspace(0, TAU, seg)
    X = np.stack([np.sin(a), a * 0, np.cos(a)], -1)
    Y = np.repeat([[0, 1.0, 0]], seg, 0)
    Z = np.repeat([[0, 1.36, 0]], seg, 0)
    arc = lambda cx, cy, r, n=7: [(cx + r * np.cos(t), cy + r * np.sin(t)) for t in np.linspace(-np.pi * .75, np.pi * .75, n)]
    go = lambda runs, uv=flat: sweep(out, Z, X, Y, runs, CROWN, uv, BODY, name='crown')
    k = 7 if q == 0 else 4
    go([arc(.1290, .006, .0105, k)]), go([arc(.1310, .062, .0085, k)])
    go([[(.1310, .012), (.1330, .034), (.1310, .056)]], strip('band', 1)), go([[(.1210, .060), (.1210, .004)]])
    for i in range(5):
        t = i * TAU / 5
        to = place((np.sin(t) * .130, 1.36 + .062, np.cos(t) * .130), .12, t)
        hs = [0, .020, .038, .054, .070, .090, .112]
        ws = [.052, .031, .019, .031, .036, .019, .0008]
        if q:
            hs, ws = hs[::2], [.052, .019, .036, .0008]
        for sg in (1, -1):
            g = np.array([[(x * w, h, sg * .0110 * (x == 0) * (1 - h * 5)) for x in (-1, 0, 1)] for h, w in zip(hs, ws)])
            P = []
            for j in range(len(hs) - 1):
                for m in range(2):
                    P.append(np.array([g[j, m], g[j, m + 1], g[j + 1, m + 1], g[j + 1, m]]))
            P = [p if np.cross(p[1] - p[0], p[2] - p[0])[2] * sg > 0 else p[::-1] for p in P]
            facets(out, [to(p) for p in P], CROWN, FLAT, BODY, 'crown')
        sm = (9, 6) if q == 0 else (6, 4)
        ball(out, to(np.array([0, .122, 0])), .0140, CROWN, FLAT, *sm, name='crown')
        if q < 2:
            cut_gem(out, .0140, .0210, .0150, lambda p: to(np.asarray(p) + [0, .069, .005]), CROWNGEM, q=q, name='crown')
            t2 = t + TAU / 10  # 뿔 사이의 낮은 구슬
            to2 = place((np.sin(t2) * .130, 1.36 + .084, np.cos(t2) * .130), 0, t2)
            ball(out, to2(np.zeros(3)), (.0135, .0165, .0135), CROWN, FLAT, *sm, name='crown')
            cut_gem(out, .0150, .0180, .0130, place((np.sin(t) * .1320, 1.36 + .034, np.cos(t) * .1320), 0, t), CROWNGEM, q=q, name='crown')


def face(out, q):
    """두건 속 어둠과 눈"""
    a = (25, 13, 9)[q], (17, 9, 7)[q]
    ball(out, tilt(np.array([0, .850, .015])), (.212, .208, .165), VOID, FLAT, *a, turn=lambda p: rot_x(p, PITCH), name='void')
    if q == 2:
        return
    nu, nv = (17, 9) if q == 0 else (9, 5)
    for s in (1, -1):  # 안쪽은 둥글고 바깥쪽 끝이 날카롭게 치켜 올라간 눈
        x, v = np.meshgrid(np.linspace(-1, 1, nu), np.linspace(-1, 1, nv))
        up = .0185 * (1 - np.abs(x) ** 2.0) ** .85 * (1 - .18 * x)
        y = v * up + .0085 * x ** 2 * (x > 0)
        z = .014 * np.sqrt(np.clip(1 - x ** 2, 0, 1)) * np.sqrt(np.clip(1 - v ** 2, 0, 1))
        p = rot_z(np.stack([x * .050, y, z], -1), .34) * [s, 1, 1]
        n = rot_z(np.stack([x * .55, v * .8, 1.15 - .0 * x], -1), .34) * [s, 1, 1]
        c = np.array([s * .080, .838, .186])
        P = tilt(p + c)
        N = rot_x(n, PITCH)
        out.add(P, N, np.repeat(np.repeat([[[1.0, 0, 0]]], nv, 0), nu, 1), FLAT, EYE, tris(nu, nv), tilt(c)[1], 'eye')


def on(surf, u, v, lift=0.0):
    p, n, _, _ = surf.frame(np.array([u]), np.array([v]))
    return p[0] + n[0] * lift, n[0]


def facing(p, n, roll=0.0):
    """법선 n 을 앞으로 보는 자리"""
    yaw = np.arctan2(n[0], n[2])
    return place(p, -np.arcsin(np.clip(n[1], -1, 1)), yaw, roll)


def make(q):
    o = Out()
    L = LOD[q]
    sheet(o, 'robe', S_robe, *L['robe'], ROBE)
    sheet(o, 'cloak', S_cloak, *L['cloak'], CLOTH)
    sheet(o, 'cape', S_cape, *L['cape'], CLOTH)
    sheet(o, 'hood', S_hood, *L['hood'], CLOTH, BODY)
    sheet(o, 'front', S_front, *L['stole'], STOLE)
    sheet(o, 'back', S_back, *L['stole'], STOLE)
    n = (1, .36, .2)[q]
    # 금테
    band(o, 'cloak', E_cloak.left, S_cloak, W_CLOAK, 50 * n, .5, q), band(o, 'cloak', E_cloak.hem(), S_cloak, W_CLOAK, 230 * n, 3, q), band(o, 'cloak', E_cloak.right, S_cloak, W_CLOAK, 50 * n, .5, q)
    band(o, 'cape', E_cape.left, S_cape, W_CAPE, 22 * n, .25, q), band(o, 'cape', E_cape.hem(), S_cape, W_CAPE, 190 * n, 2, q), band(o, 'cape', E_cape.right, S_cape, W_CAPE, 22 * n, .25, q)
    band(o, 'hood', E_hood.brim, S_hood, W_HOOD, 150 * n, 2, q, BODY)
    for E, S, w in ((E_front, S_front, .013), (E_back, S_back, .015)):
        thin = [[(-w, -.0005), (-w + .0015, .0050), (-w * .55, .0078), (-.0015, .0052), (.0016, .0), (-.0015, -.0040), (-w * .6, .0)]] if q < 2 else [[(-w, .002), (-w * .5, .007), (.001, .0)]]
        for f, k in ((E.left, 30), (E.hem(0, .5), 8), (E.hem(.5, 1), 8), (E.right, 30)):
            band(o, 'stole', f, S, w, max(2, k * n), .25, q, kind='cord', runs=thin)
    if q < 2:
        # 두건의 정수리와 솔기를 따라 꼰 금줄
        t = np.linspace(.085, 1, 44 if q == 0 else 16)
        crest = S_hood.frame(np.full(len(t), .5), t)
        seam_u = np.linspace(.5, .045, 46 if q == 0 else 16)
        seam = S_hood.frame(seam_u, np.ones(len(seam_u)))
        C = np.concatenate([crest[0] + crest[1] * .002, (seam[0] + norm(np.array([0, .15, -1.0])) * .003)[1:]])
        C = spline(C[::2], 2 * len(C[::2]))
        tube(o, C, .0070, 7 if q == 0 else 4, GOLD, strip('cord', 1), BODY, up=(1, 0, 0), name='cord')
    # 보석과 별
    chest = place((0, .600, .272), -.38)
    jewel(o, chest, .086, .122, q, 1.0)
    if q < 2:
        chest2 = lambda p: chest(np.asarray(p) * [1, 1, 1] + [0, -.158, .002])
        cut_gem(o, .0135, .0210, .0120, chest2, GEM, q=q, name='drop')
        cut_gem(o, .0135, .0210, -.0120, chest2, GEM, q=2, name='drop')
    p, nn = on(S_cape, .5, .62, .010)
    nn = norm(nn * [0, 1, 1])
    jewel(o, facing(p * [0, 1, 1], nn), .080, .092, q, .95, 'backjewel')
    p, nn = on(S_hood, .5, .125, .006)
    ang = norm(np.array([0, .60, .80]))
    f = facing(p * [0, 1, 1] + ang * .008, ang)
    star4(o, .070, .118, .026, f, GOLD, curve=5 if q == 0 else 2)
    if q == 0:
        star4(o, .034, .034, .014, lambda p: f(rot_z(p, TAU / 8)), GOLD, curve=3)
        cut_gem(o, .0135, .0135, .0110, lambda p: f(np.asarray(p) + [0, 0, .020]), GEM, name='star')
        frame_poly(o, [(np.sin(w) * .0135, np.cos(w) * .0135) for w in np.arange(8) * TAU / 8], [[(-.001, .0), (.001, .0035), (.004, .0025), (.0055, -.010)]], lambda p: f(np.asarray(p) + [0, 0, .021]), GOLD, name='star')
    c = S_hood.at(np.array([.5]), np.array([1.0]))[0] * [0, 1, 1]
    bk = norm(np.array([0, .62, -.78]))
    jewel(o, facing(c + bk * .004, bk), .046, .060, q, 0, 'clasp')
    L2 = np.linalg.norm(np.diff(S_back.at(np.full(200, .5), np.linspace(0, 1, 200)), axis=0), axis=1).cumsum()
    p, nn = on(S_back, .5, float(np.searchsorted(L2, L2[-1] * .44) / 199), .015)
    star4(o, .046, .092, .024, facing(p * [0, 1, 1], norm(nn * [0, 1, 1])), GOLD, curve=5 if q == 0 else 2)
    if q == 0:
        star4(o, .026, .026, .012, (lambda g: lambda p: g(rot_z(p, TAU / 8)))(facing(p * [0, 1, 1], norm(nn * [0, 1, 1]))), GOLD, curve=3)
    # 자락 모서리의 금 징, 덮개의 뾰족한 끝에 달린 방울
    if q < 2:
        sm = (9, 6) if q == 0 else (6, 4)
        for S, E in ((S_cloak, E_cloak), (S_cape, E_cape)):
            for f, t in ((E.left, 1.0), (E.right, 0.0)):
                u, v = f(np.array([t]), .016)
                p, nn = on(S, float(u[0]), float(v[0]), .011)
                g = facing(p, nn, TAU / 8 if S is S_cloak else 0)
                cut_gem(o, .0150, .0150, .0105, g, GOLD, SWAY, q=q, name='corner')
        for S, sgn, pt in ((S_front, 1, None), (S_back, -1, None)):  # 띠 끝의 술
            p, nn = on(S, .5, 1.0)
            c = p + np.array([0, -.010, .004 * sgn])
            ball(o, c, (.0100, .0095, .0100), GOLD, FLAT, *sm, e=SWAY, name='tassel')
            if q == 0:
                a = np.linspace(0, TAU, 15)
                X, Y = np.stack([np.sin(a), a * 0, np.cos(a)], -1), np.repeat([[0, 1.0, 0]], 15, 0)
                sweep(o, np.repeat(c[None], 15, 0), X, Y, [[(.0060, -.008), (.0085, -.012), (.0095, -.020), (.0115, -.036), (.0110, -.038), (.001, -.037)]], GOLD, strip('cord', .25), SWAY, name='tassel')
        # 가슴 보석에서 덮개의 앞깃으로 늘어진 사슬
        for s, u in ((1, .075), (-1, .925)):
            a = chest(np.array([s * .088, 0.004, .010]))
            uu = u if S_cape.at(np.array([u]), np.array([.55]))[0][0] * s > 0 else 1 - u
            b, nn = on(S_cape, uu, .62, .009)
            a2 = chest(np.array([s * .060, -.050, .010]))
            chain(o, a, b, .022, 11 if q == 0 else 7, q)
            if q == 0:
                chain(o, a2, b, .045, 15, q)
                ball(o, b, .0095, GOLD, FLAT, 9, 6, name='chain')
    base(o, q), ribbons(o, q), crown(o, q), face(o, q)
    return o


# ---------------------------------------------------------------- 그늘: 꼭짓점마다 둘레가 얼마나 막혀 있는지 잰다
def shade(M, rays=44, reach=.30):
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    solid = ~np.isin(M['mat'][M['F'][:, 0]], [CROWN, CROWNGEM, RIBBON, EYE])
    tree = BVHTree.FromPolygons([tuple(p) for p in M['P']], [tuple(int(k) for k in f) for f in M['F'][solid]], all_triangles=True)
    i = np.arange(rays) + .5
    z, a = np.sqrt(1 - i / rays), i * 2.399963
    r = np.sqrt(1 - z * z)
    D = np.stack([np.cos(a) * r, np.sin(a) * r, z], -1)
    out = np.ones((2, len(M['P'])))
    cast = tree.ray_cast
    for side in (0, 1):
        N = M['N'] * (1 if side == 0 else -1)
        T = M['T']
        B = np.cross(N, T)
        W = D[None, :, 0, None] * T[:, None] + D[None, :, 1, None] * B[:, None] + D[None, :, 2, None] * N[:, None]
        O = M['P'] + N * .0035
        for k in range(len(O)):
            m = M['mat'][k]
            if m in (CROWN, CROWNGEM, RIBBON, EYE, VOID) or (side and m not in (CLOTH, ROBE, STOLE)):
                continue
            s, o = 0.0, Vector(O[k])
            for w in W[k]:
                h = cast(o, Vector(w), reach)[3]
                if h is not None:
                    s += 1 - (h / reach) ** .8 * .75
            out[side, k] = 1 - s / rays
    return np.clip(out, 0, 1)


def copy_shade(A, ao, M):
    """성긴 도형은 촘촘한 도형에서 가장 가깝고 방향이 비슷한 점의 그늘을 물려받는다"""
    from mathutils.kdtree import KDTree
    t = KDTree(len(A['P']))
    for i, p in enumerate(A['P']):
        t.insert(p, i)
    t.balance()
    out = np.ones((2, len(M['P'])))
    for k, p in enumerate(M['P']):
        near = [i for _, i, _ in t.find_n(p, 14)]
        good = [i for i in near if A['mat'][i] == M['mat'][k] and A['N'][i] @ M['N'][k] > .6] or near[:1]
        out[:, k] = ao[:, good[:4]].mean(1)
    return out


# ---------------------------------------------------------------- 저장
def octa(n):
    n = n / np.abs(n).sum(-1, keepdims=True)
    f = (1 - np.abs(n[:, [1, 0]])) * np.where(n[:, :2] >= 0, 1, -1)
    return np.where(n[:, 2:] < 0, f, n[:, :2])


def pack(levels):
    """정점 20 바이트를 바이트 자리별로 모아 앞 정점과의 차이로 적고 압축한다 (읽는 쪽: src/piece.js)"""
    out = [struct.pack('<4sI', b'PIEC', len(levels))]
    for M, ao in levels:
        n = len(M['P'])
        lo, hi = -.6, 1.6
        p = np.round((M['P'] - lo) / (hi - lo) * 65535).astype(np.uint16)
        nr = np.round(octa(norm(M['N'])) * 32767).astype(np.int16).view(np.uint16)
        tg = np.round(octa(norm(M['T'])) * 127).astype(np.int8).view(np.uint8)
        uv = np.round((M['uv'] + 1) / 8 * 65535).astype(np.uint16)
        m8 = np.stack([M['mat'], np.round(M['e'] * 255), np.round(ao[0] * 255), np.round(ao[1] * 255)], -1).astype(np.uint8)
        raw = np.concatenate([np.ascontiguousarray(x).view(np.uint8).reshape(n, -1) for x in (p, nr, uv, tg, m8)], 1)
        d = np.diff(raw.astype(np.int16), axis=0, prepend=np.zeros((1, raw.shape[1]), np.int16)).astype(np.uint8)
        idx = M['F'].reshape(-1).astype(np.int32)
        di = np.diff(idx, prepend=0)
        z = ((di << 1) ^ (di >> 31)).astype(np.uint32)
        out.append(struct.pack('<II', n, len(idx)) + d.T.tobytes() + np.ascontiguousarray(z).view(np.uint8).reshape(-1, 4).T.tobytes())
    return b''.join(out)


def save_relief(big):
    import bpy
    img = bpy.data.images.new('relief', ATLAS * 2, ATLAS * 2, alpha=False)
    img.colorspace_settings.name = 'Non-Color'
    px = np.ones((ATLAS * 2, ATLAS * 2, 4), np.float32)
    px[..., :3] = np.clip(big[::-1], 0, 1)[..., None]
    img.pixels.foreach_set(px.ravel())
    img.filepath_raw, img.file_format = os.path.join(WORK, 'relief.png'), 'PNG'
    img.save()


PAINT = dict(cloak=paint_cloak, cape=paint_cape, robe=paint_robe, hood=paint_hood, stoles=paint_stoles, strips=paint_strips)
BLANK = (0, 0, 1, 0)

if __name__ == '__main__':
    todo = args[1:]
    if todo[0] == 'paint':  # 맡은 자리만 칠해 둔다 (자리가 서로 달라 창을 나눠 동시에 돌려도 된다)
        for name in todo[1:]:
            PAINT[name]()
        np.save(os.path.join(WORK, f'paint-{todo[1]}.npy'), np.stack([NX, NY, AO, GD]).astype(np.float16))
        say('painted', *todo[1:])
    elif todo[0] == 'merge':  # 칠한 것들을 한 장으로
        part = [np.load(os.path.join(WORK, f'paint-{n}.npy')) for n in todo[1:]]
        a, b, c, d = (z + sum(p[i] - z for p in part).astype(np.float32) for i, z in enumerate(BLANK))
        save_relief(np.block([[a * .5 + .5, b * .5 + .5], [c, d]]))
        say('relief saved')
    else:  # mesh: 도형과 그늘
        levels = [make(q).done() for q in range(3)]
        for q, M in enumerate(levels):
            say('LOD', q, 'verts', len(M['P']), 'tris', len(M['F']), 'box', M['P'].min(0).round(3), M['P'].max(0).round(3), 'nan', int(np.isnan(M['P']).sum() + np.isnan(M['N']).sum() + np.isnan(M['T']).sum()))
        ao0 = shade(levels[0])
        ao = [ao0, copy_shade(levels[0], ao0, levels[1]), copy_shade(levels[0], ao0, levels[2])]
        say('shade', ao0.mean(1).round(3))
        raw = pack(list(zip(levels, ao)))
        z = zlib.compress(raw, 9)
        with open(os.path.join(ROOT, 'src', 'piece.bin'), 'wb') as f:
            f.write(z)
        np.savez(os.path.join(WORK, 'piece.npz'), **{f'{k}{q}': v for q, M in enumerate(levels) for k, v in M.items()}, ao=ao0)
        say('piece.bin', len(raw), '->', len(z))