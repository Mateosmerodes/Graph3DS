# Arquitectura

## Estructura

```
src/
  core/      g3.h (límites, errores, arena), num (escalar exacto/real/complejo), value (matrices),
             builtins (tabla de funciones y funciones reales compartidas), eval (evaluador del AST),
             symbols (variables/funciones de usuario), format (texto), fexpr (compilador rápido)
  parser/    parser (léxico + sintáctico), ast_print (AST -> texto)
  math/      rational (int64 con detección de desbordamiento), cplx, matrix, numeric
             (Ridders, Gauss-Kronrod, bisección, Newton, búsqueda de raíces), equation, symdiff,
             poly (forma normal polinómica acotada), symval (valores simbólicos), eigen
             (valores/vectores propios, raíces de polinomios), area (áreas entre funciones)
  graph2d/   plot2d (vista, muestreo adaptativo, discontinuidades)  [C puro]
  graph3d/   surface (malla, rango robusto, color, triángulos), curve (curvas paramétricas,
             caja común de la escena) [C puro]
             render3d + surface.v.pica (citro3d)                    [3DS]
  storage/   history (búfer circular), persist (defs/config)       [C puro]
  ui/        app (estado, despacho, sesión de edición, widgets), keyboard, editor [puro],
             catalog (categorías y plantillas) [puro], scr_home (inicio), scr_calc, scr_graph2d,
             scr_graph3d, scr_equation, scr_matrix, scr_lists (menús), scr_splash (arranque),
             theme.h (paleta y medidas de la identidad visual)
  platform/  main (bucle), gfx (citro2d, primitivas de marca), input (HID)  [3DS]
tests/       pruebas del motor y módulos puros (gcc del host)
tools/       make_icon.py
assets/      icon.png
gfx/         wordmark.png + brand.t3s (logotipo, se incrusta con tex3ds)
```

Todo lo marcado como puro (core, parser, math, plot2d, surface, storage, editor) compila sin
libctru y se prueba en el PC. La interfaz depende del motor, nunca al revés.

## Flujo de una operación

1. `parse_stmt` convierte el texto en `Stmt` (expresión, asignación, definición o ecuación) con
   un AST en una **arena** temporal (sin `malloc` por nodo, sin fugas: se reinicia en cada uso).
2. `eval_node` recorre el AST con un `EvalCtx` (ajustes, tabla de símbolos, locales, contador de
   pasos y profundidad). Cada nodo produce un `Value` (escalar `Num`, matriz o texto).
3. `Num` intenta mantener la forma exacta `(p/q)·√r·π^k` con enteros de 64 bits; ante
   desbordamiento o formas incompatibles pasa a `double` (marcado como aproximado).
4. El resultado se formatea (`fmt_value`) y se guarda en el historial como texto.

Las gráficas usan **el mismo analizador y las mismas funciones reales** (`rf_unary`,
`rf_binary`), pero compilan el AST a código de pila sobre `double` (`fexpr`) para evaluar miles
de puntos por fotograma. Las funciones de usuario se insertan en línea (con límite de
anidamiento) y las variables se pliegan como constantes.

## Registro de decisiones técnicas

| # | Decisión | Motivo |
|---|---|---|
| D1 | devkitPro (devkitARM r68, libctru 2.7.0, citro2d/citro3d) instalado con pacman en un MSYS2 propio | Es el ecosistema oficial; el instalador gráfico de 2018 está desfasado; MSYS2 no requiere administrador |
| D2 | C11 en lugar de C++ | Control de memoria, compilación simple con las reglas oficiales, mismo código en el host para pruebas |
| D3 | Motor propio en vez de una biblioteca simbólica | No hay CAS mantenido y ligero para ARM11; las necesidades (racionales, √, π, derivación) caben en ~3000 líneas verificables |
| D4 | Forma exacta `(p/q)·√r·π^k` con int64 | Cubre fracciones, raíces simplificadas y múltiplos de π (trigonometría exacta en múltiplos de π/12) sin aritmética de precisión arbitraria |
| D5 | Complejos en `double` (no exactos) | Simplicidad; los resultados complejos se marcan como aproximados |
| D6 | Matrices de `Num` | La eliminación gaussiana es exacta con fracciones y cae a decimal solo si desborda |
| D7 | Arena por evaluación + límites (nodos, profundidad, pasos) | Sin fugas ni fragmentación; ninguna expresión puede bloquear la consola |
| D8 | Multiplicación implícita con la misma precedencia que `*` | Convención de las calculadoras TI; documentada (`1/2x = x/2`) |
| D9 | Compilador `fexpr` para gráficas | Evaluar el AST con `Num` es lento para miles de puntos; se mantiene la semántica usando las mismas funciones reales |
| D10 | Muestreo 2D por columna + subdivisión hasta 1/64 px; salto > 8 px a esa escala = discontinuidad | Corta asíntotas (`1/x`, `tan`) y saltos (`floor`) sin unir ramas; presupuesto de 60 000 evaluaciones por función |
| D11 | citro3d con shader propio (posición + color) y sombreado en CPU | La PICA200 no tiene la canalización de OpenGL; el color por vértice basta y es estable |
| D12 | Ejes 3D como cintas de triángulos | La PICA200 no dibuja líneas |
| D13 | Malla calculada por filas en ~10 ms por fotograma | Interfaz reactiva, barra de progreso y cancelación (B) |
| D14 | Estéreo solo en el modo 3D y con interruptor | Pedido en el enunciado; con `Mtx_PerspStereoTilt` y dos objetivos de render |
| D15 | Persistencia en texto (`defs.txt` re-ejecutable) | Sencillo, editable, sin versión binaria; exactitud preservada |
| D16 | Marca de aproximación "aprox." en lugar de `≈` o `~` | La fuente del emulador no tiene esos glifos; no se puede verificar la de la consola |
| D17 | Pruebas sin dependencias (marco propio en `tests/test.h`) | Reproducible con cualquier gcc |

