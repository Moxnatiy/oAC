# kml — the maths library (`kml.lib`: InterpolatingSpline.obj, Spline.obj, …)

## `Spline` and `InterpolatingSpline` — read 2026-11-23

From the disassembly (`ghidra_projects/decomp/spline.asm`); every float
expression below is grouped as the instructions compute it.

**Layouts** (acs.pdb). `SplinePoint` (0x14): `vec3f point` 0x0, `float
pointLength` 0xc, `int tag` 0x10. `Spline` (0x28): vtable, `vector<SplinePoint>
points` 0x8, `float m_length` 0x20, `bool m_closed` 0x24.
`InterpolatingSpline` (0x70): Spline, `grid` 0x28 (vector of vector of
GridElement), `GridData* gridData` 0x40, `CubicSpline<float, vec3f>
cubicSpline` 0x48, `bool isSplineReady` 0x68, `eAISplineInterpolationMode
interpolationMode` 0x6c. The ctor (0x1401eecd0): empty, not ready,
**interpolationMode = eCatmulRom (2)**, no grid. Modes: eLinear 0, eBezier 1,
eCatmulRom 2, eBSpline 3, eNThBezier 4, eCubicSpline 5 (the jump table of
splineToWorld 0x1401f3a5a); only Catmull-Rom is read.

**`Spline::addPoint(p, tag)`** (0x1401ed660): no points → `m_length = 0`;
else `m_length = d + m_length` with `d` the distance from the last point:
`(dy² + dx²) + dz²` (d = p − last), `SQRTSS` unless it is 0 (UCOMISS JZ: a
NaN too → 0). The point is pushed with `pointLength = m_length` and the
tag. `InterpolatingSpline::addPoint` (0x1401ef700) clears isSplineReady
first. `addSplinePoint` (0x1401ed720 / 0x1401ef710) pushes the SplinePoint
as it is.

**`Spline::length`** (0x1401ee3a0): 0 when there are no points, else
`m_length`. **`pointsCount`** (0x1401ee880): the vector's size.
**`pointAt(i)`** (0x1401ee820): the point, (0, 0, 0) when `i ≥ count`.

**`Spline::isClosed`** (0x1401ee310): fewer than 2 points → false; else
`d² = (dy² + dx²) + dz²` of last − first; `d² == 0` → true; else `SQRTSS`,
**`d > 75`** (0x1404afedc, COMISS JA) → false, else true (a NaN: true).

**`Spline::boundInsideSpline(x)`** (0x1401ed860): `x < 0` (or NaN, COMISS
JC) → 0; `n = (float)(int64)(count − 1)` (CVTSI2SS, + 2⁶⁴ 0x1404af070 when
negative); `x > n` → n; else x.

**`Spline::wrapIndex(i)`** (0x1401eead0): not closed →
`(int)boundInsideSpline((float)i)` (CVTDQ2PS, CVTTSS2SI); closed: `i < 0` →
`count + i`; `i ≥ count` → `i − count`; else i.

**`InterpolatingSpline::getNormalizedPosition(i)`** (0x1401f2d80): no points
→ 0; `length() == 0` (UCOMISS JZ, NaN too) → 0; else `points[i].pointLength
/ length()`.

**`getLastIndexFromNorm(t, float* frac)`** (0x1401f2b90): no points → 0.
`L = length()·t`; `idx = (int64)((float)(int64)(count − 1) · t)`
(CVTTSS2SI, low 32 bits), `j = idx + 1`. Loop:
* `(uint32)idx ≥ count − 1` (unsigned, so −1 too): not closed → return idx
  (frac untouched); closed → `d` = |first − last| (`(dx² + dy²) + dz²` of
  first − last, 0 → 0 else SQRTSS), `*frac = (L − points[count−1]
  .pointLength) / d` when frac is given; return idx;
* `pl = points[idx].pointLength`; `pl > L` → idx−−, j−−, again;
* `L < points[j].pointLength` (or unordered, COMISS JC) → `*frac = (L −
  pl) / (points[idx+1].pointLength − pl)` when given; return idx;
* `pl ≥ L` → idx−−, j−−; else idx++, j++; again.

**`InterpolatingSpline::splineToWorld(t)`** (0x1401f3a20): `t > 1` → t = 1
and interpolate; else `t < 0`, or `t == 0`, or NaN → the first point when
there is one (none: interpolate with t = 0); else interpolate. By
interpolationMode: Catmull-Rom 2 → `calculateCatmullRom`; a mode above 5 →
(0, 0, 0).

