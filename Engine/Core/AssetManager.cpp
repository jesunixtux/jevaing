#include <Jevaing/Assets.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>

#include <fstream>

#include <geometry/3D/ModelLoader.h>
#include <geometry/3D/TextureLoader.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include "Logger.h"

namespace Jevaing
{
    namespace
    {
        namespace fs = std::filesystem;

        struct CachedModel
        {
            std::weak_ptr<const Model> Asset;
            std::size_t ImportCount = 0;
        };

        struct CachedTexture
        {
            std::weak_ptr<const Texture2D> Asset;
        };

        struct CachedFont
        {
            std::weak_ptr<const Font> Asset;
        };

        std::mutex g_assetMutex;
        std::unordered_map<std::string, CachedModel> g_modelCache;
        std::unordered_map<std::string, CachedTexture> g_textureCache;
        // Keyed by path + baked pixel height: the same .ttf baked at a
        // different size is a different atlas/metrics, not the same asset.
        std::unordered_map<std::string, CachedFont> g_fontCache;

        std::string ResolveAssetPath(const std::string& path)
        {
            std::error_code error;
            fs::path candidate(path);

            if (fs::exists(candidate, error))
            {
                return fs::weakly_canonical(candidate, error).string();
            }

#ifdef JEVAING_SOURCE_ROOT
            error.clear();
            candidate = fs::path(JEVAING_SOURCE_ROOT) / fs::path(path);

            if (fs::exists(candidate, error))
            {
                return fs::weakly_canonical(candidate, error).string();
            }
#endif

            return fs::absolute(fs::path(path), error).string();
        }

        std::string CanonicalCacheKey(const std::string& path)
        {
            std::string key = ResolveAssetPath(path);
            std::replace(key.begin(), key.end(), '\\', '/');

#ifdef _WIN32
            std::transform(
                key.begin(),
                key.end(),
                key.begin(),
                [](unsigned char character)
                {
                    return static_cast<char>(std::tolower(character));
                }
            );
#endif
            return key;
        }

        void AssignError(std::string* error, const std::string& message)
        {
            if (error)
            {
                *error = message;
            }
        }

        std::string ResolveTextureReference(
            const std::string& modelPath,
            const std::string& texturePath
        )
        {
            if (texturePath.empty())
            {
                return {};
            }

            if (texturePath[0] == '*')
            {
                return {};
            }

            fs::path candidate(texturePath);

            if (candidate.is_absolute())
            {
                return texturePath;
            }

            return (fs::path(modelPath).parent_path() / candidate).string();
        }
    }

    namespace Assets
    {
        std::shared_ptr<const Model> LoadModel(
            const std::string& path,
            std::string* error
        )
        {
            const std::string resolvedPath = ResolveAssetPath(path);
            const std::string cacheKey = CanonicalCacheKey(path);

            {
                std::lock_guard<std::mutex> lock(g_assetMutex);
                auto cache = g_modelCache.find(cacheKey);

                if (cache != g_modelCache.end())
                {
                    if (auto asset = cache->second.Asset.lock())
                    {
                        AssignError(error, {});
                        return asset;
                    }
                }
            }

            Internal::Geometry3D::ModelLoadOptions loadOptions;
            loadOptions.CenterAndNormalize = true;
            loadOptions.TargetExtent = 1.8f;

            Model model;
            std::string loadError;

            if (!Internal::Geometry3D::ModelLoader::Load(
                resolvedPath,
                model,
                loadOptions,
                loadError
            ))
            {
                const std::string message =
                    "Failed to load model:\n" +
                    path +
                    "\n" +
                    loadError;
                Internal::Logger::Error(message);
                AssignError(error, loadError);
                return {};
            }

            for (Material& material : model.Materials)
            {
                const std::string textureReference = ResolveTextureReference(
                    resolvedPath,
                    material.BaseColorTexturePath
                );

                if (textureReference.empty())
                {
                    continue;
                }

                std::string textureError;
                material.BaseColorTexture = LoadTexture2D(textureReference, &textureError);

                if (!material.BaseColorTexture)
                {
                    Internal::Logger::Error(
                        "Material texture could not be loaded and will be skipped: " +
                        textureReference +
                        " (" +
                        textureError +
                        ")"
                    );
                }
            }

            auto asset = std::make_shared<Model>(std::move(model));

            {
                std::lock_guard<std::mutex> lock(g_assetMutex);
                CachedModel& cached = g_modelCache[cacheKey];
                cached.Asset = asset;
                ++cached.ImportCount;
            }

            AssignError(error, {});
            return asset;
        }

