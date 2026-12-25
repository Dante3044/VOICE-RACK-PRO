# VOICE RACK PRO

Vocal channel strip todo-en-uno (VST3, JUCE 8 / C++17) pensado para voces cristalinas,
suaves y modernas (reggaeton, trap, pop). Interfaz 100 % procedural (sin imagenes), 1100 x 620 px.

## Estructura

```
.
├── CMakeLists.txt                  # JUCE 8.0.8 via FetchContent, formato VST3
├── .github/workflows/build.yml     # GitHub Actions: windows-latest, Release, artifact .zip
└── Source/
    ├── PluginProcessor.h / .cpp    # APVTS, cadena DSP en serie, modos, presets, medidores
    ├── PluginEditor.h / .cpp       # Layout de 3 zonas (barra superior, 2 filas, barra inferior)
    ├── CustomLookAndFeel.h         # Perillas, switches, LEDs, VU, tornillos... todo con juce::Graphics
    └── DspModules.h                # Modulos DSP propios (header-only)
```

## Compilar en la nube (sin instalar nada)

1. Crea un repositorio vacio en GitHub y sube **todo** el contenido de esta carpeta
   (incluida la carpeta oculta `.github`).
2. Ve a la pestana **Actions**. El workflow *Build VOICE RACK PRO (Windows VST3)* se lanza solo
   con cada `push` (o pulsa *Run workflow*).
3. Cuando termine (unos 8-12 min la primera vez), abre la ejecucion y descarga el artifact
   **VoiceRackPro-VST3-Windows** (`.zip`).
4. Descomprime y copia `Voice Rack Pro.vst3` a `C:\Program Files\Common Files\VST3\`.
5. En FL Studio: *Options > Manage plugins > Find installed plugins*.

## Cadena de senal (orden exacto)

| # | Modulo | Algoritmo |
|---|--------|-----------|
| 1 | Input + Low Cut | Ganancia -18..+18 dB, HPF Butterworth 12 dB/oct (Off / 80 / 120 Hz) con crossfade |
| 2 | De-Boxy | Banda dividida dinamica 250-400 Hz; la reduccion depende de la energia de la banda relativa a la senal total |
| 3 | De-Harsher | Igual, banda ancha centrada en 3 kHz (2-4 kHz) |
| 4 | De-Esser | Sidechain pasa-banda 6.5 kHz (5-8 kHz), umbral segun `SENSITIVITY`, resta solo la banda -> salida GR para los LEDs |
| 5 | Compresor | Un solo knob -> threshold / ratio / makeup. `FAST` (FET, 1.5 ms) / `SMOOTH` (optico, release dependiente del programa). `AUTO GAIN` compensa con la GR media |
| 6 | Saturador | `TAPE` (tanh asimetrico) / `TUBE` (arcotangente simetrico), oversampling 4x opcional con crossfade y latencia constante |
| 7 | Fresh Air | Shelf agudo dinamico (se reduce si ya hay sibilancia) + excitador de armonicos (>10 kHz) con `CLARITY` |
| 8 | Width / Double | Solo se anade senal *lateral* (chorus/micro-pitch filtrado > 450 Hz): el centro mono no cambia |
| 9 | Delay | Estereo ping-pong, feedback filtrado, ducking con la voz |
| 10 | Reverb | Difusion + FDN de 8 lineas (Householder), amortiguacion y modulacion, ducking con la voz |
| 11 | Salida | Mix global dry/wet paralelo (con compensacion de latencia), Output, Gain Match (RMS), Bypass, VU in/out |

Todos los parametros usan `AudioProcessorValueTreeState` y suavizado (`SmoothedValue`) para evitar clicks.
Los IDs estan en `PluginProcessor.h` (namespace `ids`).

## Modos rapidos y presets

* `LEAD | AD-LIB | BG VOCALS` ajustan HPF, Width, Reverb y Delay (los valores se pueden retocar despues).
* `PRESETS` abre un menu con presets de fabrica (Reggaeton Cristalino, Trap Melodico, Pop Moderno Aireado...).

## Notas

* Latencia: con el motor de oversampling el plugin informa al host unas pocas muestras de latencia
  (constante, tambien con el oversampling apagado) y compensa la senal seca internamente.
* Soporta layout estereo (entrada y salida).
* Ajustar los umbrales de De-Boxy / De-Harsher / De-Esser: `prepareToPlay()` en `PluginProcessor.cpp`.
