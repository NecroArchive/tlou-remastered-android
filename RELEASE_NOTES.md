# The Last of Us Remastered Android 0.3.0

Changes since 0.2.1

- **Performance** — Optimized CPU command processing, Vulkan recording, buffer lookups, copies and GPU readbacks. Short Adreno 750 development tests recorded **2.3–5.8% higher native FPS** in selected scenes. A direct 0.2.1 comparison is unavailable.
- **Stability** — Fixed an ARM64 stack overflow, added recovery after Vulkan sparse-memory device loss and corrected fast cutscenes.
- **Graphics** — Added optional ZeroFG 2×/3×/4×, experimental FSR 1 with RCAS and a red/blue channel swap. The HUD shows real FPS followed by displayed FPS (`30->90`).
- **Drivers** — Automatic Turnip Gen 41 Performance on Adreno 7xx/8xx, dedicated 6xx defaults, in-app Turnip downloads and experimental PanVK for compatible Mali devices.
- **Controls and audio** — Added a balanced touch layout with easier sprinting and item selection, 100–300% volume with peak limiting, and updated translations in ten languages.

Android testing covered **Adreno 750, 830 and 840**. ZeroFG is off by default and awaits on-device validation.
