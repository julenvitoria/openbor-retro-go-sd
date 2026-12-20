# OpenBOR para la Game & Watch (retro-go SD)

[English](README.md)

Un núcleo externo para el firmware retro-go SD que ejecuta juegos de
OpenBOR (módulos, `.pak`) en la Nintendo Game & Watch. El motor es la
«anallyst edition» de OpenBOR 3.0 hecha por rofl0r, basada en el SVN
oficial en la r3318 (2011); en [docs/engine-base.md](docs/engine-base.md)
se explica qué supone eso para los módulos hechos para versiones
posteriores.

**Experimental.** Probado en la consola con Beats of Rage y Double Dragon
Advance.

## Qué va en la tarjeta

```
/cores/openbor.bin          el núcleo
/cores/openbor.ro           sus datos de solo lectura; siempre con openbor.bin
/roms/openbor/<juego>.pak   el juego, con los nombres normalizados (ver abajo)
/roms/openbor/<juego>.gnw   la imagen del juego, hecha a partir de ese .pak
```

La consola tiene unos 790 KB de RAM para el motor, así que los dibujos,
los fondos, las fuentes y los textos del paquete se leen de la flash: la
imagen `.gnw` los lleva ya descodificados. El primer arranque de un juego
copia su imagen a la flash de la consola («Caching game file»); los
siguientes arranques con la misma imagen empiezan antes.

## Preparar un juego (PC, Linux)

Las herramientas están en el `openbor-tools-linux-x86_64.zip` de la
versión publicada (o compila `openbor_mkimage` con
`make -f port/pc/Makefile mkimage`; necesita libpng, libvorbisfile y zlib).

1. Normaliza los nombres del paquete (los paquetes antiguos guardan
   `DATA\SPRITES\X.GIF`; el motor busca `data/sprites/x.gif`):

       python3 paknorm.py BOR.PAK bor.pak

2. Opcional: quita lo que la consola no necesita, para ahorrar espacio en
   la tarjeta y tiempo de copia. Por ejemplo, las escenas de historia de
   Double Dragon Advance:

       python3 pakslim.py dda.pak dda_slim.pak --drop data/scenes/

3. Crea la imagen a partir del paquete que vayas a copiar (lleva las
   posiciones de ese paquete, así que rehazla cada vez que cambie):

       ./openbor_mkimage bor.pak bor.gnw

4. Copia `bor.pak` y `bor.gnw` a `/roms/openbor/`.

## Qué funciona y qué no

- Los módulos de 320×240 y color de 8 bits hechos para OpenBOR hasta más o
  menos la 3.0 build 3400 son los que más opciones tienen.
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

No se incluye ningún juego: ni los paquetes, ni las imágenes, ni las ROMs
forman parte de este repositorio ni de sus versiones publicadas.
