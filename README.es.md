# OpenBOR para la Game & Watch (Retro-Go SD)

[English](README.md) | **Español**

[OpenBOR](https://github.com/DCurrent/openbor) es el motor que nació de Beats of
Rage, el juego de lucha callejera en 2D de Senile Team, y con él se han hecho
cientos de juegos. Esto es ese motor convertido en un núcleo para la Nintendo
Game & Watch con el firmware **Retro-Go SD** de sylverb: preparas un juego en el
PC, lo copias a la tarjeta SD y se abre desde el menú de RETRO-GO como
cualquier otro.

Es **experimental**. Se han probado [26 juegos](#juegos-probados) en la consola.
No todos los juegos de OpenBOR caben: mira [qué no funciona](#qué-funciona-y-qué-no).

**No se incluye ningún juego**, ni aquí ni en las versiones publicadas. El
`.pak` lo pones tú.

## Qué necesitas

- Una Game & Watch con tarjeta SD y el
  [firmware Retro-Go SD](https://github.com/sylverb/game-and-watch-retro-go-sd),
  v2.0.0-rc1 o posterior. Se ha probado en una consola con 64 MB de flash y los
  botones de la de Zelda; los de la de Mario solo se han comprobado en un
  emulador.
- Los dos archivos de la [última versión](https://github.com/julenvitoria/openbor-retro-go-sd/releases):
  `openbor-sd.zip`, para la tarjeta, y `openbor-tools-linux-x86_64.zip`, para
  preparar los juegos.
- Un PC con Linux (x86-64) y Python 3, con libpng, libvorbisfile y zlib; y
  Pillow, de Python, si quieres portadas.
- Un juego de OpenBOR: su archivo `.pak`.

## Instalación

1. Descomprime `openbor-sd.zip` en la raíz de la tarjeta SD. Deja `openbor.bin`
   y `openbor.ro` en `/cores/`. Van siempre juntos: al actualizar, cambia los
   dos.
2. Prepara cada juego, como se explica abajo, y cópialo a la tarjeta.
3. Los juegos salen en la pestaña **OpenBOR** de RETRO-GO.

## Preparar un juego

Descomprime las herramientas en el PC y, desde su carpeta:

    python3 prepare.py BOR.PAK --name "Beats of Rage"

`--name` es el nombre que saldrá en la lista de la consola. Deja una carpeta
llamada `card`: copia lo que hay dentro a la raíz de la tarjeta SD.

```
/roms/openbor/Beats of Rage.pak     el juego
/roms/openbor/Beats of Rage.gnw     su imagen: siempre con ese .pak
/covers/openbor/Beats of Rage.img   su portada
```

Opciones, para cuando hagan falta:

- `--slim` quita lo que el juego lleva dentro y no usa: ocupa menos.
- `--lazy`, si el juego se cierra con «out of memory». Muchos leen todos sus
  personajes al empezar; así, cada uno se lee cuando aparece.
- `--tables`, si aun así se cierra: las tablas de sombras y transparencias van
  en la imagen y no en la memoria de la consola.

Si un juego no puede funcionar en la consola, no lo prepara y dice por qué. Lo
mismo, herramienta a herramienta: [docs/preparing.es.md](docs/preparing.es.md).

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

## Juegos probados

| Juego | PC y emulador | Consola |
| --- | --- | --- |
| Beats of Rage | entero | entero |
| Double Dragon Advance | entero | entero |
| Double Dragon 3 | entero | entero, con su música |
| Rhythm of Destruction | entero | varias fases con su música; entero sin ella |
| Rage of the Streets (Streets of Rage) | entero | entero |
| Teenage Mutant Ninja Turtles (Tortugas Ninja) | entero | entero |
| Xenozoic Tales (Cadillacs and Dinosaurs) | entero | entero |
| Night Slashers X | entero | entero |
| BoR Xtra | entero | entero |
| Battletoads | entero | entero |
| Knights & Dragons (Tower of Doom, Shadow over Karameikos) | entero | entero |
| Strider | entero | entero |
| Megaman Forever (2022) | entero | entero |
| Golden Axe (remake: nueve versiones de la historia y un duelo) | entero | varias fases |
| He-Man (Masters of the Universe; es una demo de dos fases) | entero | entero |
| A Tale of Vengeance | entero | varias fases |
| Final Fight Apocalypse | entero | varias fases de sus dos modos |
| Captain Commando and the Avengers | entero | varias fases de sus dos modos |
| Double Dragon Gaiden | entero | varias fases |
| Double Dragon Extreme (Double Dragon 1, 2 y X, con tres versiones de cada uno) | entero | varias fases |
| Hyper Final Fight 2 | entero | varias fases |
| Mortal Kombat Trilogy | entero | varias fases de dos de sus tres modos |
| Mortal Kombat Unlimited | entero | varias fases |
| Splatterhouse 1, 2 y 3 (tres juegos) | enteros | varias fases de cada uno |
| Golden Axe: The Curse of Death Adder 3.0, He-Man (2020), TMNT Rescue Palooza | no: color de 32 bits | no |
| Ghosts'n Demons | no: pantalla de 480×272 | no |

«Entero» es que las herramientas de prueba han entrado en todas las fases y
han andado un rato por cada una, hasta el final: nadie los ha jugado todos de
principio a fin. Rage of the Streets, Teenage Mutant Ninja Turtles, Xenozoic
Tales, Night Slashers X, Battletoads, Knights & Dragons, Strider y Megaman
Forever son las versiones recortadas para el OpenBOR de la PS2.

Algunos de estos juegos traen más de un modo, hasta diez en Golden Axe y en
Double Dragon Extreme, y hay modos que salen bloqueados hasta que acabas el
juego. La tabla habla del primero; los demás se han recorrido enteros en el
PC, y solo algunos en el emulador.

## Qué funciona y qué no

- Los juegos de 320×240 y color de 8 bits hechos para OpenBOR hasta más o menos
  la 3.0 build 3400 son los que más opciones tienen.
- Los de color de 16 o 32 bits (`colourdepth` en `data/video.txt`) y los de alta
  resolución no caben en la consola.
- Los paquetes cifrados `.spk` no se pueden leer.
- El motor es el de 2011 (r3318). Un juego cuyos guiones usen funciones añadidas
  después se para con un error en la pantalla:
  [docs/engine-base.md](docs/engine-base.md) las enumera (en inglés).
- La primera vez que aparece un personaje, el juego puede pararse un instante
  mientras lo lee.
- Las ranuras de RETRO-GO no se pueden usar mientras el juego graba o reproduce
  una película (Movie Mode).

## Compilarlo

- El núcleo: `make -C port/gnw`, con el compilador Arm GNU (se usa el 15.2;
  `GCC_PATH=` dice dónde está). Genera `openbor.bin` y `openbor.ro`.
- Las herramientas del PC: `make -f port/pc/Makefile all`.

Cómo se consiguió que cupiera: [docs/console-fit.md](docs/console-fit.md) (en
inglés).

## Créditos

- [Senile Team](http://www.senileteam.com): Beats of Rage y el motor donde
  empezó todo.
- El equipo de [OpenBOR](https://github.com/DCurrent/openbor), que lo ha
  mantenido vivo desde entonces, y [rofl0r](https://github.com/rofl0r/openbor),
  cuya versión más ligera de OpenBOR 3.0 es la que se usa aquí.
- [sylverb](https://github.com/sylverb/game-and-watch-retro-go-sd): el firmware
  Retro-Go SD y las piezas para hacerle núcleos. La forma en que este núcleo se
  ejecuta desde la flash viene de dos archivos de su
  [núcleo de Neo Geo](https://github.com/sylverb/gngeo-retro-go-sd).
- [Matthew Conte](https://github.com/mattconte/tlsf): TLSF, que reparte la
  memoria.
- Los autores de cada juego.

## Licencia

Licencia Pública General de GNU, versión 2 ([COPYING](COPYING)), como el
firmware Retro-Go SD. Algunas partes conservan la suya, todas compatibles:
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) dice cuáles, y va con cada
descarga.

Los juegos, sus personajes y sus nombres son de sus dueños. Este proyecto no
tiene relación con ellos ni con Nintendo.
