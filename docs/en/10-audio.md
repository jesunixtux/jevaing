# 10. Audio

Supported files: **.wav** (8/16/24/32-bit PCM or 32-bit float, mono or stereo)
and **.ogg** (Ogg Vorbis). Put them under `Assets/` (for example `Assets/Audio`).
Playback uses XAudio2 on Windows; other platforms are silent for now.

## One-shot sounds and music

```cpp
Audio::Play("Audio/jump.wav");                 // AudioSource.PlayOneShot
Audio::Play("Audio/coin.wav", 0.5f);           // volume 0..1
Audio::SoundHandle loop = Audio::Play("Audio/engine.ogg", 1.0f, true);  // looping
Audio::SetVolume(loop, 0.3f);
Audio::Stop(loop);

Audio::PlayMusic("Audio/theme.ogg", 0.6f);     // one looping music track
Audio::StopMusic();

Audio::SetMasterVolume(0.8f);
Audio::StopAll();
```

Relative paths are resolved against the Assets folder of the loaded scene.
Clips are decoded once and cached; `Audio::LoadClip(path)` preloads one and
returns its `SampleRate`, `Channels`, `Samples` and `LengthSeconds()`.

## Audio Source component

| Field | Meaning |
| --- | --- |
| `ClipPath` | file under Assets |
| `Volume` | 0..1 |
| `Loop` | repeat forever |
| `PlayOnAwake` | start when the object becomes active |

```cpp
gameObject.PlayAudio();   // play (or restart) its clip
gameObject.StopAudio();
```

Sounds started by an Audio Source stop when its object is destroyed or the scene
unloads. Sounds started with `Audio::Play` keep playing until they end.

There is no 3D positional audio, pitch or mixer groups yet.
