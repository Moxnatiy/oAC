#pragma once

// The common base of the fake D3D11 objects: IUnknown with a reference count
// and an interface list, and what a method nobody implemented does (logs its
// name, returns zero). See gen_d3d_stubs.py.

#include <windows.h>

#include <cstring>
#include <vector>

void stubCall(const char* name); // fake_d3d11.cpp: "UNIMPL <name>" into the log

template <class T> T stubZero() {
    T t;
    std::memset(&t, 0, sizeof t);
    return t;
}

template <class I> struct Stub_IUnknown : I {
    ULONG refs = 1;
    std::vector<IID> iids; // the interfaces QueryInterface answers besides IUnknown

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        bool ok = IsEqualIID(riid, IID_IUnknown);
        for (const IID& i : iids) ok = ok || IsEqualIID(riid, i);
        if (!ok) {
            *out = nullptr;
            return E_NOINTERFACE;
        }
        ++refs;
        *out = static_cast<I*>(this);
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return refs ? --refs : 0; } // never freed: the log names stay valid
};
