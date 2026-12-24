#pragma once

#include <string>

namespace pikmin::launcher {

// Draws the touch-first Mod Studio page inside the existing launcher window.
// Project files are stored below the launcher's private data directory.
void drawModStudioPage(const std::string& dataDirectory);

} // namespace pikmin::launcher
