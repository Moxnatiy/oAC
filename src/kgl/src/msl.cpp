#include "kgl/msl.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>

namespace oac::kgl::msl {
namespace {

using dxbc::Instruction;
using dxbc::Operand;
namespace op = dxbc::op;

// D3D10_SB_OPERAND_TYPE values used here.
enum OperandType : std::uint32_t {
    Temp = 0, Input = 1, Output = 2, IndexableTemp = 3, Imm32 = 4, Sampler = 6, Resource = 7, ConstBuffer = 8,
    ImmConstBuffer = 9, OutputDepth = 12, Null = 13,
};

// How a source is read: as floats, signed or unsigned integers. The
// registers hold 32-bit patterns; the program says how each instruction
// reads them, so every register is a float4 and integer reads go through
// as_type (bit-exact).
enum class Kind { Float, Int, Uint };

const char* kindScalar(Kind k) { return k == Kind::Float ? "float" : k == Kind::Int ? "int" : "uint"; }

std::string vecType(Kind k, int n) {
    std::string s = kindScalar(k);
    return n == 1 ? s : s + std::to_string(n);
}

constexpr char kComp[4] = {'x', 'y', 'z', 'w'};

int popcount(std::uint8_t m) { return (m & 1) + ((m >> 1) & 1) + ((m >> 2) & 1) + ((m >> 3) & 1); }

class Translator {
public:
    explicit Translator(const dxbc::Shader& s) : s_(s), pixel_(s.program.type == dxbc::ProgramType::Pixel) {}

    std::optional<Translation> run(std::string* error) {
        if (!collect(error)) return std::nullopt;
        std::ostringstream body;
        indent_ = 1;
        for (const Instruction& ins : s_.program.instructions) {
            if (!emit(ins, body)) {
                if (error) *error = error_.empty() ? std::string("unsupported: ") + dxbc::opcodeName(ins.opcode) : error_;
                return std::nullopt;
            }
        }
        out_.source = header() + body.str() + "}\n";
        return out_;
    }

private:
    // ---- declarations -------------------------------------------------
    struct Resource {
        std::uint32_t dimension = 0;
        std::uint32_t returnType = 5; // float
    };

    bool collect(std::string* error) {
        for (const Instruction& ins : s_.program.instructions) {
            switch (ins.opcode) {
            case op::DclTemps:
                temps_ = ins.declValue;
                break;
            case op::DclConstantBuffer: {
                const Operand& o = ins.operands.at(0);
                if (o.indices.size() < 2) return fail(error, "constant buffer without a size");
                cbuffers_[static_cast<std::uint32_t>(o.indices[0].imm)] = static_cast<std::uint32_t>(o.indices[1].imm);
                break;
            }
            case op::DclResource: {
                Resource r;
                r.dimension = ins.controls & 0x1f;
                r.returnType = ins.declValue & 0xf;
                resources_[static_cast<std::uint32_t>(ins.operands.at(0).indices.at(0).imm)] = r;
                break;
            }
            case op::DclSampler:
                samplerMode_[static_cast<std::uint32_t>(ins.operands.at(0).indices.at(0).imm)] = ins.controls & 0xf;
                break;
            case op::DclInputPs:
            case op::DclInputPsSiv:
            case op::DclInputPsSgv: {
                const std::uint32_t reg = static_cast<std::uint32_t>(ins.operands.at(0).indices.at(0).imm);
                psInterp_[reg] = ins.controls & 0xf;
                if (ins.opcode != op::DclInputPs) psSystem_[reg] = ins.declValue;
                break;
            }
            case op::DclInputSgv:
            case op::DclInputSiv: {
                const std::uint32_t reg = static_cast<std::uint32_t>(ins.operands.at(0).indices.at(0).imm);
                vsSystem_[reg] = ins.declValue;
                break;
            }
            case op::CustomData:
                // Class 3 (bits 11+ of the opcode token): the immediate constant buffer.
                if (ins.controls == 3) icb_ = ins.data;
                break;
            default:
                break;
            }
            // Every (texture, sampler) pair the program samples with.
            for (const Operand& o : ins.operands) (void)o;
            if (ins.opcode == op::Sample || ins.opcode == op::SampleL || ins.opcode == op::SampleB ||
                ins.opcode == op::SampleCLz || ins.opcode == op::SampleC || ins.opcode == op::SampleD) {
                pairOf(static_cast<std::uint32_t>(ins.operands.at(2).indices.at(0).imm),
                       static_cast<std::int32_t>(ins.operands.at(3).indices.at(0).imm));
            } else if (ins.opcode == op::LdMs || ins.opcode == op::Ld) {
                pairOf(static_cast<std::uint32_t>(ins.operands.at(2).indices.at(0).imm), -1);
            } else if (ins.opcode == op::ResInfo) {
                pairOf(static_cast<std::uint32_t>(ins.operands.at(2).indices.at(0).imm), -1);
            }
        }
        if (out_.samplerPairs.size() > 16) return fail(error, "more than 16 texture/sampler pairs");
        prepareInputs();
        std::uint32_t offset = 0;
        for (const auto& [slot, vec4s] : cbuffers_) {
            out_.constantBuffers.push_back({slot, vec4s, offset});
            offset += vec4s * 16;
        }
        out_.uniformBytes = offset;
        return true;
    }

