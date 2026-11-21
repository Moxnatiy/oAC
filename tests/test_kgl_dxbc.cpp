// kgl/dxbc.h and kgl/msl.h on a synthetic Shader Model 4 pixel program made
// here token by token (the format: docs/functions/kgl.md, "The shaders"):
//   dcl_input_ps linear v0.xyzw; dcl_output o0.xyzw;
//   mov o0.xyzw, v0.wzyx; add_sat o0.x, v0.x, l(0.5); ret
// The whole install's 2793 shaders are the larger check (tools/dxbc_msl).

#include "check.h"
#include "kgl/dxbc.h"
#include "kgl/msl.h"

#include <cstring>
#include <string>
#include <vector>

using namespace oac::kgl;

namespace {

void put(std::vector<std::uint8_t>& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

} // namespace

int main() {
    // The program tokens.
    const std::uint32_t v0Mask = 2u | (0xfu << 4) | (1u << 12) | (1u << 20);                 // v0.xyzw (mask)
    const std::uint32_t o0Mask = 2u | (0xfu << 4) | (2u << 12) | (1u << 20);                 // o0.xyzw
    const std::uint32_t o0x = 2u | (0x1u << 4) | (2u << 12) | (1u << 20);                    // o0.x
    const std::uint32_t v0wzyx = 2u | (1u << 2) | (0x1bu << 4) | (1u << 12) | (1u << 20);  // v0.wzyx
    const std::uint32_t v0x = 2u | (2u << 2) | (0u << 4) | (1u << 12) | (1u << 20);         // v0.x (select one)
    const std::uint32_t imm1 = 1u | (4u << 12);                                               // l(…), one component
    std::vector<std::uint32_t> program = {
        0x00000040u, 0,                                         // ps_4_0, the length (filled below)
        98u | (2u << 11) | (3u << 24), v0Mask, 0,               // dcl_input_ps linear v0
        101u | (3u << 24), o0Mask, 0,                           // dcl_output o0
        54u | (5u << 24), o0Mask, 0, v0wzyx, 0,                 // mov o0.xyzw, v0.wzyx
        0u | (1u << 13) | (7u << 24), o0x, 0, v0x, 0, imm1, 0x3f000000u, // add_sat o0.x, v0.x, l(0.5)
        62u | (1u << 24),                                       // ret
    };
    program[1] = static_cast<std::uint32_t>(program.size());

    // The container: header, one chunk offset, the SHDR chunk.
    std::vector<std::uint8_t> blob = {'D', 'X', 'B', 'C'};
    for (int i = 0; i < 16; ++i) blob.push_back(0); // checksum
    put(blob, 1);
    const std::uint32_t chunkAt = 36;
    const std::uint32_t total = chunkAt + 8 + static_cast<std::uint32_t>(program.size() * 4);
    put(blob, total);
    put(blob, 1);
    put(blob, chunkAt);
    blob.insert(blob.end(), {'S', 'H', 'D', 'R'});
    put(blob, static_cast<std::uint32_t>(program.size() * 4));
    for (std::uint32_t w : program) put(blob, w);

    std::string why;
    const auto shader = dxbc::parse(blob.data(), blob.size(), &why);
    CHECK(shader.has_value());
    if (!shader) {
        std::printf("%s\n", why.c_str());
        return CHECK_RESULT();
    }
    CHECK(shader->program.type == dxbc::ProgramType::Pixel && shader->program.major == 4);
    CHECK(shader->program.instructions.size() == 5);
    const dxbc::Instruction& mov = shader->program.instructions[2];
    CHECK(mov.opcode == dxbc::op::Mov && mov.operands.size() == 2);
    CHECK(mov.operands[1].swizzle[0] == 3 && mov.operands[1].swizzle[3] == 0);
    const dxbc::Instruction& add = shader->program.instructions[3];
    CHECK(add.opcode == dxbc::op::Add && add.saturate && add.operands[2].imm32[0] == 0x3f000000u);

    // A truncated container is refused.
    CHECK(!dxbc::parse(blob.data(), blob.size() - 8));

    const auto t = msl::translate(*shader, &why);
    CHECK(t.has_value());
    if (t) {
        CHECK(t->entry == "oac_ps");
        CHECK(t->source.find("out.o0.xyzw = in.v0.wzyx;") != std::string::npos);
        CHECK(t->source.find("out.o0.x = saturate((in.v0.x + as_type<float>(0x3f000000u)));") != std::string::npos);
        CHECK(t->source.find("return out;") != std::string::npos);
    }
    return CHECK_RESULT();
}
