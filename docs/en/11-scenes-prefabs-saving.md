# 11. Scenes, prefabs and saving

## Switching scenes (SceneManager)

```cpp
SceneManager::LoadScene("level2");              // Scenes/level2.scene
SceneManager::LoadScene("Scenes/menu.scene");   // full project-relative path
SceneManager::ReloadScene();                    // restart the current scene
Scene* scene = SceneManager::GetActiveScene();
const std::string& path = SceneManager::GetActiveScenePath();
```

The new scene is loaded at the start of the next frame. The old scene sends
`OnDestroy` to its Behaviours and stops its Audio Sources.

**Every scene you load from code must be ticked in Build Settings.** Both Play
in the editor and exported builds only contain the scenes in Build Settings
(plus, for Play, the scene that is open).

There is no `DontDestroyOnLoad`: keep data that must survive between scenes in
`PlayerPrefs` or in a C++ `static`/global variable.

## Prefabs

A prefab is a `.prefab` file with the same text format as a scene. It can hold
an object and its children, with components and scripts.

Create one from code (for example from a debug key in your game):

```cpp
std::string error;
GetScene().SavePrefab(gameObject.GetId(), "Assets/Prefabs/Enemy.prefab", error);
```

…or write it by hand:

```text
scene=Coin
skybox.enabled=0

[entity]
id=1
name=Coin
parent=0
position=0,0,0
rotation=0,0,0
scale=1,1,1
tag=Coin
script=Source/Coin.cpp
sprite.texture=Sprites/coin.png
sprite.size=0.8,0.8
boxcollider2d.size=0.8,0.8
boxcollider2d.trigger=1
[/entity]
```

Spawn it:

```cpp
GameObject coin = Instantiate("Prefabs/Coin.prefab", { 3.0f, 1.0f, 0.0f });
```

Paths are relative to Assets. Ids inside the prefab are local to the file; new
ids are assigned when it is instantiated.

## PlayerPrefs

```cpp
PlayerPrefs::SetInt("HighScore", 120);
int best = PlayerPrefs::GetInt("HighScore", 0);
PlayerPrefs::SetFloat("MusicVolume", 0.7f);
PlayerPrefs::SetString("PlayerName", "Ana");
if (PlayerPrefs::HasKey("PlayerName")) { ... }
PlayerPrefs::DeleteKey("HighScore");
PlayerPrefs::DeleteAll();
```

Values are written immediately to
`%APPDATA%\Jevaing\<ProductName>\PlayerPrefs.txt` (the product name is the
project name). `Application::PersistentDataPath()` returns that folder, so you
can write your own save files there with the C++ standard library.

## The .scene file format

Plain text, one `key=value` per line, `#` for comments. Values: numbers,
`x,y` vectors, `x,y,z` vectors, `r,g,b,a` colours, `0/1` booleans. Rotations in
radians.

```text
scene=<name>
skybox.enabled=0|1
skybox.zenith=r,g,b,a    skybox.horizon=...    skybox.nadir=...

[entity]
id=<unique number>            name=<text>          parent=<id or 0>
position=x,y,z                rotation=x,y,z       scale=x,y,z
active=0                      tag=<text>           layer=<0-31>
script=Source/Player.cpp      (one line per script)
...component keys...
[/entity]
```

| Component | Keys |
| --- | --- |
| Camera | `camera.primary`, `camera.fov`, `camera.near`, `camera.far` |
| Camera 2D | `camera2d.size`, `camera2d.background`, `camera2d.clear`, `camera2d.primary` |
| Light | `light.color`, `light.intensity` |
| Mesh Renderer | `mesh.model`, `mesh.color`, `mesh.texture` |
| Sprite Renderer | `sprite.texture`, `sprite.size`, `sprite.tint`, `sprite.layer`, `sprite.flipX`, `sprite.flipY` |
| Sprite Animator | `animator.frames` (`a.png;b.png`), `animator.fps`, `animator.loop`, `animator.playing` |
| Audio Source | `audio.clip`, `audio.volume`, `audio.loop`, `audio.playOnAwake` |
| Canvas | `canvas.mode` (0 overlay, 1 camera, 2 world), `canvas.referenceResolution`, `canvas.match`, `canvas.pixelPerfect`, `canvas.sortingOrder` |
| Rect Transform | `rect.anchorMin`, `rect.anchorMax`, `rect.pivot`, `rect.position`, `rect.size` |
| Image | `uiimage.texture`, `uiimage.color`, `uiimage.preserveAspect`, `uiimage.raycast` |
| Text | `uitext.text`, `uitext.color`, `uitext.fontSize`, `uitext.raycast` |
| Button | `uibutton.interactable`, `uibutton.normalColor`, `uibutton.highlightedColor`, `uibutton.pressedColor` |
| Rigidbody 2D | `rigidbody2d.type` (static/kinematic/dynamic), `rigidbody2d.gravityScale`, `rigidbody2d.linearDamping`, `rigidbody2d.angularDamping`, `rigidbody2d.enabled`, `rigidbody2d.fixedRotation` |
| Box Collider 2D | `boxcollider2d.offset`, `.size`, `.friction`, `.restitution`, `.density`, `.trigger` |
| Circle Collider 2D | `circlecollider2d.offset`, `.radius`, `.friction`, `.restitution`, `.density`, `.trigger` |
| Rigidbody | `rigidbody3d.type`, `.gravityFactor`, `.linearDamping`, `.angularDamping`, `.enabled` |
| Box Collider | `boxcollider3d.offset`, `.size`, `.friction`, `.restitution`, `.density`, `.trigger` |
| Sphere Collider | `spherecollider3d.offset`, `.radius`, `.friction`, `.restitution`, `.density`, `.trigger` |
| Capsule Collider | `capsulecollider3d.offset`, `.radius`, `.height`, `.friction`, `.restitution`, `.density`, `.trigger` |

Saving writes `<file>.bak` first; a damaged scene falls back to its backup when
loading.

## Loading and saving from code

```cpp
Scene scene;
std::string error;
scene.Load("Scenes/level.scene", "Assets", error);
scene.Save("Scenes/level-copy.scene", error);
```
