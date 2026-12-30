// Holds one of the DLL's objects and lets it go at the end.
#pragma once
#include <memory>

struct ReleaseObject {
    void operator()(ICvUnknown* object) const { delete object; }
};
template <class T> using Ref = std::unique_ptr<T, ReleaseObject>;
template <class T> Ref<T> Own(T* object) { return Ref<T>(object); }

extern "C" ICvGameContext1* DllGetGameContext();
