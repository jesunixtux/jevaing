# 12. API reference

Everything is in namespace `Jevaing` and available with
`#include <Jevaing/Jevaing.h>`. Headers live in `Api/Include/Jevaing/`.

## Behaviour (`Behaviour.h`)

```cpp
class Behaviour {
public:
    bool Enabled = true;
    virtual void Awake();  virtual void OnEnable();  virtual void Start();
    virtual void Update(float dt);  virtual void FixedUpdate(float fixedDt);  virtual void LateUpdate(float dt);
    virtual void OnDisable();  virtual void OnDestroy();
    virtual void OnGUI(Graphics2D& gui);
    virtual void OnCollisionEnter2D(const Collision2D&);  virtual void OnCollisionExit2D(const Collision2D&);
    virtual void OnTriggerEnter2D(const GameObject&);     virtual void OnTriggerExit2D(const GameObject&);
    virtual void OnCollisionEnter(const Collision3D&);    virtual void OnCollisionExit(const Collision3D&);
    virtual void OnTriggerEnter(const GameObject&);       virtual void OnTriggerExit(const GameObject&);
    virtual void OnClick();

    GameObject& GetGameObject();  Scene& GetScene() const;
    T* GetComponent<T>();  T* AddComponent<T>();  B* GetBehaviour<B>();
    GameObject Instantiate(const GameObject& original [, Vec3 position]);
    GameObject Instantiate(const std::string& prefabPath [, Vec3 position]);
    GameObject CreateGameObject(const std::string& name);
    void Destroy(const GameObject& target, float delay = 0);
    GameObject Find(name);  GameObject FindWithTag(tag);  std::vector<GameObject> FindGameObjectsWithTag(tag);
    B* FindObjectOfType<B>();  std::vector<B*> FindObjectsOfType<B>();
    void Invoke(std::function<void()>, float delay);
    void InvokeRepeating(std::function<void()>, float delay, float rate);
    void CancelInvoke();
protected:
    GameObject gameObject;
};
JEVAING_BEHAVIOUR(Type)                 // register for the current .cpp file
JEVAING_BEHAVIOUR_AT(Type, "path.cpp")  // register for an explicit path
```

`Collision2D { GameObject Other; Vec2 Point; Vec2 Normal; }`,
`Collision3D { GameObject Other; Vec3 Point; Vec3 Normal; }`.

## GameObject (`Behaviour.h`)

See [04-gameobjects-and-components.md](04-gameobjects-and-components.md) for the
full table: identity, transform, hierarchy, components, physics shortcuts,
sprite/animation/audio shortcuts, `Destroy`.

## Scene (`Scene.h`)

```cpp
EntityId CreateEntity(name);  bool DestroyEntity(id);            // immediate, keeps children
SceneEntity* FindEntity(id);  SceneEntity* FindEntityByName(name);  SceneEntity* FindEntityWithTag(tag);
std::vector<EntityId> FindEntitiesWithTag(tag);  std::vector<EntityId> GetDescendants(id);
bool SetParent(child, parent);  bool RemoveParent(child);  Transform GetWorldTransform(id);
EntityId Instantiate(original, parent = InvalidEntityId);
EntityId InstantiatePrefab(path, std::string* error = nullptr);
bool SavePrefab(root, path, error);
void Destroy(id, delay = 0);  void DestroyImmediate(id);  bool IsPendingDestroy(id);
bool IsActiveInHierarchy(id);  void SetActive(id, active);
void Update(dt);  void Render(Graphics2D&);  void Render(Graphics3D&);  void RenderGUI(Graphics2D&);
bool Load(path, assetRoot, error);  bool Save(path, error);  void OnUnload();
const std::string& GetAssetRoot();  std::string ResolveAssetPath(relative);  bool RefreshAssets(id, error*);
Vec2 ScreenToWorld2D(pixels);  Vec2 WorldToScreen2D(world);
PhysicsWorld2D& Physics2D();  PhysicsWorld3D& Physics3D();
void SetSkybox(const Skybox&);  void ClearSkybox();
```

## Time (`Runtime.h`)

`DeltaTime()`, `UnscaledDeltaTime()`, `Elapsed()` (Time.time),
`RealtimeSinceStartup()`, `FixedDeltaTime()` / `SetFixedDeltaTime(s)`,
`TimeScale()` / `SetTimeScale(s)`, `FrameCount()`, `MaximumDeltaTime()` /
`SetMaximumDeltaTime(s)` (default 1/3 s).

## Screen / Application / Debug (`Runtime.h`)

- `Screen::Width()`, `Screen::Height()`, `Screen::AspectRatio()`
- `Application::Quit()`, `IsQuitRequested()`, `DataPath()`,
  `PersistentDataPath()`, `ProductName()`, `SetProductName(s)`, `SetQuitOnEscape(b)`
- `Debug::Log(args...)`, `Debug::LogWarning(args...)`, `Debug::LogError(args...)`

