# Changelog

All notable changes to **X-Ray DXR** will be documented in this file.

## [Unreleased]

### Performance
- *(Upcoming: ReSTIR DI for point/spot lights without disabling grass shadows or culling local lights.)*

---

## [v0.2-beta] - 2026-12-24 (Pre-Release)

### Added
- **Multi-Vendor GPU Support (AMD Radeon & Intel Arc):** cross-vendor NVIDIA NRD (**Dual-SIGMA** direct shadows + **REBLUR_DIFFUSE_SPECULAR_SH** indirect GI/specular) paired with AMD FidelityFX **FSR 3.1.2** and Intel **XeSS 3** Super Resolution upscalers.
- **Spatio-Temporal ReSTIR GI** (Pairwise MIS, geometric-normal target PDF) with 3-mode UI selector (`Off`, `Auto (NRD Only)`, `Always On`) to match DLSS-RR indoor GI richness on AMD/Intel GPUs while keeping DLSS-RR on pure white noise.
- **Native DirectX 12 SwapChain** (`IDXGISwapChain3` with `FLIP_DISCARD`, `ALLOW_TEARING`, seamless DX11 2D HUD/Menu/ImGui interop, `[F11]` DX12↔DX11 fallback, and `-nodx12sc` safety switch) so overlays (RTSS, NVIDIA Overlay, Steam, PresentMon) natively recognize the renderer as **D3D12**.
- **Low Latency & Triple Frame Generation** with live hot-switching in the StalkerRT Control Panel (`Insert`):
  - **NVIDIA Reflex** (`Off`, `On`, `On + Boost`) + **DLSS 4.5 Frame Generation** (Streamline SDK 2.14.16: 2× / 3× / 4× Multi-Frame Generation + Dynamic MFG on RTX 40/50).
  - **AMD FidelityFX FSR 3.1 Frame Generation** (cross-vendor DX12 compute OpticalFlow + Frame Interpolation with HUD-less UI separation).
  - **Intel XeSS Frame Generation + XeLL** (cross-vendor DX12 proxy SwapChain with `BACKBUFFER_HUDLESS` UI composition for crisp non-doubling crosshairs and HUD icons).
  - Dedicated pure native DX12 `hudlessTex12`, forced triple-buffering (`BufferCount = 3`) in all FG modes, engine-level latency markers (`SLEEP`, `SIMULATION`, `RENDERSUBMIT`, `PRESENT`), automatic `fps_lock` bypass, and motion blur halving when FG is active.
- **1024×1024 Priority-Flood Hydrological 3D Puddles** derived from real level terrain geometry with analytical horizontal water-plane intersection, Snell refraction, Beer-Lambert depth absorption, domain-warped organic shorelines, rain ripples, and cavity-aware surface wetness.
- **AAA World-Space Metric-Normalized Relief Parallax Occlusion Mapping (POM)** with 4-tap soft sun self-shadowing across terrain and world surfaces.
- **Psychovisual 18-EV Eye Adaptation & Luminance-Adaptive Tonemapping:** expanded log2 histogram (`[-10..+8]` EV), foveal pupillary glare metering, and Stevens/Mesopic dynamic adaptation alongside 18%-gray-calibrated filmic curves (`AgX Punchy`, `ACES`, `PBR Neutral`, `Uncharted 2`, `Gran Turismo`).
- **Ray-Traced Predator Optical-Cloak Refraction** (`DXR_MESH_CLOAK`) for invisible Bloodsuckers and distorting anomaly shells (`models\xdistort*`, `models\xanomaly`), eliminating glowing/opaque stealth silhouettes.
- **OGSR `MT_3DFLUIDVOLUME` Local Volumetric Fog/Smoke** (e.g., Lab X-18 `level.fog_vol`): extracted from level sectors and injected into the 3D froxel volumetric grid as rising, shadowed, locally-lit 3D turbulent mist.
- **Live Material Inspector** (`Shift+F10` toggle, `Ctrl+F10` log to `xray.log`) with 2px glowing orange texture-silhouette highlighting and per-level skipped/unhandled material audit logging.
- **Live Denoiser/Upscaler Switcher & Telemetry:** switch between `Auto`, `DLSS Ray Reconstruction`, `NRD + FSR 3.1`, `NRD + XeSS`, and `None` live in-game, plus NRD Validation Overlay and per-pass GPU timings.
- **Self-Contained Embedded Shaders & Hardened Release Build:** all 17 active DXIL compute shaders are compiled with `-O3 -Qstrip_debug -Qstrip_reflect -Qstrip_priv` and embedded directly inside `xrDXR.dll` (LTCG, `/GR-`, stripped debug directory, no loose `dxr_shaders/*.cso` files required).

