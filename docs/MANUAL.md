# Manual de uso de Graph3DS

La pantalla superior muestra resultados y gráficas; la inferior (táctil) contiene las pestañas
de modo, el editor de expresiones, el teclado científico y una barra con los controles de cada
pantalla. El botón START abre el menú (historial, variables, ajustes, ayuda, guardar, salir).

Al arrancar aparece durante algo menos de 2 segundos el logotipo de Esmerodes; cualquier botón o
toque lo salta.

## Pantalla de inicio (categorías)

Al arrancar se muestra la pestaña **Inicio**, con 9 categorías al estilo de las calculadoras
Casio: Calculadora, Funciones 2D, Gráficas 3D, Matrices, Vectores, Complejos, Cálculo,
Variables y sesión, Configuración.

- **Cruceta** mueve el foco; **A** o tocar abre. Arriba se describe la categoría.
- Las categorías con varias opciones muestran una lista (B o tocar la cabecera: volver).
  Cada opción explica qué hace; las que llevan **Ejemplo** lo escriben en la calculadora
  (cámbialo o pulsa EXE) o abren Ecuaciones con el ejemplo resuelto. Las de números complejos
  activan el modo complejo.
- Las pestañas y L/R siguen funcionando: Inicio, Calc, 2D, 3D, Ecuac., Matriz.

## Controles globales

| Botón | Acción |
|---|---|
| L / R | modo anterior / siguiente (también se pueden tocar las pestañas) |
| START | menú principal; en el menú, START o B lo cierran |
| Circle Pad | depende del modo (cursor del editor, desplazar o girar) |

### En cualquier campo de texto (editor compartido)

| Botón | Acción |
|---|---|
| Cruceta | mover el foco del teclado |
| A | pulsar la tecla con foco |
| B | borrar el carácter anterior; con el campo vacío, cancelar |
| X o EXE | aceptar |
| SELECT o "Cancelar" | cancelar sin cambios |
| Y | siguiente página del teclado (123, f(x), Cálc, abc) |
| Circle Pad izq./der. | mover el cursor de texto |

## Calculadora

- Escribe con el teclado y pulsa **EXE** (o X). Mientras escribes aparece una vista previa del
  resultado (sin efectos: no asigna variables ni cambia `Ans`).
- **SELECT** alterna la presentación exacta/decimal. Los resultados aproximados se marcan con
  la palabra `aprox.`; los exactos no enteros muestran también su valor decimal.
- **Circle Pad arriba/abajo** recupera operaciones anteriores. EXE con la línea vacía repite la
  última operación. Si la línea empieza por un operador (`+`, `×`, `÷`, `^`, `²`, `!`, `%`) se
  antepone `Ans`.
- Definiciones: `a = 2` (guarda el **valor**), `f(x) = x^2 + a`, `h(x,y) = x*y` (hasta 4
  parámetros). Se guardan en la SD automáticamente.
