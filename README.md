# kyty-photo-mode

[Español](README.es.md)

Makes the photo mode of GTA VI save photos on KytyPS5-Native (Linux). The game asks the console for a screenshot and Kyty answers that it can't. This mod takes the screenshot with Spectacle and tells the game it's done.

Works with **PPSA01547 01.003.001**. With any other version it changes nothing.

## Install

You need `g++` and Spectacle (KDE).

```
./compilar.sh
LD_PRELOAD=$PWD/foto.so kytyps5-run /path/to/PPSA01547.zar
```

Photos go to `GTA VI` in your pictures folder. To use another one, set `FOTO_DIR`. For another screenshot program, change `foto.sh`.

If something fails, the log is `$XDG_RUNTIME_DIR/kyty-foto.log`.
