#!/usr/bin/env python3
"""Shapes the outside of the humanoid: python3 look.py <folder for the meshes> [size of the steps in m]

Each part is described by its distance to a surface, in the upright pose of robot.py: a light shell, the dark mechanism
under it and a few lights. The surface is then laid over it as a net. All of it is only seen, contacts use the simple
shapes of robot.py. Needs numpy.
"""
import struct, sys
from pathlib import Path
import numpy as np
import robot

L = np.linalg.norm
def cone(a, b, ra, rb, flat=1.0):  # from a to b, thicker or thinner on the way; flat < 1: narrower to the sides
    a, b = np.array(a, float), np.array(b, float); d = b - a
    def f(p):
        t = np.clip((p - a) @ d / (d @ d), 0, 1); q = p - a - t[..., None] * d; q = q / np.array([1, flat, 1]); return (L(q, axis=-1) - (ra + (rb - ra) * t)) * min(flat, 1)
    return f
def ball(c, *r):
    c, r = np.array(c, float), np.array(r if len(r) > 1 else r * 3, float)
    def f(p): q = (p - c) / r; k = L(q, axis=-1); return k * (k - 1) / np.maximum(L(q / r, axis=-1), 1e-9)
    return f
def block(c, half, r):
    c, h = np.array(c, float), np.array(half, float) - r
    def f(p): q = np.abs(p - c) - h; return L(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - r
    return f
def disc(c, axis, radius, half, r=.004):  # a short cylinder along x, y or z with round edges
    c = np.array(c, float); i = "xyz".index(axis); o = [k for k in range(3) if k != i]
    def f(p):
        q = p - c; u = np.stack([L(q[..., o], axis=-1) - radius + r, np.abs(q[..., i]) - half + r], -1); return L(np.maximum(u, 0), axis=-1) + np.minimum(u.max(-1), 0) - r
    return f
def join(*fs, k=.02):  # with soft transitions
    def f(p):
        a = fs[0](p)
        for g in fs[1:]:
            b = g(p); h = np.maximum(k - np.abs(a - b), 0) / k if k else 0; a = np.minimum(a, b) - h * h * k / 4
        return a
    return f
def cut(f, *gs, k=.007):
    def h(p):
        a = f(p)
        for g in gs: b = -g(p); m = np.maximum(k - np.abs(a - b), 0) / k; a = np.maximum(a, b) + m * m * k / 4
        return a
    return h
def only(f, g): return lambda p: np.maximum(f(p), g(p))
def grow(f, d): return lambda p: f(p) - d
def gap(n, at, half=.0045): n = np.array(n, float); n /= L(n); return lambda p: np.abs((p - np.array(at, float)) @ n) - half  # a plane cut
def half(n, at): n = np.array(n, float); n /= L(n); return lambda p: (p - np.array(at, float)) @ n
def ring(c, axis, radius, thick): i = "xyz".index(axis); o = [k for k in range(3) if k != i]; c = np.array(c, float); return lambda p: np.hypot(L((p - c)[..., o], axis=-1) - radius, (p - c)[..., i]) - thick

def parts():
    out = {}
    hips = join(block((0, 0, 1.0), (.078, .108, .048), .042), cone((.004, 0, .975), (0, 0, .925), .052, .036), k=.05)
    hips = cut(hips, *(disc((0, s * .10, robot.HIP), "y", .068, .06) for s in (1, -1)))
    out["pelvis"] = [cut(hips, gap((0, 0, 1), (0, 0, 1.012))), join(grow(hips, -.007), disc((0, 0, 1.045), "z", .062, .03), disc((0, 0, .94), "y", .040, .09), k=.01), only(grow(hips, .0015), lambda p: np.maximum(np.abs(p[..., 2] - 1.012) - .0035, .045 - p[..., 0]))]
    chest = join(block((-.004, 0, 1.345), (.094, .152, .105), .07), ball((.02, 0, 1.36), .098, .142, .10), cone((0, .04, 1.21), (0, -.04, 1.21), .074, .074), k=.07)
    chest = cut(chest, *(disc((0, s * .213, robot.SHOULDER), "y", .070, .055) for s in (1, -1)), disc((0, 0, 1.47), "z", .058, .03), half((0, 0, 1), (0, 0, 1.165)))
    seam = [gap((.35, 0, 1), (.09, 0, 1.262)), lambda p: np.maximum(np.abs(np.abs(p[..., 1]) - .088) - .0035, 1.262 - p[..., 2] - .35 * (p[..., 0] - .09))]
    pack = cut(block((-.098, 0, 1.335), (.032, .088, .10), .022), gap((0, 0, 1), (0, 0, 1.30)), gap((0, 0, 1), (0, 0, 1.345)))
    belly = join(cone((0, .03, 1.12), (0, -.03, 1.12), .062, .062), cone((0, .035, 1.19), (0, -.035, 1.19), .066, .066), disc((0, 0, 1.085), "z", .058, .018), k=.012)
    shoulders = join(*(disc((0, s * .165, robot.SHOULDER), "y", .052, .028) for s in (1, -1)), k=0)
    lamp = only(grow(chest, .002), lambda p: np.maximum(np.maximum(np.abs(p[..., 2] - 1.385) - .0045, np.abs(p[..., 1]) - .034), -p[..., 0]))
    out["torso"] = [join(cut(chest, *seam), pack, k=.004), join(grow(chest, -.008), belly, shoulders, disc((0, 0, 1.475), "z", .046, .03), block((-.09, 0, 1.335), (.032, .08, .09), .015), k=.006), lamp]
    skull = join(ball((-.006, 0, 1.655), .096, .078, .100), ball((.018, 0, 1.605), .070, .060, .068), k=.05)
    face = lambda p: np.maximum(np.maximum(.030 - p[..., 0] + 1.1 * np.maximum(np.abs(p[..., 2] - 1.645) - .045, 0), np.abs(p[..., 2] - 1.645) - .062), -1)
    ears = join(*(disc((-.012, s * .076, 1.645), "y", .026, .008) for s in (1, -1)), k=0)
    out["head"] = [cut(skull, grow(face, .003)), join(grow(skull, -.005), only(grow(skull, -.001), face), cone((-.008, 0, 1.51), (-.004, 0, 1.58), .043, .040), ears, k=.004), join(only(grow(skull, .0012), lambda p: np.maximum(np.maximum(np.abs(p[..., 2] - 1.652) - .0035, np.abs(p[..., 1]) - .046), -p[..., 0])), *(ring((-.012, s * .084, 1.645), "y", .016, .0022) for s in (1, -1)), k=0)]
    for side, s in (("left", 1), ("right", -1)):
        y, a = s * robot.LEG, s * robot.ARM
        H, K, S, E = robot.HIP, robot.KNEE, robot.SHOULDER, robot.ELBOW
        out[f"{side} hip"] = [cut(disc((0, y + s * .052, H), "y", .060, .012, .008), disc((0, y + s * .066, H), "y", .036, .01)), join(ball((0, y, H), .056), disc((0, y + s * .02, H), "y", .053, .036), disc((0, y + s * .052, H), "y", .033, .009), k=.008), ring((0, y + s * .0625, H), "y", .036, .0028)]
        thigh = join(cone((.004, y, .855), (.010, y, .625), .080, .056, .92), cone((-.022, y, .84), (-.012, y, .66), .058, .046), k=.05)
        thigh = cut(thigh, ball((0, y, H), .064), disc((-.004, y, K), "y", .062, .08), half((0, 0, -1), (0, 0, .905)))
        rail = lambda p, y=y, s=s: np.maximum(np.abs(p[..., 0] - .004) - .0035, np.maximum(np.abs(p[..., 2] - .72) - .075, -s * (p[..., 1] - y)))
        out[f"{side} thigh"] = [cut(thigh, gap((-.45, 0, 1), (.0, 0, .612 + .02)), grow(rail, .003)), join(grow(thigh, -.007), cone((0, y, .88), (0, y, .56), .040, .036), disc((0, y, K), "y", .047, .046), k=.008), only(grow(thigh, -.003), rail)]
        shin = join(cone((.012, y, .435), (.008, y, .165), .050, .034, .95), cone((-.026, y, .385), (-.006, y, .20), .046, .026), k=.05)
        shin = cut(shin, disc((-.004, y, K), "y", .060, .08), half((0, 0, 1), (0, 0, .150)))
        cap = only(join(disc((.004, y, K), "y", .060, .034, .012), ball((.028, y, K - .010), .040, .040, .052), k=.02), half((-1, 0, .25), (.012, 0, K)))
        out[f"{side} shin"] = [join(cut(shin, gap((.5, 0, 1), (0, 0, .235))), cut(cap, disc((0, y, K), "y", .049, .08)), k=.003), join(grow(shin, -.007), cone((-.004, y, K - .03), (0, y, .10), .034, .022), *(disc((0, y + t * .053, K), "y", .040, .007) for t in (1, -1)), disc((0, y, robot.ANKLE), "y", .027, .030), k=.006), ring((0, y + s * .0605, K), "y", .026, .0026)]
        shoe = join(block((.028, y, .038), (.118, .047, .022), .020), cone((-.030, y, .050), (.045, y, .040), .038, .026), k=.03)
        shoe = cut(shoe, disc((0, y, robot.ANKLE + .008), "y", .036, .06), half((0, 0, 1), (0, 0, .019)))
        out[f"{side} foot"] = [cut(shoe, gap((1, 0, .5), (.092, 0, .04), .003)), join(block((.035, y, .012), (.125, .0475, .012), .008), grow(shoe, -.005), disc((0, y, robot.ANKLE - .010), "y", .024, .040), k=.004), only(grow(shoe, .0012), lambda p: np.maximum(np.abs(p[..., 2] - .034) - .0028, p[..., 0] + .055))]
        b = s * .205
        out[f"{side} shoulder"] = [cut(ball((0, b + s * .006, S), .064, .058, .064), disc((0, b - s * .06, S), "y", .08, .030), disc((0, a, S - .03), "z", .046, .06)), join(ball((0, b, S), .052), disc((0, b - s * .02, S), "y", .050, .02), k=.01), only(grow(ball((0, b + s * .006, S), .064, .058, .064), .001), lambda p, b=b, s=s: np.maximum(np.abs(p[..., 1] - (b + s * .004)) - .0028, S + .01 - p[..., 2]))]
        arm = join(cone((.0, a, 1.335), (.002, a, 1.205), .050, .040), cone((-.008, a, 1.31), (-.004, a, 1.22), .044, .036), k=.03)
        arm = cut(arm, disc((0, a, E), "y", .050, .08))
        out[f"{side} upper arm"] = [cut(arm, gap((0, 0, 1), (0, 0, 1.262))), join(grow(arm, -.006), cone((0, a, 1.39), (0, a, 1.17), .036, .030), disc((0, a, E), "y", .037, .034), k=.006), only(grow(arm, -.001), gap((0, 0, 1), (0, 0, 1.262), .0022))]
        fore = join(cone((.004, a, 1.060), (.0, a, .925), .045, .031, .95), cone((-.012, a, 1.045), (-.004, a, .96), .036, .028), k=.03)
        fore = cut(fore, disc((0, a, E), "y", .047, .08), half((0, 0, 1), (0, 0, .910)))
        out[f"{side} forearm"] = [cut(fore, gap((.4, 0, 1), (0, 0, .955), .0035)), join(grow(fore, -.006), cone((0, a, 1.10), (0, a, .89), .028, .021), *(disc((0, a + t * .040, E), "y", .031, .006) for t in (1, -1)), k=.005), ring((0, a + s * .0465, E), "y", .020, .0024)]
        finger = [cone((x, a, .790 - .004 * i), (x * 1.08 + .002, a - s * .010, .752 - .004 * i), .0098, .0092) for i, x in enumerate((.029, .0095, -.010, -.0285))] + [cone((x * 1.08 + .002, a - s * .010, .750 - .004 * i), (x * 1.06 + .003, a - s * .026, .722 - .005 * i), .0088, .0074) for i, x in enumerate((.029, .0095, -.010, -.0285))]
        thumb = [cone((.030, a - s * .004, .835), (.052, a - s * .016, .802), .0125, .0100), cone((.052, a - s * .016, .800), (.054, a - s * .028, .770), .0095, .0080)]
        palm = join(block((0, a, .828), (.038, .0165, .036), .014), disc((0, a, .866), "z", .024, .012), k=.012)
        out[f"{side} hand"] = [only(grow(block((0, a, .826), (.036, .0165, .032), .012), .003), half((0, -s, 0), (0, a + s * .006, 0))), join(palm, join(*finger, *thumb, k=.002), k=.006), None]
    return out

def net(f, lo, hi, step):
    """Vertices on the surface f = 0, their normals, and triangles."""
    n = np.ceil((hi - lo) / step).astype(int) + 1; g = np.stack(np.meshgrid(*(lo[i] + step * np.arange(n[i]) for i in range(3)), indexing="ij"), -1); v = f(g); inside = v < 0
    total = np.zeros(tuple(n - 1) + (3,)); count = np.zeros(tuple(n - 1)); faces = []
    for ax in range(3):
        a = [slice(None)] * 3; b = [slice(None)] * 3; a[ax], b[ax] = slice(None, -1), slice(1, None); va, vb = v[tuple(a)], v[tuple(b)]
        i = np.argwhere(inside[tuple(a)] != inside[tuple(b)]); x, z = va[tuple(i.T)], vb[tuple(i.T)]; p = g[tuple(i.T)].copy(); p[:, ax] += step * x / (x - z)
        u, w = (ax + 1) % 3, (ax + 2) % 3; four = []
        for du, dw in ((0, 0), (1, 0), (1, 1), (0, 1)):
            c = i.copy(); c[:, u] -= du; c[:, w] -= dw; four.append(c); np.add.at(total, tuple(c.T), p); np.add.at(count, tuple(c.T), 1)
        q = np.stack(four, 1); q[x > 0] = q[x > 0][:, ::-1]; faces.append(q)
    cells = np.argwhere(count > 0); index = np.full(count.shape, -1); index[tuple(cells.T)] = np.arange(len(cells)); P = total[tuple(cells.T)] / count[tuple(cells.T)][:, None]
    def slope(p, e=1e-3): return np.stack([f(p + e * d) - f(p - e * d) for d in np.eye(3)], -1) / (2 * e)
    for _ in range(4):
        G = slope(P); d = f(P)[:, None] * G / np.maximum((G * G).sum(-1, keepdims=True), .05); P = P - np.clip(d, -step / 2, step / 2)
    q = index[tuple(np.concatenate(faces).reshape(-1, 3).T)].reshape(-1, 4)
    for _ in range(6):  # spreads the points evenly along the surface, so that no edge looks like a saw
        s = np.zeros_like(P); k = np.zeros(len(P))
        for i in range(4): np.add.at(s, q[:, i], P[q[:, i - 1]] + P[q[:, i - 3]]); np.add.at(k, q[:, i], 2)
        P = P + .5 * (s / k[:, None] - P); G = slope(P); P = P - np.clip(f(P)[:, None] * G / np.maximum((G * G).sum(-1, keepdims=True), .05), -step / 4, step / 4)
    G = slope(P); N = G / np.maximum(L(G, axis=-1, keepdims=True), 1e-9)
    t = np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]]); m = np.cross(P[t[:, 1]] - P[t[:, 0]], P[t[:, 2]] - P[t[:, 0]]); t = t[L(m, axis=1) > 1e-10]
    m = np.cross(P[t[:, 1]] - P[t[:, 0]], P[t[:, 2]] - P[t[:, 0]]); wrong = (m * N[t].sum(1)).sum(1) < 0
    if wrong.mean() > .5: t = t[:, ::-1]
    return P, N, t

