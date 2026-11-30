# REVERSE & FX — by JeyB

Plugin de audio (VST3 para Windows y Mac, AU para Mac) que crea, sincronizados al tempo de tu proyecto:

- **REVERSE**: una reverb invertida (*swell*) que crece y termina justo en el ataque de la palabra.
- **FX**: un *stutter* (repeticiones rítmicas de un trozo de la palabra) que termina justo en el ataque.

Funciona en FL Studio, Ableton Live, Logic Pro, Cubase, Reaper, Studio One y cualquier DAW compatible con VST3 o AU.

---

## Cómo conseguir el plugin (sin instalar nada)

1. Crea una cuenta gratis en [github.com](https://github.com) y pulsa **New repository**. Ponle un nombre (por ejemplo `reverse-and-fx`) y créalo.
2. En el repositorio, pulsa **Add file → Upload files** y arrastra **todo el contenido** de esta carpeta (incluida la carpeta `.github`).
   - En Mac la carpeta `.github` está oculta. Pulsa `Cmd + Shift + .` en el Finder para verla.
3. Pulsa **Commit changes**. GitHub empezará a compilar solo.
4. Ve a la pestaña **Actions**, entra en la compilación más reciente y espera a que salga en verde (tarda 10–15 minutos).
5. Abajo, en **Artifacts**, descarga:
   - **ReverseAndFX-Windows-VST3** si usas Windows.
   - **ReverseAndFX-macOS** si usas Mac.

## Instalación

### Windows (FL Studio, Ableton, Cubase…)
1. Descomprime el zip descargado.
2. Copia la carpeta `Reverse and FX.vst3` (está dentro de `VST3`) a:
   `C:\Program Files\Common Files\VST3`
3. En FL Studio: **Options → Manage plugins → Find installed plugins**. Aparecerá como **Reverse and FX** (fabricante **JeyB**).

### Mac
1. Descomprime el zip y luego `ReverseAndFX-macOS.zip`.
2. Copia:
   - `Reverse and FX.vst3` a `~/Library/Audio/Plug-Ins/VST3`
   - `Reverse and FX.component` a `~/Library/Audio/Plug-Ins/Components` (para Logic)
3. Como el plugin no está firmado por Apple, quita la cuarentena abriendo **Terminal** y pegando:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Reverse and FX.vst3" ~/Library/Audio/Plug-Ins/Components/"Reverse and FX.component"
   ```
4. Reinicia tu DAW y vuelve a escanear los plugins.

---

## Cómo se usa

1. Inserta **Reverse and FX** en la pista de la voz (o del instrumento).
2. Pulsa **CAPTURE** y dale al play en tu DAW. El plugin empieza a grabar en cuanto suena algo y para solo tras 1,5 s de silencio (o pulsa **STOP**). También puedes arrastrar un audio a la pantalla.
3. Elige el modo **REVERSE** o **FX** y ajusta los controles. El efecto se recalcula al momento.
4. **PREVIEW** reproduce el efecto + la voz original.
5. Arrastra el botón **DRAG TO DAW** a la playlist o a una pista y coloca el final del audio justo donde empieza la palabra. Si haces clic en vez de arrastrar, se abre "Guardar como…".

- **BPM / TIME SIG**: por defecto siguen al DAW (**HOST**). En BPM, arrastra arriba o abajo para poner un tempo manual; haz clic para escribirlo o volver a sincronizar. Doble clic vuelve a **HOST**.
- **CHOP** (modo FX): haz clic en la parte DRY de la onda para elegir qué trozo se repite. Doble clic vuelve a **AUTO**.
- El audio capturado se guarda con el proyecto.

---

## Compilar en tu ordenador (opcional)

Necesitas CMake 3.22 o superior y:
- **Windows**: Visual Studio 2022 o 2026 con "Desarrollo para escritorio con C++".
- **Mac**: Xcode.

```
cmake -B build
cmake --build build --config Release
```

El plugin aparece en `build/ReverseAndFX_artefacts/Release/`.

---

Hecho con [JUCE](https://juce.com) (si vas a vender el plugin, revisa la licencia de JUCE en su web). La fuente Montserrat se usa bajo la licencia SIL Open Font License (`Resources/Montserrat-OFL.txt`).
