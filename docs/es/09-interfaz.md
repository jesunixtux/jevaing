# 9. Interfaz de usuario

Hay dos sistemas: componentes **Canvas** para interfaces persistentes y
`OnGUI` para dibujar cada fotograma.

## Canvas y botones

1. Crea una entidad Canvas con Canvas y Rect Transform.
2. Usa Screen Space – Overlay. `ReferenceResolution` vale 1920×1080 por defecto.
3. Crea hijos con Rect Transform y componentes Image o Text.
4. Añade Button para recibir clics y un Behaviour que implemente `OnClick`.

Rect Transform contiene `AnchorMin`, `AnchorMax`, `Pivot`,
`AnchoredPosition` y `SizeDelta`. Las anclas están normalizadas: (0.5,0.5)
es el centro y (0,1), arriba a la izquierda. Posición y tamaño usan píxeles de
la resolución de referencia.

```cpp
#include <Jevaing/Jevaing.h>
using namespace Jevaing;
class MenuButton : public Behaviour
{
public:
    void OnClick() override { SceneManager::LoadScene("game"); }
};
JEVAING_BEHAVIOUR(MenuButton)
```

Adjunta ese script al botón y añade `game.scene` a Build Settings.
El clic requiere pulsar y soltar el botón izquierdo sobre el elemento.
`UIButtonComponent` ofrece `Interactable`, `Hovered`, `Pressed` y los colores
normal, resaltado y pulsado.

```cpp
if (auto* text = GetComponent<UITextComponent>()) text->Text = "PLAY";
if (auto* button = GetComponent<UIButtonComponent>()) button->Interactable = false;
```

## OnGUI

Se dibuja sobre la escena, con coordenadas -1..1, centro (0,0) y +Y arriba:

```cpp
void OnGUI(Graphics2D& gui) override
{
    gui.DrawText2D("SCORE 10", { 0, 0.9f }, 0.06f, Color::Yellow());
    gui.DrawQuad({ 0, -0.8f }, { 0.5f, 0.05f }, Color::Red());
}
```

El texto está centrado en la posición indicada. Para alinear a la izquierda,
usa `left + MeasureText2D(text, height) * 0.5f` como coordenada X.
El canal alfa permite paneles semitransparentes.

## Límites

La fuente integrada es de 5×7 píxeles: letras latinas básicas, números y
puntuación. Las minúsculas se muestran en mayúsculas. Ya admite las letras
acentuadas del español (á é í ó ú ü ñ, y sus mayúsculas) y los signos de
apertura ¿ ¡ como glifos propios, leídos desde texto UTF-8. Otras letras
Unicode (acentos de otros idiomas) todavía no están en la fuente y se
muestran como `?`.

Para una fuente real, carga un archivo .ttf/.otf con
`Assets::LoadFont(path, pixelHeight)` y pasa el resultado como último
argumento opcional de `DrawText2D`/`MeasureText2D` desde `OnGUI`; cubre
ASCII más Latin-1 Supplement (español y la mayoría de idiomas de Europa
occidental). Los componentes UIText/UIButton todavía no tienen selector de
fuente en el Inspector, así que por ahora solo funciona desde código.
No hay campos de texto, sliders, scroll ni grupos de distribución automática.
