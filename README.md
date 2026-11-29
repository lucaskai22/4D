# 3D SPACE  (VST3 · Windows + macOS)

Visor **2D y 3D** de tu mezcla: cada canal / grupo aparece como una esfera alrededor del oyente, con su
nivel, su fader, su grupo (color) y su posición en el espacio. Se inserta en el canal donde terminan
todos los enrutamientos (**Hub**) y en cada canal que quieras ver (**Node**).

## Cómo funciona (importante)

Un plugin no puede leer el mixer del DAW: ningún formato (VST3/AU/AAX) expone los faders de otras pistas.
Por eso 3D SPACE usa **dos roles de un mismo plugin**:

| Rol | Dónde se inserta | Qué hace |
|-----|------------------|----------|
| **Hub**  | En el canal / bus de enrutamiento general | Muestra todos los nodos en 2D Top, 2D Front, 3D o 2D+3D |
| **Node** | En cada pista o grupo que quieras ver | Publica su nivel, su **Fader (dB)**, su grupo y su posición |

Se comunican por memoria compartida (funciona entre plugins del mismo proceso **y** entre procesos si
tu DAW aísla plugins). El audio **pasa sin tocarse** en ambos roles.

### Cómo leer el fader real de cada canal

El Node tiene un parámetro **Fader (dB)**. Dos formas de usarlo:

1. **Vincularlo al fader de la pista** con el mapeo de parámetros / automatización de tu DAW
   (el hub lee entonces el fader real). Cambia el selector *Size by* del hub a **Fader value**.
2. Activar **Apply to audio** en el Node y usar ese fader como fader real del canal
   (pon el plugin al final de la cadena). Aquí el hub lee exactamente lo que suena.

Por defecto las esferas crecen con el **nivel de audio** (*Size by: Audio level*). Ojo: los inserts suelen
estar *antes* del fader de la pista, por eso el nivel de audio no refleja el fader a menos que uses 1 ó 2.

## Uso

1. Pon **3D SPACE** en el canal de enrutamiento → modo **Hub** (es el modo por defecto).
2. Pon **3D SPACE** en cada pista/grupo → cambia **Mode** a **Node**. Cada nodo se coloca solo en un
   punto distinto y toma el nombre de la pista (si tu DAW lo informa) o el que escribas.
3. En el Hub:
   - **Arrastra una esfera** para moverla (se escribe en el parámetro del nodo, el DAW lo puede automatizar).
   - **Shift + arrastrar** = altura. **Rueda** = zoom. **Arrastrar el fondo (3D)** = orbitar. **Doble clic** = resetear cámara.
   - Botones: `2D Top`, `2D Front`, `3D`, `2D + 3D`.
   - Opciones: nombres, niveles, enlaces, estelas, auto-rotación, filtro por **grupos** (1-8) y lista de nodos.

Azimut: 0° = frente, +90° = derecha, −90° = izquierda, ±180° = atrás. Elevación: −90°…+90°. Distancia: 0…100 %.

## Compilar (sin instalar nada: GitHub Actions)

1. Crea un repositorio en GitHub y sube esta carpeta.
2. Pestaña **Actions → Build 3D SPACE → Run workflow**.
3. Al terminar, descarga los artefactos **3D-SPACE-Windows-VST3** y **3D-SPACE-macOS-VST3**.

### Instalar

- **Windows:** copia la carpeta `3D SPACE.vst3` a `C:\Program Files\Common Files\VST3\`.
- **macOS:** copia `3D SPACE.vst3` a `~/Library/Audio/Plug-Ins/VST3/` (o `/Library/Audio/Plug-Ins/VST3/`).
  Si macOS lo bloquea: `xattr -cr "3D SPACE.vst3"` en Terminal. El binario es universal (Apple Silicon + Intel).

### Compilar en local

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Requisitos: CMake ≥ 3.22 y Visual Studio 2022 (Windows) o Xcode (macOS). JUCE se descarga solo.
Opciones: `-DBUILD_AU=ON` (Audio Unit para Logic/GarageBand), `-DBUILD_STANDALONE=ON` (app para probar sin DAW),
`-DCOPY_AFTER_BUILD=OFF`.

## Licencia

Construido con [JUCE](https://juce.com) (AGPLv3 o licencia comercial). Si quieres distribuir el plugin sin
publicar el código, necesitas una licencia comercial de JUCE. El SDK de VST3 es de Steinberg.
