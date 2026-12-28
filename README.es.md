# OpenBOR para la Game & Watch (Retro-Go SD)

[English](README.md) | **Español**

[OpenBOR](https://github.com/DCurrent/openbor) es el motor que nació de Beats of
Rage, el juego de lucha callejera en 2D de Senile Team, y con él se han hecho
cientos de juegos. Esto es ese motor convertido en un núcleo para la Nintendo
Game & Watch con el firmware **Retro-Go SD** de sylverb: preparas un juego en el
PC, lo copias a la tarjeta SD y se abre desde el menú de RETRO-GO como
cualquier otro.

Es **experimental**. Se han probado [31 juegos](#juegos-probados) en la consola.
No todos los juegos de OpenBOR caben: mira [qué no funciona](#qué-funciona-y-qué-no).

**No se incluye ningún juego**, ni aquí ni en las versiones publicadas. El
`.pak` lo pones tú.

¿Has encontrado un fallo? [Abre un issue](https://github.com/julenvitoria/openbor-retro-go-sd/issues/new?template=bug_report.yml):
el formulario pide lo que hace falta. Por favor, no adjuntes juegos.

## Qué necesitas

- Una Game & Watch con tarjeta SD y el
  [firmware Retro-Go SD](https://github.com/sylverb/game-and-watch-retro-go-sd),
  v2.0.0-rc1 o posterior. Se ha probado en una consola con 64 MB de flash y los
  botones de la de Zelda; los de la de Mario solo se han comprobado en un
  emulador.
- `openbor-sd.zip`, para la tarjeta, de la
  [última versión](https://github.com/julenvitoria/openbor-retro-go-sd/releases).
- Para preparar los juegos, un navegador: la página
  [G&W Game Prep](https://julenvitoria.github.io/game-prep-retro-go-sd/) lo hace sin
  instalar nada, y tus archivos no salen de tu ordenador.
- O, para prepararlos sin la página, `openbor-tools-linux-x86_64.zip`, de esa
  misma versión, y un PC con Linux (x86-64, con glibc 2.34 o posterior, como la de Ubuntu 22.04)
  y Python 3, con libpng, libvorbisfile y zlib; y Pillow, de Python, si quieres
  portadas. En Ubuntu y Debian,
  esto instala lo que falte:

      sudo apt install python3 libpng16-16 libvorbisfile3 zlib1g python3-pil

- Un juego de OpenBOR: su archivo `.pak`. En un juego descargado para PC suele
  estar en la carpeta `Paks`.

## Instalación

1. Descomprime `openbor-sd.zip` en la raíz de la tarjeta SD. Deja `openbor.bin`
   y `openbor.ro` en `/cores/`. Van siempre juntos: al actualizar, cambia los
   dos.
2. Prepara cada juego, como se explica abajo, y cópialo a la tarjeta.
3. Los juegos salen en la pestaña **OpenBOR** de RETRO-GO.

## Preparar un juego

En el navegador: abre [G&W Game Prep](https://julenvitoria.github.io/game-prep-retro-go-sd/),
dale el `.pak` del juego y descomprime lo que te devuelve en la raíz de la
tarjeta SD. Conoce varios de los juegos probados y elige sus opciones.

En un PC con Linux: descomprime las herramientas y, desde su carpeta:

    python3 prepare.py BOR.PAK --name "Beats of Rage"

`--name` es el nombre que saldrá en la lista de la consola. Deja una carpeta
llamada `card`: copia lo que hay dentro a la raíz de la tarjeta SD.

```
/roms/openbor/Beats of Rage.pak     el juego
/roms/openbor/Beats of Rage.gnw     su imagen: siempre con ese .pak
/covers/openbor/Beats of Rage.img   su portada
```

Opciones, para cuando hagan falta. La tabla de [juegos probados](#juegos-probados)
dice con cuáles se preparó cada uno; para uno que no esté, empieza con
`--slim --lazy`:

- `--slim` quita lo que el juego lleva dentro y no usa: ocupa menos.
- `--lazy`, si el juego se cierra con «out of memory». Muchos leen todos sus
  personajes al empezar; así, los de cada fase se leen mientras carga, los que
  quepan, y los demás cuando aparecen.
- `--tables`, si aun así se cierra: las tablas de sombras y transparencias van
  en la imagen y no en la memoria de la consola.
- `--share`, para un juego cuyos personajes llevan scripts largos: usan una sola
  copia. Necesita el núcleo 0.1.11 o posterior.

Si los efectos de un juego vienen grabados tan flojos que la música los tapa
(Sailor Moon, Hyper Duel), se suben solos, y con ellos las canciones que estén
mucho más bajas que las demás.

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

Todos estos se han recorrido enteros en el PC y en un emulador de la consola (de
los tres últimos, solo unas fases en el emulador); «En la consola» es lo
que se ha probado en la propia consola. El tamaño y el SHA-1 de cada archivo,
para saber si el tuyo es el mismo:
[docs/games-tried.md](docs/games-tried.md) (en inglés).

| Juego | Autor | Versión | Preparado con | En la consola | Imágenes por segundo | Última versión probada |
| --- | --- | --- | --- | --- | --- | --- |
| Beats of Rage | Senile Team | el original | sin opciones | entero | 58-60 | 0.1.11 |
| Double Dragon Advance | Hungryman | 3.0 build 3366 | sin opciones | entero | 59-60 | 0.1.11 |
| Double Dragon 3: The Rosetta Stone | M-Impact | noviembre de 2015 | sin opciones | entero, con su música | 60 | 0.1.11 |
| Rhythm of Destruction | Mr.Q | 3.0 build 3366 | sin opciones | varias fases con su música; entero sin ella | 59-60 | 0.1.11 |
| Rage of the Streets (Streets of Rage) | no consta | edición para PS2 de Adriano_Oliveira, 2017/2023 | `--slim` | entero | 60 | 0.1.11 |
| Teenage Mutant Ninja Turtles (Tortugas Ninja) | no consta | edición para PS2 | `--slim` | entero | 58-60 | 0.1.11 |
| Xenozoic Tales (Cadillacs and Dinosaurs) | no consta | edición para PS2 | `--slim` | entero | 59-60 | 0.1.11 |
| Night Slashers X | BonusJZ | 2008, edición para PS2 | `--slim` | entero | 59-60 | 0.1.11 |
| BoR Xtra | Senile Team, DCEvolution.net | Xtra DC, 3.0 build 3366 | `--slim` | entero | 58-60 | 0.1.11 |
| Battletoads | bWWd | edición para PS2 | `--slim` | entero | 58-60 | 0.1.11 |
| Knights & Dragons (Tower of Doom, Shadow over Karameikos) | no consta | edición para PS2 de Adriano_Oliveira, 2026 | `--slim` | entero | 59-60 | 0.1.11 |
| Strider | no consta | edición para PS2 | `--slim` | entero | 59-60 | 0.1.11 |
| Megaman Forever | no consta | V. 2022, edición para PS2 | `--slim` | entero | 58-60 | 0.1.11 |
| Golden Axe Remake (nueve versiones de la historia y un duelo) | utunnels | Special Edition 1.0, 3.0 build 3366 | `--slim --lazy --tables` | varias fases | 35-60 | 0.1.11 |
| He-Man (Masters of the Universe; es una demo de dos fases) [*](#he-man) | no consta | no consta | convertido a 8 bits | entero | 60 | 0.1.11 |
| A Tale of Vengeance | AlexDC22 | no consta | `--slim --lazy` | varias fases | 41-60 | 0.1.11 |
| Final Fight Apocalypse | Mr.Q | 2nd Edition | `--slim --lazy` | varias fases de sus dos modos | 35-60 | 0.1.11 |
| Captain Commando and the Avengers | Gabo-Hanzo | 2008 | `--slim --lazy` | varias fases de sus dos modos | 44-60 | 0.1.11 |
| Double Dragon Gaiden | Gabo-Hanzo | 2007-2009, versión US | `--slim --lazy` | varias fases | 47-60 | 0.1.11 |
| Double Dragon Extreme (Double Dragon 1, 2 y X, con tres versiones de cada uno) | Mr.Q | no consta | `--slim --lazy` | varias fases | 46-60 | 0.1.11 |
| Hyper Final Fight 2 | Mr.Q | no consta | `--slim --lazy` | varias fases | 58-60 | 0.1.11 |
| Mortal Kombat Trilogy | bWWd | no consta | `--slim --lazy` | varias fases de dos de sus tres modos | 59-60 | 0.1.11 |
| Mortal Kombat Unlimited | Magggas | 2009 | `--slim --lazy` | varias fases | 57-60 | 0.1.11 |
| Splatterhouse 1: Deception of the Mask | Krauser | 2007-2008 | `--slim --lazy` | varias fases | 45-60 | 0.1.11 |
| Splatterhouse 2: Journey Through Hell | Krauser | 2007-2008 | `--slim --lazy` | varias fases | 45-60 | 0.1.11 |
| Splatterhouse 3: Back to Light | Krauser | 2007-2008 | `--slim --lazy` | varias fases | 45-60 | 0.1.11 |
| Hyper Duel | BonusJZ | 1.0 | `--lazy --tables --share` | varias fases | 59-60 | 0.1.11 |
| Castlevania: Moonlit Nocturne [*](#he-man) | no consta | no consta | convertido a 8 bits | varias fases | 60 | 0.1.11 |
| Sailor Moon | Kung Pow Productions | no consta | `--slim --lazy` | varias fases | 58-60 | 0.1.11 |
| X-Men vs Street Fighter: Galaxy Clash | no consta | no consta | `--slim --lazy` | varias fases | 58-60 | 0.1.11 |
| Crime Buster | Bloodbane | no consta | `--slim --lazy` | varias fases | 60 | 0.1.11 |

Las imágenes por segundo son las de la parte más lenta y la más rápida medidas
en la consola desde el 24 de diciembre de 2026, de unos segundos cada una, sobre
las 60 que puede enseñar. La última columna es la última versión con la que se probó cada
juego **en la consola**: el que no lleve 0.1.11 no se ha vuelto a probar allí
con ella.

Lo que todavía no va del todo fino en algunos: [Detalles conocidos](#detalles-conocidos).

El autor y la versión son los que enseña el propio juego o, si no los enseña,
los que constan donde se publicó; «no consta» es que no se han encontrado.
«3.0 build 3366» es la versión de OpenBOR para la que se publicó el paquete.
«Edición para PS2» es una versión recortada para el OpenBOR de la PS2.

<a id="he-man"></a>**He-Man y Moonlit Nocturne no se pueden preparar con estas
herramientas.** Los originales usan color de 32 y de 16 bits y `prepare.py` los
rechaza. Lo que se probó es una copia de cada uno convertida a color de 8 bits
para estas pruebas; ni las copias ni el conversor están publicados.

<a id="no-funcionan"></a>Estos no funcionan:

| Juego | Por qué |
| --- | --- |
| Golden Axe: The Curse of Death Adder 3.0 | color de 32 bits |
| He-Man (2020) | color de 32 bits |
| TMNT Rescue Palooza | color de 32 bits, y guiones para un OpenBOR más nuevo |
| X-Men: Hunter for Mutants | color de 32 bits y pantalla de 480×272 |
| Ghosts'n Demons | pantalla de 480×272 |
| Contra: Locked 'N' Loaded | color de 16 bits |
| Castlevania: Vampire Hunters | el motor lo cierra: un guion pide algo que esta versión no tiene |

«Entero» es que las herramientas de prueba han entrado en todas las fases y
han andado un rato por cada una, hasta el final: nadie los ha jugado todos de
principio a fin.

Algunos de estos juegos traen más de un modo, hasta diez en Golden Axe y en
Double Dragon Extreme, y hay modos que salen bloqueados hasta que acabas el
juego. La tabla habla del primero; los demás se han recorrido enteros en el
PC, y solo algunos en el emulador.

## Detalles conocidos

Lo que se ha visto en la consola que todavía no va del todo fino. Nada de esto
cierra el juego.

Con la 0.1.11:

| Juego | Qué pasa |
| --- | --- |
| Golden Axe Remake | una parada corta justo antes del primer jefe |
| Captain Commando | una parada de medio segundo en la primera fase |
| Final Fight Apocalypse | una parada de 0,3 segundos en una de sus fases avanzadas |
| A Tale of Vengeance | una parada de 0,6 segundos en una de sus fases avanzadas |

Visto con versiones anteriores, y sin volver a mirar con la 0.1.11:

| Juego | Qué pasa |
| --- | --- |
| Double Dragon Gaiden | paradas de 0,3 y 0,5 segundos en dos de sus fases avanzadas |
| BoR Xtra | hasta medio segundo la primera vez que eliges a un personaje; una o dos décimas en la mayoría de los demás |

**Esperas al entrar en una fase por primera vez.** Son los trozos que se copian,
con su barra. Jugando en orden, la mayoría de las fases nuevas tardan de 5 a 10
segundos y la más larga unos 20, calculado con lo que trae cada una y la
velocidad medida en la consola. Ir directamente a una fase avanzada tarda más,
porque no está nada de las anteriores: casi un minuto en Splatterhouse 1, A Tale
of Vengeance y Crime Buster, medido en la consola.

A los jefes de Hyper Duel, las pruebas solo han llegado en el emulador.

**Estas pruebas son cortas:** unos segundos en cada fase y, con la 0.1.11, solo
en dos, tres o cuatro fases de la mayoría de los juegos. En las que no se han
visitado puede haber más paradas como estas.

## Qué funciona y qué no

- Los juegos de 320×240 y color de 8 bits hechos para OpenBOR hasta más o menos
  la 3.0 build 3400 son los que más opciones tienen.
- Los de color de 16 o 32 bits (`colourdepth` en `data/video.txt`) y los de alta
  resolución no caben en la consola.
- Los paquetes cifrados `.spk` no se pueden leer.
- El motor es el de 2011 (r3318). Un juego cuyos guiones usen funciones añadidas
  después se para con un error en la pantalla:
  [docs/engine-base.md](docs/engine-base.md) las enumera (en inglés).
- Los personajes de una fase se leen mientras carga, los que quepan en la
  memoria. Cuando aparece uno de los demás, el juego puede pararse un instante.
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
- El nombre y el emblema de OpenBOR que salen en el menú de RETRO-GO son los de
  OpenBOR.
- Los autores de cada juego.

## Licencia

Licencia Pública General de GNU, versión 2 ([COPYING](COPYING)), como el
firmware Retro-Go SD. Algunas partes conservan la suya:
[THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) dice cuáles, y va con cada
descarga.

Los juegos, sus personajes y sus nombres son de sus dueños. Este proyecto no
tiene relación con ellos ni con Nintendo.
