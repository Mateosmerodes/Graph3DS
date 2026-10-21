# Manifiesto de dependencias

## Enlazadas en el ejecutable

| Paquete | Versión | Licencia | Uso |
|---|---|---|---|
| libctru | 2.7.0-1 | zlib | servicios del sistema, HID, APT, gráficos base |
| citro3d | 1.7.1-2 | zlib | GPU PICA200 (superficies 3D) |
| citro2d | 1.7.0-1 | zlib | dibujo 2D, texto con la fuente del sistema |
| devkitarm-newlib | 4.6.0.20260123-5 | varias (BSD) | biblioteca C (`libm`, `stdio`) |

No se usan otras bibliotecas: el motor matemático (racionales, complejos, matrices, métodos
numéricos, derivación simbólica) es código propio.

## Herramientas de compilación (no se distribuyen)

| Paquete | Versión |
|---|---|
| devkitARM | r68-1 |
| devkitarm-gcc | 16.1.0-1 |
| devkitarm-binutils | 2.46.0-1 |
| devkitarm-rules | 1.6.0-4 |
| devkitarm-crtls | 1.2.6-1 |
| 3dstools (3dsxtool, smdhtool) | 1.3.1-3 |
| picasso (ensamblador de shaders) | 2.7.2-3 |
| tex3ds | 2.3.0-4 |
| general-tools (bin2s) | 1.4.4-1 |
| make | 4.4.1-3 |
| devkitpro-keyring | 20241017-2 |

## Solo para pruebas y desarrollo en el PC

| Herramienta | Versión | Origen |
|---|---|---|
| MSYS2 base | 2026-09-27 | github.com/msys2/msys2-installer |
| mingw-w64-ucrt-x86_64-gcc | 16.2.0-6 | repositorio MSYS2 |
| mingw-w64-ucrt-x86_64-gdb | 18.1-3 | repositorio MSYS2 |
| Python | 3.13.5 (ya instalado) | generación del icono |
| Azahar (emulador, GPL-3.0) | 2126.2 | github.com/azahar-emu/azahar, digest SHA-256 verificado |

## Recursos

- `assets/icon.png`: generado por `tools/make_icon.py` (propio).
- Fuente: la fuente del sistema de la consola (no se distribuye).
