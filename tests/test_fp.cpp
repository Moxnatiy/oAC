// The build must not contract a*b+c into one fused multiply-add (CLAUDE.md
// rule 14): the original rounds the product and the sum separately (scalar
// SSE). The inputs are chosen so the two answers differ in the last bit; they
// come in through volatile so the compiler cannot fold them.

#include "check.h"
#include "core/platform.h"

#include <cmath>

int main() {
    volatile float va = 1.0f + 0x1p-12f;
    volatile float vb = 1.0f + 0x1p-12f;
    volatile float vc = -(1.0f + 0x1p-11f);
    const float a = va, b = vb, c = vc;

    // a*b = 1 + 2^-11 + 2^-24 exactly: half an ulp above 1 + 2^-11, which
    // rounds (to even) down to 1 + 2^-11, so the separate sum is 0. Fused, the
    // sum keeps the 2^-24.
    const float separate = a * b + c;
    const float fused = std::fma(a, b, c);

    CHECK(separate == 0.0f);
    CHECK(fused == 0x1p-24f);
    return CHECK_RESULT();
}
