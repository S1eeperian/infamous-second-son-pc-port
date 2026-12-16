// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// ISS_KARMA_CURVE=1 (default off, nothing patched): earned karma goes through a curve.
//   good (delta > 0): delta * GAIN * GROWTH^(score/4300), score counted from 0 up: it starts at
//     GAIN and grows exponentially to GAIN*GROWTH at the top of the good side.
//   evil (delta < 0): delta * LOSS.
// ISS_KARMA_GAIN (2), ISS_KARMA_GROWTH (4), ISS_KARMA_LOSS (0.25) change the numbers.
// eboot+0x1e3db0 is AddKarma(attributes, reason, float delta): it adds the delta to the score
// (+0xc0), clamps it to the game's range and calls the setter eboot+0x1e4040. Loading a save, story
// choices that set karma and resets call the setter directly, so they are not scaled.
// The function is identity-checked; another eboot stays as is.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace iss::karma {
constexpr std::uint64_t kAddKarma = 0x1e3db0, kAddKarmaSize = 0x27d, kAddKarmaHash = 0x5e83da5a594379c7ull;
constexpr std::size_t kStolen = 13; // push rbp ... push rbx: whole, position independent
constexpr std::size_t kStubSize = 64, kJumpSize = 13;
constexpr float kTopScore = 4300.0f;
inline std::uint64_t Hash(const unsigned char* p, std::size_t n) {
    std::uint64_t h = 14695981039346656037ull;
    while (n--) h = (h ^ *p++) * 1099511628211ull;
    return h;
}
struct Curve { float gain = 2.0f, growth = 4.0f, loss = 0.25f; };
inline float Scale(const Curve& c, float score, float delta) {
    if (!std::isfinite(delta) || !std::isfinite(score)) return delta;
    if (delta <= 0.0f) return delta * c.loss;
    return delta * c.gain * std::pow(c.growth, std::clamp(score / kTopScore, 0.0f, 1.0f));
}
// Keeps rdi and rsi, calls scale(attributes, delta) (System V, stack aligned to 16), then runs the
// stolen prologue and jumps back. rax holds no argument there and is written before it is read.
inline void BuildStub(unsigned char (&s)[kStubSize], const unsigned char* entry, const void* scale) {
    std::memset(s, 0xcc, sizeof(s));
    const unsigned char head[8] = {0x57, 0x56, 0x48, 0x83, 0xec, 0x08, 0x48, 0xb8}; // push; push; sub 8; mov rax
    const unsigned char tail[8] = {0xff, 0xd0, 0x48, 0x83, 0xc4, 0x08, 0x5e, 0x5f}; // call; add 8; pop; pop
    const std::uint64_t target = reinterpret_cast<std::uintptr_t>(scale);
    const std::uint64_t resume = reinterpret_cast<std::uintptr_t>(entry) + kStolen;
    std::memcpy(s, head, 8);
    std::memcpy(s + 8, &target, 8);
    std::memcpy(s + 16, tail, 8);
    std::memcpy(s + 24, entry, kStolen);
    s[37] = 0x48; s[38] = 0xb8;
    std::memcpy(s + 39, &resume, 8);
    s[47] = 0xff; s[48] = 0xe0;
}
inline void BuildJump(unsigned char (&j)[kJumpSize], const void* stub) {
    const std::uint64_t target = reinterpret_cast<std::uintptr_t>(stub);
    j[0] = 0x48; j[1] = 0xb8;
    std::memcpy(j + 2, &target, 8);
    j[10] = 0xff; j[11] = 0xe0; j[12] = 0x90;
}
void Install(std::uint64_t image_base); ///< Once, before the game loads a save.
} // namespace iss::karma
