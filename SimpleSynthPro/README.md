# Simple Synth Pro (VST3 für Ableton Live 12 Lite)

Polyphoner Synthesizer mit 3 Oszillatoren, Sub, Noise, Unison, FM, Ringmod,
Multimode-Filter, 2 Hüllkurven, 2 LFOs, Glide, Arpeggiator sowie Drive, Chorus,
Phaser, Delay, Reverb und Limiter. Dazu 6 Presets.

## Variante A: ohne lokalen Compiler (GitHub baut für dich)

1. Auf github.com ein neues (privates) Repository anlegen.
2. Den gesamten Inhalt dieses Ordners hochladen (inkl. des Ordners `.github`).
3. Im Repository auf **Actions** gehen. Der Build startet automatisch (ca. 5-10 Min.).
4. Fertigen Lauf öffnen, unten unter **Artifacts** das Paket für dein System laden.
5. Darin liegt `Simple Synth Pro.vst3`.

## Variante B: lokal bauen

Benötigt Git, CMake und Visual Studio (Windows) bzw. Xcode (Mac):

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target SimpleSynthPro_VST3

Ergebnis: `build/SimpleSynthPro_artefacts/Release/VST3/`

## Installieren

- Windows: `Simple Synth Pro.vst3` nach `C:\Program Files\Common Files\VST3`
- macOS: nach `~/Library/Audio/Plug-Ins/VST3`
  (Falls macOS blockiert: im Terminal `xattr -cr "~/Library/Audio/Plug-Ins/VST3/Simple Synth Pro.vst3"`)

In Live: Einstellungen > Plug-ins > "VST3-Systemordner verwenden", dann neu scannen.
Der Synth erscheint im Browser unter Plug-ins und wird auf eine MIDI-Spur gezogen.
