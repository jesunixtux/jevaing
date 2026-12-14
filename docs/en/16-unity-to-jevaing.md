# 16. Coming from Unity

Jevaing uses C++ instead of C#, PascalCase methods, and explicit `Get`/`Set`
instead of properties. Most concepts map one to one.

## Concepts

| Unity | Jevaing |
| --- | --- |
| Scene (`.unity`) | Scene (`.scene`, plain text) |
| GameObject | entity / `GameObject` handle |
| Transform | `TransformComponent` + `GameObject` transform methods |
| MonoBehaviour | `Behaviour` + `JEVAING_BEHAVIOUR(Class)` |
| Prefab | `.prefab` file + `Instantiate("Prefabs/X.prefab")` |
| `Assets/` folder | `Assets/` folder |
| Play button | Play (compiles C++ then runs) |
| Build Settings | Build Settings |
| Console | Console |

## Scripts

| Unity (C#) | Jevaing (C++) |
| --- | --- |
| `void Start()` | `void Start() override` |
| `void Update()` + `Time.deltaTime` | `void Update(float deltaTime) override` |
| `void FixedUpdate()` | `void FixedUpdate(float fixedDeltaTime) override` |
| `void OnCollisionEnter2D(Collision2D c)` | `void OnCollisionEnter2D(const Collision2D& c) override` |
| `void OnTriggerEnter(Collider other)` | `void OnTriggerEnter(const GameObject& other) override` |
| `void OnGUI()` | `void OnGUI(Graphics2D& gui) override` |
| `button.onClick.AddListener(...)` | `void OnClick() override` on the button's entity |
| `enabled = false` | `Enabled = false` |
| `gameObject` | `gameObject` |
| `GetComponent<Rigidbody2D>()` | `GetComponent<RigidBody2DComponent>()` |
| `AddComponent<BoxCollider2D>()` | `AddComponent<BoxCollider2DComponent>()` |
| `GetComponent<Health>()` (script) | `GetBehaviour<Health>()` |
| `gameObject.AddComponent<Health>()` | `gameObject.AddBehaviour<Health>()` |
| `Instantiate(prefab, pos, rot)` | `Instantiate("Prefabs/X.prefab", pos)` then `SetRotation` |
| `Destroy(obj, 2f)` | `Destroy(obj, 2.0f)` |
| `GameObject.Find("A")` | `Find("A")` |
| `GameObject.FindWithTag("Player")` | `FindWithTag("Player")` |
| `FindObjectOfType<T>()` | `FindObjectOfType<T>()` |
| `Invoke("Fire", 2f)` | `Invoke([this]{ Fire(); }, 2.0f)` |
| `InvokeRepeating("Spawn", 1f, 3f)` | `InvokeRepeating([this]{ Spawn(); }, 1.0f, 3.0f)` |
| `StartCoroutine(...)` | not available – use `Invoke`/timers in `Update` |
| `Debug.Log($"x {x}")` | `Debug::Log("x ", x)` |

## Transform

| Unity | Jevaing |
| --- | --- |
| `transform.position` | `gameObject.GetPosition()` / `SetPosition(v)` |
| `transform.localPosition` | `GetLocalPosition()` / `SetLocalPosition(v)` |
| `transform.eulerAngles` (degrees) | `GetEulerAngles()` / `SetEulerAngles(v)` (local, degrees) |
| `transform.rotation` (Quaternion) | `GetRotation()` / `SetRotation(v)` (Euler radians) |
| `transform.localScale` | `GetScale()` / `SetScale(v)` |
| `transform.Translate(v)` | `Translate(v)` (world space) |
| `transform.Rotate(0, 90, 0)` | `RotateDegrees({0, 90, 0})` |
| `transform.LookAt(t)` | `LookAt(t)` |
| `transform.forward` | `Forward()` |
| `transform.parent = p` | `SetParent(p)` |
| `transform.Find("Child")` | `FindChild("Child")` |

## Static classes

| Unity | Jevaing |
| --- | --- |
| `Time.deltaTime`, `Time.time`, `Time.timeScale` | `Time::DeltaTime()`, `Time::Elapsed()`, `Time::SetTimeScale()` |
| `Input.GetAxis("Horizontal")` | `Input::GetAxis("Horizontal")` |
| `Input.GetKeyDown(KeyCode.Space)` | `Input::GetKeyDown(Key::Space)` |
| `Input.GetButtonDown("Jump")` | `Input::GetButtonDown("Jump")` |
| `Input.mousePosition` | `Input::GetMousePosition()` (Y down, pixels) |
| `Camera.main.ScreenToWorldPoint` (2D) | `GetScene().ScreenToWorld2D(pixels)` |
| `Mathf.Lerp/Clamp/SmoothDamp/PingPong` | `Mathf::Lerp/Clamp/SmoothDamp/PingPong` |
| `Random.Range(0, 10)` | `Random::Range(0, 10)` (int: max exclusive) |
| `Vector3.up`, `Vector2.zero` | `Vec3::Up()`, `Vec2::Zero()` |
| `Color.red` | `Color::Red()` |
| `PlayerPrefs.SetInt` | `PlayerPrefs::SetInt` |
| `SceneManager.LoadScene("A")` | `SceneManager::LoadScene("A")` |
| `Application.Quit()` | `Application::Quit()` |
| `Screen.width` | `Screen::Width()` |
| `AudioSource.PlayClipAtPoint/PlayOneShot` | `Audio::Play("Audio/x.wav", volume)` |
| `Physics.Raycast` | `GetScene().Physics3D().Raycast(origin, dir, dist)` |
| `Physics2D.Raycast` | `GetScene().Physics2D().Raycast(origin, dir, dist)` |

## Components

| Unity | Jevaing |
| --- | --- |
| Camera (perspective) | `CameraComponent` |
| Camera (orthographic, 2D) | `Camera2DComponent` |
| Directional Light | `LightComponent` |
| MeshFilter + MeshRenderer | `MeshRendererComponent` |
| SpriteRenderer | `SpriteRenderer2DComponent` |
| Animator (sprite flip-book) | `SpriteAnimatorComponent` |
| AudioSource | `AudioSourceComponent` |
| Rigidbody2D | `RigidBody2DComponent` |
| BoxCollider2D / CircleCollider2D | `BoxCollider2DComponent` / `CircleCollider2DComponent` |
| Rigidbody | `RigidBody3DComponent` |
| BoxCollider / SphereCollider / CapsuleCollider | `BoxCollider3DComponent` / `SphereCollider3DComponent` / `CapsuleCollider3DComponent` |
| Canvas, RectTransform, Image, Text, Button | `CanvasComponent`, `RectTransformComponent`, `UIImageComponent`, `UITextComponent`, `UIButtonComponent` |

## Differences to keep in mind

- Rotations are stored as Euler angles in **radians**.
- `Input::GetMousePosition()` has (0,0) at the **top-left**.
- `JEVAING_FIELD` serializes a Behaviour field and shows it in the Inspector; the editor learns a script's fields the first time you press Play with it attached.
- Changing C++ code requires recompiling (Play does it for you).
- Escape does not quit games started with `RunProject`; call `Application::Quit()`.

See [17-limitations.md](17-limitations.md) for the list of Unity features that
are not available yet.
