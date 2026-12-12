#include <Jevaing/Audio.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xaudio2.h>
#endif

#include "../Core/Logger.h"

// Implemented by Engine/Audio/StbVorbis.c (stb_vorbis, public domain).
extern "C" int stb_vorbis_decode_filename(const char* filename, int* channels,
    int* sampleRate, short** output);

namespace Jevaing::Audio
{
    namespace
    {
        namespace fs = std::filesystem;

        std::recursive_mutex& Mutex()
        {
            static std::recursive_mutex mutex;
            return mutex;
        }

        std::unordered_map<std::string, std::shared_ptr<const AudioClip>>& Cache()
        {
            static std::unordered_map<std::string, std::shared_ptr<const AudioClip>> cache;
            return cache;
        }

        std::string& SearchRoot()
        {
            static std::string root;
            return root;
        }

        float MasterVolume = 1.0f;

        std::uint32_t ReadU32(const unsigned char* data)
        {
            return static_cast<std::uint32_t>(data[0]) | (static_cast<std::uint32_t>(data[1]) << 8) |
                (static_cast<std::uint32_t>(data[2]) << 16) | (static_cast<std::uint32_t>(data[3]) << 24);
        }

        std::uint16_t ReadU16(const unsigned char* data)
        {
            return static_cast<std::uint16_t>(data[0] | (data[1] << 8));
        }

        bool DecodeWav(const std::vector<unsigned char>& bytes, AudioClip& clip, std::string& error)
        {
            if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
                std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
            {
                error = "Not a RIFF/WAVE file.";
                return false;
            }
            std::uint16_t format = 0, channels = 0, bits = 0;
            std::uint32_t sampleRate = 0;
            const unsigned char* data = nullptr;
            std::size_t dataSize = 0;
            std::size_t offset = 12;
            while (offset + 8 <= bytes.size())
            {
                const unsigned char* chunk = bytes.data() + offset;
                const std::uint32_t size = ReadU32(chunk + 4);
                const std::size_t body = offset + 8;
                if (body + size > bytes.size()) break;
                if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16)
                {
                    format = ReadU16(bytes.data() + body);
                    channels = ReadU16(bytes.data() + body + 2);
                    sampleRate = ReadU32(bytes.data() + body + 4);
                    bits = ReadU16(bytes.data() + body + 14);
                    if (format == 0xFFFE && size >= 26) format = ReadU16(bytes.data() + body + 24);
                }
                else if (std::memcmp(chunk, "data", 4) == 0)
                {
                    data = bytes.data() + body;
                    dataSize = size;
                }
                offset = body + size + (size & 1u);
            }
            if (!data || channels == 0 || channels > 8 || sampleRate == 0)
            {
                error = "WAV file has no usable fmt/data chunk.";
                return false;
            }
            const std::size_t bytesPerSample = bits / 8;
            if (!((format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) ||
                (format == 3 && bits == 32)))
            {
                error = "Unsupported WAV encoding (use PCM 8/16/24/32-bit or 32-bit float).";
                return false;
            }
            const std::size_t count = dataSize / bytesPerSample;
            clip.Channels = channels;
            clip.SampleRate = static_cast<int>(sampleRate);
            clip.Samples.resize(count);
            for (std::size_t i = 0; i < count; ++i)
            {
                const unsigned char* sample = data + i * bytesPerSample;
                float value = 0.0f;
                if (format == 3)
                {
                    std::uint32_t raw = ReadU32(sample);
                    std::memcpy(&value, &raw, sizeof(value));
                }
                else if (bits == 8) value = (static_cast<float>(sample[0]) - 128.0f) / 128.0f;
                else if (bits == 16) value = static_cast<std::int16_t>(ReadU16(sample)) / 32768.0f;
                else if (bits == 24)
                {
                    std::int32_t raw = sample[0] | (sample[1] << 8) | (sample[2] << 16);
                    if (raw & 0x800000) raw |= ~0xFFFFFF;
                    value = static_cast<float>(raw) / 8388608.0f;
                }
                else value = static_cast<float>(static_cast<std::int32_t>(ReadU32(sample))) / 2147483648.0f;
                value = std::clamp(value, -1.0f, 1.0f);
                clip.Samples[i] = static_cast<std::int16_t>(value * 32767.0f);
            }
            return true;
        }

