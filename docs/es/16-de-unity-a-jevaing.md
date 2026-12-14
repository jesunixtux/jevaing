# 16. Si vienes de Unity

Jevaing usa C++ y métodos Get/Set en lugar de C# y propiedades.
Los conceptos básicos son parecidos, pero no existe paridad completa.

| Unity | Jevaing |
| --- | --- |
| Scene `.unity` | Scene `.scene`, texto |
| GameObject | Entidad y manejador `GameObject` |
| MonoBehaviour | `Behaviour` y `JEVAING_BEHAVIOUR(Clase)` |
| Prefab | Archivo `.prefab` |
| Play | Compila el C++ y ejecuta el juego |
| `Update()` y `Time.deltaTime` | `Update(float dt)` |
| `FixedUpdate()` | `FixedUpdate(float fixedDt)` |
| `GetComponent<Rigidbody2D>()` | `GetComponent<RigidBody2DComponent>()` |
| `GetComponent<Health>()` | `GetBehaviour<Health>()` |
| `AddComponent<Health>()` | `gameObject.AddBehaviour<Health>()` |
| `enabled` | `Enabled` |
| `transform.position` | `gameObject.GetPosition()` / `SetPosition(v)` |
| `transform.localPosition` | `GetLocalPosition()` / `SetLocalPosition(v)` |
| `transform.localEulerAngles` | `GetEulerAngles()` / `SetEulerAngles(v)` |
| `transform.localScale` | `GetScale()` / `SetScale(v)` |
| `transform.Rotate` | `RotateDegrees(v)` o `Rotate(v)` en radianes |
| `transform.LookAt` | `LookAt(v)` |
| `transform.parent` | `GetParent()` / `SetParent(obj)` |
| `Instantiate(prefab, pos, rot)` | `Instantiate("Prefabs/X.prefab", pos)` y `SetRotation` |
| `Destroy(obj, 2f)` | `Destroy(obj, 2.0f)` |
| `FindObjectOfType<T>()` | `FindObjectOfType<T>()` |
| `Invoke("Fire", 2f)` | `Invoke([this]{ Fire(); }, 2.0f)` |
| `Debug.Log(...)` | `Debug::Log(...)` |
| `Input.GetAxis("Horizontal")` | `Input::GetAxis("Horizontal")` |
| `Input.GetKeyDown(KeyCode.Space)` | `Input::GetKeyDown(Key::Space)` |
| `Time.timeScale` | `Time::TimeScale()` / `SetTimeScale(v)` |
| `PlayerPrefs.SetInt` | `PlayerPrefs::SetInt` |
| `SceneManager.LoadScene` | `SceneManager::LoadScene` |
| `Application.Quit()` | `Application::Quit()` |
| `Physics.Raycast` | `GetScene().Physics3D().Raycast(...)` |
| `AudioSource.PlayOneShot` | `Audio::Play("Audio/clip.wav")` |

## Componentes

Camera usa `CameraComponent` en 3D y `Camera2DComponent` en 2D.
MeshFilter/MeshRenderer se agrupan en `MeshRendererComponent`.
SpriteRenderer corresponde a `SpriteRenderer2DComponent`.
La animación por imágenes usa `SpriteAnimatorComponent`, sin máquina de estados.
AudioSource corresponde a `AudioSourceComponent`.
Canvas, RectTransform, Image, Text y Button tienen componentes equivalentes
con sufijo `Component` (Image, Text y Button llevan prefijo `UI`).

## Diferencias importantes

- Rotaciones internas en Euler **radianes**, no cuaterniones. El Inspector muestra grados.
- `GetRotation`/`SetRotation` operan sobre la rotación local.
- `Translate` usa espacio del mundo.
- El ratón devuelve píxeles con origen arriba a la izquierda.
- `JEVAING_FIELD` serializa un campo de Behaviour y se muestra en el Inspector; el editor aprende los campos de un script la primera vez que se presiona Play con él adjunto.
- No hay corutinas; usa temporizadores o `Invoke`.
- Los cambios en scripts necesitan recompilación.
- Escape no cierra automáticamente un juego iniciado con `RunProject`.

Consulta [Limitaciones](17-limitaciones.md) antes de planear una migración.
