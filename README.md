# Aether Vision Studio

Aether Vision Studio is a real-time 3D motion graphics, audio-reactive particle, and compositing workstation written in C++17 and OpenGL 4.3 for Windows (x64).

## Overview

Built as a standalone native desktop application, Aether Vision Studio combines a GPU-accelerated 3D particle and compositing engine with a multi-track timeline, real-time audio DSP chain, 64-bit VST3 effect hosting, non-destructive modulation routing, bytecode expressions, and native video export.

## Key Features

### 3D Scene Architecture and Compositing
- **Multi-Layer 3D Scene Stack:** Supports up to 12 scene layers per composition (`Form`, `Solid`, `Null Object`, `Adjustment`, `Pre-Comp`, and `Media`) with cycle-safe parent-child 3D transform hierarchies.
- **2D / 3D Layer Modes:** Per-layer 2D/3D switching and 4 blend modes (`Additive`, `Normal`, `Screen`, `Multiply`).
- **Nested Pre-Compositions:** Up to 8 offscreen compositions with recursive rendering and direct routing into 3D planes or particle Layer Maps.
- **Masks and Track Mattes:** Analytic SDF Layer Masks (`Rectangle`, `Ellipse`, and `Bezier/Polygon` with Feather and Expansion) and `Alpha`/`Luma` Track Mattes.
- **Per-Layer GPU Effect Pipeline:** Modular effect stack supporting `Color Correction`, `2-Pass Gaussian Blur`, `Directional/Radial Zoom Blur`, `Optical Glow (Modes 1-5)`, `Chromatic Aberration`, `Turbulent Displace / Glitch`, and `Displacement Map`.

### 3D Geometry, Particles, and Lighting
- **Base Forms:** `Box Grid`, `Box Strings` (with endpoint String Taper), `Sphere`, and Wavefront `.OBJ` 3D models.
- **OBJ Engine:** Vertex, uniform edge, and R2 quasirandom uniform surface sampling (up to 300,000 particles), numbered `.OBJ` sequence animation, and a `Solid Mesh Base` to `Disperse` hybrid dissolve shader.
- **Particle Types:** `Sphere`, `Glow Sphere`, `Star`, `Cloudlet`, `Polygon`, `Custom Sprite` (image, sprite sheet, or video), and instanced 3D-rotated `Textured Polygon` quads with double-sided lighting.
- **Layer Maps and Quick Maps:** 3 independent Layer Map slots (`Slot A/B/C`) with per-channel assignment, built-in UTF-8 GDI text generator (`2048x1024`), and 256x4 RGBA16F LUT-based `Quick Maps` over X, Y, Z, and Radial axes.
- **3D Modifiers and Physics:** 4D Fractal Field (with Seamless Flow Loop), Disperse, Twist, Kaleidospace, 4-slot Multi-Spherical Fields, Directional Wind, and 3D Curl Noise fluid turbulence.
- **Camera, Lighting, and Motion Blur:** 3D Camera with Perspective/Orthographic blending, real-time Depth of Field (DOF), Near/Far Visibility and Fog, 1/2/4 multi-view split viewports, 3D transform gizmos, 4-slot Point/Spot 3D lights with a 2x2 Shadow Map Atlas (`Shadowlets`), and velocity-based motion blur.

### Audio Engine, VST3 Rack, Modulation, and Expressions
- **Real-Time Audio Chain:** Multi-clip timeline mixing and system loopback capture routed through a 4-slot 64-bit VST3 Effects Rack (SEH-isolated with native GUI windows), Core 12/24 dB Filter, and Dynamics Limiter/Compressor/Gate.
- **Audio Modulation Matrix:** Non-destructive drag-and-drop modulation across 6 analysis bands (`Sub`, `Bass`, `Mid`, `High`, `RMS`, `Peak`) plus 256-bin 1D FFT spectrum reactivity.
- **Bytecode Expression Engine:** High-speed compiled parameter expressions supporting `time`, `frame`, `bpm`, `beat`, `value`, `audioLevel`, `bass`, `mid`, `high`, `wiggle()`, `noise()`, and standard math functions.

### Multi-Track Timeline and Video Export
- **Timeline Workstation:** Universal tracks, track grouping and renaming, multi-level waveform LOD rendering, loop regions, linked automation clips (`Make Unique` and Min/Max output range), Paint/Cut/Slip tools, marquee multi-selection, magnetic alignment guides, and video speed/reverse playback.
- **Dual Export Backends:** Built-in Windows Native Media Foundation encoder for standard `MP4` (H.264 BT.709 + AAC) without external dependencies, plus FFmpeg backend support for `yuv444p` and alpha-channel `MOV`/`WebM` exports.

### Performance and Interface
- **Resource Controls:** GPU preview profiles (`Eco`, `Balanced`, `Maximum`), preview and glow downsampling, adaptive resolution with 4-slot FBO cache pooling, 20 FPS idle throttling, CPU core affinity/priority controls, and a real-time Performance HUD.
- **UI/UX:** Dark and Light glassmorphism themes, Per-Monitor V2 DPI scaling, global screen color picker, and English/Korean localization.

## Download and Quick Start

1. Open the [Releases](https://github.com/Ketchop2222/aethervision-studio/releases) page and download the latest Windows x64 archive (`AetherVisionStudio_v2.0.0.zip`).
2. Extract all files into a single folder.
3. Run `AetherVisionStudio.exe`.

Notes:
- Standard `MP4` export works out of the box via Windows Media Foundation.
- For video layer decoding, alpha-channel `MOV`/`WebM` export, and extended audio codec fallback, keep `ffmpeg.exe` and `ffprobe.exe` in the same folder or in your system `PATH`.

## Project Structure

```text
AetherVisionStudio/
├── main.cpp           # Application entry point, render loop, and workstation UI layout
├── AppState.h         # Shared state, 3D math, scene/timeline data structures, theme palettes
├── Shaders.h          # OpenGL 4.3 Compute, Particle, Shadow Atlas, Mask/Matte, and FX shaders
├── AudioEngine.h      # Audio thread, FFT, DSP filter/limiter, automation/expression engine, export
├── GuiPanels.h        # Custom widgets, multi-track timeline, inspector panels, global eyedropper
├── VstHost.h          # Minimal 64-bit VST3 COM host with SEH exception isolation
└── miniaudio.h        # Audio playback, loopback capture, and decoding library
