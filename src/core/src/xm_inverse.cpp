#include "core/xm_inverse.h"

namespace oac::core {

namespace {

// One XMM register.
struct V {
    float f[4];
};

// SHUFPS dst, src, imm: lanes 0, 1 from dst, lanes 2, 3 from src.
V shuf(const V& a, const V& b, int imm) {
    return {{a.f[imm & 3], a.f[(imm >> 2) & 3], b.f[(imm >> 4) & 3], b.f[(imm >> 6) & 3]}};
}
V mul(const V& a, const V& b) { return {{a.f[0] * b.f[0], a.f[1] * b.f[1], a.f[2] * b.f[2], a.f[3] * b.f[3]}}; }
V sub(const V& a, const V& b) { return {{a.f[0] - b.f[0], a.f[1] - b.f[1], a.f[2] - b.f[2], a.f[3] - b.f[3]}}; }
V add(const V& a, const V& b) { return {{a.f[0] + b.f[0], a.f[1] + b.f[1], a.f[2] + b.f[2], a.f[3] + b.f[3]}}; }
V div(const V& a, const V& b) { return {{a.f[0] / b.f[0], a.f[1] / b.f[1], a.f[2] / b.f[2], a.f[3] / b.f[3]}}; }

V row(const mat44f& m, int i) {
    const float* p = &m.M11 + i * 4;
    return {{p[0], p[1], p[2], p[3]}};
}

} // namespace

// Register for register, 0x14006c2c5..0x14006c534.
mat44f xmMatrixInverse(const mat44f& m, float* determinant) {
    V x0 = row(m, 0), x1 = row(m, 1), x2 = row(m, 2), x3 = row(m, 3);
    V x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14;
    // The transpose.
    x13 = shuf(x0, x1, 0xee);
    x12 = shuf(x0, x1, 0x44);
    x1 = shuf(x2, x3, 0x44);
    x2 = shuf(x2, x3, 0xee);
    x11 = x13;
    x14 = x12;
    x12 = shuf(x12, x1, 0xdd);
    x14 = shuf(x14, x1, 0x88);
    x11 = shuf(x11, x2, 0x88);
    x13 = shuf(x13, x2, 0xdd);
    // The 2×2 products.
    x1 = shuf(x11, x11, 0xee);
    x10 = shuf(x12, x12, 0xee);
    x5 = x12;
    x0 = shuf(x13, x13, 0x50);
    x9 = shuf(x13, x13, 0xee);
    x4 = shuf(x13, x12, 0xdd);
    x1 = mul(x1, x0);
    x5 = shuf(x5, x12, 0x49);
    x0 = shuf(x11, x11, 0x50);
    x9 = mul(x9, x0);
    x0 = shuf(x12, x12, 0x50);
    x9 = sub(x9, x1);
    x1 = shuf(x14, x14, 0xee);
    x1 = mul(x1, x0);
    x7 = x9;
    x2 = x9;
    x0 = shuf(x14, x14, 0x50);
    x10 = mul(x10, x0);
    x0 = shuf(x13, x12, 0x88);
    x10 = sub(x10, x1);
    x1 = shuf(x11, x14, 0xdd);
    x1 = mul(x1, x0);
    x8 = x10;
    x3 = x10;
    x0 = shuf(x11, x14, 0x88);
    x4 = mul(x4, x0);
    x4 = sub(x4, x1);
    x1 = shuf(x12, x12, 0x9e);
    x7 = shuf(x7, x4, 0x5d);
    x8 = shuf(x8, x4, 0xfd);
    x2 = shuf(x2, x4, 0x04);
    x0 = x7;
    x6 = x8;
    x0 = shuf(x0, x9, 0x32);
    x7 = shuf(x7, x9, 0x99);
    x6 = shuf(x6, x10, 0x32);
    x5 = mul(x5, x0);
    x8 = shuf(x8, x10, 0x99);
    x3 = shuf(x3, x4, 0xa4);
    x0 = shuf(x14, x14, 0x12);
    x7 = mul(x7, x0);
    x0 = shuf(x13, x13, 0x49);
    x6 = mul(x6, x0);
    x0 = shuf(x11, x11, 0x12);
    x8 = mul(x8, x0);
    x0 = shuf(x9, x2, 0x93);
    x1 = mul(x1, x0);
    x5 = sub(x5, x1);
    x1 = shuf(x14, x14, 0x7b);
    x0 = shuf(x9, x2, 0x26);
    x12 = shuf(x12, x12, 0x33);
    x1 = mul(x1, x0);
    x0 = shuf(x13, x13, 0x9e);
    x13 = shuf(x13, x13, 0x33);
    x7 = sub(x7, x1);
    x1 = shuf(x10, x3, 0x93);
    x2 = x7;
    x1 = mul(x1, x0);
    x0 = shuf(x11, x11, 0x7b);
    x11 = shuf(x11, x11, 0x8d);
    x6 = sub(x6, x1);
    x1 = shuf(x10, x3, 0x26);
    x1 = mul(x1, x0);
    x0 = shuf(x9, x4, 0x4a);
    x9 = shuf(x9, x4, 0x4c);
    x8 = sub(x8, x1);
    x1 = shuf(x10, x4, 0xea);
    x0 = shuf(x0, x0, 0x2c);
    x10 = shuf(x10, x4, 0xec);
    x4 = x6;
    x12 = mul(x12, x0);
    x1 = shuf(x1, x1, 0x2c);
    x9 = shuf(x9, x9, 0x93);
    x0 = shuf(x14, x14, 0x8d);
    x13 = mul(x13, x1);
    x10 = shuf(x10, x10, 0x93);
    x1 = x5;
    x5 = sub(x5, x12);
    x1 = add(x1, x12);
    x4 = add(x4, x13);
    x6 = sub(x6, x13);
    x0 = mul(x0, x9);
    x1 = shuf(x1, x5, 0xd8);
    x10 = mul(x10, x11);
    x5 = x8;
    x2 = sub(x2, x0);
    x7 = add(x7, x0);
    x5 = sub(x5, x10);
    x0 = x14;
    x1 = shuf(x1, x1, 0xd8);
    x2 = shuf(x2, x7, 0xd8);
    x4 = shuf(x4, x6, 0xd8);
    x8 = add(x8, x10);
    x0 = mul(x0, x1);
    x5 = shuf(x5, x8, 0xd8);
    x2 = shuf(x2, x2, 0xd8);
    x14 = shuf(x14, x0, 0x40);
    x4 = shuf(x4, x4, 0xd8);
    x5 = shuf(x5, x5, 0xd8);
    // The determinant, splatted.
    x14 = add(x14, x0);
    x0 = shuf(x0, x14, 0x30);
    x0 = add(x0, x14);
    x0 = shuf(x0, x0, 0xaa);
    if (determinant != nullptr) *determinant = x0.f[0];
    // 1/det (DIVPS) times each row.
    x3 = div(V{{1.0f, 1.0f, 1.0f, 1.0f}}, x0);
    const V r0 = mul(x3, x1), r1 = mul(x3, x2), r2 = mul(x3, x4), r3 = mul(x3, x5);
    mat44f out;
    float* o = &out.M11;
    for (int k = 0; k < 4; ++k) {
        o[k] = r0.f[k];
        o[4 + k] = r1.f[k];
        o[8 + k] = r2.f[k];
        o[12 + k] = r3.f[k];
    }
    return out;
}

} // namespace oac::core
