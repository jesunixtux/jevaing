#include "IconTool.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

#include <stb_image.h>

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <stb_image_resize2.h>

namespace Jevaing::Internal
{
    namespace
    {
        // Standard sizes understood by Explorer, the taskbar and Alt+Tab.
        constexpr std::array<int, 6> kIconSizes = { 16, 32, 48, 64, 128, 256 };

        std::vector<unsigned char> ResizeRgba(
            const unsigned char* source, int sourceWidth, int sourceHeight, int targetSize)
        {
            std::vector<unsigned char> resized(static_cast<std::size_t>(targetSize) * targetSize * 4);
            stbir_resize_uint8_srgb(
                source, sourceWidth, sourceHeight, 0,
                resized.data(), targetSize, targetSize, 0,
                STBIR_RGBA);
            return resized;
        }

        // One square BGRA (bottom-up, as classic BMP/ICO rows require),
        // 32bpp DIB with an all-opaque AND mask: real transparency comes
        // from the alpha channel, which every Windows version since Vista
        // understands for 32bpp icons.
        void AppendIconBitmap(std::vector<unsigned char>& out, const unsigned char* rgba, int size)
        {
#pragma pack(push, 1)
            struct BitmapInfoHeader
            {
                uint32_t biSize = 40;
                int32_t biWidth = 0;
                int32_t biHeight = 0;
                int16_t biPlanes = 1;
                int16_t biBitCount = 32;
                uint32_t biCompression = 0;
                uint32_t biSizeImage = 0;
                int32_t biXPelsPerMeter = 0;
                int32_t biYPelsPerMeter = 0;
                uint32_t biClrUsed = 0;
                uint32_t biClrImportant = 0;
            };
#pragma pack(pop)

            BitmapInfoHeader header;
            header.biWidth = size;
            header.biHeight = size * 2; // ICO convention: color + AND mask
            header.biSizeImage = static_cast<uint32_t>(size) * static_cast<uint32_t>(size) * 4u;

            const std::size_t headerOffset = out.size();
            out.resize(headerOffset + sizeof(BitmapInfoHeader));
            std::memcpy(out.data() + headerOffset, &header, sizeof(BitmapInfoHeader));

            // XOR colour data: bottom-up rows, BGRA byte order.
            for (int row = size - 1; row >= 0; --row)
            {
                const unsigned char* sourceRow = rgba + static_cast<std::size_t>(row) * size * 4;
                for (int column = 0; column < size; ++column)
                {
                    const unsigned char* pixel = sourceRow + static_cast<std::size_t>(column) * 4;
                    out.push_back(pixel[2]); // B
                    out.push_back(pixel[1]); // G
                    out.push_back(pixel[0]); // R
                    out.push_back(pixel[3]); // A
                }
            }

            // AND mask: 1 bit per pixel, rows padded to 32-bit boundary, all
            // zero (fully opaque per mask; alpha channel still applies).
            const std::size_t maskRowBytes = static_cast<std::size_t>((size + 31) / 32) * 4;
            out.insert(out.end(), maskRowBytes * static_cast<std::size_t>(size), 0);
        }
    }

