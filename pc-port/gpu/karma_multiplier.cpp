// SPDX-License-Identifier: GPL-2.0-or-later
#include "karma_multiplier.h"
#include <cstdio>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace iss::karma {
void Install(std::uint64_t image_base) {
    static bool done = false;
    const char* text = std::getenv("ISS_KARMA_MULTIPLIER");
    if (done || !text || !image_base) return;
    done = true;
    char* end = nullptr;
    const float multiplier = std::strtof(text, &end);
    if (end == text || !(multiplier >= 0.1f && multiplier <= 50.0f)) {
        std::fprintf(stderr, "KARMA_MULTIPLIER ignored: '%s' is not a number from 0.1 to 50\n", text);
        return;
    }
    if (multiplier == 1.0f) return;
    auto* entry = reinterpret_cast<unsigned char*>(static_cast<std::uintptr_t>(image_base + kAddKarma));
    MEMORY_BASIC_INFORMATION info{};
    const DWORD readable = PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if (!VirtualQuery(entry, &info, sizeof(info)) || info.State != MEM_COMMIT || !(info.Protect & readable) ||
        reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize <
            reinterpret_cast<std::uintptr_t>(entry) + kAddKarmaSize ||
        Hash(entry, kAddKarmaSize) != kAddKarmaHash) {
        std::fprintf(stderr, "KARMA_MULTIPLIER off: the game's karma code is not the known 1.07 one\n");
        return;
    }
    void* page = VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!page) return;
    unsigned char stub[kStubSize], jump[kJumpSize];
    BuildStub(stub, entry, multiplier);
    BuildJump(jump, page);
    std::memcpy(page, stub, sizeof(stub));
    DWORD old = 0, ignored = 0;
    if (!VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &old) ||
        !FlushInstructionCache(GetCurrentProcess(), page, sizeof(stub)) ||
        !VirtualProtect(entry, sizeof(jump), PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(page, 0, MEM_RELEASE);
        std::fprintf(stderr, "KARMA_MULTIPLIER off: could not patch (error %lu)\n", GetLastError());
        return;
    }
    std::memcpy(entry, jump, sizeof(jump));
    VirtualProtect(entry, sizeof(jump), old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), entry, sizeof(jump));
    std::fprintf(stderr, "KARMA_MULTIPLIER on: earned karma x%.2f\n", double(multiplier));
}
} // namespace iss::karma