    int pairOf(std::uint32_t texture, std::int32_t sampler) {
        for (std::size_t i = 0; i < out_.samplerPairs.size(); ++i) {
            if (out_.samplerPairs[i].texture == texture && out_.samplerPairs[i].sampler == sampler) return static_cast<int>(i);
        }
        SamplerPair p;
        p.texture = texture;
        p.sampler = sampler;
        const auto it = resources_.find(texture);
        p.dimension = it != resources_.end() ? it->second.dimension : 3;
        out_.samplerPairs.push_back(p);
        return static_cast<int>(out_.samplerPairs.size()) - 1;
    }

    bool fail(std::string* error, const std::string& m) {
        if (error) *error = m;
        return false;
    }

    // Is texture tN sampled with a comparison anywhere? Then it is a depth
    // texture in Metal (sample_compare exists only there).
    bool comparedTexture(std::uint32_t t) const {
        for (const Instruction& ins : s_.program.instructions) {
            if ((ins.opcode == op::SampleCLz || ins.opcode == op::SampleC) && ins.operands.at(2).indices.at(0).imm == t) return true;
        }
        return false;
    }

    std::string textureType(const SamplerPair& p) const {
        const bool depth = p.sampler >= 0 && comparedTexture(p.texture);
        switch (p.dimension) {
        case 2: return "texture1d<float>";
        case 4: return "texture2d_ms<float>";
        case 5: return "texture3d<float>";
        case 6: return depth ? "depthcube<float>" : "texturecube<float>";
        case 8: return depth ? "depth2d_array<float>" : "texture2d_array<float>";
        case 10: return "texturecube_array<float>";
        default: return depth ? "depth2d<float>" : "texture2d<float>";
        }
    }

    // The inputs: which registers hold integers or system values, and the
    // vertex attributes — before the body, which reads them.
    void prepareInputs() {
        if (pixel_) {
            for (const dxbc::SignatureElement& e : s_.inputs) {
                const auto sys = psSystem_.find(e.reg);
                const std::uint32_t sv = sys != psSystem_.end() ? sys->second : e.systemValue;
                if (sv == 9) frontFacingReg_ = static_cast<int>(e.reg);
                else if (sv == 10) sampleIdReg_ = static_cast<int>(e.reg);
                else if (sv == 7) primitiveIdReg_ = static_cast<int>(e.reg);
                else if (sv != 1 && e.componentType != 3) intInputs_.insert(e.reg);
            }
            return;
        }
        std::vector<dxbc::SignatureElement> sorted = s_.inputs;
        std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.reg < b.reg; });
        for (const dxbc::SignatureElement& e : sorted) {
            const auto sys = vsSystem_.find(e.reg);
            if (sys != vsSystem_.end() && (sys->second == 6 || sys->second == 8)) {
                (sys->second == 6 ? vertexIdReg_ : instanceIdReg_) = static_cast<int>(e.reg);
                continue;
            }
            if (e.componentType != 3) intInputs_.insert(e.reg);
            out_.vertexInputs.push_back({e.semanticName, e.semanticIndex, e.reg, e.mask, e.componentType});
        }
    }

