#pragma once

#include <string>
#include <vector>

namespace Jevaing::Internal
{
    // Converts any image stb_image can decode (PNG, JPG, BMP...) into a
    // multi-resolution Windows .ico file (16/32/48/64/128/256), preserving
    // alpha transparency. sourcePath and icoPath are plain filesystem paths
    // (already resolved/validated by the caller).
    bool ConvertImageToIco(const std::string& sourcePath, const std::string& icoPath, std::string& error);

    // Decodes one image out of a .ico written by ConvertImageToIco (the
    // entry closest to preferredSize) back into top-down RGBA8 pixels, for
    // showing a live preview in the editor UI. Only understands the classic
    // BMP-style ICO entries this tool itself writes, not arbitrary icons.
    bool ReadIcoPreviewRgba(const std::string& icoPath, int preferredSize,
        std::vector<unsigned char>& outRgba, int& outWidth, int& outHeight, std::string& error);

    bool IconToolRoundTripTest(std::string& error);
}
