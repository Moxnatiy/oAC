#pragma once

// The SSE approximation instructions RCPPS and RSQRTPS, one lane, as the
// machine running the original computes them. They are not IEEE operations:
// each CPU (and Rosetta 2, which runs acs.exe in the CrossOver bottle — the
// reference, CLAUDE.md rule 14) has its own table. Ours is the bottle's,
// measured over every input by tools/rcp_probe (rcp_probe.exe, checked and
// turned into tables by rcp_table.py): the result depends on the input's sign,
// exponent and top 12 mantissa bits only.
//
// acs.exe uses RCPPS in _dLDLTRemove (0x14034c6bc, 0x14034c6ea).

#include <cstdint>

namespace oac::sse {

float rcpps(float x);
float rsqrtps(float x);

} // namespace oac::sse

// For ODE's C++ sources, which do not include OpenAsetto's headers.
extern "C" float oac_sse_rcpps(float x);