- Memoria (página "Cálc"): **MS** guarda `Ans` en `M`, **M+**/**M−** suman/restan `Ans`,
  **MR** inserta `M`, **MC** la borra. La barra de estado muestra `M` si hay valor guardado.

## Sintaxis y convenciones

| Expresión | Significado |
|---|---|
| `-2^2` | `-(2^2) = -4` (la potencia liga más que el menos unario) |
| `2^3^2` | `2^(3^2) = 512` (potencia asociativa por la derecha) |
| `2^-1` | `0.5` (se admite signo en el exponente) |
| `1/2x` | `(1/2)·x` (la multiplicación implícita tiene la misma precedencia que `*` y `/`) |
| `2x`, `3(4+1)`, `(a)(b)`, `2sin(x)`, `xy` | multiplicación implícita |
| `√4^2` | `(√4)^2` (√ se aplica al operando inmediato) |
| `50%` | `0.5` (`x% = x/100`; `200+10%` es `200 + 0.1`) |
| `30°` | grados convertidos a la unidad angular activa |
| `1.5E-3`, `2e5` | notación científica (`2e` sin dígitos es `2·e`) |
| `log(x)`, `ln(x)`, `log(x,b)` | logaritmo decimal, natural y en base `b` |
| `[1,2;3,4]` o `[[1,2],[3,4]]` | matriz; `[1,2,3]` vector fila, `[1;2;3]` columna |
| `i` | unidad imaginaria |

Precedencia (de mayor a menor): postfijos (`!`, `%`, `°`, `²`) → `^` → menos unario →
`*`, `/` e implícita → `+`, `-`. Identificadores de varias letras desconocidos se separan en
productos si cada letra es conocida (`xy` → `x·y`).

### Funciones

`sin cos tan sec csc cot asin acos atan atan2 sinh cosh tanh asinh acosh atanh ln log exp
sqrt cbrt root(x,n) abs round(x[,dec]) floor ceil sign fact gamma mod gcd lcm nCr nPr min max
rad deg`

Complejos: `re im conj arg polar(r,ángulo)`. Matrices y vectores: `det inv trans ident(n)
zeros(f,c) dot cross norm linsolve(A,b) rref rank trace`, además de `A+B`, `A-B`, `A*B`,
`k*A`, `A/k`, `A^n`, `A^-1`.

Formas especiales (la expresión no se evalúa antes de llamar):

| Forma | Método |
|---|---|
| `deriv(expr, x, x0)` | derivada numérica de Ridders; si existe derivada simbólica y coincide, da el valor exacto |
| `integ(expr, x, a, b)` | Gauss-Kronrod 7-15 adaptativo (intervalo finito) |
| `sum(expr, k, a, b)`, `prod(...)` | suma/producto con `k` entero (máx. 100 000 términos) |
| `solve(expr, x, x0)` | Newton-Raphson desde `x0` |
| `bisect(expr, x, a, b)` | bisección en `[a,b]` (requiere cambio de signo) |
| `diff(expr, x)` | derivada **simbólica** (resultado de texto) |
| `approx(x)`, `frac(x)` | forzar decimal / buscar una fracción cercana (marcada como aproximación) |

Errores que se informan sin bloquear la aplicación: sintaxis (con posición), división por cero,
fuera del dominio, desbordamiento, no definido, argumentos incorrectos, dimensiones,
matriz singular, recursión/ciclo, no converge y "demasiado complejo" (límite de trabajo).

## Gráfica 2D

- Abajo: funciones Y1..Y6. Toca el **color** para cambiarlo, la **casilla** para activarla, el
  **texto** para editarla y la etiqueta de **estilo** (fina, gruesa, puntos).
- **Circle Pad**: desplazar el plano. **Cruceta izq./der.**: mover el cursor de trazado (la
  vista le sigue); **arriba/abajo**: cambiar de función. **X / Y**: acercar / alejar (centrado en
  el cursor). **A**: editar la función seleccionada. **B**: activarla/desactivarla.
  **SELECT**: vista inicial.
- Botones: Zoom +, Zoom −, Inicio, **Ajustar Y** (encuadra la función seleccionada usando los
  percentiles 2–98 %, ignorando asíntotas) y **x = …** (evaluar en un valor exacto de x).
- Las asíntotas, saltos y zonas no definidas se cortan; los errores de cada función y los
  avisos ("no definida en esta vista", "muestreo limitado") aparecen abajo a la derecha.

### Área entre funciones

Botón **Área**: `f` es la función seleccionada y `g` otra función activa o el eje x (toca cada
casilla para cambiarlas). Al entrar, `[a, b]` es el tramo entre las dos intersecciones que
rodean el cursor (o la mitad central de la vista si no hay dos).

- Límites: toca `a = …` / `b = …` para escribirlos (se admiten expresiones: `pi/2`), usa
  "a = cursor" / "b = cursor", pulsa **A** (fija a y b alternativamente en el cursor) o
  recorre los tramos entre intersecciones visibles con "< tramo" / "tramo >".
- Resultados: **integral con signo** `∫(f−g)dx` (de a a b; cambia de signo si b < a) y **área
  geométrica** `∫|f−g|dx` (siempre ≥ 0). Sombreado verde donde f > g y rojo donde f < g; las
  intersecciones se marcan con puntos blancos.
- Método: intersecciones por cambio de signo (bisección + Newton) y Gauss-Kronrod adaptativo
  en cada tramo; se muestran el número de intersecciones y tramos, el error estimado y si no
  se alcanzó la tolerancia. Las discontinuidades evitables (`sin(x)/x` en 0) se integran; con
  una asíntota o una zona no definida no se da resultado (se explica el motivo).
- **B** o "Salir" vuelven a la lista de funciones.

## Gráfica 3D

Escena de hasta **4 objetos**, cada uno superficie `z = f(x,y)` o curva paramétrica
`(x(t), y(t), z(t))`, dibujados en una caja común.

- Fila de objetos: la **casilla** muestra u oculta el objeto; tocar el nombre lo selecciona y,
  si ya estaba seleccionado, abre el editor (también **A**).
- Superficie: se escribe `f(x,y)` (se acepta `z = …`). Curva: tres componentes separadas por
  comas, `cos(t), sin(t), t/5`; el intervalo de `t` se fija tocando `t: [..]` (se admiten
  expresiones como `4pi`).
- **Tipo** cambia el objeto entre superficie y curva; el botón de color recorre 8 colores.
- "Dominio" (`xmin, xmax, ymin, ymax`) es común a todas las superficies. Las curvas amplían el
  rango de `z`; si no hay superficies, la caja se ajusta a las curvas. La parte de una curva
  fuera del dominio x/y de las superficies no se dibuja.
- **Circle Pad** o arrastrar en el recuadro táctil: girar. **Cruceta**: desplazar.
  **X / Y**: acercar / alejar. **SELECT**: cámara inicial. **B**: cancelar un cálculo largo.
- Malla de 8×8 a 64×64 (botones − / +) y altura relativa. Si varios objetos no caben en el búfer
  de la GPU, la malla de cada superficie se reduce automáticamente.
- Color: con una sola superficie, color por altura (azul < 0, blanco = 0, rojo > 0) y barra de
  rango; con varias, cada objeto usa su color y se muestra una leyenda. Los puntos no definidos
  y los saltos bruscos dejan huecos (en las curvas, cortes); los valores extremos aislados se
  recortan. Todo ello se indica en la línea de estado.
- Un objeto con error se marca en rojo y los demás se siguen dibujando.
- **Estéreo**: actívalo con el botón y usa el deslizador 3D de la consola. "prof." ajusta la
  intensidad (20 %–100 %; 100 % es la separación máxima de las versiones anteriores). Con el
  deslizador a 0 se ve en 2D.
- Modo **Dibujo 3D: CPU** (menú): malla de alambre; si hay demasiadas líneas se dibuja una de
  cada dos (o menos) y se indica "líneas reducidas".

## Ecuaciones

- Escribe `lado = lado` (o una expresión, que se iguala a 0) y pulsa X.
- Grado 1 y 2 en la variable: solución **exacta** (fracciones, raíces, complejos conjugados).
- Otras: búsqueda **numérica** en el intervalo indicado (por defecto [−10, 10]): muestreo,
  bisección en cada cambio de signo y pulido con Newton; también detecta raíces dobles. Se
  descartan polos (p. ej. `tan(x)`). Cada solución se marca como exacta o aproximada y las
  numéricas muestran su residuo |f|.
- **SELECT**: sistema lineal n×n (2 a 4 incógnitas `x, y, z, w`). Cruceta para elegir la celda,
  A para editarla, B la pone a 0, X resuelve con Gauss-Jordan exacto. Distingue sistemas
  incompatibles e indeterminados.

## Matrices

- Matrices A, B y C (guardadas como variables; también se usan en la calculadora).
  **Y** cambia de matriz; **cruceta** elige la celda; **A** la edita (admite `1/3`, `sqrt(2)`,
  `pi`…); **B** la pone a 0; botones − / + cambian filas y columnas (máximo 8×8).
- Operaciones: det (**X**), inv (**SELECT**), trans, rref, rango, A+B, A−B, A×B, cuadrado y
  `A·x = B`. Los resultados se añaden al historial.

## Menú (START)

Historial (A reutiliza la expresión, X el resultado, Y borra, SELECT ×2 borra todo),
Variables y funciones (A editar, X insertar, Y ×2 eliminar), Ajustes (unidad angular,
complejos, formato polar, exacto/decimal, cifras, tolerancia, iteraciones, malla 3D, estéreo,
borrar definiciones, restablecer), Ayuda, Guardar ahora y Salir.

## Límites

| Elemento | Límite |
|---|---|
| Longitud de expresión | 256 bytes |
| Nodos por expresión | 1024; anidamiento 64 |
| Pasos de evaluación por cálculo | 2 000 000 |
| Matrices | 8×8 |
| Variables / funciones | 64 / 32 |
| Historial | 60 entradas (se descartan las más antiguas) |
| Malla 3D | 64×64 |
| Enteros exactos | 64 bits (al desbordar se pasa a decimal) |