        std::shared_ptr<const Texture2D> LoadTexture2D(
            const std::string& path,
            std::string* error
        )
        {
            const std::string resolvedPath = ResolveAssetPath(path);
            const std::string cacheKey = CanonicalCacheKey(path);

            {
                std::lock_guard<std::mutex> lock(g_assetMutex);
                auto cache = g_textureCache.find(cacheKey);

                if (cache != g_textureCache.end())
                {
                    if (auto asset = cache->second.Asset.lock())
                    {
                        AssignError(error, {});
                        return asset;
                    }
                }
            }

            Texture2D texture;
            std::string loadError;

            if (!Internal::Geometry3D::TextureLoader::Load(resolvedPath, texture, loadError))
            {
                Internal::Logger::Error(
                    "Failed to load texture:\n" +
                    path +
                    "\n" +
                    loadError
                );
                AssignError(error, loadError);
                return {};
            }

            auto asset = std::make_shared<Texture2D>(std::move(texture));

            {
                std::lock_guard<std::mutex> lock(g_assetMutex);
                g_textureCache[cacheKey].Asset = asset;
            }

            AssignError(error, {});
            return asset;
        }

        std::shared_ptr<const Texture2D> CreateCheckerTexture(
            int width,
            int height,
            int cellSize
        )
        {
            width = std::max(width, 2);
            height = std::max(height, 2);
            cellSize = std::max(cellSize, 1);

            auto texture = std::make_shared<Texture2D>();
            texture->SourcePath = "procedural://checker";
            texture->Width = width;
            texture->Height = height;
            texture->Channels = 4;
            texture->Format = PixelFormat::Rgba8;
            texture->Pixels.resize(
                static_cast<std::size_t>(width) *
                static_cast<std::size_t>(height) *
                4u
            );

            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    const bool bright = ((x / cellSize) + (y / cellSize)) % 2 == 0;
                    const std::uint8_t r = bright ? 245 : 38;
                    const std::uint8_t g = bright ? 232 : 48;
                    const std::uint8_t b = bright ? 180 : 76;
                    const std::size_t offset =
                        (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                         static_cast<std::size_t>(x)) *
                        4u;

                    texture->Pixels[offset + 0] = r;
                    texture->Pixels[offset + 1] = g;
                    texture->Pixels[offset + 2] = b;
                    texture->Pixels[offset + 3] = 255;
                }
            }

