# 말을 깎는 도구들: 매끈한 격자 곡면, 단면을 따라 미는 금테, 회전체, 각진 보석, 무늬(거리 함수)
import numpy as np

TAU = 2 * np.pi
ATLAS = 2048  # 돋을새김 그림 한 변


def norm(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def rot_x(p, a):
    c, s = np.cos(a), np.sin(a)
    p = np.asarray(p, float)
    return np.stack([p[..., 0], p[..., 1] * c - p[..., 2] * s, p[..., 1] * s + p[..., 2] * c], -1)


def rot_y(p, a):
    c, s = np.cos(a), np.sin(a)
    p = np.asarray(p, float)
    return np.stack([p[..., 0] * c + p[..., 2] * s, p[..., 1], -p[..., 0] * s + p[..., 2] * c], -1)


def rot_z(p, a):
    c, s = np.cos(a), np.sin(a)
    p = np.asarray(p, float)
    return np.stack([p[..., 0] * c - p[..., 1] * s, p[..., 0] * s + p[..., 1] * c, p[..., 2]], -1)


PIVOT = np.array([0, 0.70, 0])
PITCH = -0.36


def tilt(p):
    """두건은 얼굴이 위를 보도록 뒤로 젖혀져 있다"""
    return rot_x(np.asarray(p, float) - PIVOT, PITCH) + PIVOT


def spline(pts, n, closed=False):
    """점들을 지나는 매끈한 곡선 (캣멀-롬)"""
    p = np.asarray(pts, float)
    k = len(p)
    t = np.linspace(0, k if closed else k - 1, n, endpoint=not closed)
    i = np.minimum(np.floor(t).astype(int), k - 1 if closed else k - 2)
    f = (t - i)[:, None]
    at = (lambda j: p[j % k]) if closed else (lambda j: np.where((j < 0)[:, None], 2 * p[0] - p[1], np.where((j > k - 1)[:, None], 2 * p[-1] - p[-2], p[np.clip(j, 0, k - 1)])))
    a, b, c, d = at(i - 1), at(i), at(i + 1), at(i + 2)
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f ** 3)


class Surf:
    """[nv, nu, 3] 격자를 지나는 매끈한 곡면. side = 바깥쪽 법선이 되도록 하는 부호"""

    def __init__(self, P, closed=False, side=1):
        P = np.asarray(P, float)
        self.nv, self.nu = P.shape[:2]
        self.closed = closed  # u 방향의 첫 열과 끝 열이 같은 자리
        Q = np.empty((self.nv + 2, self.nu + 2, 3))
        Q[1:-1, 1:-1] = P
        if closed:
            Q[1:-1, 0], Q[1:-1, -1] = P[:, -2], P[:, 1]
        else:
            Q[1:-1, 0], Q[1:-1, -1] = 2 * P[:, 0] - P[:, 1], 2 * P[:, -1] - P[:, -2]
        Q[0], Q[-1] = 2 * Q[1] - Q[2], 2 * Q[-2] - Q[-3]
        self.Q, self.side = Q, side

    def at(self, u, v):
        u, v = np.broadcast_arrays(np.asarray(u, float), np.asarray(v, float))
        x, y = np.clip(u, 0, 1) * (self.nu - 1), np.clip(v, 0, 1) * (self.nv - 1)
        i, j = np.minimum(x.astype(int), self.nu - 2), np.minimum(y.astype(int), self.nv - 2)
        fx, fy = x - i, y - j

        def w(t):
            return 0.5 * np.stack([-t + 2 * t ** 2 - t ** 3, 2 - 5 * t ** 2 + 3 * t ** 3, t + 4 * t ** 2 - 3 * t ** 3, -t ** 2 + t ** 3], -1)

        wx, wy = w(fx), w(fy)
        out = np.zeros(u.shape + (3,))
        for a in range(4):
            for b in range(4):
                out += (wy[..., a] * wx[..., b])[..., None] * self.Q[j + a, i + b]
        return out

    def frame(self, u, v, e=0.002):
        """자리, 법선, u 방향, v 방향 (길이 포함)"""
        u, v = np.broadcast_arrays(np.asarray(u, float), np.asarray(v, float))
        if self.closed:
            du = (self.at((u + e) % 1, v) - self.at((u - e) % 1, v)) / (2 * e)
        else:
            a, b = np.clip(u - e, 0, 1), np.clip(u + e, 0, 1)
            du = (self.at(b, v) - self.at(a, v)) / (b - a)[..., None]
        c, d = np.clip(v - e, 0, 1), np.clip(v + e, 0, 1)
        dv = (self.at(u, d) - self.at(u, c)) / (d - c)[..., None]
        return self.at(u, v), norm(np.cross(du, dv)) * self.side, du, dv


