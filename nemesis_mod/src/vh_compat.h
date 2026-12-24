// Leonida Nemesis v1.1.1 - Dynamic ViceHook Compatibility Wrappers (by LucVoid)
// Resolves ViceHook 0.6/0.7/0.10+ exports via GetProcAddress so nemesis_mod.asi
// loads cleanly on both older and newer ViceHook builds without loader error 127.
#pragma once
#include "main.h"
#include <windows.h>

namespace nemesis {

inline HMODULE getViceHookModule() {
    static HMODULE h = nullptr;
    if (!h) h = GetModuleHandleW(L"ViceHook.dll");
    return h;
}

inline void vhUnloadHandlerRegister(HMODULE mod, void (*handler)()) {
    using Fn = void (*)(HMODULE, void (*)());
    static Fn fn = nullptr;
    static bool resolved = false;
    if (!resolved) {
        resolved = true;
        if (HMODULE vh = getViceHookModule()) {
            fn = reinterpret_cast<Fn>(GetProcAddress(vh, "unloadHandlerRegister"));
        }
    }
    if (fn) fn(mod, handler);
}

inline int vhMapMarkerAddForEntity(Entity entity, uint32_t style) {
    using Fn = int (*)(Entity, uint32_t);
    static Fn fn = nullptr;
    static bool resolved = false;
    if (!resolved) {
        resolved = true;
        if (HMODULE vh = getViceHookModule()) {
            fn = reinterpret_cast<Fn>(GetProcAddress(vh, "mapMarkerAddForEntity"));
        }
    }
    if (!fn) return -1;
    int id = fn(entity, style);
    return (id > 0) ? id : -1;
}

inline BOOL vhMapMarkerRemove(int id) {
    if (id < 0) return FALSE;
    using Fn = BOOL (*)(int);
    static Fn fn = nullptr;
    static bool resolved = false;
    if (!resolved) {
        resolved = true;
        if (HMODULE vh = getViceHookModule()) {
            fn = reinterpret_cast<Fn>(GetProcAddress(vh, "mapMarkerRemove"));
        }
    }
    return fn ? fn(id) : FALSE;
}

inline void vhBlockGameKey(int vk) {
    using Fn = void (*)(int);
    static Fn fn = nullptr;
    static bool resolved = false;
    if (!resolved) {
        resolved = true;
        if (HMODULE vh = getViceHookModule()) {
            fn = reinterpret_cast<Fn>(GetProcAddress(vh, "blockGameKey"));
        }
    }
    if (fn) fn(vk);
}

inline BOOL vhGiveWeapon(Ped ped, uint32_t weaponKey) {
    using Fn = BOOL (*)(Ped, uint32_t);
    static Fn fn = nullptr;
    static bool resolved = false;
    if (!resolved) {
        resolved = true;
        if (HMODULE vh = getViceHookModule()) {
            fn = reinterpret_cast<Fn>(GetProcAddress(vh, "giveWeapon"));
        }
    }
    return fn ? fn(ped, weaponKey) : FALSE;
}

} // namespace nemesis
