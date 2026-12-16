// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// port-tweaks.txt, in the port's folder (one above bin\): ISS_NAME=value lines set before the
// renderer reads its switches, so a switch can be tried without another build. The launcher drops
// ISS_* variables it inherits, which leaves no other way to set one in a release. '#' starts a
// comment. Only ISS_ names are accepted. No file: nothing changes.
#include <string>

namespace iss::tweaks {
std::wstring PortFolder(); ///< The folder above bin\, without a trailing separator; empty on failure.
void Load();               ///< First thing in iss_gpu_initialize.
} // namespace iss::tweaks