## Errores corregidos durante el desarrollo (verificados)

- Orden de evaluación de argumentos: `chk(c, f(&r), r)` leía `r` antes de calcularlo (fallo de
  segmentación con matrices). Ahora los ayudantes reciben punteros.
- `__int128` no existe en ARM de 32 bits: comparación racional exacta por fracciones continuas.
- `f(x) = ...` con nombre predefinido (`cos(x) = x`) se trataba como definición: ahora es ecuación.
- Newton se estancaba en raíces múltiples: el paso de la derivada numérica se adapta al último paso.
- citro3d: `C3D_GetBufInfo()` marca el estado como modificado; sin volver a llamarlo, la malla
  se dibujaba con el búfer de los ejes.
- citro2d no restaura la mezcla alfa: si el render 3D la cambia, el texto sale como bloques.
- `ed_set` dejaba un byte inicial UTF-8 suelto al truncar (detectado por las pruebas).

## Graph3DS 2.0: decisiones añadidas

| # | Decisión | Motivo |
|---|---|---|
| D18 | Escena 3D en un único búfer y `C3D_DrawArrays` por rangos (malla completa y reducida) | `C3D_DrawElements` con cambio de búfer colgaba la GPU de una Old 3DS real |
| D19 | Curvas 3D como dos cintas cruzadas | La PICA200 no dibuja líneas; dos cintas se ven desde cualquier ángulo |
| D20 | Presupuestos explícitos: 72 000 vértices de escena, 9 000 líneas en modo CPU, 120 000 evaluaciones por área | Ninguna escena ni cálculo puede desbordar búferes ni bloquear la consola |
| D21 | Área = suma de ∫|f−g| por tramos entre intersecciones | Correcta aunque se escape alguna intersección; integral con signo aparte |
| D22 | `MODE_HOME` al final del enum, primera en las pestañas | No cambia los valores de los modos existentes |
| D23 | Catálogo de la pantalla de inicio como datos puros | Una prueba ejecuta todas las plantillas con el motor real |

## Graph3DS 2.1: identidad visual Esmerodes

Guía de marca: `claudehouse/esmerodes-identidad-visual-v0.1.md`; logotipos en
`claudehouse/Logo_Esmerodes/` (no se modifican).

| # | Decisión | Motivo |
|---|---|---|
| D24 | Toda la paleta en `src/ui/theme.h`: neutros de la marca (Obsidian `#090909`, Off-white `#F4F4F2`, grafitos) y acento óxido en tres tonos: `COL_RUST #B4472A` (rellenos), `COL_ACCENT #E07045` (texto, 6:1 sobre negro), `COL_ACCENT_D #4A1E12` (fondos teñidos) | La marca fija la estructura en blanco y negro y deja el acento a cada proyecto; el óxido base no llega a 4.5:1 como texto, de ahí el tono claro |
| D25 | Errores en `#FF4F7B` (rosa frambuesa), no rojo | Que un error no se confunda con el acento |
| D26 | Esquina inferior derecha cortada (`gfx_cut_rect`, `CUT_S/M/L`) y barras con extremo en diagonal (`gfx_slant_bar`) en lugar de esquinas redondeadas | Lenguaje geométrico derivado de los cortes del símbolo; además, 3 objetos de citro2d por rectángulo en vez de 7 |
| D27 | Símbolo dibujado con 10 triángulos a partir de los polígonos del SVG oficial (`gfx_brand_symbol`) | Nítido a cualquier tamaño sin textura; geometría exacta, sin redibujarlo |
| D28 | Logotipo "Esmerodes" como textura RGBA8 incrustada (`gfx/wordmark.png` 260×35, derivado del PNG blanco oficial; `gfx/brand.t3s` → tex3ds → bin2o) y teñido con `C2D_PlainImageTint` | La tipografía del logotipo no existe en la consola; tamaño 1:1 en pantalla, sin escalar |
| D29 | Pantalla de arranque de 110 fotogramas (`scr_splash.c`), se salta con cualquier entrada pasando al fundido de salida | Breve y precisa (guía: animaciones rápidas y justificadas) |
| D30 | Primer color de gráficas 2D y de objetos 3D = óxido (`GRAPH_COLORS[0]`, `PAL[0]`) | La primera función lleva el color del proyecto; los demás colores siguen siendo distintos entre sí |
