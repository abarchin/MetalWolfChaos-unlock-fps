// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace iron {

void logLine(const char* fmt, ...);

// The rendering rate chosen in the Graphics menu. It applies to the next
// mission frame. save() persists it as FrameRate= in MetalWolfChaos-unlock-fps.ini.
int frameRate();
void setFrameRate(int rate);
void saveFrameRate();

} // namespace iron
