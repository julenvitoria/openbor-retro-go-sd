# OpenBOR para la Game & Watch (Retro-Go SD)

[English](README.md) | **Español**

[OpenBOR](https://github.com/DCurrent/openbor) es el motor que nació de Beats of
Rage, el juego de lucha callejera en 2D de Senile Team, y con él se han hecho
cientos de juegos. Esto es ese motor convertido en un núcleo para la Nintendo
Game & Watch con el firmware **Retro-Go SD** de sylverb: preparas un juego, lo
copias a la tarjeta SD y se abre desde el menú de RETRO-GO como cualquier otro.

Es **experimental** y **no se incluye ningún juego**, ni aquí ni en las versiones
publicadas: el `.pak` lo pones tú. No todos los juegos de OpenBOR caben: mira
[qué no funciona](#qué-funciona-y-qué-no).

- [Qué necesitas](#qué-necesitas)
- [Instalación](#instalación)
- [Preparar un juego](#preparar-un-juego)
- [Botones](#botones)
- [Guardar la partida](#guardar-la-partida)
- [Juegos probados](#juegos-probados)
- [Qué funciona y qué no](#qué-funciona-y-qué-no)
- [Detalles conocidos](#detalles-conocidos)
- [Compilarlo](#compilarlo)
- [Créditos](#créditos) y [licencia](#licencia)

## Qué necesitas

- Una Game & Watch con tarjeta SD y el
  [firmware Retro-Go SD](https://github.com/sylverb/game-and-watch-retro-go-sd),
  v2.0.0-rc1 o posterior. Se ha probado en una consola con 64 MB de flash y los
  botones de la de Zelda; los de la de Mario solo se han comprobado en un
  emulador.
- `openbor-sd.zip`, de la
  [última versión](https://github.com/julenvitoria/openbor-retro-go-sd/releases).
- Un juego de OpenBOR: su archivo `.pak`. En un juego descargado para PC suele
  estar en la carpeta `Paks`.

## Instalación

1. Descomprime `openbor-sd.zip` en la raíz de la tarjeta SD. Deja `openbor.bin`
   y `openbor.ro` en `/cores/`. Van siempre juntos: al actualizar, cambia los
   dos.
2. Prepara cada juego, como se explica abajo, y cópialo a la tarjeta.
3. Los juegos salen en la pestaña **OpenBOR** de RETRO-GO.

## Preparar un juego

Abre [G&W Game Prep](https://julenvitoria.github.io/game-prep-retro-go-sd/) en el
navegador, dale el `.pak` del juego y descomprime lo que te devuelve en la raíz
de la tarjeta SD. No hay que instalar nada, y tus archivos no salen de tu
ordenador. Conoce varios de los juegos probados y elige sus opciones.

En un PC con Linux hay también herramientas que lo hacen sin la página:
[docs/preparing.es.md](docs/preparing.es.md).

## Botones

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

Qué cambia en la consola de Mario y cómo elegir otros botones:
[docs/playing.es.md](docs/playing.es.md#botones).

## Guardar la partida

- **Las ranuras de RETRO-GO** (PAUSE/SET) guardan en cualquier momento, pero **no
  se cargan después de actualizar el núcleo**.
- **La partida del propio juego** («Load Game» en su menú) se guarda al empezar
  cada fase, y sigue valiendo después de actualizar.

Más sobre las dos: [docs/playing.es.md](docs/playing.es.md#guardar-la-partida).

## Juegos probados

Se han probado 31 juegos en la consola. El autor, la versión, las opciones, la
velocidad y el estado de cada uno: **[docs/games.es.md](docs/games.es.md)**.

- **Enteros:** Beats of Rage, Double Dragon Advance, Double Dragon 3, Rhythm of
  Destruction (sin su música), Rage of the Streets, Teenage Mutant Ninja Turtles
  (Tortugas Ninja), Xenozoic Tales, Night Slashers X, BoR Xtra, Battletoads,
  Knights & Dragons, Strider, Megaman Forever, He-Man [*](#he-man).
- **Varias fases:** Golden Axe Remake, A Tale of Vengeance, Final Fight
  Apocalypse, Captain Commando and the Avengers, Double Dragon Gaiden, Double
  Dragon Extreme, Hyper Final Fight 2, Mortal Kombat Trilogy, Mortal Kombat
  Unlimited, Splatterhouse 1, 2 y 3, Hyper Duel, Castlevania: Moonlit Nocturne
  [*](#he-man), Sailor Moon, X-Men vs Street Fighter, Crime Buster.
- <a id="no-funcionan"></a>**No funcionan:** Golden Axe: The Curse of Death Adder
  3.0, He-Man (2020), TMNT Rescue Palooza, X-Men: Hunter for Mutants, Ghosts'n
  Demons, Contra: Locked 'N' Loaded, Castlevania: Vampire Hunters.
  [Por qué](docs/games.es.md#juegos-que-no-funcionan).

<a id="he-man"></a>\* Probado en una copia convertida; los originales no se pueden
preparar con estas herramientas.
[Por qué](docs/games.es.md#he-man-y-moonlit-nocturne).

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

## Detalles conocidos

- <a id="la-primera-vez-tarda-más"></a>**La primera vez tarda más.** Cada parte
  de un juego se copia a la flash de la consola la primera vez que hace falta,
  con una barra en la pantalla: de media, 13 segundos hasta el menú del juego y
  46 hasta la primera fase. Lo copiado se queda.
  [Cómo funciona](docs/playing.es.md#la-primera-vez-tarda-más).
- Algunos juegos se paran un instante en mitad de una fase. Lo que se ha visto,
  juego a juego: [docs/games.es.md](docs/games.es.md#detalles-conocidos).

¿Has encontrado un fallo? [Abre un issue](https://github.com/julenvitoria/openbor-retro-go-sd/issues/new?template=bug_report.yml):
el formulario pide lo que hace falta. Por favor, no adjuntes juegos.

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
