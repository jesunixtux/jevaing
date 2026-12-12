# 11. Escenas, prefabs y guardado

## Cambiar de escena

```cpp
SceneManager::LoadScene("level2");
SceneManager::LoadScene("Scenes/menu.scene");
SceneManager::ReloadScene();
Scene* scene = SceneManager::GetActiveScene();
```

La carga se realiza al comienzo del siguiente fotograma. La escena anterior
envía `OnDestroy` y detiene sus Audio Sources.
**Marca en Build Settings todas las escenas que cargas desde código**, también
para Play. Play incluye esas escenas y la que está abierta.

No existe `DontDestroyOnLoad`: conserva datos entre escenas en PlayerPrefs o
variables estáticas de C++.

## Prefabs

Un `.prefab` usa el mismo formato textual que una escena y contiene un objeto,
sus componentes, scripts e hijos. Puedes escribirlo a mano o guardarlo:

```cpp
std::string error;
GetScene().SavePrefab(gameObject.GetId(), "Assets/Prefabs/Enemy.prefab", error);
```

La ruta de guardado es una ruta de archivo; asegúrate de que su carpeta existe.
Para cargar, la ruta es relativa a Assets:

```cpp
GameObject enemy = Instantiate("Prefabs/Enemy.prefab", { 3, 1, 0 });
Destroy(enemy, 5.0f);
```

Al instanciar se asignan identificadores nuevos y se conserva la jerarquía.
Ejemplo mínimo:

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
sprite.texture=Sprites/coin_0.png
sprite.size=0.8,0.8
boxcollider2d.size=0.8,0.8
boxcollider2d.trigger=1
[/entity]
```

## Guardar preferencias

```cpp
PlayerPrefs::SetInt("HighScore", 120);
int best = PlayerPrefs::GetInt("HighScore", 0);
PlayerPrefs::SetFloat("MusicVolume", 0.7f);
PlayerPrefs::SetString("PlayerName", "Ana");
PlayerPrefs::DeleteKey("HighScore");
```

Los cambios se escriben inmediatamente. En Windows se guardan en
`%APPDATA%\Jevaing\<ProductName>\PlayerPrefs.txt`.
`Application::PersistentDataPath()` devuelve la carpeta para tus propias partidas.
`DeleteAll()` borra las preferencias del producto.

## Formato de escena

Una clave `key=value` por línea; vectores separados por comas, booleanos 0/1 y
rotaciones en radianes. Cada entidad está delimitada por `[entity]` y `[/entity]`.
Usa una línea `script=Source/Archivo.cpp` por cada script.

| Grupo | Claves principales |
| --- | --- |
| Identidad | `id`, `name`, `parent`, `active`, `tag`, `layer` |
| Transform | `position`, `rotation`, `scale` |
| Camera 2D | `camera2d.size`, `.background`, `.clear`, `.primary` |
| Camera 3D | `camera.fov`, `.near`, `.far`, `.primary` |
| Luz | `light.color`, `.intensity` |
| Malla | `mesh.model`, `.color`, `.texture` |
| Sprite | `sprite.texture`, `.size`, `.tint`, `.layer`, `.flipX`, `.flipY` |
| Animación | `animator.frames` (separados por `;`), `.fps`, `.loop`, `.playing` |
| Audio | `audio.clip`, `.volume`, `.loop`, `.playOnAwake` |
| UI | Prefijos `canvas.`, `rect.`, `uiimage.`, `uitext.`, `uibutton.` |
| Física | Prefijos `rigidbody2d.`, `rigidbody3d.`, `boxcollider2d.`, `spherecollider3d.`… |

La [tabla completa de claves](../en/11-scenes-prefabs-saving.md) y las escenas
de los ejemplos sirven de referencia. El guardado mantiene una copia `.bak`.

```cpp
Scene scene;
std::string error;
scene.Load("Scenes/level.scene", "Assets", error);
scene.Save("Scenes/level-copy.scene", error);
```
