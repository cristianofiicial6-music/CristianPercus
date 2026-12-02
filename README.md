# CristianPercus

Instrumento de percusión latina para macOS (Audio Unit para **Logic Pro**, VST3 y Standalone).
Cajón flamenco (bajo + slap), congas, bongós, shaker, pandereta, cencerro y claves.

## Mapa MIDI
| Nota | Sonido | Nota | Sonido |
|---|---|---|---|
| 36 | Cajón Bajo | 47 | Bongó Hembra |
| 38 | Cajón Slap | 48 | Bongó Macho |
| 40 | Conga Alta | 50 | Shaker |
| 41 | Conga Slap | 52 | Pandereta |
| 43 | Conga Baja | 53 | Cencerro |
| 45 | Conga Tapada | 55 | Claves |

## Dinámica y edición
- La velocity controla volumen, brillo, capa de muestra y un ligero cambio de afinación (como un parche real).
- Por instrumento: **Vol, Pan, Tune, Decay, Tone**. Globales: **Master, Veloc. (curva), Humanize**.
- Clic en un pad: centro = golpe fuerte, borde = suave.

## Sonido real con muestras propias
Sin muestras, el plugin usa un modelo sintético de respaldo. Para realismo total, graba (o usa
muestras con licencia) y colócalas así:

```
~/Music/CristianPercus/Samples/
  cajon_bajo/        cajon_bajo_1.wav, cajon_bajo_2.wav, ... (de suave a fuerte)
  cajon_slap/
  conga_alta_abierta/  conga_alta_slap/  conga_baja_abierta/  conga_baja_tapada/
  bongo_hembra/  bongo_macho/  shaker/  pandereta/  cowbell/  claves/
```
Los archivos de cada carpeta se ordenan por nombre y se reparten como capas de velocity
(5 archivos = 5 capas). Botón **Cargar muestras...** para elegir otra carpeta.

## Compilar en tu Mac
```bash
brew install cmake
cmake -B build -G Xcode
cmake --build build --config Release
```
Se instala en `~/Library/Audio/Plug-Ins/Components/CristianPercus.component` (Logic) y `.../VST3/`.

## Compilar en GitHub
Cada `push` compila en macOS (Actions) y publica `CristianPercus-mac.zip` en la pestaña **Actions → Artifacts**.

## Instalar el .zip descargado
Copia `CristianPercus.component` a `~/Library/Audio/Plug-Ins/Components/`, y en Terminal:
`xattr -cr ~/Library/Audio/Plug-Ins/Components/CristianPercus.component`
Reinicia Logic (Ajustes > Plug-ins > Administrador de plug-ins > Reanalizar).

## Licencia
Construido con JUCE (AGPLv3 / comercial). Mantén el repositorio público bajo AGPLv3 o adquiere licencia JUCE.
