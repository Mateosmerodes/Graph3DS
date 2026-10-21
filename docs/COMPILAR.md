# Compilación reproducible

## Entorno verificado (21-10-2026)

- Windows 11 Pro 10.0.26300, sin permisos de administrador.
- MSYS2 base `2026-09-27` (SHA-256 del archivo `msys2-base-x86_64-20260927.tar.xz`:
  `ea2f31a0b6ade63914ce441ffb022f0f6aa96982bfefa2326460a26d5fb01322`, verificado) extraído en
  `%USERPROFILE%\msys64`.
- Repositorios pacman oficiales de devkitPro (`dkp-libs`, `dkp-windows`).
- Versiones exactas: ver [DEPENDENCIAS.md](DEPENDENCIAS.md).

## Instalación paso a paso (Windows)

1. Descargar y verificar MSYS2 base desde <https://github.com/msys2/msys2-installer/releases>
   y extraerlo (no requiere instalador ni administrador). Iniciar una vez:
   `%USERPROFILE%\msys64\usr\bin\bash.exe -lc "true"` (crea el anillo de claves de pacman).
2. Importar y firmar la clave de devkitPro (WinterMute,
   `BC26F752D25B92CE272E0F44F7FD5492264BB9D0`) desde `keyserver.ubuntu.com`:
   ```
   pacman-key --recv BC26F752D25B92CE272E0F44F7FD5492264BB9D0 --keyserver keyserver.ubuntu.com
   pacman-key --lsign BC26F752D25B92CE272E0F44F7FD5492264BB9D0
   ```
3. Añadir a `/etc/pacman.conf`:
   ```
   [dkp-libs]
   Server = https://pkg.devkitpro.org/packages

   [dkp-windows]
   Server = https://pkg.devkitpro.org/packages/windows/$arch/
   ```
4. Instalar el paquete `devkitpro-keyring` (incluye la clave de firma de las bases de datos).
   Se descargó `devkitpro-keyring-20241017-2-any.pkg.tar.zst`, se comprobó su firma
   (“Good signature from Dave Murphy (WinterMute)”) y se instaló con `pacman -U`.
5. `pacman -Sy` y después:
   ```
   pacman -S --needed 3ds-dev make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gdb
   ```
   (`mingw-w64-ucrt-x86_64-gcc` solo se usa para las pruebas en el PC.)

En Linux/macOS se usa el instalador oficial `dkp-pacman` y `sudo dkp-pacman -S 3ds-dev`.

## Compilar

```bash
make          # Graph3DS.3dsx, Graph3DS.smdh, Graph3DS.elf
make test     # compila tests/ con el gcc del host y escribe tests/results.txt
make dist     # copia el .3dsx a dist/3ds/Graph3DS/
make clean
```

Desde Windows: `build.bat [objetivo]` (localiza MSYS2 en `%USERPROFILE%\msys64`,
`C:\devkitPro\msys2` o `C:\msys64`; se puede fijar con la variable `MSYS2_ROOT`).

El icono `assets/icon.png` (48×48) se regenera con `python tools/make_icon.py assets/icon.png`.

## .cia

No se genera. Requiere `makerom` y `bannertool`, que no forman parte de los repositorios
oficiales de devkitPro; el formato `.3dsx` es el recomendado para homebrew con el
Homebrew Launcher.