    bool ConvertImageToIco(const std::string& sourcePath, const std::string& icoPath, std::string& error)
    {
        error.clear();

        int sourceWidth = 0, sourceHeight = 0, sourceChannels = 0;
        unsigned char* pixels = stbi_load(sourcePath.c_str(), &sourceWidth, &sourceHeight, &sourceChannels, 4);
        if (!pixels)
        {
            const char* reason = stbi_failure_reason();
            error = "Could not read icon image: " + sourcePath + " (" + (reason ? reason : "unknown error") + ")";
            return false;
        }

        struct Entry
        {
            int Size = 0;
            std::vector<unsigned char> Rgba;
        };

        std::vector<Entry> entries;
        for (int size : kIconSizes)
        {
            Entry entry;
            entry.Size = size;
            if (size == sourceWidth && size == sourceHeight)
                entry.Rgba.assign(pixels, pixels + static_cast<std::size_t>(size) * size * 4);
            else
                entry.Rgba = ResizeRgba(pixels, sourceWidth, sourceHeight, size);
            entries.push_back(std::move(entry));
        }
        stbi_image_free(pixels);

#pragma pack(push, 1)
        struct IconDirEntryOnDisk
        {
            uint8_t Width = 0;
            uint8_t Height = 0;
            uint8_t ColorCount = 0;
            uint8_t Reserved = 0;
            uint16_t Planes = 1;
            uint16_t BitCount = 32;
            uint32_t BytesInRes = 0;
            uint32_t ImageOffset = 0;
        };
#pragma pack(pop)

        const uint16_t entryCount = static_cast<uint16_t>(entries.size());
        const std::size_t headerSize = 6 + static_cast<std::size_t>(entryCount) * sizeof(IconDirEntryOnDisk);

        std::vector<IconDirEntryOnDisk> directoryEntries(entryCount);
        std::vector<unsigned char> imageData;
        for (std::size_t index = 0; index < entries.size(); ++index)
        {
            const std::size_t beforeSize = imageData.size();
            AppendIconBitmap(imageData, entries[index].Rgba.data(), entries[index].Size);
            const std::size_t bytesWritten = imageData.size() - beforeSize;

            IconDirEntryOnDisk& entry = directoryEntries[index];
            // ICO uses 0 to mean 256 in the single-byte width/height fields.
            entry.Width = entries[index].Size >= 256 ? 0 : static_cast<uint8_t>(entries[index].Size);
            entry.Height = entry.Width;
            entry.BytesInRes = static_cast<uint32_t>(bytesWritten);
            entry.ImageOffset = static_cast<uint32_t>(headerSize + beforeSize);
        }

        std::error_code dirError;
        const std::filesystem::path outputPath(icoPath);
        if (outputPath.has_parent_path())
            std::filesystem::create_directories(outputPath.parent_path(), dirError);

        std::ofstream file(outputPath, std::ios::binary | std::ios::trunc);
        if (!file)
        {
            error = "Could not write icon file: " + icoPath;
            return false;
        }

        const uint16_t reserved = 0;
        const uint16_t type = 1; // icon, not cursor
        file.write(reinterpret_cast<const char*>(&reserved), sizeof(reserved));
        file.write(reinterpret_cast<const char*>(&type), sizeof(type));
        file.write(reinterpret_cast<const char*>(&entryCount), sizeof(entryCount));
        file.write(reinterpret_cast<const char*>(directoryEntries.data()),
            static_cast<std::streamsize>(directoryEntries.size() * sizeof(IconDirEntryOnDisk)));
        file.write(reinterpret_cast<const char*>(imageData.data()),
            static_cast<std::streamsize>(imageData.size()));

        return file.good();
    }

    bool ReadIcoPreviewRgba(const std::string& icoPath, int preferredSize,
        std::vector<unsigned char>& outRgba, int& outWidth, int& outHeight, std::string& error)
    {
        error.clear();
        outRgba.clear();
        outWidth = outHeight = 0;

        std::ifstream file(icoPath, std::ios::binary);
        if (!file) { error = "Could not open icon file: " + icoPath; return false; }

        uint16_t reserved = 0, type = 0, count = 0;
        file.read(reinterpret_cast<char*>(&reserved), sizeof(reserved));
        file.read(reinterpret_cast<char*>(&type), sizeof(type));
        file.read(reinterpret_cast<char*>(&count), sizeof(count));
        if (!file || reserved != 0 || type != 1 || count == 0)
        {
            error = "Not a valid .ico file: " + icoPath;
            return false;
        }

#pragma pack(push, 1)
        struct IconDirEntryOnDisk
        {
            uint8_t Width = 0, Height = 0, ColorCount = 0, Reserved = 0;
            uint16_t Planes = 0, BitCount = 0;
            uint32_t BytesInRes = 0, ImageOffset = 0;
        };
#pragma pack(pop)

        std::vector<IconDirEntryOnDisk> entries(count);
        file.read(reinterpret_cast<char*>(entries.data()),
            static_cast<std::streamsize>(entries.size() * sizeof(IconDirEntryOnDisk)));
        if (!file) { error = "Truncated .ico directory: " + icoPath; return false; }

        const IconDirEntryOnDisk* best = &entries.front();
        int bestDistance = std::abs((best->Width == 0 ? 256 : best->Width) - preferredSize);
        for (const IconDirEntryOnDisk& entry : entries)
        {
            const int size = entry.Width == 0 ? 256 : entry.Width;
            const int distance = std::abs(size - preferredSize);
            if (distance < bestDistance) { bestDistance = distance; best = &entry; }
        }
        const int size = best->Width == 0 ? 256 : best->Width;

#pragma pack(push, 1)
        struct BitmapInfoHeader
        {
            uint32_t biSize = 0;
            int32_t biWidth = 0, biHeight = 0;
            int16_t biPlanes = 0, biBitCount = 0;
            uint32_t biCompression = 0, biSizeImage = 0;
            int32_t biXPelsPerMeter = 0, biYPelsPerMeter = 0;
            uint32_t biClrUsed = 0, biClrImportant = 0;
        };
#pragma pack(pop)

        file.seekg(best->ImageOffset, std::ios::beg);
        BitmapInfoHeader header{};
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        if (!file || header.biBitCount != 32 || header.biWidth != size)
        {
            error = "Unsupported .ico entry (not a 32bpp BMP written by Jevaing): " + icoPath;
            return false;
        }

        std::vector<unsigned char> bgra(static_cast<std::size_t>(size) * size * 4);
        file.read(reinterpret_cast<char*>(bgra.data()), static_cast<std::streamsize>(bgra.size()));
        if (!file) { error = "Truncated .ico pixel data: " + icoPath; return false; }

        // Stored bottom-up BGRA; convert to top-down RGBA for the editor's texture cache.
        outRgba.resize(bgra.size());
        for (int row = 0; row < size; ++row)
        {
            const unsigned char* sourceRow = bgra.data() + static_cast<std::size_t>(size - 1 - row) * size * 4;
            unsigned char* destRow = outRgba.data() + static_cast<std::size_t>(row) * size * 4;
            for (int column = 0; column < size; ++column)
            {
                destRow[column * 4 + 0] = sourceRow[column * 4 + 2];
                destRow[column * 4 + 1] = sourceRow[column * 4 + 1];
                destRow[column * 4 + 2] = sourceRow[column * 4 + 0];
                destRow[column * 4 + 3] = sourceRow[column * 4 + 3];
            }
        }
        outWidth = outHeight = size;
        return true;
    }