        std::string ResolvePath(const std::string& path)
        {
            std::error_code ec;
            const fs::path requested(path);
            if (requested.is_absolute()) return path;
            if (!SearchRoot().empty())
            {
                const fs::path candidate = fs::path(SearchRoot()) / requested;
                if (fs::is_regular_file(candidate, ec)) return candidate.string();
            }
            return path;
        }

#ifdef _WIN32
        struct Voice
        {
            SoundHandle Handle = InvalidSound;
            IXAudio2SourceVoice* Source = nullptr;
            std::shared_ptr<const AudioClip> Clip;
            float Volume = 1.0f;
            bool Loop = false;
        };

        IXAudio2* Engine = nullptr;
        IXAudio2MasteringVoice* MasteringVoice = nullptr;
        bool InitializationTried = false;
        bool ComInitialized = false;
        std::vector<Voice> Voices;
        SoundHandle NextHandle = 1;
        SoundHandle MusicHandle = InvalidSound;

        bool EnsureEngine()
        {
            if (Engine) return true;
            if (InitializationTried) return false;
            InitializationTried = true;
            const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            ComInitialized = SUCCEEDED(com);
            if (FAILED(XAudio2Create(&Engine, 0, XAUDIO2_DEFAULT_PROCESSOR)) || !Engine)
            {
                Engine = nullptr;
                Internal::Logger::Warning("[Jevaing][Audio] XAudio2 is not available; sounds are muted.");
                return false;
            }
            if (FAILED(Engine->CreateMasteringVoice(&MasteringVoice)) || !MasteringVoice)
            {
                Engine->Release();
                Engine = nullptr;
                Internal::Logger::Warning("[Jevaing][Audio] No audio output device; sounds are muted.");
                return false;
            }
            MasteringVoice->SetVolume(MasterVolume);
            Internal::Logger::Info("[Jevaing][Audio] XAudio2 initialized.");
            return true;
        }

        void ReapFinishedVoices()
        {
            for (auto it = Voices.begin(); it != Voices.end();)
            {
                XAUDIO2_VOICE_STATE state = {};
                it->Source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
                if (state.BuffersQueued == 0)
                {
                    it->Source->DestroyVoice();
                    it = Voices.erase(it);
                }
                else ++it;
            }
        }