            return texture;
        }

        std::shared_ptr<const Font> LoadFont(
            const std::string& path,
            float pixelHeight,
            std::string* error
        )
        {
            if (pixelHeight <= 0.0f) pixelHeight = 32.0f;
            const std::string resolvedPath = ResolveAssetPath(path);
            const std::string cacheKey = CanonicalCacheKey(path) + "|" + std::to_string(pixelHeight);

            {
                std::lock_guard<std::mutex> lock(g_assetMutex);
                auto cache = g_fontCache.find(cacheKey);
                if (cache != g_fontCache.end())
                {
                    if (auto asset = cache->second.Asset.lock())
                    {
                        AssignError(error, {});
                        return asset;
                    }
                }
            }

            std::ifstream file(resolvedPath, std::ios::binary);
            if (!file)
            {
                const std::string message = "Could not open font file: " + path;
                Internal::Logger::Error(message);
                AssignError(error, message);
                return {};
            }
            const std::vector<unsigned char> fileData(
                (std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            file.close();

            stbtt_fontinfo fontInfo;
            if (fileData.empty() ||
                !stbtt_InitFont(&fontInfo, fileData.data(), stbtt_GetFontOffsetForIndex(fileData.data(), 0)))
            {
                const std::string message = "Not a valid TrueType/OpenType font: " + path;
                Internal::Logger::Error(message);
                AssignError(error, message);
                return {};
            }

            // Codepoints 0x20-0xFF: ASCII + Latin-1 Supplement, enough for
            // Spanish and most Western European languages' accented
            // letters. A square atlas sized to the requested pixel height,
            // oversampled 2x for anti-aliasing (cheap with stb's pack API).
            constexpr int kFirstCodepoint = 0x20;
            constexpr int kCodepointCount = 0xFF - 0x20 + 1;
            const int atlasSize = pixelHeight <= 24.0f ? 512 : pixelHeight <= 48.0f ? 1024 : 2048;

            std::vector<unsigned char> atlasPixels(
                static_cast<std::size_t>(atlasSize) * static_cast<std::size_t>(atlasSize), 0);
            std::vector<stbtt_packedchar> packedChars(kCodepointCount);

            stbtt_pack_context packContext;
            if (!stbtt_PackBegin(&packContext, atlasPixels.data(), atlasSize, atlasSize, 0, 1, nullptr))
            {
                const std::string message = "Could not initialize font atlas packing: " + path;
                Internal::Logger::Error(message);
                AssignError(error, message);
                return {};
            }
            stbtt_PackSetOversampling(&packContext, 2, 2);
            const int packResult = stbtt_PackFontRange(&packContext, fileData.data(), 0, pixelHeight,
                kFirstCodepoint, kCodepointCount, packedChars.data());
            stbtt_PackEnd(&packContext);

            if (packResult == 0)
            {
                const std::string message = "Font atlas too small for all glyphs: " + path;
                Internal::Logger::Error(message);
                AssignError(error, message);
                return {};
            }

            auto font = std::make_shared<Font>();
            font->SourcePath = path;
            font->PixelHeight = pixelHeight;

            int ascentRaw = 0, descentRaw = 0, lineGapRaw = 0;
            stbtt_GetFontVMetrics(&fontInfo, &ascentRaw, &descentRaw, &lineGapRaw);
            const float fontScale = stbtt_ScaleForPixelHeight(&fontInfo, pixelHeight);
            font->Ascent = static_cast<float>(ascentRaw) * fontScale;
            font->Descent = static_cast<float>(descentRaw) * fontScale;

            auto atlasTexture = std::make_shared<Texture2D>();
            atlasTexture->SourcePath = "procedural://font/" + path;
            atlasTexture->Width = atlasSize;
            atlasTexture->Height = atlasSize;
            atlasTexture->Channels = 4;
            atlasTexture->Format = PixelFormat::Rgba8;
            atlasTexture->Pixels.resize(atlasPixels.size() * 4u);
            for (std::size_t i = 0; i < atlasPixels.size(); ++i)
            {
                // White RGB + the rasterizer's coverage as alpha, so the
                // existing tinted-sprite draw path (Color multiplies RGBA)
                // colours glyphs exactly like the built-in bitmap font.
                atlasTexture->Pixels[i * 4 + 0] = 255;
                atlasTexture->Pixels[i * 4 + 1] = 255;
                atlasTexture->Pixels[i * 4 + 2] = 255;
                atlasTexture->Pixels[i * 4 + 3] = atlasPixels[i];
            }
            font->Atlas = atlasTexture;

            for (int i = 0; i < kCodepointCount; ++i)
            {
                const stbtt_packedchar& packedChar = packedChars[i];
                FontGlyph glyph;
                glyph.AdvanceX = packedChar.xadvance;
                if (packedChar.x1 > packedChar.x0 && packedChar.y1 > packedChar.y0)
                {
                    stbtt_aligned_quad quad;
                    float penX = 0.0f, penY = 0.0f;
                    stbtt_GetPackedQuad(packedChars.data(), atlasSize, atlasSize, i, &penX, &penY, &quad, 0);
                    // stb's quad is in its own Y-down pen-relative space;
                    // this API is Y-up, so the vertical offset is negated.
                    glyph.OffsetX = quad.x0;
                    glyph.OffsetY = -quad.y0;
                    glyph.Width = quad.x1 - quad.x0;
                    glyph.Height = quad.y1 - quad.y0;
                    glyph.U0 = quad.s0;
                    glyph.V0 = quad.t0;
                    glyph.U1 = quad.s1;
                    glyph.V1 = quad.t1;
                }
                font->Glyphs[static_cast<char32_t>(kFirstCodepoint + i)] = glyph;
            }

            {
                std::lock_guard<std::mutex> lock(g_assetMutex);
                g_fontCache[cacheKey].Asset = font;
            }

            AssignError(error, {});
            return font;
        }

        void ClearCache()
        {
            std::lock_guard<std::mutex> lock(g_assetMutex);
            g_modelCache.clear();
            g_textureCache.clear();
            g_fontCache.clear();
        }

        std::size_t GetModelImportCountForPath(const std::string& path)
        {
            const std::string cacheKey = CanonicalCacheKey(path);

            std::lock_guard<std::mutex> lock(g_assetMutex);
            auto cache = g_modelCache.find(cacheKey);

            if (cache == g_modelCache.end())
            {
                return 0;
            }

            return cache->second.ImportCount;
        }
    }
}