    bool IconToolRoundTripTest(std::string& error)
    {
        const std::filesystem::path tempDir =
            std::filesystem::temp_directory_path() / "jevaing-icon-tool-test";
        std::error_code ec;
        std::filesystem::create_directories(tempDir, ec);

        // A tiny 2x2 RGBA PNG with distinct, fully-opaque and fully-transparent
        // corner pixels, written with stb_image_write would need another
        // dependency; instead synthesize pixels directly and round-trip
        // through the PNG loader by writing a minimal valid PNG is overkill,
        // so this test exercises the resize+encode path straight from an
        // in-memory bitmap via a tiny 2x2 BMP, which stbi_load also decodes.
        const std::filesystem::path sourcePath = tempDir / "source.bmp";
        {
#pragma pack(push, 1)
            struct BmpFileHeader { char Magic[2] = { 'B','M' }; uint32_t FileSize = 0; uint16_t R1 = 0, R2 = 0; uint32_t DataOffset = 54; };
            struct BmpInfoHeader { uint32_t Size = 40; int32_t W = 2, H = 2; int16_t Planes = 1, Bpp = 32; uint32_t Comp = 0, ImgSize = 0, XPpm = 0, YPpm = 0, ClrUsed = 0, ClrImp = 0; };
#pragma pack(pop)
            BmpFileHeader fileHeader;
            BmpInfoHeader infoHeader;
            const unsigned char pixels[2 * 2 * 4] = {
                255,0,0,255,   0,255,0,255,
                0,0,255,255,   255,255,0,0,
            };
            fileHeader.FileSize = static_cast<uint32_t>(sizeof(fileHeader) + sizeof(infoHeader) + sizeof(pixels));
            std::ofstream bmp(sourcePath, std::ios::binary | std::ios::trunc);
            bmp.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
            bmp.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
            bmp.write(reinterpret_cast<const char*>(pixels), sizeof(pixels));
        }

        const std::filesystem::path icoPath = tempDir / "icon.ico";
        std::filesystem::remove(icoPath, ec);

        if (!ConvertImageToIco(sourcePath.string(), icoPath.string(), error)) return false;
        if (!std::filesystem::is_regular_file(icoPath, ec) ||
            std::filesystem::file_size(icoPath, ec) < 64)
        {
            error = "Generated .ico file is missing or too small.";
            return false;
        }

        std::ifstream check(icoPath, std::ios::binary);
        uint16_t reserved = 0, type = 0, count = 0;
        check.read(reinterpret_cast<char*>(&reserved), sizeof(reserved));
        check.read(reinterpret_cast<char*>(&type), sizeof(type));
        check.read(reinterpret_cast<char*>(&count), sizeof(count));
        if (reserved != 0 || type != 1 || count != 6)
        {
            error = "Generated .ico file has an unexpected header.";
            return false;
        }

        std::vector<unsigned char> preview;
        int width = 0, height = 0;
        if (!ReadIcoPreviewRgba(icoPath.string(), 64, preview, width, height, error)) return false;
        if (width != 64 || height != 64 || preview.size() != static_cast<std::size_t>(64 * 64 * 4))
        {
            error = "Icon preview has unexpected dimensions.";
            return false;
        }
        bool hasOpaque = false, hasTransparent = false;
        for (std::size_t i = 3; i < preview.size(); i += 4)
        {
            if (preview[i] > 200) hasOpaque = true;
            if (preview[i] < 50) hasTransparent = true;
        }
        if (!hasOpaque || !hasTransparent)
        {
            error = "Icon preview lost the source image's alpha variation.";
            return false;
        }
        return true;
    }
}
