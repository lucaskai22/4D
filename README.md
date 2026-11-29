# 3D SPACE  (VST3 · Windows + macOS)

Analizador del **campo estéreo** con visor **2D y 3D**. Se inserta en el canal donde terminan todos tus
enrutamientos: escucha la señal estéreo que llega ahí y dibuja **dónde está ubicada cada parte de la mezcla**.
El audio pasa sin modificarse.

## Cómo se lee la imagen

| Eje | Qué significa | Cómo se mide |
|-----|---------------|--------------|
| Izquierda ↔ derecha | Panorama | Relación de amplitud L/R en cada banda de frecuencia |
| Abajo ↔ arriba | Frecuencia (graves abajo, agudos arriba) | Posición de la banda en el espectro (40 Hz – 18 kHz, 48 bandas) |
| Adelante ↔ atrás | **Enfocado** ↔ **difuso** | Coherencia entre L y R: lo que suena igual en ambos canales va adelante; lo ancho / ambiental / reverb va atrás |

Cada esfera es una banda de frecuencia; su tamaño y brillo siguen el nivel.

> La profundidad real no existe en una señal estéreo. "Adelante / atrás" es una aproximación basada en cuán
> parecidos son L y R (así funcionan los analizadores de imagen estéreo), no una medida de distancia física.

## Uso

1. Inserta **3D SPACE** en el canal / bus donde llegan todos tus enrutamientos.
2. Reproduce la mezcla. Si ves poco, sube **Gain** o baja **Floor**.
3. Vistas: `2D Front` (pan × frecuencia), `2D Top` (pan × profundidad), `3D`, `2D + 3D`.
4. En 3D: arrastra para orbitar, rueda para zoom, doble clic para resetear. Pasa el ratón por una esfera para ver su frecuencia, panorama y enfoque.

Controles: **Gain**, **Floor** (nivel mínimo que se dibuja), **Release** (cuánto tarda en bajar), **Tilt**
(compensa que los agudos tienen menos energía), **Color by** (frecuencia / profundidad / fase),
**Spine** (línea que une las bandas), **Trails** (estela), **Labels**, **Auto-rotate 3D**.
Medidores: pico L/R, correlación de fase (rojo = fuera de fase) y balance.

## Compilar (GitHub Actions)

Sube la carpeta a un repositorio, ve a **Actions → Build 3D SPACE → Run workflow** y descarga
`3D-SPACE-Windows-VST3` o `3D-SPACE-macOS-VST3`.

### Instalar

- **Windows:** copia la carpeta `3D SPACE.vst3` a `C:\Program Files\Common Files\VST3\`.
- **macOS:** copia `3D SPACE.vst3` a `~/Library/Audio/Plug-Ins/VST3/`. Si macOS lo bloquea: `xattr -cr "3D SPACE.vst3"`.

### Compilar en local

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Opciones: `-DBUILD_AU=ON` (Audio Unit), `-DBUILD_STANDALONE=ON` (app para probar sin DAW), `-DCOPY_AFTER_BUILD=OFF`.

### Tests del análisis (sin JUCE)

```bash
g++ -std=c++17 -O2 -ISource tests/test_analyzer.cpp -o t && ./t
```

## Licencia

Construido con [JUCE](https://juce.com) (AGPLv3 o licencia comercial). Para distribuirlo sin publicar el
código necesitas una licencia comercial de JUCE. El SDK de VST3 es de Steinberg.
