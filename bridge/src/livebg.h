#pragma once

#include <filesystem>
#include <string>

namespace livebg
{
    // Grabs the monitor the game window is on (DXGI desktop duplication -
    // works for borderless/windowed), shrinks it by `factor` and writes an
    // uncompressed BGRA DDS to `out`. Returns an empty string on success,
    // else the error.
    std::string CaptureToDds(HWND game, const std::filesystem::path& out, std::uint32_t factor);
}
