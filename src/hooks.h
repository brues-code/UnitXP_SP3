#pragma once

#include <cstdint>
#include <type_traits>

// A hook on a function, which installHooks creates. Each file declares the hooks it needs at file
// scope; they join one list during static initialization, before DllMain runs, so the order the
// files initialize in does not matter.
//
// FuncT is deduced from both the hook and the variable that receives the original, so a hook whose
// signature or calling convention differs from its original's does not compile. A __thiscall
// function is hooked in its __fastcall form, with an unused edx as the second parameter.
class HookRegistration {
public:
    template<typename FuncT>
    HookRegistration(const char* name, uintptr_t target, FuncT hook, FuncT* original)
        : HookRegistration(name, reinterpret_cast<void*>(target), hook, original) {
    }

    template<typename FuncT>
    HookRegistration(const char* name, void* target, FuncT hook, FuncT* original)
        : name(name), target(target), hook(reinterpret_cast<void*>(hook)), original(reinterpret_cast<void**>(original)), next(head()) {
        static_assert(std::is_function<std::remove_pointer_t<FuncT>>::value, "a hook must be a function");
        head() = this;
    }

    HookRegistration(const HookRegistration&) = delete;
    HookRegistration& operator=(const HookRegistration&) = delete;

    const char* name;
    void* target;
    void* hook;
    void** original;
    const HookRegistration* next;

    static const HookRegistration*& head() {
        static const HookRegistration* list = nullptr;
        return list;
    }
};

// Creates every registered hook and enables them together. When one fails, none is enabled and a
// message box names it; returns false then.
bool installHooks();
