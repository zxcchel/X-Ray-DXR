<div align="center">

# X-Ray DXR

**Native DirectX 12 Path Tracing for S.T.A.L.K.E.R.: Shadow of Chernobyl (OGSR-Engine)**

*Pre-Release (`v0.2-beta`) — Full hardware-accelerated DXR 1.1 Path Tracing for NVIDIA, AMD, and Intel GPUs, Native DX12 SwapChain, Triple Frame Generation (DLSS 4.5 / FSR 3.1 / XeSS-FG), ReSTIR GI, 3D Hydrological Puddles, and 3D Volumetrics.*

[![Status](https://img.shields.io/badge/Status-v0.2%20Pre--Release-orange?style=for-the-badge)](#status--hardware-requirements)
[![Boosty](https://img.shields.io/badge/Boosty-Early%20Builds%20%26%20Support-F15F2C?style=for-the-badge)](https://boosty.to/zxcchel)
[![DonationAlerts](https://img.shields.io/badge/DonationAlerts-Support-F57507?style=for-the-badge)](https://www.donationalerts.com/r/zzxcchell)
[![YouTube](https://img.shields.io/badge/YouTube-Official%20Footage-FF0000?style=for-the-badge&logo=youtube&logoColor=white)](https://www.youtube.com/@stonedbaby2472)
[![Discord](https://img.shields.io/badge/Discord-Community-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/fJ4sbWTqFg)
[![Telegram](https://img.shields.io/badge/Telegram-News%20%26%20Updates-26A5E4?style=for-the-badge&logo=telegram&logoColor=white)](https://t.me/StalkerDXR)

<br>

<!-- Drag & drop Hero screenshot here -->

</div>

---

## Support the Project & Community

X-Ray DXR is an independent solo project. Any financial support directly accelerates development, multi-vendor GPU testing, and upcoming ports:

* **Boosty (Early Builds & Experimental Features):** [https://boosty.to/zxcchel](https://boosty.to/zxcchel) — get early access to dev builds and experimental rendering features while supporting development.
* **DonationAlerts:** [https://www.donationalerts.com/r/zzxcchell](https://www.donationalerts.com/r/zzxcchell)
* **USDT (TRC-20):** `TF96fZ3cTaEjLtGFUbQGeu8234vwMn5ra8`
* **Official YouTube Channel (Video Footage & Showcases):** [https://www.youtube.com/@stonedbaby2472](https://www.youtube.com/@stonedbaby2472)
* **Discord Server:** [https://discord.gg/fJ4sbWTqFg](https://discord.gg/fJ4sbWTqFg)
* **Telegram Channel:** [https://t.me/StalkerDXR](https://t.me/StalkerDXR)

---

## Overview

**X-Ray DXR** replaces the legacy rasterization pipeline of *S.T.A.L.K.E.R.: Shadow of Chernobyl* (via a modified 64-bit **OGSR-Engine**) with a native **DirectX 12 / DXR 1.1 Path Tracing** renderer supporting **NVIDIA RTX**, **AMD Radeon RX**, and **Intel Arc** GPUs out of the box.

### Key Features
* **Native DX12 Path Tracing & Native DX12 SwapChain:** physically based multi-bounce global illumination, soft area shadows, deterministic Fresnel glass & water reflections, synced 3rd-person player shadows, and native D3D12 presentation (fully recognized by RTSS, NVIDIA Overlay, Steam, and PresentMon).
* **Multi-Vendor Upscaling & Denoising (Live Switchable in-game):**
  * **NVIDIA RTX:** **DLSS 4.5 Ray Reconstruction** (`nvngx_dlssd.dll` included).
  * **AMD Radeon & Intel Arc (and NVIDIA fallback):** cross-vendor **NVIDIA NRD** (Dual-SIGMA direct shadows + REBLUR indirect GI/specular) paired with **AMD FidelityFX FSR 3.1.2** or **Intel XeSS 3** Super Resolution + **Spatio-Temporal ReSTIR GI** (`Auto (NRD Only)` enabled by default).
* **Low Latency & Triple Frame Generation:**
  * **NVIDIA Reflex** (`Off` / `On` / `On + Boost`) + **DLSS 4.5 Frame Generation** (2× / 3× / 4× Multi-Frame Generation + Dynamic MFG on RTX 40/50 via Streamline 2.14).
  * **AMD FidelityFX FSR 3.1 Frame Generation** (works across NVIDIA, AMD, and Intel GPUs with HUD-less UI separation).
  * **Intel XeSS Frame Generation + XeLL** (works across NVIDIA, AMD, and Intel GPUs with `BACKBUFFER_HUDLESS` crisp non-doubling crosshairs & HUD).
* **SHARC, 3D Volumetrics & Atmospheric Fog:** world-space Spatial Hash Radiance Cache, 3D froxel volumetric lighting (sun shafts, stable anti-aliased spotlight/flashlight cones, campfires, anomalies, plus **Lab X-18 `MT_3DFLUIDVOLUME`** swirling local fog), and horizon-matched aerial perspective fog.
* **Weather, Puddles, POM & Authentic Effects:**
  * **1024×1024 Priority-Flood Hydrological 3D Puddles** computed from real level terrain geometry with refraction, depth absorption, rain ripples, and cavity wetness.
  * **AAA Metric Relief Parallax Occlusion Mapping (POM)** with self-shadowing across terrain and world geometry.
  * **Time-of-day & 2-layer weather clouds parity** with original S.T.A.L.K.E.R., live Perlin wind gusts on grass & trunk-locked tree canopies, 3-octave water waves, ray-traced **Bloodsucker Optical Cloak** refraction, **18-EV Eye Adaptation & Filmic Tonemapping** (`AgX`, `ACES`, `PBR Neutral`, `Uncharted 2`, `Gran Turismo`), authentic radiation TV-static post-process, bokeh DoF, and 3D bullet tracers.
* **Real-Time Control Panel (`Insert`):** tweak denoiser/upscaler, Frame Generation, Reflex, ReSTIR GI, bounces, lighting, puddles, POM, fog, volumetrics, and color grading live in-game, with a pre-tuned author config included by default.

---

## Roadmap

* **ReSTIR DI (Direct Illumination):** reservoir-sampled many-light direct lighting for dense indoor/outdoor scenes without sacrificing grass shadows or local light range.
* **Parallel `xray-monolith` Port (S.T.A.L.K.E.R. Anomaly / GAMMA):** porting X-Ray DXR to **`xray-monolith`** (supporting **Anomaly** and **GAMMA**) in parallel.
* **Early Builds & Experiments:** early test builds and experimental features are published on [**Boosty**](https://boosty.to/zxcchel).

---

## Screenshots

### Mod Showcase
| | |
| :---: | :---: |
| <!-- Drag & drop Shot 1 here --> | <!-- Drag & drop Shot 2 here --> |
| <!-- Drag & drop Shot 3 here --> | <!-- Drag & drop Shot 4 here --> |

### Before / After
| Vanilla / Raster | X-Ray DXR (Path Tracing) |
| :---: | :---: |
| <!-- Drag & drop Before 1 here --> | <!-- Drag & drop After 1 here --> |
| <!-- Drag & drop Before 2 here --> | <!-- Drag & drop After 2 here --> |
| <!-- Drag & drop Before 3 here --> | <!-- Drag & drop After 3 here --> |

---

## Status & Hardware Requirements

> **PRE-RELEASE (`v0.2-beta`):** Full multi-vendor DXR 1.1 Path Tracing pre-release with NVIDIA, AMD, and Intel GPU support and Triple Frame Generation.
> All required runtime libraries (DirectX 12 Agility SDK, DLSS 4.5 SR/RR/FG, Streamline/Reflex, Intel XeSS/XeSS-FG/XeLL, and built-in NRD + FSR 3.1.2/FG) and compiled shaders are bundled — no external downloads needed.

* **OS:** Windows 10 / 11 (64-bit, version 2004 or newer)
* **GPU (DXR 1.1 + Shader Model 6.6):**
  * **NVIDIA:** GeForce RTX 20xx / 30xx / 40xx / 50xx (DLSS 4.5 Ray Reconstruction + Reflex + DLSS-G / FSR 3.1 FG / XeSS-FG)
  * **AMD:** Radeon RX 6000 / 7000 / 9000 series (NRD Dual-SIGMA + REBLUR + ReSTIR GI + FSR 3.1.2 / XeSS 3 + FSR 3.1 FG / XeSS-FG)
  * **Intel:** Arc A-series / B-series (NRD Dual-SIGMA + REBLUR + ReSTIR GI + XeSS 3 / FSR 3.1.2 + XeSS-FG + XeLL / FSR 3.1 FG)
* **Base Game:** Clean **S.T.A.L.K.E.R.: Shadow of Chernobyl 1.0006** (Steam / GOG / Original)
* **Runtime:** [Microsoft Visual C++ Redistributable 2015-2022 (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe)

### Reference Performance
* **RTX 3080 (10 GB):** **75–85 FPS** native rendered (**140–160+ FPS** with Frame Generation) at **1080p** (DLSS-RR upscaling from **720p**) with **3 bounces** and **2 samples**.

---

## Installation & Controls

1. Download **`X-Ray_DXR_v0.2-beta.zip`** from the [**Releases**](https://github.com/zxcchel/X-Ray-DXR/releases) page.
2. Extract the archive directly into your clean **S.T.A.L.K.E.R.: Shadow of Chernobyl 1.0006** root folder (overwrite `fsgame.ltx` if prompted; the original `bin` folder is untouched).
3. Launch the game via **`bin_x64\xrEngine.exe`**.
4. Keep the in-game renderer set to **Enhanced Full Dynamic Lighting (DX11 / `renderer_r4`)**. All required upscaler/FG DLLs and the author's pre-tuned `dxr_settings.ini` are already included.
   * Use the **`Insert`** menu to enable **Frame Generation** (`DLSS-G`, `FSR 3.1 FG`, or `XeSS-FG`) or switch between `DLSS-RR`, `NRD + FSR 3.1`, and `NRD + XeSS`.
   * If you ever need to force legacy DX11 presentation for troubleshooting, launch with `-nodx12sc`.

### Hotkeys
* **`Insert`** — Open / close the X-Ray DXR Control Panel
* **`Home`** — Toggle compact performance HUD (FPS, GPU/CPU pass timings, VRAM)
* **`F11`** — Toggle DXR Path Tracing ↔ OGSR DX11 Raster renderer
* **`F10`** — Cycle debug visualization modes
* **`Shift + F10`** — Toggle Live Material Inspector (`Ctrl + F10` to log aimed material to `xray.log`)

---

## Known Issues (v0.2 Pre-Release)

* **NRD Mode (AMD / Intel):** compared to NVIDIA DLSS Ray Reconstruction, classical spatial-temporal denoising (NRD + FSR/XeSS) can still show subtle bilateral edge shimmer on thin grazing surfaces and slightly softer shadow edges in low-light scenes.
* **Particles:** occasional particle transparency quirks in rare scenes.

---

## Source Code, Credits & Licenses

* **OGSR-Engine:** huge thanks to the **OGSR Team** (KRodin and all contributors) for the open-source 64-bit X-Ray engine fork that made X-Ray DXR possible, and to **GSC Game World** for *S.T.A.L.K.E.R.* and the X-Ray Engine. All engine-side modifications to OGSR-Engine are open-source and hosted in this repository.
* **X-Ray DXR Renderer (`xrDXR.dll`):** the renderer binary (with embedded compiled shaders) is currently distributed in binary form; the full source code will be open-sourced at a later stage.
* **NVIDIA DLSS / Ray Reconstruction / Streamline:** `This software contains source code provided by NVIDIA Corporation.` The unmodified NVIDIA DLLs (`nvngx_dlss*.dll`, `sl.*.dll`) are redistributed under the NVIDIA RTX SDKs License and are excluded from any open-source license.
* **AMD FidelityFX SDK (FSR 3.1.2 & Frame Generation), NVIDIA NRD, Intel XeSS / XeSS-FG / XeLL, and DirectX 12 Agility SDK:** used under their respective open-source and vendor redistribution licenses.

See [`LICENSES_AND_CREDITS.txt`](LICENSES_AND_CREDITS.txt) and [`CHANGELOG.md`](CHANGELOG.md) for complete release notes, license texts, and third-party notices.
