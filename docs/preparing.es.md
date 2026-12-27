# Preparar un juego, paso a paso

[English](preparing.md)

`prepare.py` hace todo esto de una vez (está en el [LÉEME](../README.es.md));
aquí va lo que hace, herramienta a herramienta. Las herramientas están en el
`openbor-tools-linux-x86_64.zip` de la versión publicada, o se compilan con
`make -f port/pc/Makefile mkimage pakmusic`.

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

4. Solo para los juegos que se quedan sin memoria porque sus personajes llevan
   scripts largos (Hyper Duel): haz que los personajes los compartan. El juego
   hace lo mismo; necesita el núcleo 0.1.11 o posterior:

       python3 pakshare.py hyper.pak hyper_shared.pak

5. Crea la imagen a partir del paquete que vayas a copiar (lleva las
   posiciones de ese paquete, así que rehazla cada vez que cambie):

       ./openbor_mkimage bor.pak bor.gnw

6. Parte la imagen en trozos, para que a la flash de la consola solo se copie
   lo que necesita cada fase:

       python3 pakchunks.py bor.pak bor.gnw

7. Copia `bor.pak` y `bor.gnw` a `/roms/openbor/`.

8. Opcional: una portada para el menú, sacada de la pantalla de título del
   juego (necesita Pillow, de Python). Cópiala a `/covers/openbor/` con el
   nombre del paquete:

       python3 pakcover.py bor.pak bor.img

## Imágenes de una versión anterior

Una imagen hecha con las herramientas de una versión anterior, de una pieza,
sigue funcionando: se copia entera a la flash de la consola en el primer
arranque («Almacenando en caché el juego»). Para que se copie por trozos, haz
el paso 6 con el paquete que está en la tarjeta; tarda un segundo. Los núcleos
anteriores a la v0.1.8 no entienden las imágenes en trozos y dicen «bad sprite
image».

En trozos o no, la imagen no debe pasar de lo que el firmware deja libre en la
flash: 61 MB en la consola donde se ha probado, que tiene 64.