class Out:
    """정점 모음. mat = 재질, e = 흔들리는 정도(천) / 1 = 받침처럼 움직이지 않음"""

    def __init__(self):
        self.P, self.N, self.T, self.uv, self.mat, self.e, self.F, self.n = [], [], [], [], [], [], [], 0
        self.parts = {}

    def add(self, P, N, T, uv, mat, F, e=0.0, name=None):
        P, N, T = (np.asarray(x, float).reshape(-1, 3) for x in (P, N, T))
        k = len(P)
        N = norm(N)
        T = norm(T - N * (T * N).sum(-1, keepdims=True))
        F = np.asarray(F, int).reshape(-1, 3)
        fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
        keep = np.linalg.norm(fn, axis=1) > 1e-10
        F, fn = F[keep], fn[keep]
        bad = (fn * N[F].mean(1)).sum(1) < 0
        F[bad] = F[bad][:, ::-1]
        self.P.append(P), self.N.append(N), self.T.append(T)
        self.uv.append(np.broadcast_to(np.asarray(uv, float), (k, 2)).reshape(-1, 2))
        self.mat.append(np.broadcast_to(np.asarray(mat, float), (k,)))
        self.e.append(np.broadcast_to(np.asarray(e, float), (k,)) if np.ndim(e) < 2 else np.asarray(e, float).reshape(-1))
        self.F.append(F + self.n)
        if name:
            self.parts.setdefault(name, []).append((self.n, self.n + k))
        self.n += k

    def done(self):
        return dict(P=np.concatenate(self.P), N=np.concatenate(self.N), T=np.concatenate(self.T), uv=np.concatenate(self.uv), mat=np.concatenate(self.mat), e=np.concatenate(self.e), F=np.concatenate(self.F))


def tris(nu, nv):
    """격자를 삼각형으로 (모두 같은 방향으로 가른다: 굽는 쪽의 계산과 맞춘다)"""
    i, j = np.meshgrid(np.arange(nu - 1), np.arange(nv - 1))
    a = (j * nu + i).ravel()
    b, c, d = a + 1, a + nu, a + nu + 1
    return np.concatenate([np.stack([a, b, d], -1), np.stack([a, d, c], -1)])


def profile(runs):
    """단면: 부드러운 구간들의 목록 -> 점, 법선, 둘레 위치(0..1), 구간 경계"""
    pts, nrm, pos, cut, at, k = [], [], [], [], 0.0, 0
    for r in runs:
        r = np.asarray(r, float)
        t = np.gradient(r, axis=0) if len(r) > 2 else np.repeat((r[1] - r[0])[None], 2, 0)
        t = t / np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(r, axis=0), axis=1))])
        pts.append(r), nrm.append(np.stack([t[:, 1], -t[:, 0]], -1)), pos.append(at + d)
        at += d[-1]
        cut.append((k, k + len(r)))
        k += len(r)
    return np.concatenate(pts), np.concatenate(nrm), np.concatenate(pos) / at, cut


def sweep(out, C, X, Y, runs, mat, uv, e=0.0, flip=1, name=None):
    """길을 따라 단면을 민다. C = 길의 점, X / Y = 단면의 두 축. uv(s, v) -> 그림 자리"""
    q, n, v, cut = profile(runs)
    m = len(C)
    s = np.linspace(0, 1, m)
    T = np.gradient(C, axis=0) if np.ptp(C, axis=0).max() > 1e-6 else np.cross(Y, X)
    P = C[None] + q[:, 0, None, None] * X[None] + q[:, 1, None, None] * Y[None]
    if np.ptp(C, axis=0).max() <= 1e-6:
        T = np.gradient(P[np.argmax(np.abs(q[:, 0]))], axis=0)
    N = flip * (n[:, 0, None, None] * X[None] + n[:, 1, None, None] * Y[None])
    S, W = np.meshgrid(s, v)
    for a, b in cut:
        out.add(P[a:b], N[a:b], np.repeat(T[None], b - a, 0), uv(S[a:b], W[a:b]).reshape(-1, 2), mat, tris(m, b - a), e, name)


