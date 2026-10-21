# Pruebas

## 1. Pruebas automatizadas (PC)

`make test` (o `build.bat test`) compila el motor y los módulos puros con el gcc del host y
ejecuta `tests/build/g3tests`. La salida se guarda en `tests/results.txt`.

Resultado de la última ejecución (21-10-2026, gcc 16.2.0 ucrt64, Windows 11):

| Suite | Superadas | Fallidas |
|---|---|---|
| parser (precedencia, asociatividad, sentencias, errores, límites) | 32 | 0 |
| aritmética (2+3·4=14, sqrt(9)=3, sin(π/2)=1, log(100)=2, potencias, notación científica, errores) | 81 | 0 |
| exactos y fracciones (racionales, √, π, trigonometría exacta, desbordamiento, formato) | 55 | 0 |
| complejos (operaciones, módulo, conjugado, ramas, polar, división por cero) | 30 | 0 |
| matrices y vectores (det, inversas, sistemas, singulares, dimensiones, producto escalar/vectorial) | 43 | 0 |
| ecuaciones (lineales, cuadráticas exactas y complejas, numéricas, raíces dobles, polos, no convergencia) | 49 | 0 |
| derivadas e integrales (polinomios, puntos no derivables, integrales conocidas, singularidad integrable, simbólica) | 30 | 0 |
| variables y funciones (ámbito, referencias circulares, nombres reservados, Ans, límites de trabajo) | 34 | 0 |
| gráficas: evaluador compilado (misma semántica, NaN fuera del dominio, errores) | 31 | 0 |
| gráficas 2D: muestreo de sin(x), discontinuidad de 1/x, tan, floor, sqrt, presupuesto, zoom | 19 | 0 |
| gráficas 3D: superficies, valores no definidos, singularidades, colores | 21 | 0 |
| persistencia: historial (límite, guardado/carga) | 12 | 0 |
| persistencia: definiciones y configuración (ida y vuelta exacta, líneas dañadas) | 23 | 0 |
| editor de expresiones (UTF-8, cursor, límites) | 11 | 0 |
| **Total** | **471** | **0** |

Las comparaciones numéricas usan tolerancias explícitas (`CHECK_NEAR(a, b, tol)`, relativa a
max(1,|b|)); los resultados exactos se comparan como texto.

## 2. Pruebas en emulador

Emulador: **Azahar 2126.2** (continuación de Citra), Windows, renderizador OpenGL, fuente del
sistema sustituida por la libre del emulador. Entrada simulada con mensajes de ventana
(táctil y teclado asignado a los botones).

| Prueba | Resultado |
|---|---|
| Arranque y cierre (START → Salir vuelve a la lista del emulador) | Superada |
| Dos pantallas: superior (resultados/gráficas) e inferior (teclado) | Superada |
| Entrada táctil (teclado, listas, botones, pestañas) | Superada |
| Botones físicos: A, B, X, Y, L, R, START, SELECT, cruceta | Superada |
| Evaluación: `√(8)` → `2√2`; `1÷3+1÷6` → `1/2` (aprox. 0.5) | Superada |
| Funciones de usuario: `d(x)=x^2+1`, `d(3)` → 10; `+2` → `Ans+2` = 12; MS → M = 12 | Superada |
| Vista previa del resultado al escribir | Superada |
| Gráfica 2D: sin(x), x^2, 1/x simultáneas; asíntota de 1/x sin unir ramas; cursor (x=0.8 → y=1.25); zoom | Superada |
| Errores en funciones 2D (`sin(`): mensaje en rojo, el resto se sigue dibujando | Superada |
| Gráfica 3D: sin(x)·cos(y), malla 32×32, sombreado, escala de color, ejes con rangos | Superada |
| 3D estereoscópico (Azahar en modo lado a lado, factor 60 %): imágenes izquierda/derecha distintas | Superada |
| Ecuaciones: x²−5x+6=0 → 2 y 3 exactas; cos(x)=x → 0.7390851332 aproximada con residuo | Superada |
| Sistema lineal 2×2 (Gauss-Jordan exacto) | Superada |
| Matrices: A+B, inv(A) = [3/5,−1/5;−1/5,2/5], edición de celda con `1/3`, det = 0 | Superada |
| Menú, ajustes, historial (con operaciones de matrices) | Superada |
| Persistencia: historial, definiciones (`A = [1/3,1;1,3]`, `M = 12`, `d(x) = x^2+1`) y configuración tras reiniciar | Superada |

