# OpenBOR para la Game & Watch (retro-go SD)

[English](README.md)

Un núcleo externo para el firmware retro-go SD que ejecuta juegos de
OpenBOR (módulos, `.pak`) en la Nintendo Game & Watch. El motor es la
«anallyst edition» de OpenBOR 3.0 hecha por rofl0r, basada en el SVN
oficial en la r3318 (2011); en [docs/engine-base.md](docs/engine-base.md)
se explica qué supone eso para los módulos hechos para versiones
posteriores.

**Experimental.** Los [juegos probados](#juegos-probados) hasta ahora están
más abajo.

## Qué va en la tarjeta

```
/cores/openbor.bin          el núcleo
/cores/openbor.ro           sus datos de solo lectura; siempre con openbor.bin
/roms/openbor/<juego>.pak   el juego, con los nombres normalizados (ver abajo)
/roms/openbor/<juego>.gnw   la imagen del juego, hecha a partir de ese .pak
/covers/openbor/<juego>.img opcional: su portada, para los temas con portadas
```

La consola tiene unos 940 KB de RAM para el motor, así que los dibujos,
los fondos, las fuentes y los textos del paquete se leen de la flash: la
imagen `.gnw` los lleva ya descodificados, partida en trozos de hasta 1 MB.
Cada trozo se copia a la flash de la consola la primera vez que hace falta,
con una barra en la pantalla: lo que usan todas las fases al abrir el juego,
un personaje cuando lo eliges y lo que trae una fase antes de que empiece. Lo
copiado se queda ahí, también con la consola apagada, y esa espera no vuelve
hasta que otros juegos necesitan el sitio: entonces se pisa lo más antiguo, y
solo eso se copia otra vez. Al cargar una ranura de RETRO-GO se copia primero
lo que necesita ese momento del juego.

Una imagen hecha con las herramientas de una versión anterior, de una pieza,
sigue funcionando: se copia entera en el primer arranque («Almacenando en
caché el juego»). Un núcleo anterior no entiende las imágenes nuevas. En
trozos o no, la imagen no debe pasar de lo que el firmware deja libre en la
flash: 61 MB en la consola donde se ha probado, que tiene 64.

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

Las ranuras del menú de RETRO-GO solo valen con la versión del núcleo que las
hizo: al cambiarlo no se cargan y el juego empieza de cero. Las partidas del
propio juego («Load Game») y los récords siguen ahí.

Hasta la v0.1.5 los botones eran otros. Los juegos que ya habías jugado pasan
solos a los de la tabla, también aquellos en los que los habías cambiado:
vuelve a ponerlos si los prefieres.

## Preparar un juego (PC, Linux)

Las herramientas están en el `openbor-tools-linux-x86_64.zip` de la
versión publicada (o compila `openbor_mkimage` y `openbor_pakmusic` con
`make -f port/pc/Makefile mkimage pakmusic`; necesitan libpng,
libvorbisfile y zlib). Una sola orden lo hace todo:

    python3 prepare.py BOR.PAK --name "Beats of Rage"

Deja en la carpeta `card` el juego, su imagen y su portada, dentro de las
carpetas que les tocan en la tarjeta: copia lo que hay dentro a la raíz de la
SD. `--name` es el nombre que saldrá en la lista del menú. Con `--slim` quita
además lo que el juego lleva dentro y no usa (paso 2 de abajo). `--lazy` es
para un juego que se cierra con «out of memory»: muchos leen todos sus
personajes al empezar, y así cada uno se lee cuando aparece. Si aun así se
cierra, añade `--tables`: las tablas de sombras y transparencias van en la
imagen y no en la RAM. Si un juego no cabe en la consola (alta resolución,
color de 16/32 bits), lo dice y no lo prepara. La portada necesita Pillow, de Python; sin él se hace todo lo demás.

### Paso a paso

Lo que hace `prepare.py`, herramienta a herramienta:

1. Normaliza los nombres del paquete (los paquetes antiguos guardan
   `DATA\SPRITES\X.GIF`; el motor busca `data/sprites/x.gif`):

       python3 paknorm.py BOR.PAK bor.pak

2. Opcional: quita lo que la consola no necesita, para ahorrar espacio en
   la tarjeta y tiempo de copia. `--unused` quita la música, las escenas,
   los personajes y los fondos que nada en el juego nombra: la mitad de los
   132 MB de BoR Xtra es de otra edición suya. `--drop` quita lo que elijas;
   por ejemplo, las escenas de historia de Double Dragon Advance:

       python3 pakslim.py borx.pak borx_slim.pak --unused
       python3 pakslim.py dda.pak dda_slim.pak --drop data/scenes/

   Guarda el paquete original: `--unused` no ve los nombres que un script
   compone mientras corre el juego.

3. Solo para los juegos con música Ogg (`data/music/*.ogg`, como Double
   Dragon 3): conviértela al formato propio del motor. La consola no tiene
   memoria para un descodificador Ogg, así que sin este paso el juego no
   tiene música. No cambia nada más del paquete, y los que no llevan Ogg no
   lo necesitan:

       ./openbor_pakmusic dd3.pak dd3_music.pak

4. Crea la imagen a partir del paquete que vayas a copiar (lleva las
   posiciones de ese paquete, así que rehazla cada vez que cambie):

       ./openbor_mkimage bor.pak bor.gnw

5. Parte la imagen en trozos, para que a la flash de la consola solo se copie
   lo que necesita cada fase:

       python3 pakchunks.py bor.pak bor.gnw

6. Copia `bor.pak` y `bor.gnw` a `/roms/openbor/`.

7. Opcional: una portada para el menú, sacada de la pantalla de título del
   juego (necesita Pillow, de Python). Cópiala a `/covers/openbor/` con el
   nombre del paquete:

       python3 pakcover.py bor.pak bor.img

## Juegos probados

No se incluye ninguno, ni aquí ni en las versiones publicadas: el `.pak` lo
pones tú.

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

- Los módulos de 320×240 y color de 8 bits hechos para OpenBOR hasta más o
  menos la 3.0 build 3400 son los que más opciones tienen.
- Los enemigos se cargan cuando aparecen y los personajes jugables cuando se
  eligen, así que caben módulos con muchos (BoR Xtra tiene nueve, dos de
  ellos secretos).
- Los módulos de color de 16/32 bits (`colourdepth` en `data/video.txt`) y
  los de alta resolución no caben.
- Los paquetes cifrados `.spk` no se pueden leer.
- Los módulos que usan funciones de script añadidas después de la r3318 se
  paran con un error en la pantalla
  ([docs/engine-base.md](docs/engine-base.md) las enumera).

## Compilar

- Núcleo de la consola: `make -C port/gnw` (toolchain Arm GNU; el SDK de
  núcleos externos está en `port/gnw/sdk`) genera `port/gnw/openbor.bin` y
  `openbor.ro`.
- Ejecutable y herramientas del PC: `make -f port/pc/Makefile all`.

## Licencia

El proyecto en su conjunto está bajo la Licencia Pública General de GNU,
versión 2 ([COPYING](COPYING)), porque el núcleo enlaza el puente de
núcleos externos del firmware (`port/gnw/sdk`), que es GPL v2. Algunas
partes conservan su propia licencia:

- OpenBOR (`third_party/openbor`): BSD de 3 cláusulas,
  [third_party/openbor/LICENSE](third_party/openbor/LICENSE).
- TLSF (`third_party/tlsf`): BSD de 3 cláusulas, aviso en `tlsf.h`.
- sd_onecmd (`port/gnw/sd_onecmd`), lecturas y escrituras enteras en la
  tarjeta SD: MIT, [port/gnw/sd_onecmd/LICENSE](port/gnw/sd_onecmd/LICENSE).

No se incluye ningún juego: ni los paquetes, ni las imágenes, ni las ROMs
forman parte de este repositorio ni de sus versiones publicadas.