    std::string header() {
        std::ostringstream h;
        h << "#include <metal_stdlib>\nusing namespace metal;\n\n";
        if (!icb_.empty()) {
            h << "constant uint4 icb[" << icb_.size() / 4 << "] = {";
            for (std::size_t i = 0; i + 3 < icb_.size(); i += 4) {
                if (i) h << ", ";
                char buf[96];
                std::snprintf(buf, sizeof buf, "uint4(0x%xu, 0x%xu, 0x%xu, 0x%xu)", icb_[i], icb_[i + 1], icb_[i + 2], icb_[i + 3]);
                h << buf;
            }
            h << "};\n\n";
        }
        if (!cbuffers_.empty()) {
            h << "struct CBs {\n";
            for (const auto& [slot, vec4s] : cbuffers_) h << "    float4 cb" << slot << "[" << std::max<std::uint32_t>(vec4s, 1) << "];\n";
            h << "};\n\n";
        }
        // Inputs.
        h << "struct In {\n";
        bool anyInput = false;
        if (pixel_) {
            std::set<std::uint32_t> regs;
            for (const dxbc::SignatureElement& e : s_.inputs) {
                if (!regs.insert(e.reg).second) continue; // packed semantics share a register
                const int reg = static_cast<int>(e.reg);
                if (reg == frontFacingReg_ || reg == sampleIdReg_ || reg == primitiveIdReg_) continue;
                const auto sys = psSystem_.find(e.reg);
                const std::uint32_t sv = sys != psSystem_.end() ? sys->second : e.systemValue;
                anyInput = true;
                if (sv == 1) {
                    h << "    float4 v" << e.reg << " [[position]];\n";
                    continue;
                }
                const std::uint32_t mode = psInterp_.count(e.reg) ? psInterp_[e.reg] : 2;
                const char* qual = mode == 1 ? " [[flat]]" : mode == 3 ? " [[centroid_perspective]]"
                                 : mode == 4 ? " [[center_no_perspective]]" : mode == 5 ? " [[centroid_no_perspective]]" : "";
                h << "    " << (e.componentType == 3 ? "float4" : e.componentType == 2 ? "int4" : "uint4") << " v" << e.reg
                  << " [[user(loc" << e.reg << ")]]" << qual << ";\n";
            }
        } else {
            std::uint32_t attribute = 0;
            for (const VertexInput& v : out_.vertexInputs) {
                const char* type = v.componentType == 3 ? "float4" : v.componentType == 2 ? "int4" : "uint4";
                h << "    " << type << " v" << v.reg << " [[attribute(" << attribute++ << ")]];\n";
                anyInput = true;
            }
        }
        if (!anyInput) h << "    float oac_unused;\n"; // no stage_in at all (below)
        h << "};\n\n";
        anyInput_ = anyInput;
        // Outputs.
        h << "struct Out {\n";
        if (pixel_) {
            std::uint32_t maxReg = 0;
            for (const dxbc::SignatureElement& e : s_.outputs) {
                if (e.semanticName == "SV_Depth" || e.reg == 0xffffffffu) continue;
                if (e.semanticName == "SV_Target" || e.semanticName == "SV_TARGET") {
                    h << "    float4 o" << e.reg << " [[color(" << e.reg << ")]];\n";
                    maxReg = std::max(maxReg, e.reg + 1);
                }
            }
            out_.colorOutputs = maxReg;
            if (usesDepth_) h << "    float oDepth [[depth(any)]];\n";
        } else {
            std::set<std::uint32_t> regs;
            for (const dxbc::SignatureElement& e : s_.outputs) {
                if (!regs.insert(e.reg).second) continue;
                if (e.systemValue == 1) h << "    float4 o" << e.reg << " [[position]];\n";
                else h << "    float4 o" << e.reg << " [[user(loc" << e.reg << ")]];\n";
            }
        }
        out_.writesDepth = usesDepth_;
        h << "};\n\n";
        // The entry point.
        out_.entry = pixel_ ? "oac_ps" : "oac_vs";
        h << (pixel_ ? "fragment" : "vertex") << " Out " << out_.entry << "(";
        std::vector<std::string> params;
        if (anyInput_) params.push_back("In in [[stage_in]]");
        if (!cbuffers_.empty()) params.push_back("constant CBs& cb [[buffer(0)]]");
        for (std::size_t i = 0; i < params.size(); ++i) h << (i ? ", " : "") << params[i];
        const char* sep = params.empty() ? "" : ", ";
        for (std::size_t i = 0; i < out_.samplerPairs.size(); ++i) {
            const SamplerPair& p = out_.samplerPairs[i];
            h << sep << textureType(p) << " t" << i << " [[texture(" << i << ")]]";
            h << ", sampler s" << i << " [[sampler(" << i << ")]]";
            sep = ", ";
        }
        if (frontFacingReg_ >= 0) { h << sep << "bool oac_front [[front_facing]]"; sep = ", "; }
        if (sampleIdReg_ >= 0) { h << sep << "uint oac_sample [[sample_id]]"; sep = ", "; }
        if (primitiveIdReg_ >= 0) { h << sep << "uint oac_primitive [[primitive_id]]"; sep = ", "; }
        if (vertexIdReg_ >= 0) { h << sep << "uint oac_vertex [[vertex_id]]"; sep = ", "; }
        if (instanceIdReg_ >= 0) { h << sep << "uint oac_instance [[instance_id]]"; sep = ", "; }
        h << ") {\n    Out out = {};\n";
        for (std::uint32_t i = 0; i < temps_; ++i) h << "    float4 r" << i << " = 0.0;\n";
        // Integer inputs and system values as the 32-bit patterns the
        // program reads.
        for (std::uint32_t reg : intInputs_) h << "    float4 iv" << reg << " = as_type<float4>(in.v" << reg << ");\n";
        if (frontFacingReg_ >= 0)
            h << "    float4 iv" << frontFacingReg_ << " = float4(as_type<float>(oac_front ? 0xffffffffu : 0u));\n";
        if (sampleIdReg_ >= 0) h << "    float4 iv" << sampleIdReg_ << " = float4(as_type<float>(oac_sample));\n";
        if (primitiveIdReg_ >= 0) h << "    float4 iv" << primitiveIdReg_ << " = float4(as_type<float>(oac_primitive));\n";
        if (vertexIdReg_ >= 0) h << "    float4 iv" << vertexIdReg_ << " = float4(as_type<float>(oac_vertex));\n";
        if (instanceIdReg_ >= 0) h << "    float4 iv" << instanceIdReg_ << " = float4(as_type<float>(oac_instance));\n";
        return h.str();
    }