def frames(C, up=(0, 1, 0), closed=False):
    """곡선을 따라가는 축 두 개 (비틀림이 적게)"""
    T = norm(np.gradient(C, axis=0)) if not closed else norm(np.roll(C, -1, 0) - np.roll(C, 1, 0))
    X = np.empty_like(C)
    x = np.cross(T[0], up)
    if np.linalg.norm(x) < 1e-3:
        x = np.cross(T[0], (1, 0, 0))
    for i in range(len(C)):
        x = x - T[i] * (x @ T[i])
        x = x / np.linalg.norm(x)
        X[i] = x
    return X, np.cross(T, X)


def ring(r, k, at=0.0):
    a = np.linspace(0, TAU, k + 1) + at
    return [np.stack([np.cos(a) * r, np.sin(a) * r], -1)]


def tube(out, C, r, k, mat, uv, e=0.0, up=(0, 1, 0), name=None):
    """굵기가 변하는 관"""
    C = np.asarray(C, float)
    X, Y = frames(C, up)
    r = np.broadcast_to(np.asarray(r, float), (len(C),))[:, None]
    sweep(out, C, X * r, Y * r, ring(1, k), mat, uv, e, name=name)


def ball(out, c, r, mat, uv, nu=14, nv=9, e=0.0, turn=lambda p: p, name=None):
    a, t = np.meshgrid(np.linspace(0, TAU, nu), np.linspace(0, np.pi, nv))
    n = np.stack([np.sin(t) * np.sin(a), np.cos(t), np.sin(t) * np.cos(a)], -1)
    r = np.broadcast_to(np.asarray(r, float), (3,))
    o = turn(np.zeros(3))
    P = turn(n * r) + c
    N = turn(norm(n / r)) - o
    T = turn(np.stack([np.cos(a), np.zeros_like(a), -np.sin(a)], -1)) - o
    out.add(P - o, N, T, uv, mat, tris(nu, nv), e, name)


def face_normal(p):
    """다각형의 법선 (세 점이 한 줄에 놓여도 맞게)"""
    q = np.roll(p, -1, 0)
    return np.cross(p - p[0], q - p[0]).sum(0)


def facets(out, polys, mat, uv, e=0.0, name=None):
    """각진 면들: 면마다 정점을 따로 둔다. polys = [점 목록(볼록), ...]"""
    for p in polys:
        p = np.asarray(p, float)
        n = face_normal(p)
        if np.linalg.norm(n) < 1e-12:
            continue
        out.add(p, np.repeat(n[None], len(p), 0), np.repeat((p[1] - p[0])[None], len(p), 0), uv, mat, [[0, i, i + 1] for i in range(1, len(p) - 1)], e, name)


# ---------------------------------------------------------------- 무늬: 거리 함수 (음수 = 안쪽)
def astroid(x, y, r):
    """네 갈래 별"""
    a, b = np.abs(x) / r, np.abs(y) / r
    return ((a + 1e-5) ** 0.58 + (b + 1e-5) ** 0.58) ** (1 / 0.58) * r - r


def seg(x, y, a, b):
    px, py, bx, by = x - a[0], y - a[1], b[0] - a[0], b[1] - a[1]
    h = np.clip((px * bx + py * by) / (bx * bx + by * by), 0, 1)
    return np.hypot(px - bx * h, py - by * h)


def leaf(x, y, c, ang, L, W):
    """끝이 뾰족한 잎"""
    dx, dy = x - c[0], y - c[1]
    ca, sa = np.cos(ang), np.sin(ang)
    t, n = (dx * ca + dy * sa) / L, (-dx * sa + dy * ca)
    w = W * np.sqrt(np.clip(t, 0, 1)) * np.clip(1 - t, 0, 1) * 2.1
    return np.where((t > 0) & (t < 1), np.abs(n) - w, np.hypot(dx - np.clip(t, 0, 1) * L * ca, dy - np.clip(t, 0, 1) * L * sa))


