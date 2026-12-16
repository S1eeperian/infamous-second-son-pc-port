// SPDX-License-Identifier: GPL-2.0-or-later
#include "karma_multiplier.h"
#include <cstdio>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace iss::karma {
namespace {
Curve g_curve;
// On the game's thread. One line for the first changes of a session, to check the curve.
float __attribute__((sysv_abi)) ScaleEarned(const unsigned char* attributes, float delta) {
    float score;
    std::memcpy(&score, attributes + 0xc0, 4);
    const float scaled = Scale(g_curve, score, delta);
    static int shown = 0;
    if (delta != 0.0f && shown < 200) {
        ++shown;
        std::fprintf(stderr, "KARMA score=%.1f earned=%.2f applied=%.2f\n", double(score), double(delta), double(scaled));
    }
    return scaled;
}
void Read(const char* name, float low, float high, float& value) {
    const char* text = std::getenv(name);
    if (!text) return;
    char* end = nullptr;
    const float v = std::strtof(text, &end);
    if (end != text && v >= low && v <= high) value = v;
    else std::fprintf(stderr, "%s ignored: '%s' is not a number from %g to %g\n", name, text, double(low), double(high));
}
} // namespace
void Install(std::uint64_t image_base) {
    static bool done = false;
    const char* on = std::getenv("ISS_KARMA_CURVE");
    if (done || !on || on[0] != '1' || !image_base) return;
    done = true;
    Read("ISS_KARMA_GAIN", 0.1f, 50.0f, g_curve.gain);
    Read("ISS_KARMA_GROWTH", 1.0f, 50.0f, g_curve.growth);
    Read("ISS_KARMA_LOSS", 0.0f, 50.0f, g_curve.loss);
    auto* entry = reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(image_base + kAddKarma));
    MEMORY_BASIC_INFORMATION info{};
    const DWORD readable = PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if (!VirtualQuery(entry, &info, sizeof(info)) || info.State != MEM_COMMIT || !(info.Protect & readable) ||
        reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize <
            reinterpret_cast<std::uintptr_t>(entry) + kAddKarmaSize ||
        Hash(entry, kAddKarmaSize) != kAddKarmaHash) {
        std::fprintf(stderr, "KARMA_CURVE off: the game's karma code is not the known 1.07 one\n");
        return;
    }
    void* page = VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!page) return;
    unsigned char stub[kStubSize], jump[kJumpSize];
    BuildStub(stub, entry, reinterpret_cast<const void*>(&ScaleEarned));
    BuildJump(jump, page);
    std::memcpy(page, stub, sizeof(stub));
    DWORD old = 0, ignored = 0;
    if (!VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &old) ||
        !FlushInstructionCache(GetCurrentProcess(), page, sizeof(stub)) ||
        !VirtualProtect(entry, sizeof(jump), PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(page, 0, MEM_RELEASE);
        std::fprintf(stderr, "KARMA_CURVE off: could not patch (error %lu)\n", GetLastError());
        return;
    }
    std::memcpy(entry, jump, sizeof(jump));
    VirtualProtect(entry, sizeof(jump), old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), entry, sizeof(jump));
    std::fprintf(stderr, "KARMA_CURVE on: good x%g growing to x%g, evil x%g\n", double(g_curve.gain),
                 double(g_curve.gain * g_curve.growth), double(g_curve.loss));
}
} // namespace iss::karma