    static bool declaredReg(const std::set<std::uint32_t>& regs, std::uint32_t r) { return regs.empty() || regs.count(r); }

    // ---- operands -----------------------------------------------------
    std::string imm(std::uint32_t bits, Kind k) const {
        char buf[48];
        if (k == Kind::Float) std::snprintf(buf, sizeof buf, "as_type<float>(0x%08xu)", bits);
        else if (k == Kind::Int) std::snprintf(buf, sizeof buf, "as_type<int>(0x%08xu)", bits);
        else std::snprintf(buf, sizeof buf, "0x%08xu", bits);
        return buf;
    }

    // An index: its immediate plus, when present, a relative register
    // component read as an integer.
    std::string index(const Operand::Index& idx) {
        std::string s = std::to_string(idx.imm);
        if (!idx.relative.empty()) s = "(" + s + " + " + source(idx.relative[0], Kind::Int, 1, 1) + ")";
        return s;
    }

    // The register's float4 expression (before swizzle).
    std::string base(const Operand& o) {
        switch (o.type) {
        case Temp: return "r" + std::to_string(o.indices.at(0).imm);
        case Input: {
            const std::uint32_t reg = static_cast<std::uint32_t>(o.indices.at(0).imm);
            if (intInputs_.count(reg) || static_cast<int>(reg) == frontFacingReg_ || static_cast<int>(reg) == sampleIdReg_ ||
                static_cast<int>(reg) == primitiveIdReg_ || static_cast<int>(reg) == vertexIdReg_ || static_cast<int>(reg) == instanceIdReg_)
                return "iv" + std::to_string(reg);
            return "in.v" + std::to_string(reg);
        }
        case Output: return "out.o" + std::to_string(o.indices.at(0).imm);
        case ConstBuffer: return "cb.cb" + std::to_string(o.indices.at(0).imm) + "[" + index(o.indices.at(1)) + "]";
        case ImmConstBuffer: return "as_type<float4>(icb[" + index(o.indices.at(0)) + "])";
        default:
            error_ = "unsupported operand type " + std::to_string(o.type);
            return "float4(0)";
        }
    }

    // Component c (0..3) of the source's swizzle.
    std::uint8_t swz(const Operand& o, int c) const {
        if (o.numComponents == 1) return 0;
        if (o.selectionMode == 0) return static_cast<std::uint8_t>(c); // a mask on a source: identity
        return o.swizzle[c];
    }

    // A source read as `n` components of kind k; `comps` lists which of the
    // destination's components (0..3) select the swizzle entries.
    std::string sourceFor(const Operand& o, Kind k, const std::vector<int>& comps) {
        const int n = static_cast<int>(comps.size());
        std::string e;
        if (o.type == Imm32) {
            if (o.numComponents == 1) {
                e = imm(o.imm32[0], k);
                if (n > 1) e = vecType(k, n) + "(" + e + ")";
            } else {
                e = vecType(k, n) + "(";
                for (int i = 0; i < n; ++i) e += (i ? ", " : "") + imm(o.imm32[comps[i]], k);
                e += ")";
                if (n == 1) e = imm(o.imm32[comps[0]], k);
            }
        } else {
            std::string b = base(o);
            std::string sw = ".";
            for (int c : comps) sw += kComp[swz(o, c)];
            e = b + sw;
            if (k != Kind::Float) e = "as_type<" + vecType(k, n) + ">(" + e + ")";
        }
        switch (o.modifier) {
        case 1: e = "(-" + e + ")"; break;
        case 2: e = "abs(" + e + ")"; break;
        case 3: e = "(-abs(" + e + "))"; break;
        default: break;
        }
        return e;
    }

    // The first n components of the swizzle (dot products, coordinates).
    std::string source(const Operand& o, Kind k, int n, int /*unused*/ = 0) {
        std::vector<int> comps;
        for (int i = 0; i < n; ++i) comps.push_back(i);
        return sourceFor(o, k, comps);
    }

    static std::vector<int> maskComps(std::uint8_t mask) {
        std::vector<int> c;
        for (int i = 0; i < 4; ++i) {
            if (mask & (1 << i)) c.push_back(i);
        }
        return c;
    }

    std::string destName(const Operand& d) {
        if (d.type == OutputDepth) {
            usesDepth_ = true;
            return "out.oDepth";
        }
        return base(d);
    }