## PlayerPrefs / SceneManager (`Runtime.h`)

- `PlayerPrefs::SetInt/GetInt/SetFloat/GetFloat/SetString/GetString/HasKey/DeleteKey/DeleteAll/Save`
- `SceneManager::LoadScene(nameOrPath)`, `ReloadScene()`, `GetActiveScene()`, `GetActiveScenePath()`
- `int RunProject(argc, argv, GameConfig config = {})`, `class ProjectGame : public Game`

## Input (`Input.h`)

`GetKey/GetKeyDown/GetKeyUp(Key)`, `GetMouseButton/Down/Up(MouseButton)`,
`GetMousePosition()`, `GetMouseDelta()`, `GetMouseWheelDelta()`,
`GetAxis(name)`, `GetAxisRaw(name)`, `GetButton/Down/Up(name)`,
`BindButton(name, Key|MouseButton|GamepadButton)`, `AnyKey()`, `AnyKeyDown()`,
`IsGamepadConnected(i)`, `IsGamepadButtonDown/Pressed/Released(i, button)`,
`GetGamepadState(i)`. Class `InputMap` for action maps.

## Mathf and Random (`Mathf.h`)

- Constants: `Mathf::PI`, `Deg2Rad`, `Rad2Deg`, `Epsilon`, `Infinity`
- `Abs, Min, Max, Sign, Sqrt, Pow, Sin, Cos, Tan, Atan2, Floor, Ceil, Round,
  FloorToInt, CeilToInt, RoundToInt, Clamp, Clamp01, Lerp, LerpUnclamped,
  InverseLerp, MoveTowards, SmoothStep, SmoothDamp, Approximately, Repeat,
  PingPong, DeltaAngle, LerpAngle, ClampMagnitude`
- `Random::InitState(seed)`, `Value()`, `Range(float, float)`,
  `Range(int, int)` (max exclusive), `InsideUnitCircle()`, `InsideUnitSphere()`,
  `OnUnitSphere()`, `ColorHSV(...)`; `ColorFromHSV(h, s, v, a)`

## Vectors and colours (`Types.h`)

- `Vec2{X,Y}`, `Vec3{X,Y,Z}` with `+ - * /`, unary `-`, `+= -= *=`, `== !=`,
  `Dot`, `Cross`, `Length`, `Normalize`, `Distance`, `Lerp`, `Scale`
- Constants: `Vec2::Zero/One/Up/Down/Left/Right()`,
  `Vec3::Zero/One/Up/Down/Left/Right/Forward/Back()`
- `Color{R,G,B,A}` with `Color::White/Black/Red/Green/Blue/Yellow/Cyan/Magenta/Gray/Clear()`, `Lerp`
- `Mat4` (Identity, Scale, Translation, RotationX/Y/Z, Perspective, LookAt),
  `Inverse`, `TransformPoint`, `TransformDirection`; `Transform{Position, Rotation, Scale}`

## Audio (`Audio.h`)

`Audio::Play(path, volume = 1, loop = false)`, `Play(clip, ...)`, `Stop(handle)`,
`StopAll()`, `IsPlaying(handle)`, `SetVolume(handle, v)`, `PlayMusic(path, v)`,
`StopMusic()`, `SetMasterVolume(v)`, `GetMasterVolume()`, `LoadClip(path)`,
`IsAvailable()`.

## Graphics2D (`Graphics2D.h`)

`Clear(color)`, `DrawTriangle(a, b, c, color)`, `DrawQuad(center, size, color)`,
`DrawSprite(texture, center, size, tint)`, `DrawSpriteQuad(texture, corners[4], tint, flipX, flipY)`,
`DrawText2D(text, center, height, color)`; free function `MeasureText2D(text, height)`.

## Graphics3D (`Graphics3D.h`)

`SetCamera`, `DrawSkybox`, `DrawCube(transform, color)`,
`DrawMesh(mesh, transform, material)`, `SetDirectionalLight`.

## Assets (`Assets.h`)

`Assets::LoadModel(path)`, `Assets::LoadTexture2D(path)`,
`Assets::CreateCheckerTexture()`, `Assets::ClearCache()`.

## Physics (`Physics.h`)

`PhysicsWorld2D` / `PhysicsWorld3D`: `SetLinearVelocity`, `GetLinearVelocity`,
`ApplyForce`, `ApplyImpulse`, `SetAngularVelocity`, `GetAngularVelocity`,
`SetBodyTransform`, `GetBodyTransform`, `Raycast(origin, direction, maxDistance)`,
`GetCollisionEvents()`, `GetTriggerEvents()`, `HasBody(id)`; 3D also `WakeUp(id)`.

## Low-level game loop (`Game.h`, `Jevaing.h`)

If you need full control instead of `RunProject`, derive from `Game` and call
`Jevaing::Run(game, config, argc, argv)`. `GameConfig` has `Title`, `Width`,
`Height`, `QuitOnEscape`.
