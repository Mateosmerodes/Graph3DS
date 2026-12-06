# Graph3DS

Calculadora científica gráfica nativa para **Nintendo 3DS** (homebrew `.3dsx`), escrita en C11
sobre devkitARM, libctru, citro2d y citro3d.

- **Calculadora** con analizador de expresiones (AST), resultados exactos (fracciones, raíces
  `2√2`, múltiplos de `π`), números complejos, matrices y vectores, historial, memoria
  (MS/MR/M+/M−/MC) y variables/funciones de usuario (`a = 2`, `f(x) = sin(x)`, `h(x,y) = x*y`).
- **Gráficas 2D**: hasta 6 funciones simultáneas con color y estilo, zoom, desplazamiento,
  cursor de trazado, evaluación en un punto y ajuste automático del eje Y. Corta asíntotas y
  discontinuidades.
- **Áreas**: área entre dos funciones (o bajo una curva): intersecciones, integral con
  signo y área geométrica, sombreado y avisos de convergencia.
- **Gráficas 3D**: hasta 4 objetos (superficies `z = f(x,y)` y curvas paramétricas) con la GPU
  (citro3d), sombreado, malla reducida mientras se mueve la cámara, 3D estereoscópico con
  intensidad ajustable.
- **Simbólico acotado**: variables libres, definiciones diferidas `A := expr`, matrices
  simbólicas hasta 6×6 (det, inversa, polinomio característico), valores y vectores propios
  exactos cuando es posible.
- **Vectores y complejos**: `dot`, `cross`, `unit`, `angle`, `grad`/`div`/`rot`; forma polar
  `r∠θ`, conversiones y polinomios de grado ≤ 4 con coeficientes complejos.
- **Ecuaciones**: solución exacta de grado 1 y 2 (incluidas raíces complejas), búsqueda numérica
  (bisección + Newton) para el resto y sistemas lineales n×n con fracciones.
- **Cálculo**: derivadas numéricas (Ridders) con estimación de error, integrales (Gauss-Kronrod
  adaptativo), sumas/productos y **derivación simbólica limitada** (`diff(x^3,x)` → `3*x^2`).
- **Pantalla de inicio por categorías** (estilo Casio) con ejemplos listos para calcular.
- Interfaz propia para las dos pantallas: resultados/gráficas arriba, editor + teclado
  científico táctil abajo. Pantalla táctil y botones físicos funcionan a la vez.
- **Identidad visual Esmerodes** (2.1): base negro/blanco/grafito, acento **óxido** propio
  del proyecto, esquinas cortadas en diagonal y pantalla de arranque con el logotipo.

> Estado: versión 2.1.0 verificada en el emulador Azahar (907 pruebas automáticas). En una Old
> 3DS real solo se ha confirmado (por el usuario) el modo 3D de la 0.1.2; las novedades de la
> 2.0 y 2.1 están **pendientes de probar en hardware** (ver [docs/PRUEBAS.md](docs/PRUEBAS.md)).

## Compilación

Requisitos: devkitPro (devkitARM, libctru, citro2d, citro3d, 3dstools, picasso) y `make`.
Instalación completa y probada en Windows: [docs/COMPILAR.md](docs/COMPILAR.md).

```bash
make            # -> Graph3DS.3dsx y Graph3DS.smdh
make test       # pruebas automatizadas en el PC (gcc del host)
make dist       # -> dist/3ds/Graph3DS/Graph3DS.3dsx
```

En Windows con MSYS2: `build.bat`, `build.bat test`, `build.bat dist`.

## Instalación en la consola

1. Copia `Graph3DS.3dsx` a la tarjeta SD en `/3ds/Graph3DS/Graph3DS.3dsx`.
2. Abre el Homebrew Launcher y elige **Graph3DS**.
3. Los datos se guardan en `sdmc:/3ds/Graph3DS/` (`config.ini`, `defs.txt`, `history.txt`).

## Documentación

| Documento | Contenido |
|---|---|
| [docs/MANUAL.md](docs/MANUAL.md) | Guía de uso: modos, controles, sintaxis y funciones |
| [docs/ARQUITECTURA.md](docs/ARQUITECTURA.md) | Módulos, flujo de datos y registro de decisiones técnicas |
| [docs/PRUEBAS.md](docs/PRUEBAS.md) | Pruebas automatizadas, en emulador, lista para hardware real y rendimiento |
| [docs/FORMATOS.md](docs/FORMATOS.md) | Formato de los archivos guardados |
| [docs/COMPILAR.md](docs/COMPILAR.md) | Instalación reproducible del entorno y compilación |
| [docs/DEPENDENCIAS.md](docs/DEPENDENCIAS.md) | Manifiesto de dependencias, versiones y licencias |

## Licencia

MIT (ver [LICENSE](LICENSE)). Las bibliotecas enlazadas (libctru, citro2d, citro3d) usan la
licencia zlib. Proyecto homebrew no oficial, sin relación con Nintendo.