def spiral(x, y, c, r0, r1, a0, turns, side):
    """안으로 감기는 덩굴손의 가운데 선까지 거리"""
    dx, dy = x - c[0], (y - c[1]) * side
    r, a = np.hypot(dx, dy), np.arctan2(dy, dx) - a0
    d = np.full(r.shape, 9.0)
    for k in range(-1, int(np.ceil(turns)) + 2):
        t = (a + TAU * k) / (TAU * turns)
        ok = (t >= 0) & (t <= 1)
        d = np.where(ok, np.minimum(d, np.abs(r - (r0 + (r1 - r0) * t))), d)
    for t in (0, 1):
        q, w = r0 + (r1 - r0) * t, a0 + TAU * turns * t
        d = np.minimum(d, np.hypot(dx - q * np.cos(w), dy - q * np.sin(w)))
    return d


def vine(s, d, period, size, w):
    """물결치는 덩굴: s = 길이 방향, d = 가운데에서 벗어난 거리. 반 주기마다 덩굴손과 잎이 번갈아 난다"""
    out = np.full(s.shape, 9.0)
    half = period / 2
    k = np.floor(s / half)
    for q in (-1, 0, 1):
        i = k + q
        side = np.where(i % 2 == 0, 1.0, -1.0)
        x, y = s - (i + 0.5) * half, d * side
        # 줄기: 이 반 주기에서는 위로 볼록
        stem = np.abs(y - size * 0.42 * np.cos(np.pi * np.clip(x / half, -0.5, 0.5))) * 0.9
        out = np.minimum(out, np.where(np.abs(x) <= half / 2, stem - w, 9))
        # 볼록한 줄기 아래로 감겨 들어오는 덩굴손
        out = np.minimum(out, spiral(x, y, (half * 0.05, -size * 0.22), size * 0.42, size * 0.09, 2.5, 1.35, -1) - w * 0.85)
        out = np.minimum(out, np.hypot(x - half * 0.05, y + size * 0.22) - w * 1.7)
        # 바깥으로 난 잎
        out = np.minimum(out, leaf(x, y, (-half * 0.10, size * 0.40), 1.05, size * 0.55, size * 0.17))
        out = np.minimum(out, leaf(x, y, (half * 0.16, size * 0.40), 0.25, size * 0.48, size * 0.14))
        out = np.minimum(out, leaf(x, y, (-half * 0.30, size * 0.22), 2.6, size * 0.42, size * 0.13))
    return out


def cover(d, aa):
    """거리 -> 칠해진 정도 (경계 aa 만큼 부드럽게)"""
    return np.clip(0.5 - d / aa, 0, 1)


def blur(h, r, wrap=True):
    """상자 흐림 세 번 (가우시안에 가깝다)"""
    for _ in range(3):
        for ax in (0, 1):
            m = 'wrap' if wrap and ax == 1 else 'edge'
            q = np.pad(h, [(r + 1, r) if a == ax else (0, 0) for a in (0, 1)], mode=m)
            c = np.cumsum(q, ax)
            h = (np.take(c, np.arange(2 * r + 1, c.shape[ax]), ax) - np.take(c, np.arange(0, c.shape[ax] - 2 * r - 1), ax)) / (2 * r + 1)
    return h


def value_noise(x, y, seed=0):
    r = np.random.default_rng(seed).random((256, 256))
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    f, g = x - i, y - j
    f, g = f * f * f * (f * (f * 6 - 15) + 10), g * g * g * (g * (g * 6 - 15) + 10)
    at = lambda a, b: r[(j + b) % 256, (i + a) % 256]
    return (at(0, 0) * (1 - f) + at(1, 0) * f) * (1 - g) + (at(0, 1) * (1 - f) + at(1, 1) * f) * g


def fbm(x, y, seed=0, n=4):
    s, a, t = 0, 0.5, 0
    for k in range(n):
        s, t = s + a * value_noise(x, y, seed + k), t + a
        x, y, a = (0.8 * x + 0.6 * y) * 2.03 + 17.1, (-0.6 * x + 0.8 * y) * 2.03 + 17.1, a * 0.5
    return s / t
