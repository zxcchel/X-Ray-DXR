<div align="center">

# X-Ray DXR

**Native DirectX 12 Path Tracing for S.T.A.L.K.E.R.: Shadow of Chernobyl (OGSR-Engine)**

*Public Beta — Full hardware-accelerated ray tracing, DLSS Ray Reconstruction, 3D volumetrics, and real-time global illumination.*

[![Status](https://img.shields.io/badge/Status-Public%20Beta-orange?style=for-the-badge)](#status--hardware-requirements)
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

X-Ray DXR is an independent solo project. Any financial support directly accelerates development, GPU testing, and upcoming ports:

* **Boosty (Early Builds & Experimental Features):** [https://boosty.to/zxcchel](https://boosty.to/zxcchel) — get early access to dev builds and experimental rendering features while supporting development.
* **DonationAlerts:** [https://www.donationalerts.com/r/zzxcchell](https://www.donationalerts.com/r/zzxcchell)
* **USDT (TRC-20):** `TF96fZ3cTaEjLtGFUbQGeu8234vwMn5ra8`
* **Official YouTube Channel (Video Footage & Showcases):** [https://www.youtube.com/@stonedbaby2472](https://www.youtube.com/@stonedbaby2472)
* **Discord Server:** [https://discord.gg/fJ4sbWTqFg](https://discord.gg/fJ4sbWTqFg)
* **Telegram Channel:** [https://t.me/StalkerDXR](https://t.me/StalkerDXR)

---

## Overview

**X-Ray DXR** replaces the legacy rasterization pipeline of *S.T.A.L.K.E.R.: Shadow of Chernobyl* (via a modified 64-bit **OGSR-Engine**) with a native **DirectX 12 / DXR 1.1 Path Tracing** renderer.

### Key Features
* **Native DX12 Path Tracing:** physically based multi-bounce global illumination, soft shadows, specular/glass/water reflections, and wet surfaces.
* **NVIDIA DLSS Ray Reconstruction:** integrated out of the box (`nvngx_dlssd.dll` included in the release package).
* **SHARC & 3D Volumetrics:** world-space spatial hash radiance cache for multi-bounce GI, 3D froxel volumetric lighting (sun shafts, flashlights, campfires, anomalies), and physically coupled atmospheric fog.
* **Weather & Effects:** wind-driven 3D rain synchronized with puddle impact ripples, physical HDR bloom, eye adaptation, bokeh DoF, and 3D bullet tracers.
* **Real-Time Control Panel:** tweak presets, DLSS modes, bounces, lighting, fog, and post-processing live in-game (`Insert`), with a pre-tuned author config included by default.

---

## Roadmap

* **AMD FSR / Intel XeSS & Multi-Vendor GPU Support:** full support for AMD Radeon and Intel Arc ray-tracing GPUs along with FSR and XeSS upscaling/denoising will be added in the near future.
* **Parallel `xray-monolith` Port (S.T.A.L.K.E.R. Anomaly / GAMMA):** in the near future, a port of X-Ray DXR to **`xray-monolith`** (supporting **Anomaly** and **GAMMA**) will be developed in parallel.
* **Early Builds & Experiments:** early test builds and experimental features are published on [**Boosty**](https://boosty.to/zxcchel).

---

## Screenshots

### Mod Showcase
| | |
| :---: | :---: |
| <img width="1919" height="1063" alt="1233333" src="https://github.com/user-attachments/assets/9a23001b-3800-4642-8b6f-69f4185cece4" /> |
| <img width="1919" height="1079" alt="f1ec57a7-3194-4012-b8ad-febe4d8382cf" src="https://github.com/user-attachments/assets/e1c1419b-ba33-46b8-9c68-8857e88a3219" /> |
| <img width="1919" height="1079" alt="8632cfbb-9e84-4890-9f93-4adadb3b0480" src="https://github.com/user-attachments/assets/355ec7f3-9aeb-423d-b8d6-e2dcb0206dc0" /> |
| <img width="1919" height="1079" alt="efc791d3-1d8e-4cfc-ab0a-315efdfe3267" src="https://github.com/user-attachments/assets/84927c97-7696-4f0f-8eec-2a0e345a77e0" /> |

### Before / After
| Vanilla / Raster | X-Ray DXR (Path Tracing) |
| :---: | :---: |
| <img width="1919" height="1079" alt="1f9c60ac-2796-478e-b386-33df7a07d536" src="https://github.com/user-attachments/assets/e0ee10c6-4119-49cc-b813-ac05d7924af2" />> | <img width="1919" height="1079" alt="cfd06e32-948b-458a-a8a1-423735c2fa90" src="https://github.com/user-attachments/assets/f468fe40-f024-4eb7-af2f-1f8a1eeaa336" /> |
| <img width="1280" height="710" alt="a108c9f4-827c-4f1a-b944-27c8c3e68a97" src="https://github.com/user-attachments/assets/2f89bbb7-ac05-4ea6-ad00-e6037040413f" /> | <img width="1919" height="1047" alt="b49b891c-5dac-4a9d-b0f1-9bc446f06c53" src="https://github.com/user-attachments/assets/add61058-14a6-43b5-937c-1b57c5c3e71d" /> |
| <img width="1919" height="1045" alt="b180dfea-5ded-4e81-bfd7-82b41e7b738a" src="https://github.com/user-attachments/assets/be3e0622-b984-4bde-b2c5-61a88de4d30f" /> | <img width="1919" height="1058" alt="d38407b4-01be-4581-958c-86661612998e" src="https://github.com/user-attachments/assets/b15b7516-a923-4a36-8c71-366af96c3d85" /> |

---

## Status & Hardware Requirements

> **PUBLIC BETA:** This is an early public beta release intended for testing and feedback.
> Currently, **ONLY NVIDIA GeForce RTX 20-series (RTX 20xx) and newer GPUs are supported** (DXR 1.1 + DLSS Ray Reconstruction). Support for AMD and Intel GPUs (FSR / XeSS) is coming soon.

* **OS:** Windows 10 / 11 (64-bit, version 2004 or newer)
* **GPU:** NVIDIA GeForce RTX 20xx / 30xx / 40xx / 50xx with up-to-date drivers
* **Base Game:** Clean **S.T.A.L.K.E.R.: Shadow of Chernobyl 1.0006** (Steam / GOG / Original)
* **Runtime:** [Microsoft Visual C++ Redistributable 2015-2022 (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe)

### Reference Performance
* **RTX 3080 (10 GB):** **75–85 FPS** at **1080p** (DLSS-RR upscaling from **720p**) with **2 bounces** and **2 samples**.

---

## Installation & Controls

1. Download **`X-Ray_DXR_Beta.zip`** from the [**Releases**](https://github.com/zxcchel/X-Ray-DXR/releases) page.
2. Extract the archive directly into your clean **S.T.A.L.K.E.R.: Shadow of Chernobyl 1.0006** root folder (overwrite `fsgame.ltx` if prompted; the original `bin` folder is untouched).
3. Launch the game via **`bin_x64\xrEngine.exe`**.
4. The archive already includes `nvngx_dlssd.dll` and the author's pre-tuned configuration — you can start playing immediately or customize settings in-game.
   * Keep the in-game renderer set to **Enhanced Full Dynamic Lighting (DX11 / `renderer_r4`)**.

### Hotkeys
* **`Insert`** — Open / close the X-Ray DXR Control Panel
* **`Home`** — Toggle compact performance HUD (FPS, GPU/CPU pass timings, VRAM)
* **`F11`** - Render switch
* **`F10`** - Debug modes

---

## Known Issues (Public Beta)

* **Particles:** occasional particle rendering quirks and ghosting in specific scenes.
* **Atmospheric Fog:** fog can occasionally behave unexpectedly in certain transitions or angles.
* **Suit Glass Reflections:** visor/glass reflections on NPC suits may exhibit noticeable noise.

---

## Source Code, Credits & Licenses

* **OGSR-Engine:** huge thanks to the **OGSR Team** (KRodin and all contributors) for the open-source 64-bit X-Ray engine fork that made X-Ray DXR possible, and to **GSC Game World** for *S.T.A.L.K.E.R.* and the X-Ray Engine. All engine-side modifications to OGSR-Engine are open-source and hosted in this repository.
* **X-Ray DXR Renderer (`xrDXR.dll`):** the renderer binary and compiled shaders are currently distributed in binary form; the full source code will be open-sourced at a later stage.
* **NVIDIA DLSS / Ray Reconstruction:** `This software contains source code provided by NVIDIA Corporation.` The unmodified `nvngx_dlssd.dll` binary is redistributed under the NVIDIA RTX SDKs License and is excluded from any open-source license.

See [`LICENSES_AND_CREDITS.txt`](LICENSES_AND_CREDITS.txt) for complete license texts and third-party notices (OGSR-Engine / GSC Game World, NVIDIA RTX SDKs, Dear ImGui, and bundled OGSR libraries).