        Voice* FindVoice(SoundHandle handle)
        {
            for (Voice& voice : Voices)
                if (voice.Handle == handle) return &voice;
            return nullptr;
        }
#endif
    }

    std::shared_ptr<const AudioClip> LoadClip(const std::string& path, std::string* error)
    {
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        const std::string resolved = ResolvePath(path);
        const auto cached = Cache().find(resolved);
        if (cached != Cache().end()) return cached->second;

        auto clip = std::make_shared<AudioClip>();
        clip->SourcePath = resolved;
        std::string localError;
        std::string extension = fs::path(resolved).extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        bool decoded = false;
        if (extension == ".ogg")
        {
            int channels = 0, sampleRate = 0;
            short* output = nullptr;
            const int frames = stb_vorbis_decode_filename(resolved.c_str(), &channels, &sampleRate, &output);
            if (frames > 0 && output && channels > 0)
            {
                clip->Channels = channels;
                clip->SampleRate = sampleRate;
                clip->Samples.assign(output, output + static_cast<std::size_t>(frames) * static_cast<std::size_t>(channels));
                decoded = true;
            }
            else localError = "Cannot decode Ogg Vorbis file.";
            std::free(output);
        }
        else
        {
            std::ifstream file(resolved, std::ios::binary);
            if (!file) localError = "Cannot open audio file.";
            else
            {
                std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),
                    std::istreambuf_iterator<char>());
                decoded = DecodeWav(bytes, *clip, localError);
            }
        }

        if (!decoded || clip->Samples.empty())
        {
            if (localError.empty()) localError = "Audio file is empty.";
            if (error) *error = path + ": " + localError;
            return nullptr;
        }
        Cache()[resolved] = clip;
        return clip;
    }

    SoundHandle Play(const std::string& path, float volume, bool loop)
    {
        std::string error;
        const std::shared_ptr<const AudioClip> clip = LoadClip(path, &error);
        if (!clip)
        {
            Internal::Logger::Warning("[Jevaing][Audio] " + error);
            return InvalidSound;
        }
        return Play(clip, volume, loop);
    }

    SoundHandle Play(const std::shared_ptr<const AudioClip>& clip, float volume, bool loop)
    {
        if (!clip || clip->Samples.empty()) return InvalidSound;
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        if (!EnsureEngine()) return InvalidSound;
        ReapFinishedVoices();

        WAVEFORMATEX format = {};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = static_cast<WORD>(clip->Channels);
        format.nSamplesPerSec = static_cast<DWORD>(clip->SampleRate);
        format.wBitsPerSample = 16;
        format.nBlockAlign = static_cast<WORD>(format.nChannels * 2);
        format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;

        IXAudio2SourceVoice* source = nullptr;
        if (FAILED(Engine->CreateSourceVoice(&source, &format)) || !source)
        {
            Internal::Logger::Warning("[Jevaing][Audio] Cannot create a voice for " + clip->SourcePath);
            return InvalidSound;
        }
        XAUDIO2_BUFFER buffer = {};
        buffer.AudioBytes = static_cast<UINT32>(clip->Samples.size() * sizeof(std::int16_t));
        buffer.pAudioData = reinterpret_cast<const BYTE*>(clip->Samples.data());
        buffer.Flags = XAUDIO2_END_OF_STREAM;
        buffer.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;
        if (FAILED(source->SubmitSourceBuffer(&buffer)))
        {
            source->DestroyVoice();
            return InvalidSound;
        }
        source->SetVolume(std::clamp(volume, 0.0f, 4.0f));
        source->Start(0);

        Voice voice;
        voice.Handle = NextHandle++;
        if (NextHandle == InvalidSound) NextHandle = 1;
        voice.Source = source;
        voice.Clip = clip;
        voice.Volume = volume;
        voice.Loop = loop;
        Voices.push_back(voice);
        return voice.Handle;
#else
        (void)volume;
        (void)loop;
        return InvalidSound;
#endif
    }

    void Stop(SoundHandle sound)
    {
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        for (auto it = Voices.begin(); it != Voices.end(); ++it)
        {
            if (it->Handle != sound) continue;
            it->Source->Stop(0);
            it->Source->FlushSourceBuffers();
            it->Source->DestroyVoice();
            Voices.erase(it);
            break;
        }
#else
        (void)sound;
#endif
    }

    void StopAll()
    {
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        for (Voice& voice : Voices)
        {
            voice.Source->Stop(0);
            voice.Source->DestroyVoice();
        }
        Voices.clear();
        MusicHandle = InvalidSound;
#endif
    }

    bool IsPlaying(SoundHandle sound)
    {
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        ReapFinishedVoices();
        return FindVoice(sound) != nullptr;
#else
        (void)sound;
        return false;
#endif
    }

    void SetVolume(SoundHandle sound, float volume)
    {
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        if (Voice* voice = FindVoice(sound))
        {
            voice->Volume = volume;
            voice->Source->SetVolume(std::clamp(volume, 0.0f, 4.0f));
        }
#else
        (void)sound;
        (void)volume;
#endif
    }

    void PlayMusic(const std::string& path, float volume)
    {
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        if (MusicHandle != InvalidSound) Stop(MusicHandle);
        MusicHandle = Play(path, volume, true);
#else
        (void)path;
        (void)volume;
#endif
    }

    void StopMusic()
    {
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        if (MusicHandle != InvalidSound) Stop(MusicHandle);
        MusicHandle = InvalidSound;
#endif
    }

    void SetMasterVolume(float volume)
    {
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        MasterVolume = std::clamp(volume, 0.0f, 1.0f);
#ifdef _WIN32
        if (MasteringVoice) MasteringVoice->SetVolume(MasterVolume);
#endif
    }

    float GetMasterVolume()
    {
        return MasterVolume;
    }

    bool IsAvailable()
    {
#ifdef _WIN32
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        return EnsureEngine();
#else
        return false;
#endif
    }

    void SetSearchRoot(const std::string& directory)
    {
        std::lock_guard<std::recursive_mutex> lock(Mutex());
        SearchRoot() = directory;
    }

    void Shutdown()
    {
        std::lock_guard<std::recursive_mutex> lock(Mutex());
#ifdef _WIN32
        StopAll();
        if (MasteringVoice) MasteringVoice->DestroyVoice();
        MasteringVoice = nullptr;
        if (Engine) Engine->Release();
        Engine = nullptr;
        if (ComInitialized) CoUninitialize();
        ComInitialized = false;
        InitializationTried = false;
#endif
        Cache().clear();
    }
}