### Fixed
- **Volumetric Cone Apex Artifacts:** eliminated walking breakup/flickering at the origin of spotlight/flashlight cones via 3-point deterministic slice quadrature, Nyquist froxel-footprint penumbra anti-aliasing, lampshade shadow clearance, and CPU moving-spotlight tracking so stationary hanging lamps retain full world-locked temporal stability.
- **Atmospheric Fog Rework:** matched OGSR's exact `fog_near..fog_far` aerial perspective span with smooth onset, valley/ground height mist boost, and directionally-matched horizon sky/weather fog color for seamless horizon blending.
- **Authentic Game Wind & Trunk-Locked Tree Canopies:** wired OGSR's live Perlin gust engine (`env.wind_strength_factor`) into flora wind, added per-tree deterministic phase offsets so adjacent trees sway organically, and locked tall tree canopies to their exact trunk lean (eliminating trunk/crown phase drift).
- **Sky, Clouds & Time-of-Day Lighting Parity:** synchronized `envdesc->hemi_color` and `ps_r2_sun_lumscale_hemi/amb`, fixed OGSR 2-layer scrolling weather clouds projection and channel parity, unified skybox GI chromaticity, and fixed dark distant tree canopy outlines and close-up Software OMM leaf doubling.
- **Point Light Calibration:** hue-preserving HDR-to-linear light conversion with a soft high-intensity knee, filtering of legacy DX9 unshadowed `CHangingLamp::light_ambient` duplicates, merging of overlapping fire/point lights within `0.85 m`, and physical windowed inverse-square falloff.
- **Radioactive Swamp Water (`effects\waterstuden`):** removed spurious neon-green emissive tagging and upgraded `MESH_WATER` to 3-octave wind-driven waves and capillary ripples.
- **HUD Hands Normals & 3rd-Person Actor Shadow Sync:** eliminated razor-sharp black polygon creases on first-person forearms/hands (strict Chiang terminator smooth check, C1 normal bend, skin/fabric bump softening, `tMin = 0.0045` on HUD shadow/GI rays) and aligned the 3rd-person player shadow mesh directly to the camera via `bip01_head` before skinning (synced across body + held weapon, zero shadow doubling or opposite-direction drift).
- **Authentic S.T.A.L.K.E.R. Radiation Post-Process:** resolution-independent chunky TV static grain with ionizing white/dark flecks, exact duality separation, and heavy-radiation blur.
- **Glass, Monolith & Special Materials:** switched `MESH_GLASS` to deterministic Fresnel reflections with full-resolution transmitted differentials, fixed Sarcophagus Monolith Crystal 3-layer glass/emissive rendering, free-hanging translucent sheets, `particles_xadd` burning/explosion particles, `xdistortcolor*` anomalies, `glow_ghost`, and `hud_keydoor` screens.
- **Terrain Parallax & Wetness:** fixed broken blurred terrain under `r_terrain_parallax_enable` (`Blender_BmmD.cpp`), added hard-surface splat tagging for puddles, and eliminated milky grazing-angle glare on wet slopes and bush wetness halos.
- **NRD Stability & Cross-Light Bleeding:** fixed Electra/anomaly wall bleeding and smeared HUD weapon specular in NRD mode via globally-locked dominant non-anomaly `SIGMA #2` with hysteresis, fixed per-lobe GI bounce stratification, and stabilized SHARC world-space radiance cache decay.

---

## [v0.1-beta] - 2026-12-19

### Added
- Initial public beta release of native DirectX 12 (DXR 1.1) Path Tracing for S.T.A.L.K.E.R.: Shadow of Chernobyl (OGSR-Engine).
- Detailed step-by-step DXR initialization and pipeline diagnostics logging in `xrDXR.dll`.

### Fixed
- Fixed DXR initialization failure on Windows 10 (`Unsupported bit-flag set (root signature flags 400)`) by bundling DirectX 12 Agility SDK (`D3D12Core.dll` v608) and exporting `D3D12SDKVersion` / `D3D12SDKPath` in `xrEngine.exe`.
- Fixed release archive extraction with the built-in Windows Explorer ZIP extractor (properly stored 0-byte entries and removed leftover dev dotfiles from `gamedata/shaders/`).
