# Formatos de archivo

Todos los archivos están en `sdmc:/3ds/Graph3DS/`, son de texto UTF-8 y se pueden editar a
mano. Se guardan unos 2 segundos después de cada cambio, desde "Guardar ahora" y al salir.
Las líneas dañadas o los valores fuera de rango se ignoran al cargar (no impiden arrancar).

## defs.txt — variables y funciones

```
# Graph3DS definiciones v1
a = 3/4
r2 = sqrt(2)/3
z = (1+(2)*i)
A = [1/3,1;1,3]
b = 0.45130167757018458
f(x) = sin(x) + a
h(x,y) = x*y - 1
```

- Una definición por línea con la sintaxis de la calculadora; se cargan ejecutándolas en orden.
- Los valores exactos se escriben en forma exacta (`3/4`, `sqrt(2)/3`, `2*pi`); los aproximados,
  con 17 cifras significativas (se recupera el mismo `double`).
- Las funciones guardan el texto del cuerpo.

## config.ini — configuración

Formato `clave=valor`:

| Clave | Valores |
|---|---|
| `angle` | `rad` / `deg` |
| `complex` | 0 / 1 |
| `cfmt` | `rect` / `polar` |
| `digits` | 4..15 |
| `tol` | 1e-15..1e-3 |
| `maxiter` | 10..1000 |
| `exact` | 0 / 1 (resultado preferido) |
| `yN.on`, `yN.color`, `yN.style`, `yN.expr` | funciones 2D (N = 1..6; color 0..7; estilo 0..2) |
| `view` | `xmin,xmax,ymin,ymax` de la vista 2D |
| `surf.dom`, `surf.n`, `surf.zscale` | dominio x/y común, malla y altura de la escena 3D |
| `objN.type` | `surface` / `curve` (N = 1..4, objetos de la escena 3D) |
| `objN.on`, `objN.color` | activado 0 / 1; color 0..7 |
| `objN.e1`, `objN.e2`, `objN.e3` | superficie: `e1` = f(x,y); curva: x(t), y(t), z(t) (máx. 95 caracteres) |
| `objN.t` | `t0,t1` intervalo del parámetro de una curva (t0 < t1) |
| `surf.expr` | formato 0.1.x: se lee como `obj1.e1` (superficie); ya no se escribe |
| `stereo` | 0 / 1 |
| `stereo.depth` | intensidad del estéreo 0.2..1 (fuera de rango se ignora) |
| `eq.range` | `a,b` intervalo de búsqueda de raíces |

## history.txt — historial

Una entrada por línea, campos separados por tabulador:

```
seq  ángulo(R|D)  exacto(0|1)  error(0|1)  formato(0|1)  expresión  resultado  aproximación  nota
```

Los tabuladores y saltos de línea dentro de los textos se sustituyen por espacios.
