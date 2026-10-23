# Graph3DS 2.0: auditoría y plan de cambios

## A. Auditoría de la versión de referencia (v0.1.2, etiqueta git `v0.1.2`)

### Entorno y compilación
- C11, devkitARM r68 (gcc 16.1.0), libctru 2.7.0, citro2d 1.7.0, citro3d 1.7.1; `make` con
  `3ds_rules` (sin CMake). Pruebas en el PC con gcc 16.2.0 (MSYS2 ucrt64).
- Compilación de referencia: sin errores ni avisos. Pruebas: **471 superadas, 0 fallidas**.
- Ejecutable: `.text` 405 KB, `.data` 7 KB, `.bss` 1.72 MB; pila 256 KB (`__stacksize__`).
  Mayores bloques estáticos: arena de evaluación 768 KB, trazos 2D 141 KB, arenas de análisis
  2 × 128 KB, malla 3D 96 KB + 47 KB.

### Componentes
| Componente | Archivos | Estado |
|---|---|---|
| Punto de entrada y bucle | `platform/main.c` | completo |
| Gráficos 2D / texto | `platform/gfx.c` (citro2d) | completo |
| Entrada | `platform/input.c` (autorrepetición, táctil, Circle Pad) | completo |
| Parser + AST | `parser/` | completo; límites: 256 bytes, 1024 nodos, profundidad 64 |
| Evaluador | `core/eval.c` | completo; arena por evaluación, límite de 2 M pasos |
| Números | `core/num.c` (exacto (p/q)·√r·π^k, real, complejo double) | completo |
| Matrices | `math/matrix.c` (Num: exactas con fracciones) | sin valores propios ni elementos simbólicos |
| Vectores | como matrices 1×n / n×1: `dot`, `cross` (3D validado), `norm` | sin unitario, ángulo, grad/div/rot |
| Complejos | `math/cplx.c` (double, ramas principales) | sin entrada en forma polar con ∠, formato global, ecuaciones complejas solo cuadráticas reales |
| Simbólico | `math/symdiff.c` (derivadas + simplificación local) | sin forma normal; los resultados simbólicos son texto |
| Ecuaciones | `math/equation.c` | exactas grado ≤ 2, numéricas en intervalo |
| Gráficas 2D | `graph2d/plot2d.c` + `ui/scr_graph2d.c` | sin intersecciones ni áreas |
| Gráficas 3D | `graph3d/surface.c`, `render3d.c` + shader | una superficie, malla fija; sin curvas ni LOD |
| Persistencia | `storage/` (config.ini, defs.txt, history.txt) | completa (se conserva) |
| Interfaz | `ui/` (5 pestañas + menú START) | sin pantalla de categorías |

### Fallos encontrados y corregidos en hardware (Old 3DS)
- `C3D_DrawElements` + cambio de búfer a mitad de fotograma colgaba la GPU (en el emulador
  funcionaba). Corregido en 0.1.2: un único búfer, `C3D_DrawArrays`. **Verificado por el usuario
  en Old 3DS.**

### APIs disponibles comprobadas
- Tiempos: `C3D_GetDrawingTime()` (GPU), `C3D_GetProcessingTime()`, `C3D_GetCmdBufUsage()`.
- Estéreo real: dos objetivos de render (ojo izq./der.), `gfxSet3D`, `Mtx_PerspStereoTilt`,
  `osGet3DSliderState`. La ruta ya existe y se comprobó en el emulador en modo lado a lado;
  **no se ha comprobado en la consola**.
- Modelo: `APT_CheckNew3DS`.

### Rendimiento
No hay mediciones en hardware todavía. La app muestra la CPU por fotograma (menú START), el
tiempo de muestreo 2D y el de cálculo de la malla 3D.

## B. Plan

Principio: cambios incrementales sobre la arquitectura existente, un commit por bloque, pruebas
de regresión antes de tocar cada parte. Se conservan todas las funciones de la 0.1.2 y la
persistencia.

| Fase | Cambios | Archivos | Pruebas |
|---|---|---|---|
| 1 | Auditoría (este documento), métricas GPU en pantalla | `PLAN_2.0.md`, `render3d.c`, `scr_lists.c` | suite actual (471) |
| 2 | Rendimiento 3D: niveles de detalle (malla completa y reducida en el mismo búfer), malla reducida mientras se mueve la cámara o si el tiempo de GPU supera el presupuesto, refinamiento progresivo de baja a alta resolución, calidad máxima configurable | `render3d.c`, `surface.c`, `scr_graph3d.c` | pruebas de `surface` (LOD), medición en emulador |
| 3 | Núcleo simbólico acotado: valor `VAL_EXPR` (expresión), forma normal polinómica multivariable con coeficientes racionales exactos (expandir y agrupar), átomos opacos para funciones no polinómicas, modo "variables libres simbólicas" solo en contextos explícitos | `core/value`, `core/eval.c`, nuevo `math/poly.c` | pruebas de expansión, agrupación, límites de términos |
| 4 | Matrices: celdas con expresiones (se reevalúan con las variables globales), operaciones simbólicas (+, −, ×, k·A, trans, det por cofactores n ≤ 4, inversa = adj/det n ≤ 4, potencias), polinomio característico exacto, valores propios (raíces racionales y cuadráticas exactas; resto numérico etiquetado) y vectores propios con verificación ‖Av−λv‖; editor con cualquier letra A–F; límite 6×6 para lo simbólico | `math/matrix.c`, nuevo `math/eigen.c`, `ui/scr_matrix.c` | det/inv simbólicos conocidos, valores propios conocidos, singulares |
| 5 | Vectores: `unit`, `angle`, editor de vectores con nombre; `grad`, `div`, `rot` (simbólico; evaluación en un punto; diferencias finitas si no hay derivada simbólica). Complejos: entrada `r∠θ`, conversiones por resultado, formato contextual, polinomios de grado 1–4 con coeficientes complejos (exacto para grado ≤ 2 real, Aberth numérico etiquetado en el resto, multiplicidades, verificación por sustitución) | `math/vector.c`, `math/polyroots.c`, `parser`, `ui` | casos de la especificación |
| 6 | Gráficas 3D: varios objetos (superficies y curvas paramétricas) activables, rango común, control de intensidad estéreo con límite | `graph3d/`, `scr_graph3d.c` | muestreo de curvas, objetos múltiples |
| 7 | 2D: intersecciones, selección de límites, área geométrica frente a integral con signo, sombreado. Interfaz por categorías (pantalla principal tipo Casio) | `scr_graph2d.c`, `ui/app.c`, nuevas pantallas | intersecciones y áreas conocidas |

### Riesgos
- **Memoria y tiempo de lo simbólico**: el número de términos crece rápido (det 6×6 genérico =
  720 términos). Límite de términos por polinomio y de tamaño de matriz para operaciones
  simbólicas; si se supera, error "Resultado simbólico demasiado grande" (nunca un resultado falso).
- **Valores propios complejos**: las matrices no admiten complejos; los valores propios
  complejos se muestran, pero sus vectores propios no (se indicará).
- **GPU de la Old 3DS**: el emulador no reproduce sus límites (lo demostró el fallo de
  `C3D_DrawElements`). Cada cambio de render necesita validación en la consola.
- **Interfaz**: pasar de pestañas a categorías cambia hábitos; L/R seguirán recorriendo modos.