    // dest.mask = value (value has popcount(mask) components of kind k).
    void assign(std::ostream& os, const Instruction& ins, const Operand& d, const std::string& value, Kind k) {
        if (d.type == Null) return;
        std::string v = value;
        if (ins.saturate && k == Kind::Float) v = "saturate(" + v + ")";
        const std::vector<int> comps = maskComps(d.numComponents == 4 ? d.mask : 1);
        if (d.type == OutputDepth) {
            os << pad() << "out.oDepth = " << (k == Kind::Float ? v : "as_type<float>(" + v + ")") << ";\n";
            usesDepth_ = true;
            return;
        }
        std::string sw = ".";
        for (int c : comps) sw += kComp[c];
        if (k != Kind::Float) v = "as_type<" + vecType(Kind::Float, static_cast<int>(comps.size())) + ">(" + v + ")";
        os << pad() << destName(d) << sw << " = " << v << ";\n";
    }

    std::string pad() const { return std::string(static_cast<std::size_t>(indent_) * 4, ' '); }

    // A component-wise instruction: dest = f(src...) over the dest mask.
    bool componentwise(std::ostream& os, const Instruction& ins, Kind in, Kind outKind, int nsrc,
                       const std::string& pattern) {
        const Operand& d = ins.operands.at(0);
        const std::vector<int> comps = maskComps(d.numComponents == 4 ? d.mask : 1);
        std::vector<std::string> a;
        for (int i = 0; i < nsrc; ++i) a.push_back(sourceFor(ins.operands.at(1 + i), in, comps));
        std::string e = pattern;
        // Replace $0, $1, $2 and $T (the result vector type), $N (the width).
        for (int i = nsrc - 1; i >= 0; --i) {
            const std::string key = "$" + std::to_string(i);
            for (std::size_t p; (p = e.find(key)) != std::string::npos;) e.replace(p, key.size(), a[i]);
        }
        const std::string T = vecType(outKind, static_cast<int>(comps.size()));
        const std::string U = vecType(Kind::Uint, static_cast<int>(comps.size()));
        for (std::size_t p; (p = e.find("$T")) != std::string::npos;) e.replace(p, 2, T);
        for (std::size_t p; (p = e.find("$U")) != std::string::npos;) e.replace(p, 2, U);
        assign(os, ins, d, e, outKind);
        return error_.empty();
    }

    // A comparison: all bits set per true component.
    bool compare(std::ostream& os, const Instruction& ins, Kind in, const char* opText) {
        return componentwise(os, ins, in, Kind::Uint, 2, std::string("select($U(0u), $U(0xffffffffu), $0 ") + opText + " $1)");
    }

    bool dot(std::ostream& os, const Instruction& ins, int n) {
        const Operand& d = ins.operands.at(0);
        const std::string e = n == 1 ? "" : "dot(" + source(ins.operands.at(1), Kind::Float, n) + ", " + source(ins.operands.at(2), Kind::Float, n) + ")";
        const int w = popcount(d.numComponents == 4 ? d.mask : 1);
        assign(os, ins, d, w == 1 ? e : vecType(Kind::Float, w) + "(" + e + ")", Kind::Float);
        return error_.empty();
    }

    int coordCount(std::uint32_t dimension) const {
        switch (dimension) {
        case 2: return 1;
        case 5: case 6: case 8: return 3;
        case 10: return 4;
        default: return 2;
        }
    }

