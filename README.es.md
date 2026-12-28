# kyty-photo-mode

[English](README.md)

Hace que el modo foto de GTA VI guarde las fotos en KytyPS5-Native (Linux). El juego le pide la captura a la consola y Kyty contesta que no puede. Este mod hace la captura con Spectacle y avisa al juego de que ya está.

Funciona con **PPSA01547 01.003.001**. Con otra versión no cambia nada.

## Instalar

Hace falta `g++` y Spectacle (KDE).

```
./compilar.sh
LD_PRELOAD=$PWD/foto.so kytyps5-run /ruta/a/PPSA01547.zar
```

Las fotos van a `GTA VI`, en tu carpeta de imágenes. Para usar otra, pon `FOTO_DIR`. Para otro programa de capturas, cambia `foto.sh`.

Si algo falla, el registro está en `$XDG_RUNTIME_DIR/kyty-foto.log`.
