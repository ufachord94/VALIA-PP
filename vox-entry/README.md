# VOX ENTRY: entradas vocales para FL Studio

Plugin VST3 (Windows/Mac) que coge tu voz, eliges una palabra y te genera la **entrada** a esa palabra, cuadrada al BPM del proyecto, lista para **arrastrarla al Playlist**.

Inspirado en el flujo de *Backverb* y *StutterVox* (Yoshi Audio): **Capture → seleccionar palabra → Preview → Drag to DAW**. Vox Entry junta los dos efectos y añade dos más.

## Modos

| Modo | Qué hace | Cómo colocarlo |
|---|---|---|
| **REVERSE VERB** | Swell de reverb invertida que crece hasta la palabra (estilo Backverb). Length 1/4–2 compases, Size, Tone, Width, Tremolo sincronizado y Low Cut. | El clip **termina** donde empieza la palabra. |
| **STUTTER** | Repite el inicio de la palabra en la rejilla (p-p-p-pick up), estilo StutterVox. Repeats 2–16, Rate 1/32–1/4 (y tresillos), Gate, Fade In, Pan alternado, Rise (sube el tono hacia la palabra), Build (acelera 1/8 → 1/16 → 1/32), efectos Phone y Chorus. | Con **+ WORD** el clip incluye la palabra: colócalo para que la palabra caiga en su tiempo. Sin **+ WORD**, el clip termina donde empieza la palabra. |
| **REVERSE ECHO** | Ecos invertidos (ping-pong) con wash de reverb que entran en la palabra. Time 1/4, 1/8D, 1/8 y 1/16; Feedback, Tone, Ping-Pong y Wash. | El clip **termina** donde empieza la palabra. |
| **TAPE START** | Arranque de cinta: la palabra acelera desde 0 hasta su velocidad normal mientras se abre un filtro. Spin-up de 1/16 a 1 compás. | El clip **empieza** en el tiempo donde quieres la entrada. |

Todos los clips miden un número exacto de tiempos o compases del BPM del host, así encajan con la rejilla del Playlist.

## Instalación

### Windows (FL Studio 20/21/24/2025)
1. Descarga el artefacto **VoxEntry-Windows** (GitHub, pestaña *Actions*, workflow *Vox Entry plugin build*, última ejecución en verde).
2. Copia la carpeta `Vox Entry.vst3` en `C:\Program Files\Common Files\VST3\`.
3. En FL Studio: **Options → Manage plugins → Find installed plugins**. Marca la estrella de *Vox Entry*.

### macOS
1. Descarga **VoxEntry-macOS.zip** y descomprímelo.
2. Copia `Vox Entry.vst3` en `~/Library/Audio/Plug-Ins/VST3/` (y `Vox Entry.component` en `~/Library/Audio/Plug-Ins/Components/` para Logic).
3. El plugin no está notarizado. Si macOS lo bloquea, ejecuta esto en Terminal:
   `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Vox Entry.vst3"`
4. FL Studio: *Manage plugins → Find installed plugins*.

## Uso en FL Studio

1. Pon **Vox Entry** como efecto en la pista del **Mixer** donde va la voz (acapella o vocal grabada). El audio pasa sin cambios: el plugin no colorea la mezcla.
2. Pulsa **CAPTURE** y dale a **play** en FL. Cuando haya sonado la frase, pulsa **STOP**. El silencio se recorta solo y se autoselecciona la primera palabra.
   - También puedes **arrastrar un WAV/MP3/FLAC** directamente sobre la forma de onda, o hacer clic en ella para abrir uno.
3. Elige la palabra:
   - **Clic** sobre una palabra para autoseleccionarla.
   - **Arrastra** para hacer una selección manual. Usa los bordes para ajustarla o el centro para moverla.
   - **PLAY WORD** para escucharla.
4. Elige el modo y ajusta los parámetros. El render se actualiza solo.
5. **PREVIEW** reproduce el efecto con la palabra en seco detrás, para oírlo en contexto. La vista **RESULT** muestra el clip con la marca **WORD** y la rejilla de tiempos.
6. **DRAG TO DAW**: arrastra el botón al **Playlist** y suelta el clip en la rejilla. Si haces clic sin arrastrar, se guarda el WAV. **OPEN FOLDER** abre la carpeta de renders.

Los archivos se guardan en `Documentos/Vox Entry/Renders` (WAV 24 bits). Las capturas se guardan en `Documentos/Vox Entry/Captures` y se recargan al abrir el proyecto.

**BPM**: con **HOST SYNC** activado se usa el tempo de FL. Si lo desactivas, puedes fijar el BPM a mano (arrastra o haz doble clic en la caja).

## Compilar desde el código

Requisitos: CMake 3.22+ y un compilador C++17 (Visual Studio 2022, Xcode o GCC). JUCE 8.0.9 se descarga solo.

```bash
cmake -S vox-entry -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target VoxEntry_VST3
```

- `tools/render_cli.cpp` (`VoxEntryCli`) renderiza todos los modos desde un WAV, sin DAW, para probar el DSP: `VoxEntryCli voz.wav salida/ 140`.
- `tools/ui_snapshot.cpp` (opción `-DVOX_BUILD_SNAPSHOT=ON`) prueba captura, preview, exportación y restauración del estado, y genera capturas PNG de la interfaz.

## Estructura

```
Source/EntryDSP.*        motor offline: reverb FDN de 8 líneas, stutter, eco invertido, tape start, detección de palabras
Source/PluginProcessor.* captura, tempo del host, preview, exportación WAV, estado
Source/PluginEditor.*    interfaz (pestañas por modo, controles, drag & drop)
Source/WaveformView.*    forma de onda + selección de palabra
Source/VoxLookAndFeel.h  estilo neón por modo
```

Licencia: JUCE 8 se usa bajo su licencia *Personal/Starter* (gratuita por debajo de 50 000 $ de facturación). Si algún día vendes el plugin, revisa los términos de JUCE.
