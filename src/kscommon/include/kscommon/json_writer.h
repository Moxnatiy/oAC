#pragma once

// JSONWriter.obj (ksCommon): namespace jsonwriter — a tree of Object /
// Array / Value nodes and its text (docs/functions/ksCommon.md
// "jsonwriter"). Users: JsonOutputFile (the race results), WarningReporter.
// Only the members acs.exe has are ported; the rest of the class (Set(bool),
// Set(double), SetNull, operator=, ==) is inlined into its users or not
// linked.

#include "kscommon/string_utility.h"

#include <memory>
#include <utility>
#include <vector>

namespace oac::ks::jsonwriter {

// The destructors are the implicit ones: ~Node (0x14023cd60: the vtable),
// ~Value (0x14023cdb0: valueStr freed); ~Writer / ~FileWriter / MD5Result's
// / TagDocumentText's are 0x140239f40, one function folded for every class
// whose only member to free is a wstring at +0.
class Node {
public:
    enum Type { Object_ = 0, Array_ = 1, Value_ = 2 }; // Node::Type: what GetType returns
    virtual ~Node() = default;                         // vtable +0x0
    virtual Type GetType() const = 0;                  // +0x8
    virtual Node* GetCopy() const = 0;                 // +0x10
};

class Value : public Node {
public:
    enum ValueType { VT_NULL = 0, VT_wstring = 1, VT_NUMBER = 2, VT_BOOL = 3 };

    Value() = default;
    // Value(const Value&) (0x14023ca90): valueStr and type copied.
    Value(const Value& o) : Node(), valueStr(o.valueStr), type(o.type) {}
    Value& operator=(const Value&) = default;
    // Value(const wstring&) (0x14023cb00) and Value(const wchar_t*)
    // (0x14023cc00): VT_wstring.
    explicit Value(const wstring& s) : valueStr(s), type(VT_wstring) {}
    explicit Value(const char16_t* s) : valueStr(s), type(VT_wstring) {}
    // Value(int) (0x14023cb60), Value(float) (0x14023cbb0): Set.
    explicit Value(int v) { Set(v); }
    explicit Value(float v) { Set(v); }

    Type GetType() const override { return Value_; }
    // GetCopy (0x14023d4d0): new Value(*this) (0x30 bytes).
    Node* GetCopy() const override { return new Value(*this); }
    // IsNull (0x14023d530), Iswstring (0x14023d540).
    virtual bool IsNull() const { return type == VT_NULL; }        // +0x18
    virtual bool Iswstring() const { return type == VT_wstring; }  // +0x20
    // Towstring (0x14023d880): VT_NULL → L"null"; else valueStr.
    virtual wstring Towstring() const { return type == VT_NULL ? wstring(u"null") : valueStr; } // +0x28

    // Set(int) (0x14023d550): a wstringstream << v (MSVCP120's num_put,
    // "%d"); VT_NUMBER.
    void Set(int v);
    // Set(float) (0x14023d6e0): wstringstream << v — num_put's double path
    // with the stream's defaults: "%g", precision 6 (msvcr120's sprintf:
    // a three-digit exponent); VT_NUMBER.
    void Set(float v);

    wstring valueStr;        // 0x8
    ValueType type = VT_NULL; // 0x28
};

class Array : public Node {
public:
    Array() = default; // 0x14023c9a0
    // Array(const Array&) (0x14023c8a0): each child's GetCopy pushed.
    Array(const Array& o);
    Array& operator=(const Array&) = delete; // ours: the children are owned
    // ~Array (0x14023ccd0): each child deleted (vtable +0), the vector freed.
    ~Array() override;
    // GetType (0x14023d520: MOV EAX,1; folded with
    // FWCmdFFBEffectRamp::EffectIdGet).
    Type GetType() const override { return Array_; }
    // GetCopy (0x14023d450): new Array(*this).
    Node* GetCopy() const override { return new Array(*this); }
    // Add(Node&) (0x14023d050): node.GetCopy() pushed.
    void Add(const Node& n) { children.push_back(n.GetCopy()); }
    // Add(Value) (0x14023d100): a new Value(v) pushed.
    void Add(const Value& v) { children.push_back(new Value(v)); }
    // GetCount (0x14023d510, vtable +0x18).
    virtual unsigned long long GetCount() const { return children.size(); }

    std::vector<Node*> children; // 0x8
};

class Object : public Node {
public:
    Object() = default; // 0x14023ca70
    // Object(const Object&) (0x14023c9c0): each (name, child.GetCopy()).
    Object(const Object& o);
    Object& operator=(const Object&) = delete; // ours: the children are owned
    // ~Object (0x14023cd70): Clear, the vector freed.
    ~Object() override { Clear(); }
    Type GetType() const override { return Object_; }
    // GetCopy (0x14023d490): new Object(*this).
    Node* GetCopy() const override { return new Object(*this); }
    // Add(name, Node&) (0x14023d210): (name, node.GetCopy()) pushed — no
    // check for a name already there.
    void Add(const wstring& name, const Node& n) { children.emplace_back(name, n.GetCopy()); }
    // Add(name, Value) (0x14023d280): (name, new Value(v)).
    void Add(const wstring& name, const Value& v) { children.emplace_back(name, new Value(v)); }
    // Clear (0x14023d3b0): each child deleted, the names cleared, the vector
    // emptied.
    void Clear();

    std::vector<std::pair<wstring, Node*>> children; // 0x8
};

// Writer (acs.pdb 0x28: result, root).
class Writer {
public:
    explicit Writer(const Node& r) : root(r) {}
    // writeNode(node, depth) (0x14023e160): by GetType — Object 0, Array 1,
    // Value 2.
    void writeNode(const Node& n, unsigned depth);
    // writeObject(o, depth) (0x14023e1f0): L"\n" + depth tabs + L"{\n";
    // each child: (not the first) L",\n", depth + 1 tabs + L"\"" + name +
    // L"\"" + L":" + L" ", writeNode(child, depth + 1); then L"\n" + depth
    // tabs + L"}".
    void writeObject(const Object& o, unsigned depth);
    // writeArray(a, depth) (0x14023e080): L"[", children separated by
    // L", ", each writeNode(child, depth + 1), L"]".
    void writeArray(const Array& a, unsigned depth);
    // writeValue(v) (0x14023e640): Iswstring → L"\"" + Towstring + L"\"";
    // else Towstring. Nothing escaped (callers escape with
    // ksEscapeJsonDoubleQuotesAndBackslash).
    void writeValue(const Value& v);

    wstring result;    // 0x0
    const Node& root;  // 0x20
};

// FileWriter (acs.pdb 0x20: filename).
class FileWriter {
public:
    // Write(node) (0x14023d900): a Writer over node (its root dispatch as
    // writeNode's, depth 0), then a wfstream on filename (mode out|trunc,
    // 0x12) imbued with codecvt_utf8<wchar_t>, the result written (UTF-8,
    // no BOM).
    void Write(const Node& n);
    // WriteFile(filename, node) (0x14023dba0, static): FileWriter{filename}
    // .Write(node).
    static void WriteFile(const wstring& filename, const Node& n);

    wstring filename; // 0x0
};

} // namespace oac::ks::jsonwriter
