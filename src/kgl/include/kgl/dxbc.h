#pragma once

// A compiled Direct3D shader as the original ships it: a DXBC container —
// every `system/shaders/win/*.fxo` (Shader Model 4.1) and the shaders
// embedded in acs.exe (Shader Model 4.0, YEBIS's). kgl's KGLShader
// (acs.exe, KGLShader::loadShaderBinary 0x14001f0c0) hands the blob to
// D3D11 and reflects it with D3DReflect (KGLShader::reflectVars
// 0x14001f5f0); this reads the same blob ourselves: the container, the
// reflection (RDEF), the signatures (ISGN, OSGN) and the program (SHDR,
// SHEX) decoded to instructions. The format is Microsoft's published
// tokenized program format for Shader Model 4; docs/functions/kgl.md.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace oac::kgl::dxbc {

enum class ProgramType { Pixel = 0, Vertex = 1, Geometry = 2, Hull = 3, Domain = 4, Compute = 5 };

// RDEF: one constant buffer's variables, its bindings.
struct Variable {
    std::string name;
    std::uint32_t offset = 0; // bytes into the buffer
    std::uint32_t size = 0;   // bytes
    std::uint32_t flags = 0;  // D3D_SVF_USED = 2
};

struct ConstantBuffer {
    std::string name;
    std::uint32_t size = 0; // bytes
    std::uint32_t type = 0; // D3D_CT_CBUFFER 0, TBUFFER 1, ...
    std::vector<Variable> variables;
};

// D3D_SHADER_INPUT_TYPE: 0 cbuffer, 1 tbuffer, 2 texture, 3 sampler.
struct Binding {
    std::string name;
    std::uint32_t type = 0;
    std::uint32_t returnType = 0;
    std::uint32_t dimension = 0; // D3D_SRV_DIMENSION
    std::uint32_t samples = 0;
    std::uint32_t bindPoint = 0;
    std::uint32_t bindCount = 0;
    std::uint32_t flags = 0;
};

struct Reflection {
    std::vector<ConstantBuffer> constantBuffers;
    std::vector<Binding> bindings;
    std::uint32_t target = 0; // the version word (major/minor, program type)
    std::string creator;
};

// ISGN / OSGN: one signature element.
struct SignatureElement {
    std::string semanticName;
    std::uint32_t semanticIndex = 0;
    std::uint32_t systemValue = 0;   // D3D_NAME
    std::uint32_t componentType = 0; // 1 uint32, 2 sint32, 3 float32
    std::uint32_t reg = 0;
    std::uint8_t mask = 0;
    std::uint8_t rwMask = 0;
};

// One operand of an instruction or declaration.
struct Operand {
    // D3D10_SB_OPERAND_TYPE: 0 temp, 1 input, 2 output, 3 indexable temp,
    // 4 immediate32, 5 immediate64, 6 sampler, 7 resource, 8 constant
    // buffer, 9 immediate constant buffer, 10 label, 11 input primitive id,
    // 12 output depth, 13 null, …
    std::uint32_t type = 0;
    std::uint32_t numComponents = 0; // 0, 1 or 4
    // For four components: 0 mask, 1 swizzle, 2 select one.
    std::uint32_t selectionMode = 0;
    std::uint8_t mask = 0xf;
    std::uint8_t swizzle[4] = {0, 1, 2, 3};
    // The modifier from an extended operand token: 0 none, 1 neg, 2 abs, 3 -abs.
    std::uint32_t modifier = 0;
    // Up to three indices: an immediate, optionally plus a relative operand.
    struct Index {
        std::int64_t imm = 0;
        std::vector<Operand> relative; // zero or one operand
    };
    std::vector<Index> indices;
    std::uint32_t imm32[4] = {0, 0, 0, 0}; // immediate values (type 4)
};

// One instruction or declaration of the program.
struct Instruction {
    std::uint32_t opcode = 0;     // D3D10_SB_OPCODE_TYPE
    std::uint32_t controls = 0;   // the opcode token's bits 11..23
    bool saturate = false;        // bit 13 for arithmetic instructions
    bool testNonZero = false;     // bit 18 for conditionals
    // Extended opcode tokens: sample offsets (type 1), resource dimension
    // (type 2), return type (type 3).
    std::int8_t offset[3] = {0, 0, 0};
    std::vector<Operand> operands;
    // Declaration payloads.
    std::uint32_t declValue = 0;      // dcl_temps count, dcl_*_siv name, dcl_resource return type…
    std::vector<std::uint32_t> data;  // customdata (the immediate constant buffer)
};

struct Program {
    ProgramType type = ProgramType::Pixel;
    std::uint32_t major = 0, minor = 0;
    std::vector<Instruction> instructions;
};

struct Shader {
    std::optional<Reflection> reflection;
    std::vector<SignatureElement> inputs;
    std::vector<SignatureElement> outputs;
    Program program;
};

// Parses a whole container; nullopt and a message when anything does not
// read exactly to its length.
std::optional<Shader> parse(const std::uint8_t* data, std::size_t size, std::string* error = nullptr);

// The name of an opcode (D3D10_SB_OPCODE_TYPE), e.g. "mad".
const char* opcodeName(std::uint32_t opcode);

// D3D10_SB opcodes the translator handles by name.
namespace op {
enum : std::uint32_t {
    Add = 0, And = 1, Break = 2, Breakc = 3, Continue = 7, Continuec = 8, DerivRtx = 11, DerivRty = 12, Discard = 13,
    Div = 14, Dp2 = 15, Dp3 = 16, Dp4 = 17, Else = 18, EndIf = 21, EndLoop = 22, Eq = 24, Exp = 25, Frc = 26, Ftoi = 27,
    Ftou = 28, Ge = 29, Iadd = 30, If = 31, Ieq = 32, Ige = 33, Ilt = 34, Imad = 35, Imax = 36, Imin = 37, Imul = 38,
    Ine = 39, Ineg = 40, Ishl = 41, Ishr = 42, Itof = 43, Ld = 45, LdMs = 46, Log = 47, Loop = 48, Lt = 49, Mad = 50,
    Min = 51, Max = 52, CustomData = 53, Mov = 54, Movc = 55, Mul = 56, Ne = 57, Nop = 58, Not = 59, Or = 60,
    ResInfo = 61, Ret = 62, Retc = 63, RoundNe = 64, RoundNi = 65, RoundPi = 66, RoundZ = 67, Rsq = 68, Sample = 69,
    SampleC = 70, SampleCLz = 71, SampleL = 72, SampleD = 73, SampleB = 74, Sqrt = 75, Sincos = 77, Udiv = 78, Ult = 79,
    Uge = 80, Umul = 81, Umad = 82, Umax = 83, Umin = 84, Ushr = 85, Utof = 86, Xor = 87, DclResource = 88,
    DclConstantBuffer = 89, DclSampler = 90, DclIndexRange = 91, DclInput = 95, DclInputSgv = 96, DclInputSiv = 97,
    DclInputPs = 98, DclInputPsSgv = 99, DclInputPsSiv = 100, DclOutput = 101, DclOutputSgv = 102, DclOutputSiv = 103,
    DclTemps = 104, DclIndexableTemp = 105, DclGlobalFlags = 106,
};
} // namespace op

} // namespace oac::kgl::dxbc