Limitaciones observadas solo en el emulador: la fuente sustituta de Azahar tiene espaciado
irregular y glifos pequeños para `×`, `÷` y `√`, y carece de `≈` y `~` (por eso se usa
"aprox."). En la consola se usa su fuente del sistema, que no se ha podido comprobar.

## 3. Rendimiento medido (emulador, no representativo de la consola)

Condiciones: Azahar 2126.2, CPU del PC, velocidad emulada 100 %.

| Medida | Valor |
|---|---|
| Tasa de fotogramas mostrada por el emulador en todos los modos probados | 60 FPS |
| CPU por fotograma (media móvil, menú START) | 5.42 ms (máx. reciente 49.8 ms, al recalcular) |
| Malla 3D 32×32 de sin(x)·cos(y) | 6 ms |
| Muestreo 2D de x^2 y 1/x en la vista inicial | 3.9 ms, 1450 evaluaciones |
| Memoria lineal libre tras iniciar | 27 243 KB |

El emulador no reproduce los tiempos del ARM11 a 268 MHz; estos valores deben medirse en la
consola (el menú START y las pantallas 2D/3D muestran los tiempos medidos).

## 4. Hardware real

**Pendiente: no se ha tenido acceso a una consola física.** Lista de comprobación:

### Instalación
1. Con la consola apagada, saca la SD y cópiale `Graph3DS.3dsx` en `/3ds/Graph3DS/`.
2. Enciende la consola, abre el Homebrew Launcher y elige Graph3DS.

### Comprobaciones
| # | Pasos | Esperado |
|---|---|---|
| 1 | Arrancar | Ambas pantallas con la interfaz; textos con acentos, `√`, `π`, `×`, `÷` legibles |
| 2 | Teclear `2+3*4`, EXE | `14` |
| 3 | `sqrt(8)` | `2√2` y `aprox. 2.828427125` |
| 4 | `sin(pi/2)`; Ajustes → grados; `sin(30)` | `1`; `1/2` |
| 5 | `1/0`, `sqrt(-1)`, `2+` | errores claros, la aplicación sigue respondiendo |
| 6 | `f(x)=x^2+1`, `f(3)`; salir y volver a entrar; `f(3)` | `10` en ambos casos (persistencia) |
| 7 | MS, MR, M+, MC con `Ans` | indicador M y valores correctos |
| 8 | 2D: activar Y1–Y5, mover con Circle Pad, zoom X/Y, cruceta | fluido; 1/x sin línea vertical; anotar los ms de "muestreo" |
| 9 | 2D: "Ajustar Y" con `exp(-x^2)`; "x = ..." con `pi` | encuadre correcto; cursor en x = 3.14159 |
| 10 | 3D: ejemplos, malla 64, girar/zoom/desplazar | sin parpadeos; anotar los ms de cálculo |
| 11 | 3D: Estéreo sí + deslizador 3D | profundidad estable; desactivar el estéreo funciona |
| 12 | 3D: `1/(x*y)`, `ln(x*y)` | huecos y aviso de puntos no definidos, sin bloqueo |
| 13 | Ecuaciones: ejemplos y sistema 3×3 | soluciones exactas/aproximadas marcadas |
| 14 | Matrices 8×8 (todas las celdas) y `inv` | tiempo aceptable; singular → mensaje |
| 15 | `sum(sum(k*j,j,1,1000),k,1,1000)` | "Demasiado complejo" sin colgarse |
| 16 | Botón HOME y suspensión (cerrar la tapa) durante el modo 3D | al volver la aplicación continúa |
| 17 | Menú START: CPU por fotograma en cada modo | anotar media y máximo (Old/New 3DS) |
| 18 | Salir desde el menú | vuelve al Homebrew Launcher; los archivos de `sdmc:/3ds/Graph3DS/` existen |

Registra los resultados (modelo de consola, versión del sistema, observaciones) en este archivo.