    // A sample: dest = t.sample(...) swizzled by the resource operand.
    bool sample(std::ostream& os, const Instruction& ins) {
        const Operand& d = ins.operands.at(0);
        const std::uint32_t t = static_cast<std::uint32_t>(ins.operands.at(2).indices.at(0).imm);
        const std::int32_t s = static_cast<std::int32_t>(ins.operands.at(3).indices.at(0).imm);
        const int pair = pairOf(t, s);
        const SamplerPair& p = out_.samplerPairs[static_cast<std::size_t>(pair)];
        const int nc = coordCount(p.dimension);
        const std::string coord = source(ins.operands.at(1), Kind::Float, nc);
        std::string args;
        std::string uv = coord;
        if (p.dimension == 8) {
            // An array: xy, then the slice from z, rounded (round_ne).
            uv = source(ins.operands.at(1), Kind::Float, 2) + ", uint(rint(" + sourceFor(ins.operands.at(1), Kind::Float, {2}) + "))";
        }
        std::string offset;
        if (ins.offset[0] || ins.offset[1] || ins.offset[2]) {
            offset = nc == 3 ? ", int3(" : ", int2(";
            offset += std::to_string(ins.offset[0]) + ", " + std::to_string(ins.offset[1]);
            if (nc == 3) offset += ", " + std::to_string(ins.offset[2]);
            offset += ")";
        }
        const std::string tex = "t" + std::to_string(pair);
        const std::string smp = "s" + std::to_string(pair);
        std::string e;
        bool scalar = false;
        switch (ins.opcode) {
        case op::Sample:
            e = tex + ".sample(" + smp + ", " + uv + offset + ")";
            break;
        case op::SampleL:
            e = tex + ".sample(" + smp + ", " + uv + ", level(" + sourceFor(ins.operands.at(4), Kind::Float, {0}) + ")" + offset + ")";
            break;
        case op::SampleB:
            e = tex + ".sample(" + smp + ", " + uv + ", bias(" + sourceFor(ins.operands.at(4), Kind::Float, {0}) + ")" + offset + ")";
            break;
        case op::SampleCLz:
            e = tex + ".sample_compare(" + smp + ", " + uv + ", " + sourceFor(ins.operands.at(4), Kind::Float, {0}) + ", level(0)" + offset + ")";
            scalar = true;
            break;
        case op::SampleC:
            e = tex + ".sample_compare(" + smp + ", " + uv + ", " + sourceFor(ins.operands.at(4), Kind::Float, {0}) + offset + ")";
            scalar = true;
            break;
        default:
            error_ = std::string("unsupported sample ") + dxbc::opcodeName(ins.opcode);
            return false;
        }
        const std::vector<int> comps = maskComps(d.numComponents == 4 ? d.mask : 1);
        if (scalar) {
            assign(os, ins, d, comps.size() == 1 ? e : vecType(Kind::Float, static_cast<int>(comps.size())) + "(" + e + ")", Kind::Float);
        } else {
            std::string sw = ".";
            for (int c : comps) sw += kComp[swz(ins.operands.at(2), c)];
            assign(os, ins, d, e + sw, Kind::Float);
        }
        return error_.empty();
    }

    bool load(std::ostream& os, const Instruction& ins) {
        // ld_ms: texture2d_ms read at integer xy, the sample index.
        const Operand& d = ins.operands.at(0);
        const std::uint32_t t = static_cast<std::uint32_t>(ins.operands.at(2).indices.at(0).imm);
        const int pair = pairOf(t, -1);
        std::string e = "t" + std::to_string(pair) + ".read(uint2(" + source(ins.operands.at(1), Kind::Int, 2) + ")";
        if (ins.opcode == op::LdMs) e += ", uint(" + sourceFor(ins.operands.at(3), Kind::Int, {0}) + ")";
        else e += ", uint(" + sourceFor(ins.operands.at(1), Kind::Int, {3}) + ")";
        e += ")";
        std::string sw = ".";
        for (int c : maskComps(d.mask)) sw += kComp[swz(ins.operands.at(2), c)];
        assign(os, ins, d, e + sw, Kind::Float);
        return error_.empty();
    }

    bool resinfo(std::ostream& os, const Instruction& ins) {
        // resinfo: width, height, depth/array size, mip count of the level;
        // the return type from bits 11..12: 0 float, 1 rcp float, 2 uint.
        const Operand& d = ins.operands.at(0);
        const std::uint32_t t = static_cast<std::uint32_t>(ins.operands.at(2).indices.at(0).imm);
        const int pair = pairOf(t, -1);
        const std::string tex = "t" + std::to_string(pair);
        const std::string lod = "uint(" + sourceFor(ins.operands.at(1), Kind::Int, {0}) + ")";
        // A multisampled texture has one level and no level argument.
        const bool ms = out_.samplerPairs[static_cast<std::size_t>(pair)].dimension == 4;
        const std::string v = ms ? "uint4(" + tex + ".get_width(), " + tex + ".get_height(), 0u, 1u)"
                                 : "uint4(" + tex + ".get_width(" + lod + "), " + tex + ".get_height(" + lod + "), 0u, " + tex + ".get_num_mip_levels())";
        const std::uint32_t ret = ins.controls & 3;
        std::string sw = ".";
        for (int c : maskComps(d.mask)) sw += kComp[swz(ins.operands.at(2), c)];
        const int w = popcount(d.mask);
        if (ret == 2) assign(os, ins, d, v + sw, Kind::Uint);
        else if (ret == 1) assign(os, ins, d, "(" + vecType(Kind::Float, w) + "(1.0) / float4(" + v + ")" + sw + ")", Kind::Float);
        else assign(os, ins, d, "float4(" + v + ")" + sw, Kind::Float);
        return error_.empty();
    }

    std::string cond(const Instruction& ins, const Operand& o) {
        return "(" + sourceFor(o, Kind::Uint, {0}) + (ins.testNonZero ? " != 0u)" : " == 0u)");
    }

