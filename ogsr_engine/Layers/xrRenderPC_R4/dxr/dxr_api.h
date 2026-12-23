#pragma once

#include <cstdint>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;
struct ID3D11Resource;
struct ID3D11Texture2D;
struct IDXGIAdapter1;

using DXRLogFn = void (*)(const char* msg);

enum DXRLatencyMarker : uint32_t
{
    DXR_MARKER_SLEEP              = 0u,
    DXR_MARKER_SIMULATION_START   = 1u,
    DXR_MARKER_SIMULATION_END     = 2u,
    DXR_MARKER_RENDERSUBMIT_START = 3u,
    DXR_MARKER_RENDERSUBMIT_END   = 4u,
    DXR_MARKER_PRESENT_START      = 5u,
    DXR_MARKER_PRESENT_END        = 6u,
    DXR_MARKER_INPUT_SAMPLE       = 7u,
};

enum DXRMeshFlags : uint32_t
{
    DXR_MESH_NONE           = 0,
    DXR_MESH_ALPHA_TEST     = 1u << 0,
    DXR_MESH_IS_TREE        = 1u << 1,
    DXR_MESH_EMISSIVE       = 1u << 2,
    DXR_MESH_WATER          = 1u << 3,
    DXR_MESH_GLASS          = 1u << 4,
    DXR_MESH_TRANSPARENT    = 1u << 5,
    DXR_MESH_TERRAIN        = 1u << 6,
    DXR_MESH_DETAIL         = 1u << 7,
    DXR_MESH_DYNAMIC        = 1u << 8,
    DXR_MESH_HUD            = 1u << 9,
    DXR_MESH_PARTICLE       = 1u << 10, // Additive/emissive fire, sparks, anomalies
    DXR_MESH_PARTICLE_ALPHA = 1u << 11, // Soft alpha smoke/dust billboards
    DXR_MESH_ACTOR_SHADOW   = 1u << 12, // First-person player body (hidden from primary rays, casts real shadows & reflects!)
    DXR_MESH_CLOAK          = 1u << 17, // Optical-cloak / refractive distortion shells (invisible Bloodsucker, anomalies)
    DXR_MESH_TERRAIN_HARD_R = 1u << 20, // Terrain splat channel R is hard surface (asphalt/concrete/stone/road)
    DXR_MESH_TERRAIN_HARD_G = 1u << 21, // Terrain splat channel G is hard surface
    DXR_MESH_TERRAIN_HARD_B = 1u << 22, // Terrain splat channel B is hard surface
    DXR_MESH_TERRAIN_HARD_A = 1u << 23, // Terrain splat channel A is hard surface
};

struct DXRVertex
{
    float pos[3];
    float normal[3];
    float uv[2];
};

struct DXRMaterialTex
{
    ID3D11Resource* albedoTex;
    ID3D11Resource* bumpTex;
    ID3D11Resource* bumpXTex;
    ID3D11Resource* detailTex;
    ID3D11Resource* detailBumpTex;
    ID3D11Resource* detailBumpXTex;
    ID3D11Resource* maskTex;
    ID3D11Resource* dtTex[4];
    ID3D11Resource* dnTex[4];
    float           uvScale;
    float           detailScale;
    float           materialId; // X-Ray CTexture::m_material [0..4] (metal >= 2.5)
    uint32_t        flags;
    const char*     dbgShaderName;
    const char*     dbgTextureName;
};

struct DXRLevelMesh
{
    uint32_t       vbIdx;
    uint32_t       vBase;
    uint32_t       vCount;
    uint32_t       ibIdx;
    uint32_t       iBase;
    uint32_t       iCount;
    float          transform3x4[12];
    DXRMaterialTex mat;
};

struct DXRGrassModel
{
    const DXRVertex* verts;
    uint32_t         vertCount;
    const uint16_t*  indices;
    uint32_t         indexCount;
    DXRMaterialTex   mat;
};

struct DXRGrassInstance
{
    uint32_t modelIdx;
    float    transform3x4[12];
};

struct DXRDynamicMesh
{
    uint64_t       meshKey; // Stable ID for per-vertex Motion Vectors
    uint32_t       vOffset; // Inside DXRFrameParams::dynVertices (already skinned to world space)
    uint32_t       vCount;
    uint32_t       iOffset; // Inside DXRFrameParams::dynIndices
    uint32_t       iCount;
    DXRMaterialTex mat;
};

struct DXRLightData
{
    float    pos[3];
    float    range;
    float    color[3];
    float    radius;
    float    dir[3];
    float    cosHalfCone;
    uint32_t isSpot;
    uint32_t flags; // bit0=shadow, bit1=hud, bit2=static, bit3=volumetric, bit4=anomaly, bit5=moving
    uint32_t pad[2];
};

struct DXRFogVolume
{
    float    invRow0[4]; // World-to-local box [-0.5..+0.5]^3 row 0
    float    invRow1[4]; // World-to-local box [-0.5..+0.5]^3 row 1
    float    invRow2[4]; // World-to-local box [-0.5..+0.5]^3 row 2
    float    params[4];  // x=density, y=buoyancySpeed, z=hemi, w=simType (0=Fog, 1=Fire)
};

struct DXRInitParams
{
    ID3D11Device*        d3d11Device;
    ID3D11DeviceContext* d3d11ImmCtx;
    IDXGIAdapter1*       adapter;
    DXRLogFn             logFn;
    bool                 useDebugLayer;
    bool                 startDisabled;
    void*                hwnd;
    uint32_t             width;
    uint32_t             height;
    uint32_t             bufferCount;
    bool                 enableDx12SwapChain;
};

