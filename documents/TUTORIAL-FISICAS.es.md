# Física 2D y 3D desde el Inspector

1. Selecciona un objeto en **Hierarchy**. En **Inspector**, pulsa **Add Physics 2D** o **Add Physics 3D**.
2. Para un objeto que debe caer y chocar, elige **Dynamic body** con un collider de caja, círculo (2D), esfera o cápsula (3D).
3. Para el suelo, crea otro objeto, dale el tamaño y la posición adecuados y elige **Static box collider (ground)**. Un cuerpo dinámico necesita un collider para participar en las colisiones.
4. Ajusta **Type**, gravedad, amortiguación, tamaño, desplazamiento, fricción, rebote, densidad y **Trigger** en los componentes del Inspector.
5. Pulsa **Simulate Scene** para probar las físicas rápidamente. Pulsa **Stop** para volver a la escena de edición. **Play** compila el C++ actual y ejecuta el juego con una copia de la escena abierta, incluidos los cambios sin guardar.

La física 2D usa los ejes X/Y y Box2D. La física 3D usa X/Y/Z y Jolt. El objeto puede tener componentes 2D y 3D, pero conviene usar un solo sistema físico por objeto para evitar movimientos contradictorios. Los cuerpos dinámicos deben ser objetos raíz de la jerarquía para que sus transformaciones vuelvan correctamente a la escena.
