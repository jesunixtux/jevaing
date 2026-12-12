# 10. Audio

Guarda los sonidos en `Assets/Audio`. Se admiten WAV (PCM de 8/16/24/32 bits
o float de 32 bits, mono o estéreo) y Ogg Vorbis.
La reproducción está implementada en Windows; las otras plataformas permanecen
en silencio.

## Sonidos y música

```cpp
Audio::Play("Audio/coin.wav", 0.5f);
Audio::SoundHandle loop = Audio::Play("Audio/engine.ogg", 1.0f, true);
Audio::SetVolume(loop, 0.3f);
Audio::Stop(loop);
Audio::PlayMusic("Audio/theme.ogg", 0.6f);
Audio::StopMusic();
Audio::SetMasterVolume(0.8f);
Audio::StopAll();
```

Las rutas relativas parten de Assets de la escena cargada. Los clips se
decodifican y guardan en caché; `Audio::LoadClip(path)` permite precargarlos.
`Audio::IsAvailable()` indica si el dispositivo de audio está disponible.

## Audio Source

Añade el componente al objeto y configura:

| Campo | Significado |
| --- | --- |
| `ClipPath` | Ruta relativa a Assets |
| `Volume` | Volumen de 0 a 1 |
| `Loop` | Repetir |
| `PlayOnAwake` | Iniciar al activarse el objeto |

`gameObject.PlayAudio()` inicia o reinicia el clip; `StopAudio()` lo detiene.
Los sonidos de Audio Source se detienen al destruir su objeto o descargar su
escena. Los iniciados con `Audio::Play` continúan hasta terminar.

Todavía no hay sonido espacial 3D, cambios de tono, efectos ni grupos de mezcla.
