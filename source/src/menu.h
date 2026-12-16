// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

namespace iron::menu {

// Add a FRAME RATE row to Options > Graphics. Every patched instruction is
// verified first; on any mismatch nothing is changed and false is returned.
bool install(std::uintptr_t base);

} // namespace iron::menu
