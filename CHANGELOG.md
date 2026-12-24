# Changelog

All notable changes to **X-Ray DXR** will be documented in this file.

## [Unreleased]

### Performance
- *(Upcoming: ReSTIR DI for point/spot lights without disabling grass shadows or culling local lights.)*

---

## [v0.2-beta] - 2026-12-24 (Pre-Release)

### Added
- **Multi-Vendor GPU Support (AMD Radeon & Intel Arc):** full Path Tracing support on non-NVIDIA GPUs via NVIDIA NRD denoising paired with **AMD FSR 3.1.2** and **Intel XeSS 3** upscaling.
- **ReSTIR GI:** added a 3-mode selector (`Off`, `Auto`, `Always On`) to boost indoor indirect lighting richness on AMD/Intel GPUs while keeping DLSS Ray Reconstruction optimal on NVIDIA.
- **Native DirectX 12 SwapChain:** the renderer is now natively recognized as **D3D12** by overlays (RTSS, NVIDIA Overlay, Steam, PresentMon) with seamless DX11 HUD/Menu/ImGui interop, `[F11]` DX12↔DX11 fallback, and `-nodx12sc` safety switch.
- **Low Latency & Triple Frame Generation** (live hot-switching in the `Insert` menu):
  - **NVIDIA Reflex** + **DLSS 4.5 Frame Generation** (including 2×/3×/4× Multi-Frame Generation on RTX 40/50).
  - **AMD FSR 3.1 Frame Generation** (cross-vendor, with HUD-less UI separation).
  - **Intel XeSS Frame Generation + XeLL** (cross-vendor, with crisp HUD/crosshair preservation).
- **Dynamic 3D Puddles & Wetness:** terrain-accurate puddles with refraction, depth absorption, rain ripples, and surface wetness. (not completely)
- **World-Space Relief Parallax Occlusion Mapping (POM):** added metric-normalized POM with soft sun self-shadowing across terrain and world surfaces.
- **Upgraded Eye Adaptation & Tonemapping:** expanded dynamic range adaptation with calibrated filmic curves (`AgX Punchy`, `ACES`, `PBR Neutral`, `Uncharted 2`, `Gran Turismo`).
- **Ray-Traced Optical Cloak Refraction:** true refractive invisibility for Bloodsuckers and distortion anomalies, replacing glowing/opaque silhouettes. (not completely)
- **Local Volumetric Fog & Smoke:** support for OGSR `MT_3DFLUIDVOLUME` zones (e.g., Lab X-18), rendered as locally-lit, shadowed 3D turbulent mist.
- **Live Material Inspector:** toggleable in-game (`Shift+F10`, log via `Ctrl+F10`) for inspecting and auditing level materials.
- **Live Denoiser/Upscaler Switcher & Telemetry:** switch between `Auto`, `DLSS-RR`, `NRD + FSR 3.1`, `NRD + XeSS`, and `None` live in-game, with per-pass GPU timings.

### Fixed
- **Volumetric Lighting Artifacts:** eliminated flickering and breakup at the origin of flashlight/spotlight cones while keeping stationary lamps temporally stable.
- **Atmospheric Fog Rework:** matched OGSR's aerial perspective range with smooth onset, ground/valley mist, and seamless horizon sky blending. (not completely)
- **Wind & Tree Canopies:** wired live engine wind gusts into flora with natural per-tree sway and fixed trunk/canopy desync. (not completely)
- **Sky, Clouds & Time-of-Day Parity:** improved skybox/weather lighting sync, fixed 2-layer scrolling clouds, dark distant tree outlines, and close-up leaf doubling. (not completely)
- **Point Light Calibration:** improved light color/intensity balance, removed legacy unshadowed duplicate lights, and refined distance falloff.
- **Swamp Water:** removed false neon-green emissive glow on radioactive water and upgraded water surfaces with wind-driven waves and ripples. (not completely)
- **HUD Hands & Player Shadow:** fixed sharp dark polygon creases on first-person hands/arms and aligned the 3rd-person player shadow (body + weapon) cleanly with the camera.
- **Radiation Post-Process:** reworked into authentic resolution-independent chunky static grain with heavy-radiation blur. (not completely)
- **Glass, Monolith & Special Materials:** improved Fresnel glass reflections, Sarcophagus Monolith Crystal rendering, translucent fabrics, fire/explosion particles, and special anomaly/HUD materials.
- **Terrain Parallax & Wetness:** fixed blurred terrain with parallax enabled and eliminated milky glare on wet slopes and bushes.
- **NRD Stability:** fixed anomaly light bleeding through walls, smeared HUD weapon speculars, and overall indirect lighting stability in NRD mode.

---

## [v0.1-beta] - 2026-12-19

### Added
- Initial public beta release of native DirectX 12 (DXR 1.1) Path Tracing for S.T.A.L.K.E.R.: Shadow of Chernobyl (OGSR-Engine).
- Detailed step-by-step DXR initialization and pipeline diagnostics logging in `xrDXR.dll`.

### Fixed
- Fixed DXR initialization failure on Windows 10 (`Unsupported bit-flag set (root signature flags 400)`) by bundling DirectX 12 Agility SDK (`D3D12Core.dll` v608) and exporting `D3D12SDKVersion` / `D3D12SDKPath` in `xrEngine.exe`.
- Fixed release archive extraction with the built-in Windows Explorer ZIP extractor (properly stored 0-byte entries and removed leftover dev dotfiles from `gamedata/shaders/`).