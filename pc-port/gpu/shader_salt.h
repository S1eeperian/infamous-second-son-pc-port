// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// ISS_SHADER_SALT=<hex> (measurement only): every SPIR-V module handed to the driver differs from
// earlier runs (generator word xor the salt, id bound raised), so neither the driver's own disk
// cache nor the port's caches recognise it: a run measures compiles as a player who never saw
// the shaders. The SPIR-V stays valid (the generator word is informational, a larger bound only
// reserves ids). The port's own cache keeps the unsalted words.
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fstream>
#include <span>
#include <string>
#include <vector>
#include "common/types.h"
#include "port_tweaks.h"

namespace iss::shader_salt {
inline u32 Value() {
    static const u32 salt = [] {
        const char* p = std::getenv("ISS_SHADER_SALT");
        return p && *p ? u32(std::strtoul(p, nullptr, 16)) : 0u;
    }();
    return salt;
}
/// ISS_SHADER_SWAP=1 (default off; idea from HayatoG/iss_pc): the lighting shader ce1675e0 replaced
/// by shader-swap/ce1675e0.<words>.<FNV-1a of the words>.spv in the port's folder. The name holds
/// the fingerprint of the original, so any other translation keeps its own words.
inline bool Swap(std::span<const u32> code, std::vector<u32>& storage) {
    static const bool on = [] {
        const char* p = std::getenv("ISS_SHADER_SWAP");
        return p && p[0] == '1';
    }();
    if (!on || code.size() != 22484) return false;
    u64 hash = 14695981039346656037ull;
    for (const u32 word : code)
        for (u32 shift = 0; shift < 32; shift += 8) hash = (hash ^ ((word >> shift) & 0xFF)) * 1099511628211ull;
    wchar_t name[96];
    std::swprintf(name, 96, L"\\shader-swap\\ce1675e0.%zu.%016llx.spv", code.size(), (unsigned long long)hash);
    std::ifstream f((iss::tweaks::PortFolder() + name).c_str(), std::ios::binary | std::ios::ate);
    if (!f) return false;
    const std::streamoff size = f.tellg();
    if (size < 20 || size % 4) return false;
    std::vector<u32> words(size_t(size) / 4);
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(words.data()), size) || words[0] != 0x07230203u) return false;
    std::fprintf(stderr, "SHADER_SWAP ce1675e0: %zu words in place of %zu\n", words.size(), code.size());
    storage = std::move(words);
    return true;
}
/// The words to create the module from: `code` itself, or a salted copy kept in `storage`.
inline std::span<const u32> Apply(std::span<const u32> code, std::vector<u32>& storage) {
    if (code.size() >= 5 && Swap(code, storage)) return storage;
    const u32 salt = Value();
    if (!salt || code.size() < 5) return code;
    storage.assign(code.begin(), code.end());
    storage[2] ^= salt;
    storage[3] += 1 + (salt & 0xF);
    return storage;
}
} // namespace iss::shader_salt