def write(file, pieces):
    """One mesh in Ogre's own format, version 1.100. pieces: (material, vertices, normals, triangles)."""
    chunk = lambda i, b: struct.pack("<HI", i, len(b) + 6) + b; V = []; sub = b""; first = 0; wide = sum(len(x[1]) for x in pieces) > 65535
    for name, p, n, t in pieces:
        V.append(np.hstack([p, n])); t = t + first; first += len(p)
        sub += chunk(0x4000, name.encode() + b"\n\x01" + struct.pack("<I?", t.size, wide) + t.astype("<u4" if wide else "<u2").tobytes() + chunk(0x4010, struct.pack("<H", 4)))
    V = np.vstack(V).astype("<f4"); p = V[:, :3]
    shape = chunk(0x5100, chunk(0x5110, struct.pack("<5H", 0, 2, 1, 0, 0)) + chunk(0x5110, struct.pack("<5H", 0, 2, 4, 12, 0))) + chunk(0x5200, struct.pack("<2H", 0, 24) + chunk(0x5210, V.tobytes()))
    size = chunk(0x9000, struct.pack("<7f", *p.min(0), *p.max(0), L(p, axis=1).max()))
    Path(file).write_bytes(struct.pack("<H", 0x1000) + b"[MeshSerializer_v1.100]\n" + chunk(0x3000, b"\0" + chunk(0x5000, struct.pack("<I", len(V)) + shape) + sub + size))
    return len(V), sum(len(x[3]) for x in pieces)

