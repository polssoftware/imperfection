# Imperfection v1.0.0

A Windows x64 VST3 lo-fi effect from polS Software. Select a recording medium and shape its character with Age, Warmth, Wobble, Noise, Crush, Damage, Space, and bipolar Tone. The preset menu includes 66 factory presets by category and a User section for saving your own settings.

## Install

1. Extract the Windows release ZIP.
2. Copy the entire `Imperfection.vst3` folder from `Imperfection/Release` to `C:\Program Files\Common Files\VST3`.
3. Rescan VST3 plug-ins in your DAW, then insert Imperfection as an audio effect.

## Controls

- Use the lights above the knobs to disable effects while keeping their amounts. Double-click a knob to reset it and Shift-drag for fine adjustment. Right-click for exact values and host automation options when available.
- Use the left and right arrows to browse presets. Highlight a factory preset to see its description. Save custom presets through **User → Save current preset**.
- Click the **Noise** label to choose a texture and turn its knob to set the level. Right-click **Noise** to switch between input-following and continuous noise.
- **HP** and **LP** filter the wet signal. Push HP fully left or LP fully right to switch that filter off.
- **Clip** controls output clipping after Out. Turn it left toward -100% for soft clipping or right toward +100% for hard clipping. The center is off. The L and R meters show separate output peaks.
- **Tone** tilts the EQ darker or brighter using the same curve on both stereo channels.
- **Mono** applies to the processed signal. **Auto Gain** uses a slowly changing, bounded RMS estimate. **Mix** blends the processed path with the latency-aligned input.
- The sun button switches between Ivory and Midnight. Theme preference is stored per Windows user. Settings and automation are saved with the DAW project.

Init is transparent after latency compensation. Imperfection reports approximately 6 ms of latency so the host can align the dry and wet paths, including while bypassed. Mono and stereo are supported at 44.1–192 kHz.

## Build the source

Use CMake 3.22 or later, Git, Visual Studio 2022 with the Desktop development with C++ workload, and a Windows SDK. Run these commands from the source archive's `Imperfection` directory.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Imperfection_VST3
```

CMake fetches JUCE 8.0.12 by default. Set `-DJUCE_DIR=C:/path/to/JUCE` when configuring to use a local checkout. The bundle is written to `build/Imperfection_artefacts/Release/VST3/Imperfection.vst3`.

To build and run the processor smoke tests, configure with `-DIMPERFECTION_BUILD_TESTS=ON`, then run the following.

```powershell
cmake --build build --config Release --target ImperfectionSmoke
ctest --test-dir build -C Release --output-on-failure
```

The smoke test also accepts optional paths to 48 kHz audio files for recording-based checks.

## License

The source is provided under AGPL-3.0. See `LICENSE`, `JUCE-LICENSE.md`, and `VST3-SDK-LICENSE.txt`.


