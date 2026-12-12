#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Simple sound playback (AudioSource.PlayOneShot / background music).
// Supports 8/16-bit PCM and 32-bit float .wav files and Ogg Vorbis (.ogg).
// Windows uses XAudio2; other platforms currently play nothing.
namespace Jevaing
{
    struct AudioClip
    {
        std::string SourcePath;
        int SampleRate = 0;
        int Channels = 0;
        // Interleaved signed 16-bit samples.
        std::vector<std::int16_t> Samples;

        float LengthSeconds() const
        {
            return SampleRate > 0 && Channels > 0
                ? static_cast<float>(Samples.size()) / static_cast<float>(SampleRate * Channels)
                : 0.0f;
        }
    };

    namespace Audio
    {
        using SoundHandle = std::uint32_t;
        inline constexpr SoundHandle InvalidSound = 0;

        // Decodes (and caches) a clip. Relative paths are looked up in the
        // search root first (the project's Assets folder at runtime).
        std::shared_ptr<const AudioClip> LoadClip(const std::string& path,
            std::string* error = nullptr);

        // Plays a clip and returns a handle; InvalidSound on failure.
        SoundHandle Play(const std::string& path, float volume = 1.0f, bool loop = false);
        SoundHandle Play(const std::shared_ptr<const AudioClip>& clip, float volume = 1.0f,
            bool loop = false);
        void Stop(SoundHandle sound);
        void StopAll();
        bool IsPlaying(SoundHandle sound);
        void SetVolume(SoundHandle sound, float volume);

        // One looping music track at a time.
        void PlayMusic(const std::string& path, float volume = 1.0f);
        void StopMusic();

        void SetMasterVolume(float volume);
        float GetMasterVolume();

        // True when an audio device was opened.
        bool IsAvailable();

        void SetSearchRoot(const std::string& directory);
        void Shutdown();
    }
}
