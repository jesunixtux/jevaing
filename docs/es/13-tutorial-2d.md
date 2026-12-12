# 13. Tutorial: Coin Rush, un juego 2D

Objetivo: recoger 15 monedas evitando enemigos que rebotan. Tienes tres vidas,
pausa, menú, sonidos y récord persistente. El proyecto completo y compilable
está en [Samples/CoinRush2D](../../Samples/CoinRush2D/README.md).

## 1. Preparar el proyecto

Crea `CoinRush` desde el editor. Copia las carpetas `Sprites`, `Audio` y `Prefabs`
del ejemplo a `Assets` del proyecto. Copia también sus scripts de `Source`
(incluido `GameManager.h`); puedes conservar el `Game.cpp` generado.
Los archivos del ejemplo son la implementación completa de este tutorial.

Para construir las escenas tú mismo, sigue los pasos siguientes. Para empezar
directamente con el juego terminado, copia `Scenes/menu.scene` y `game.scene`
del ejemplo y ábrelas en el editor.

## 2. Arena

Elimina el cubo Player y la luz. Sustituye el componente Camera por Camera 2D,
con tamaño ortográfico 6 y fondo azul oscuro.

| Objeto | Posición | Tamaño del sprite y Box Collider 2D |
| --- | --- | --- |
| Floor | 0,0,0 | Sprite 24×14, sin collider, Layer -10 |
| Wall Top | 0,7.5,0 | 26×1 |
| Wall Bottom | 0,-7.5,0 | 26×1 |
| Wall Left | -12.5,0,0 | 1×14 |
| Wall Right | 12.5,0,0 | 1×14 |

Asigna tag `Wall` a las paredes, fricción 0 y restitución 1.
No necesitan Rigidbody: son estáticas.

## 3. Jugador

Crea Player en el origen, tag `Player`:

- Sprite Renderer: `Sprites/player.png`, tamaño 1×1, Layer 5.
- Rigidbody 2D: Dynamic, Gravity Scale 0 y Freeze Rotation.
- Circle Collider 2D: radio 0.42, fricción 0, densidad 40.
- Script `Source/PlayerController.cpp`.

El controlador normaliza la entrada para no correr más rápido en diagonal y
escribe la velocidad en `FixedUpdate`:

```cpp
Vec2 input{ Input::GetAxisRaw("Horizontal"), Input::GetAxisRaw("Vertical") };
if (Length(input) > 1.0f) input = Normalize(input);
gameObject.SetVelocity2D(input * Speed);
```

La implementación completa también detiene al jugador cuando termina la partida,
invierte el sprite y da 1.5 segundos de invulnerabilidad tras un golpe.
`OnCollisionEnter2D` comprueba `collision.Other.CompareTag("Enemy")` y llama a
`GameManager::PlayerHit()`.

## 4. Gestor de partida

Crea Game Manager y adjunta `Source/GameManager.cpp`. Su cabecera permite que
el jugador y las monedas encuentren el gestor con `FindObjectOfType<GameManager>()`.

El gestor contiene los estados Playing, Paused, Won y Lost:

1. `Start` lee `PlayerPrefs::GetInt("BestScore", 0)`, restablece la escala de
   tiempo, crea tres monedas y un enemigo.
2. `InvokeRepeating` genera monedas cada 1.5 segundos y enemigos cada 7 segundos.
3. `AddCoin` aumenta el marcador y reproduce `Audio/coin.wav`.
4. `PlayerHit` resta una vida y reproduce `Audio/hit.wav`.
5. Al ganar o perder guarda el récord y pone `Time::SetTimeScale(0)`.
6. `Update` gestiona P, R y Escape; `OnGUI` dibuja marcador, vidas y mensajes.
7. `OnDestroy` restablece la escala de tiempo a 1 para la escena siguiente.

Los temporizadores usan tiempo escalado; `Update` sigue permitiendo leer la
entrada cuando el juego está pausado.

## 5. Monedas y enemigos

`Assets/Prefabs/Coin.prefab` combina Sprite Renderer, Sprite Animator, collider
Trigger y `Source/Coin.cpp`. Sus cuatro imágenes `coin_0.png` a `coin_3.png`
se reproducen a 10 fotogramas por segundo.

El script de moneda evita recogerla dos veces:

```cpp
void OnTriggerEnter2D(const GameObject& other) override
{
    if (m_collected || !other.CompareTag("Player")) return;
    m_collected = true;
    if (auto* manager = FindObjectOfType<GameManager>()) manager->AddCoin();
    Destroy(gameObject);
}
```

`m_collected` es un miembro booleano inicializado a `false`.
El prefab enemigo tiene Rigidbody 2D dinámico sin gravedad, Circle Collider
con radio 0.45, fricción 0 y restitución 1. `Enemy.cpp` elige una dirección
aleatoria y mantiene constante la magnitud de su velocidad.
El gestor instancia ambos tipos lejos del jugador.

## 6. Cámara

Adjunta `Source/CameraFollow.cpp` a Camera 2D. Sigue suavemente al jugador y
limita el desplazamiento para no mostrar fuera de la arena.
Guarda esta escena como `Scenes/game.scene`.

## 7. Menú

Crea `Scenes/menu.scene` con Camera 2D, un Canvas y estos hijos:

- Título con Rect Transform y Text: `COIN RUSH`.
- `PlayButton` con Rect Transform, Image, Text y Button.
- `QuitButton` con los mismos componentes.

Adjunta `Source/MenuButton.cpp` a los dos botones. Su `OnClick` reproduce el
sonido de clic; si el nombre es `QuitButton`, llama a `Application::Quit()`;
en otro caso, a `SceneManager::LoadScene("game")`.
`MenuController.cpp` permite iniciar con Intro y salir con Escape.
Usa la escena del ejemplo como referencia para las posiciones y tamaños.

## 8. Ejecutar y publicar

Marca **menu.scene y game.scene en Build Settings**. Esto es necesario para
las transiciones también en Play. Elige el menú como escena inicial al exportar.
Play arranca desde la escena abierta.

- WASD o flechas: mover.
- P: pausar/reanudar.
- R o Intro: repetir después de ganar o perder.
- Escape: volver al menú.

Prueba recoger monedas, recibir daño, pausar, volver al menú y reiniciar.
Después exporta con **Build Windows Desktop x64** y comparte la carpeta completa.
Consulta [Compilar y publicar](15-compilar-y-publicar.md).

Para ampliarlo, añade potenciadores con `Invoke`, otros niveles con
`LoadScene` o pequeños sprites con vida limitada usando `Destroy(obj, 0.5f)`.