MATERIALS = "HumanoidShell", "HumanoidMechanism", "HumanoidLight"

def make(job):
    name, folder, step = job; layers = parts()[name]; c = np.array([dict((p["name"], p["pose"]) for _, p in robot.PARTS)[name][k] for k in "xyz"]); pieces = []
    for material, f in zip(MATERIALS, layers):
        if f is None: continue
        near = np.stack(np.meshgrid(*(c[i] + np.arange(-.30, .301, .01) for i in range(3)), indexing="ij"), -1); near = near[f(near) < .01]  # where it is, roughly
        fine = step * (.8 if material == MATERIALS[2] or "hand" in name else 1); p, n, t = net(f, near.min(0) - .012, near.max(0) + .012, fine); 
        if material == MATERIALS[1] and layers[0]:  # what the shell hides is left out
            hidden = layers[0](p) < -.003; t = t[~hidden[t].all(1)]; use = np.unique(t); new = np.zeros(len(p), int); new[use] = np.arange(len(use)); p, n, t = p[use], n[use], new[t]
        pieces.append((material, p - c, n, t))
    return (name,) + write(Path(folder) / f"Humanoid_{name.title().replace(' ', '')}.mesh", pieces)

if __name__ == "__main__":
    from multiprocessing import Pool
    folder = Path(sys.argv[1]); step = float(sys.argv[2]) if len(sys.argv) > 2 else .0042
    with Pool(4) as pool: done = pool.map(make, [(p["name"], folder, step) for _, p in robot.PARTS], 1)
    for d in done: print("%-18s %6d vertices %6d triangles" % d)
    print("in all", sum(d[1] for d in done), "vertices,", sum(f.stat().st_size for f in folder.glob("Humanoid_*.mesh")) // 1000, "kB")
