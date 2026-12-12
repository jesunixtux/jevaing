# 14. Tutorial: Roller, un juego 3D

Mueve una bola, salta y recoge ocho cubos dorados en el menor tiempo posible.
El récord se guarda entre partidas. El proyecto terminado está en
[Samples/Roller3D](../../Samples/Roller3D/README.md).

## 1. Preparar el proyecto

Crea `Roller` desde el editor. Copia `Assets/Prefabs/Pickup.prefab` y los scripts
de `Source` del ejemplo, incluido `RollerGame.h`. Conserva el `Game.cpp` generado
si quieres crear las escenas paso a paso. También puedes copiar directamente
la escena terminada de `Samples/Roller3D/Scenes`.

Elimina el cubo Player. Coloca Camera en (0,9,-11), rotación X de 37 grados y
tag `MainCamera`. Orienta Directional Light a (52,34,0) grados. Activa el cielo
en Scene Settings.

## 2. Construir la arena

Cada objeto lleva Mesh Renderer sin modelo y Box Collider con tamaño base 1×1×1:

| Objeto | Posición | Escala |
| --- | --- | --- |
| Ground | 0,-0.5,0 | 20,1,20 |
| Wall North | 0,0.5,10.5 | 22,2,1 |
| Wall South | 0,0.5,-10.5 | 22,2,1 |
| Wall East | 10.5,0.5,0 | 1,2,20 |
| Wall West | -10.5,0.5,0 | 1,2,20 |

Usa verde para Ground y fricción 0.8. Estos objetos no necesitan Rigidbody.

## 3. Bola y controles

Crea `Player Sphere` en (0,1,0), tag `Player`, con Mesh Renderer azul claro,
Rigidbody dinámico (amortiguación lineal y angular 0.3) y Sphere Collider
de radio 0.5 y fricción 0.8. Adjunta `Source/PlayerBall.cpp`.

El movimiento aplica fuerzas:

```cpp
void FixedUpdate(float) override
{
    Vec3 input{ Input::GetAxis("Horizontal"), 0, Input::GetAxis("Vertical") };
    gameObject.AddForce(input * 12.0f);
}
```

El script completo lee Jump en `Update` y guarda la solicitud hasta
`FixedUpdate`. Para saltar comprueba el suelo con un rayo:

```cpp
const Vec3 origin = gameObject.GetPosition() - Vec3{ 0, 0.55f, 0 };
const bool grounded = GetScene().Physics3D().Raycast(origin, Vec3::Down(), 0.2f).Hit;
if (grounded) gameObject.AddImpulse({ 0, 5, 0 });
```

Ejecuta ese impulso solo cuando exista una solicitud de salto.
Si la bola cae por debajo de Y = -10, el controlador la devuelve a (0,1,0)
y pone su velocidad a cero.

## 4. Cámara

Adjunta `Source/CameraFollow3D.cpp` a Camera. En `LateUpdate` busca el tag
Player, interpola hacia su posición más (0,9,-11) y usa `LookAt`.
Así la cámara sigue al jugador después del paso físico.

## 5. Objetos recogibles

`Pickup.prefab` contiene un cubo dorado de escala 0.5, tag `Pickup`, Box Collider
con Trigger y `Source/Pickup.cpp`. El script lo gira en `Update`:

```cpp
gameObject.Rotate({ 0, 2.0f * deltaTime, 0 });
```

En `OnTriggerEnter`, si el otro objeto tiene tag Player, marca el pickup como
recogido, llama a `RollerGame::Collect()` y lo destruye. El indicador evita
puntuar dos veces antes de que se procese la destrucción diferida.

## 6. Gestor y marcador

Crea Game Manager y adjunta `Source/RollerGame.cpp`.

- `Start` instancia ocho pickups en un círculo de radio 6 usando seno y coseno.
- `Update` acumula tiempo hasta ganar, reinicia con R y sale con Escape.
- `Collect` incrementa el contador. Al llegar a ocho guarda `BestTime` si el
  nuevo tiempo mejora el anterior.
- `OnGUI` dibuja contador, tiempo, controles y mensaje de victoria.

Para generar cada posición, el ángulo es `2 * Mathf::PI * i / PickupCount`,
X es `Mathf::Cos(angle) * 6` y Z es `Mathf::Sin(angle) * 6`.
La altura del prefab es 0.6.

## 7. Probar y exportar

Guarda la escena, márcala en Build Settings y pulsa Play:
WASD/flechas mueve la bola, Espacio salta, R reinicia y Escape sale.
Comprueba que los ocho pickups desaparecen, el tiempo se detiene al ganar
y el récord se conserva al reiniciar.

Exporta en Release siguiendo [Compilar y publicar](15-compilar-y-publicar.md).
Puedes añadir obstáculos cinemáticos, límite de tiempo, modelos importados o
sonidos al recoger objetos.