    // ---- instructions -------------------------------------------------
    bool emit(const Instruction& ins, std::ostream& os) {
        switch (ins.opcode) {
        // Declarations were read in collect().
        case op::DclResource: case op::DclConstantBuffer: case op::DclSampler: case op::DclIndexRange: case op::DclInput:
        case op::DclInputSgv: case op::DclInputSiv: case op::DclInputPs: case op::DclInputPsSgv: case op::DclInputPsSiv:
        case op::DclOutput: case op::DclOutputSgv: case op::DclOutputSiv: case op::DclTemps: case op::DclGlobalFlags:
        case op::CustomData: case op::Nop:
            return true;
        case op::DclIndexableTemp:
            error_ = "indexable temps are not handled";
            return false;
        case op::Mov: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "$0");
        case op::Add: return componentwise(os, ins, Kind::Float, Kind::Float, 2, "($0 + $1)");
        case op::Mul: return componentwise(os, ins, Kind::Float, Kind::Float, 2, "($0 * $1)");
        case op::Mad: return componentwise(os, ins, Kind::Float, Kind::Float, 3, "($0 * $1 + $2)");
        case op::Div: return componentwise(os, ins, Kind::Float, Kind::Float, 2, "($0 / $1)");
        case op::Min: return componentwise(os, ins, Kind::Float, Kind::Float, 2, "fmin($0, $1)");
        case op::Max: return componentwise(os, ins, Kind::Float, Kind::Float, 2, "fmax($0, $1)");
        case op::Sqrt: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "sqrt($0)");
        case op::Rsq: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "rsqrt($0)");
        case op::Exp: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "exp2($0)");
        case op::Log: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "log2($0)");
        case op::Frc: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "fract($0)");
        case op::RoundNi: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "floor($0)");
        case op::RoundPi: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "ceil($0)");
        case op::RoundZ: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "trunc($0)");
        case op::RoundNe: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "rint($0)");
        case op::DerivRtx: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "dfdx($0)");
        case op::DerivRty: return componentwise(os, ins, Kind::Float, Kind::Float, 1, "dfdy($0)");
        case op::Dp2: return dot(os, ins, 2);
        case op::Dp3: return dot(os, ins, 3);
        case op::Dp4: return dot(os, ins, 4);
        case op::Lt: return compare(os, ins, Kind::Float, "<");
        case op::Ge: return compare(os, ins, Kind::Float, ">=");
        case op::Eq: return compare(os, ins, Kind::Float, "==");
        case op::Ne: return compare(os, ins, Kind::Float, "!=");
        case op::Ilt: return compare(os, ins, Kind::Int, "<");
        case op::Ige: return compare(os, ins, Kind::Int, ">=");
        case op::Ieq: return compare(os, ins, Kind::Int, "==");
        case op::Ine: return compare(os, ins, Kind::Int, "!=");
        case op::Ult: return compare(os, ins, Kind::Uint, "<");
        case op::Uge: return compare(os, ins, Kind::Uint, ">=");
        case op::And: return componentwise(os, ins, Kind::Uint, Kind::Uint, 2, "($0 & $1)");
        case op::Or: return componentwise(os, ins, Kind::Uint, Kind::Uint, 2, "($0 | $1)");
        case op::Xor: return componentwise(os, ins, Kind::Uint, Kind::Uint, 2, "($0 ^ $1)");
        case op::Not: return componentwise(os, ins, Kind::Uint, Kind::Uint, 1, "(~$0)");
        case op::Iadd: return componentwise(os, ins, Kind::Int, Kind::Int, 2, "($0 + $1)");
        case op::Imul: return componentwise(os, ins, Kind::Int, Kind::Int, 2, "($0 * $1)");
        case op::Imad: return componentwise(os, ins, Kind::Int, Kind::Int, 3, "($0 * $1 + $2)");
        case op::Imin: return componentwise(os, ins, Kind::Int, Kind::Int, 2, "min($0, $1)");
        case op::Imax: return componentwise(os, ins, Kind::Int, Kind::Int, 2, "max($0, $1)");
        case op::Umin: return componentwise(os, ins, Kind::Uint, Kind::Uint, 2, "min($0, $1)");
        case op::Umax: return componentwise(os, ins, Kind::Uint, Kind::Uint, 2, "max($0, $1)");
        case op::Ineg: return componentwise(os, ins, Kind::Int, Kind::Int, 1, "(-$0)");
        case op::Ishl: return componentwise(os, ins, Kind::Int, Kind::Int, 2, "($0 << ($1 & 31))");
        case op::Ishr: return componentwise(os, ins, Kind::Int, Kind::Int, 2, "($0 >> ($1 & 31))");
        case op::Ushr: return componentwise(os, ins, Kind::Uint, Kind::Uint, 2, "($0 >> ($1 & 31u))");
        case op::Ftoi: return componentwise(os, ins, Kind::Float, Kind::Int, 1, "$T($0)");
        case op::Ftou: return componentwise(os, ins, Kind::Float, Kind::Uint, 1, "$T($0)");
        case op::Itof: {
            const Operand& d = ins.operands.at(0);
            const std::vector<int> c = maskComps(d.mask);
            assign(os, ins, d, vecType(Kind::Float, static_cast<int>(c.size())) + "(" + sourceFor(ins.operands.at(1), Kind::Int, c) + ")", Kind::Float);
            return error_.empty();
        }
        case op::Utof: {
            const Operand& d = ins.operands.at(0);
            const std::vector<int> c = maskComps(d.mask);
            assign(os, ins, d, vecType(Kind::Float, static_cast<int>(c.size())) + "(" + sourceFor(ins.operands.at(1), Kind::Uint, c) + ")", Kind::Float);
            return error_.empty();
        }
        case op::Movc: {
            // dest = cond != 0 ? a : b, per component, the bits moved as they are.
            const Operand& d = ins.operands.at(0);
            const std::vector<int> c = maskComps(d.mask);
            const std::string e = "select(" + sourceFor(ins.operands.at(3), Kind::Uint, c) + ", " +
                                  sourceFor(ins.operands.at(2), Kind::Uint, c) + ", " +
                                  sourceFor(ins.operands.at(1), Kind::Uint, c) + " != 0u)";
            if (ins.saturate) {
                assign(os, ins, d, "as_type<" + vecType(Kind::Float, static_cast<int>(c.size())) + ">(" + e + ")", Kind::Float);
            } else {
                assign(os, ins, d, e, Kind::Uint);
            }
            return error_.empty();
        }
        case op::Sincos: {
            const Operand& s = ins.operands.at(2);
            if (ins.operands.at(0).type != Null) {
                const std::vector<int> c = maskComps(ins.operands.at(0).mask);
                assign(os, ins, ins.operands.at(0), "sin(" + sourceFor(s, Kind::Float, c) + ")", Kind::Float);
            }
            if (ins.operands.at(1).type != Null) {
                const std::vector<int> c = maskComps(ins.operands.at(1).mask);
                assign(os, ins, ins.operands.at(1), "cos(" + sourceFor(s, Kind::Float, c) + ")", Kind::Float);
            }
            return error_.empty();
        }
        case op::Sample: case op::SampleL: case op::SampleB: case op::SampleCLz: case op::SampleC:
            return sample(os, ins);
        case op::LdMs: case op::Ld:
            return load(os, ins);
        case op::ResInfo:
            return resinfo(os, ins);
        case op::Discard:
            os << pad() << "if " << cond(ins, ins.operands.at(0)) << " discard_fragment();\n";
            return error_.empty();
        case op::If:
            os << pad() << "if " << cond(ins, ins.operands.at(0)) << " {\n";
            ++indent_;
            return error_.empty();
        case op::Else:
            --indent_;
            os << pad() << "} else {\n";
            ++indent_;
            return true;
        case op::EndIf:
        case op::EndLoop:
            --indent_;
            os << pad() << "}\n";
            return true;
        case op::Loop:
            os << pad() << "while (true) {\n";
            ++indent_;
            return true;
        case op::Break:
            os << pad() << "break;\n";
            return true;
        case op::Breakc:
            os << pad() << "if " << cond(ins, ins.operands.at(0)) << " break;\n";
            return error_.empty();
        case op::Continue:
            os << pad() << "continue;\n";
            return true;
        case op::Continuec:
            os << pad() << "if " << cond(ins, ins.operands.at(0)) << " continue;\n";
            return error_.empty();
        case op::Ret:
            os << pad() << "return out;\n";
            return true;
        case op::Retc:
            os << pad() << "if " << cond(ins, ins.operands.at(0)) << " return out;\n";
            return error_.empty();
        default:
            return false;
        }
    }

    const dxbc::Shader& s_;
    bool pixel_;
    Translation out_;
    std::string error_;
    int indent_ = 1;
    std::uint32_t temps_ = 0;
    std::map<std::uint32_t, std::uint32_t> cbuffers_;     // slot → float4s
    std::map<std::uint32_t, Resource> resources_;         // tN
    std::map<std::uint32_t, std::uint32_t> samplerMode_;  // sN → mode (1 comparison)
    std::map<std::uint32_t, std::uint32_t> psInterp_;     // vN → interpolation mode
    std::map<std::uint32_t, std::uint32_t> psSystem_;     // vN → system value
    std::map<std::uint32_t, std::uint32_t> vsSystem_;
    std::set<std::uint32_t> inputRegs_;
    std::set<std::uint32_t> intInputs_;
    std::vector<std::uint32_t> icb_;
    bool usesDepth_ = false;
    bool anyInput_ = false;
    int frontFacingReg_ = -1, sampleIdReg_ = -1, primitiveIdReg_ = -1, vertexIdReg_ = -1, instanceIdReg_ = -1;
};

} // namespace

std::optional<Translation> translate(const dxbc::Shader& shader, std::string* error) {
    Translator t(shader);
    return t.run(error);
}

} // namespace oac::kgl::msl