struct DXRFrameParams
{
    float                   invViewProj[16];
    float                   viewProj[16];
    float                   viewMat[16];
    float                   projMat[16];
    float                   camPos[3];
    float                   camDir[3];
    float                   sunDir[3];
    float                   sunColor[3];
    float                   skyColor[3];
    float                   ambientColor[3];
    float                   hemiColor[4]; // xyz = envdesc->hemi_color, w = ps_r2_sun_lumscale_hemi
    float                   skyWeight;
    float                   skyRotation;
    ID3D11Resource*         skyTex0;
    ID3D11Resource*         skyTex1;
    ID3D11Resource*         cloudsTex0;
    ID3D11Resource*         cloudsTex1;
    float                   cloudsColor[4];
    float                   fogColor[3];
    float                   fogNear;
    float                   fogFar;
    float                   fogDensity;
    float                   wetness;
    float                   rainDensity;
    float                   rainColor[3];
    float                   windDir[2];  // Normalized XZ wind direction from CEnvDescriptor::wind_direction
    float                   windSpeed;   // Normalized [0..1] wind strength from CEnvDescriptor::wind_velocity
    const DXRLightData*     lights;
    uint32_t                lightCount;
    const DXRGrassInstance* grassInstances;
    uint32_t                grassInstanceCount;
    const DXRVertex*        dynVertices;
    uint32_t                dynVertexCount;
    const uint16_t*         dynIndices;
    uint32_t                dynIndexCount;
    const DXRDynamicMesh*   dynMeshes;
    uint32_t                dynMeshCount;
    float                   timeSec;
    uint32_t                frameIndex;
    float                   exposure;
    float                   contrast;
    float                   saturation;
    float                   bumpStrength;
    float                   toe;         // Shadow curve (<1 lifts shadows, >1 deepens shadows)
    float                   shoulder;    // Highlight curve (<1 softer rolloff, >1 punchier)
    uint32_t                tonemapMode; // 0=AgX Neutral, 1=OGSR ACESUnity, 2=AgX Punchy
    uint32_t                giSamples;   // 1..4 stratified indirect GI samples
    uint32_t                maxBounces;  // 2..6 path depth
    ID3D11RenderTargetView* dstRTV;

    // OGSR Post-Process (Radiation, Damage, Controller, Classic NVG via SPPInfo / phase_pp)
    float                   ppDuality[2];   // param_duality_h, param_duality_v
    float                   ppNoise[3];     // param_noise, param_noise_scale, param_noise_fps
    float                   ppGray;         // param_gray [0..1]
    float                   ppBlur;         // param_blur [0..1]
    float                   ppColorBase[3]; // param_color_base RGB [0..1], neutral = 0.5
    float                   ppColorGray[3]; // param_color_gray RGB [0..1], default = 0.3
    float                   ppColorAdd[3];  // param_color_add  RGB [-1..1], neutral = 0.0

    // OGSR Beef's Shader NVG (ps_pnv_*)
    uint32_t                pnvMode;        // 0=off, 1=NVG, 2/3=thermal
    float                   pnvParams0[4];  // radius, numTubes, gain, vignette
    float                   pnvParams1[4];  // noise, scanlines, scintillation, colorMode

    // OGSR ADS Zoom & Engine DoF
    float                   hudZoomFactor;  // shader_exports.get_hud_params().x [0..1]
    float                   engineDof[4];   // shader_exports.get_dof_params()

    // Local 3D Volumetric Fog/Smoke Volumes (MT_3DFLUIDVOLUME, e.g. Lab X-18 level.fog_vol)
    const DXRFogVolume*     fogVolumes;
    uint32_t                fogVolumeCount;
};

#ifdef XRDXR_EXPORTS
#define XRDXR_API extern "C" __declspec(dllexport)
#else
#define XRDXR_API extern "C" __declspec(dllimport)
#endif

using PFN_DXR_Initialize        = bool (*)(const DXRInitParams*);
using PFN_DXR_Shutdown          = void (*)();
using PFN_DXR_OnBeforeResize    = void (*)();
using PFN_DXR_OnLevelUnload     = void (*)();
using PFN_DXR_UploadLevelVB     = void (*)(uint32_t vbIdx, const DXRVertex* verts, uint32_t vertCount);
using PFN_DXR_UploadLevelIB     = void (*)(uint32_t ibIdx, const uint16_t* indices, uint32_t indexCount);
using PFN_DXR_UploadGrassModels = void (*)(const DXRGrassModel* models, uint32_t modelCount);
using PFN_DXR_SubmitLevelMeshes = void (*)(const DXRLevelMesh* meshes, uint32_t meshCount);
using PFN_DXR_IsAvailable       = bool (*)();
using PFN_DXR_IsEnabled         = bool (*)();
using PFN_DXR_SetEnabled        = void (*)(bool);
using PFN_DXR_PollHotkeys       = void (*)();
using PFN_DXR_ReloadShaders         = bool (*)();
using PFN_DXR_RenderFrame           = bool (*)(const DXRFrameParams*);
using PFN_DXR_HasNativeSwapChain    = bool (*)();
using PFN_DXR_GetSharedBackbuffer11 = ID3D11Texture2D* (*)();
using PFN_DXR_ResizeSwapChain       = bool (*)(uint32_t width, uint32_t height, uint32_t bufferCount);
using PFN_DXR_WaitFrameLatency      = void (*)();
using PFN_DXR_Present               = bool (*)(bool vsync, bool isMenuOrLoading);
using PFN_DXR_LatencyMarker         = void (*)(uint32_t markerType, uint64_t frameId);
using PFN_DXR_IsFrameGenActive      = bool (*)();
