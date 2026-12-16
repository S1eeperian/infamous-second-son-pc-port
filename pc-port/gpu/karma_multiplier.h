// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// ISS_KARMA_MULTIPLIER=x (0.1 to 50; unset or 1: off, nothing patched): earned karma times x.
// eboot+0x1e3db0 is AddKarma(attributes, reason, float delta): it adds the delta to the score
// (+0xc0), clamps it to the game's range and calls the setter eboot+0x1e4040. Loading a save, story
// choices that set karma and resets call the setter directly, so they are not scaled.
// Good and evil deltas are both scaled. The function is identity-checked; another eboot stays as is.
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace iss::karma {
constexpr std::uint64_t kAddKarma = 0x1e3db0, kAddKarmaSize = 0x27d, kAddKarmaHash = 0x5e83da5a594379c7ull;
constexpr std::size_t kStolen = 13; // push rbp ... push rbx: whole, position independent
constexpr std::size_t kStubSize = 40, kJumpSize = 13;
inline std::uint64_t Hash(const unsigned char* p, std::size_t n) {
    std::uint64_t h = 14695981039346656037ull;
    while (n--) h = (h ^ *p++) * 1099511628211ull;
    return h;
}
// vmulss xmm0, xmm0, [rip+multiplier]; the stolen prologue; mov rax, resume; jmp rax; multiplier.
// rax holds no argument there and the function writes it before reading it.
inline void BuildStub(unsigned char (&s)[kStubSize], const unsigned char* entry, float multiplier) {
    std::memset(s, 0xcc, sizeof(s));
    const unsigned char mul[4] = {0xc5, 0xfa, 0x59, 0x05};
    const std::int32_t to_constant = 36 - 8;
    std::memcpy(s, mul, 4);
    std::memcpy(s + 4, &to_constant, 4);
    std::memcpy(s + 8, entry, kStolen);
    const std::uint64_t resume = reinterpret_cast<std::uintptr_t>(entry) + kStolen;
    s[21] = 0x48; s[22] = 0xb8;
    std::memcpy(s + 23, &resume, 8);
    s[31] = 0xff; s[32] = 0xe0;
    std::memcpy(s + 36, &multiplier, 4);
}
inline void BuildJump(unsigned char (&j)[kJumpSize], const void* stub) {
    const std::uint64_t target = reinterpret_cast<std::uintptr_t>(stub);
    j[0] = 0x48; j[1] = 0xb8;
    std::memcpy(j + 2, &target, 8);
    j[10] = 0xff; j[11] = 0xe0; j[12] = 0x90;
}
void Install(std::uint64_t image_base); ///< Once, before the game loads a save.
} // namespace iss::karma