**`calculateCatmullRom(t)`** (0x1401efde0): fewer than 4 points → (0, 0,
0). `i = getLastIndexFromNorm(t, &frac)` (frac not used), `i0 =
wrapIndex(i − 1)`, `i2 = wrapIndex(i + 1)`, `i3 = wrapIndex(i + 2)`; `n1 =
getNormalizedPosition(i)`, `n2 = getNormalizedPosition(i2)`; `d = n2 − n1`;
when `!(d ≥ 0)`: `d = (n2 + 1) − n1`; `d ≤ 0` or NaN → the **last** point.
Else `u = (t − n1) / d`, `p3 = u·(u·u)`, `p2 = u·u` (std::pow's binary
exponentiation), and with `h = 0.5` (0x1414196ec):
* `w3 = p3 − p2` (point i3), `w2 = (p2·4 − p3·3) + u` (i2; 4 0x1404a6868, 3
  0x1414196f8), `w1 = (p3·3 − p2·5) + 2` (i; 5 0x141419708, 2 0x1404a6864),
  `w0 = (p2·2 − p3) − u` (i0);
* each term `(P·h)·w` per coordinate; the result `t3 + (t2 + (t0 + t1))`.

**`computeSplineLength`** (0x1401f1db0), called by `AISpline::loadFast`
after loading: nothing when there are no points; `total = 0`; when there
are 2 or more points, for `i = 1 … count − 1`: `a = wrapIndex(i − 2)`, `P1
= points[i − 1]`, `b = wrapIndex(i)`, `c = wrapIndex(i + 1)`, `prev =
points[i − 1].point`, `seg = 0`; for `t = 0; t ≤ 1; t += 0.001`
(0x1404abae0, float): the Catmull-Rom point of (a, i − 1, b, c) at t (the
same weights, terms and sum as above, u = t), `seg += √((dy² + dx²) +
dz²)` (0 → 0) from prev, prev = the point. Then `total = seg + total`,
`points[b].pointLength = total`. Then `m_closed = isClosed()`; when closed,
the segment from the last point to the first: `i = count − 1`, P0 =
`wrapIndex(i − 1)`, P1 = i, P2 = `wrapIndex(i + 1)`, P3 = `wrapIndex(i +
2)`, prev = points[i], the same t loop but **`total = total + d` at every
step**. Last `m_length = total`. `points[0].pointLength` is not touched.

Ported: `core/spline.h` (Spline, InterpolatingSpline with Catmull-Rom).
Not read: the other interpolation modes, the grid (`buildGrid`, `loadGrid`,
`saveGrid`, `closestPointIndexGrid`), `getPointSmooth`,
`getSplineDirection`, `closestPointIndex*`, `loadFromCSV`, `reverse`,
`applyMatrix`, `CubicSpline`.

### `InterpolatingSpline::worldToSpline(p, index)` (0x1401f3bf0) — read 2026-11-23, not ported

Decompilation `ghidra_projects/decomp/w2s.c`, disassembly `w2s.asm` (the
grouping is to be taken from there when ported). index −1: 0 for an empty
spline, else `closestPointIndexGrid(p)` when a grid exists, else
`Spline::closestPointIndex(p)`. The normalised positions of the points
`wrapIndex(index − 1)`, `index`, `index + 1` (each the point's +0xc
length / `Spline::length()`, 0 for an empty or zero-length spline): a, m,
b. The distances from p to `splineToWorld(a)` and `splineToWorld(b)`
(square root only when non-zero). The nearer side (b when |b| ≤ |a|) sets
the span — `b − m` (+1 when negative), or `a − m` mirrored to `−(1 − (a −
m))` when positive — then **10 halvings** from u = 0.5 with step 0.25: the
two candidates `(u ∓ step)·span + m` (wrapped into [0, 1] by ±1 on a closed
spline — `1.0f`, `−1.0f` — or `boundInsideSpline` on an open one), each to
world and measured against p, u moves to the nearer one, step · 0.5f. The
result `span·u + m`, wrapped the same way. Used by `Track::addTimeLine`
(the sector positions) and, by its name, the spline locator — the next
pass, with `SplineLocator` and the page's `normalizedCarPosition`.
