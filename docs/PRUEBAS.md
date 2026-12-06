# Pruebas

## 1. Pruebas automatizadas (PC)

`make test` (o `build.bat test`) compila el motor y los módulos puros con el gcc del host y
ejecuta `tests/build/g3tests`. La salida se guarda en `tests/results.txt`.

Resultado de la última ejecución (23-10-2026, gcc 16.2.0 ucrt64, Windows 11, versión 2.0.0):

| Suite | Superadas | Fallidas |
|---|---|---|
| parser | 32 | 0 |
| aritmetica | 81 | 0 |
| exactos y fracciones | 55 | 0 |
| complejos | 30 | 0 |
| matrices y vectores | 43 | 0 |
| ecuaciones | 58 | 0 |
| derivadas e integrales | 30 | 0 |
| variables y funciones | 34 | 0 |
| graficas: evaluador compilado | 31 | 0 |
| graficas 2D: muestreo | 19 | 0 |
| graficas 3D: superficies | 26 | 0 |
| persistencia: historial | 12 | 0 |
| persistencia: definiciones y configuracion | 24 | 0 |
| editor de expresiones | 11 | 0 |
| simbolico: forma normal | 24 | 0 |
| simbolico: calculadora y matrices | 37 | 0 |
| simbolico: persistencia de definiciones diferidas | 7 | 0 |
| matrices: valores y vectores propios | 33 | 0 |
| polinomios de grado 1 a 4 (coeficientes reales y complejos) | 13 | 0 |
| matrices: eigvals y charpoly en la calculadora | 7 | 0 |
| complejos: forma polar y conversiones | 29 | 0 |
| vectores | 23 | 0 |
| calculo vectorial | 22 | 0 |
| graficas 3D: curvas parametricas | 18 | 0 |
| graficas 3D: curvas con puntos no definidos y asintotas | 23 | 0 |
| graficas 3D: configuracion de la escena | 17 | 0 |
| 2D: areas entre funciones | 17 | 0 |
| 2D: area bajo una curva (eje x) | 15 | 0 |
| 2D: areas en casos limite | 26 | 0 |
| inicio: catalogo de categorias | 110 | 0 |
| **Total** | **907** | **0** |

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

### Graph3DS 2.0 (emulador Azahar 2126.2, 23-10-2026)

| Comprobación | Resultado |
|---|---|
| Pantalla de inicio: 9 categorías, cruceta/A/táctil, listas con B para volver | correcto |
| Plantilla Complejos → `torect(polar(2,pi/4))` en la calculadora, modo complejo activado | vista previa `1.414213562+1.414213562i` |
| Plantilla "Raíces de un polinomio" → Ecuaciones `x^2+(1-i)x-i = 0` | `x1 = -1`, `x2 = i`, verificadas |
| Cálculo → Área entre funciones: `cos(x)` y eje x en [−π/2, π/2]; "tramo >" | 2 y 2; luego integral −2, área 2 |
| Área `cos(x)` − `x^2` en [−π/2, π/2] | integral −0.58385639 (= 2 − π³/12), área 2.773363607 (comprobada aparte) |
| Área con `g = 1/x` cruzando x = 0 | sin resultado, motivo explicado |
| Escena 3D con 1, 3 y 4 objetos (2 superficies + 2 curvas), leyenda, caja común | correcto |
| Curva con error de sintaxis: el resto de objetos se sigue dibujando | correcto |
| Modo CPU con 4 objetos (antes desbordaba citro2d) | correcto, "líneas reducidas" |
| Migración de `surf.expr` (0.1.x) y guardado de `objN.*` en `config.ini` | correcto |

Los glifos acentuados se ven tenues en las capturas del emulador (también en versiones
anteriores); no se ha podido comprobar en la consola.

### Graph3DS 2.1 — identidad visual (emulador Azahar 2126.2, 06-12-2026)

| Comprobación | Resultado |
|---|---|
| Pantalla de arranque: logotipo (textura) arriba, línea de óxido, nombre y versión abajo | correcto (capturada con una compilación temporal que la mantiene fija; revertida) |
| Arranque normal: tras el logotipo se llega a Inicio | correcto |
| Inicio, Calculadora (teclado y foco), 2D, 3D, Ecuaciones, Matrices y Menú con la paleta nueva | correcto, sin colores antiguos |
| Símbolo vectorial en la barra superior y en el menú | correcto |
| Pruebas automáticas | 907 superadas, 0 fallidas |

No comprobado: la animación (fundidos y línea) solo se ha visto en capturas sueltas; el salto con
un botón no se ha capturado.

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
| 19 | (2.1) Arranque | logotipo nítido, fundido suave, sin parpadeo; un botón lo salta |
| 20 | (2.1) Colores en la pantalla real | óxido reconocible (no marrón ni rosa); textos grises legibles; error distinto del acento |

Registra los resultados (modelo de consola, versión del sistema, observaciones) en este archivo.
