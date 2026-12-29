# Jugar: botones, partidas y esperas

[English](playing.md) | **Español**

Volver al [LÉEME](../README.es.md).

## Botones

Los mismos en todos los juegos mientras no los cambies:

| Botón | En el juego |
| --- | --- |
| Cruceta | moverse |
| B | ataque 1 |
| A | salto |
| SELECT | ataque 2 |
| TIME | ataque 3 |
| START | especial |
| GAME | Start: empezar, continuar y la pausa del propio juego |
| PAUSE/SET | el menú de RETRO-GO: sus ranuras de guardado, volumen y brillo |

El ataque 4 no tiene botón. Muchos juegos solo usan el ataque 1, el salto y
el especial: en ellos los demás ataques no hacen nada. La consola de Mario no
tiene START ni SELECT, así que en ella el especial es TIME, y los ataques 2 y
3 tampoco tienen botón.

En los menús del propio juego vale cualquiera para aceptar, y GAME cierra la
pausa que abrió.

Para cambiarlos, en el menú principal del juego entra en Options, Control
Options, Setup Player 1. Elige una acción: pone «Press button», y el siguiente
botón que pulses es el que se queda (si lo tenía otra acción, se los
intercambian). OK guarda los cambios y Cancel los deja como estaban. Cada
juego tiene los suyos, guardados en la tarjeta. Para volver a los de la tabla:
Options, System Options, Config Settings, Restore OpenBoR Defaults (también
devuelve a su sitio los volúmenes y las demás opciones del juego).

## Guardar la partida

Hay dos formas, y no son iguales:

- **Las ranuras de RETRO-GO** (PAUSE/SET) guardan en cualquier momento. **Solo
  valen con la versión del núcleo que las hizo:** al actualizarlo no se cargan y
  el juego empieza de cero. Antes de actualizar, sigue hasta el principio de una
  fase, que es donde guarda el propio juego.
- **La partida del propio juego** («Load Game» en su menú) se guarda al empezar
  cada fase. Sigue valiendo después de actualizar, igual que los récords.

## La primera vez tarda más

La consola tiene unos 940 KB de memoria para el motor, así que los dibujos, los
fondos y las letras del juego se leen de su flash. Se copian allí desde la
tarjeta por trozos, la primera vez que hacen falta, con una barra en la
pantalla: al abrir el juego, al elegir a un personaje y al entrar en una fase
nueva. De media son 13 segundos hasta el menú del juego y 46 hasta la primera
fase.

Lo copiado se queda, también con la consola apagada, así que las siguientes
veces no hay espera. Cuando otros juegos necesitan el sitio se pisa lo más
antiguo, y solo eso se vuelve a copiar.
