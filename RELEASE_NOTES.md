# The Last of Us Remastered Android 0.3.0

Changes since 0.2.1

- **Performance** — Approximately **10–30% higher native FPS** with the updated app and bundled Turnip driver. This rounded estimate comes from selected 720p scenes on Adreno 750 with ZeroFG off. Improvements cover CPU command processing, Vulkan recording, copies and GPU readbacks.
- **Stability** — Fixed an ARM64 stack overflow and a bug that made cutscenes play too fast. Added recovery after Vulkan sparse-memory device loss.
- **Graphics** — Added optional ZeroFG 2×/3×/4×, experimental FSR 1 with RCAS and a red/blue channel swap. The HUD shows real FPS followed by displayed FPS (`30->90`).
- **Drivers** — Automatic Turnip Gen 41 Performance on Adreno 7xx/8xx, dedicated 6xx defaults, in-app Turnip downloads and bundled experimental PanVK selected automatically on compatible Mali CSF devices running Android 15 or later.
- **Controls and audio** — Added a balanced touch layout with easier sprinting and item selection, 100–300% volume with peak limiting, and updated translations in ten languages.

Android testing covered **Adreno 750, 830 and 840**. ZeroFG is off by default and awaits on-device validation.
