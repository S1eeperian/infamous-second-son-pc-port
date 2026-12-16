// SPDX-License-Identifier: GPL-2.0-or-later
#include "port_tweaks.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace iss::tweaks {
std::wstring PortFolder() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), DWORD(path.size())));
    for (int up = 0; up < 2; ++up) { // bin\iss-probe.exe, then bin
        const auto slash = path.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return {};
        path.resize(slash);
    }
    return path;
}
static std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
void Load() {
    const std::wstring folder = PortFolder();
    if (folder.empty()) return;
    std::ifstream f((folder + L"\\port-tweaks.txt").c_str());
    std::string line;
    while (f && std::getline(f, line)) {
        line = Trim(line.substr(0, line.find('#')));
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string name = Trim(line.substr(0, eq)), value = Trim(line.substr(eq + 1));
        if (name.rfind("ISS_", 0) != 0 || value.empty()) continue;
        const bool ok = _putenv_s(name.c_str(), value.c_str()) == 0;
        std::fprintf(stderr, "PORT_TWEAK %s=%s%s\n", name.c_str(), value.c_str(), ok ? "" : " FAILED");
    }
}
} // namespace iss::tweaks
