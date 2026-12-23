#include "stdafx.h"
#include "dxr_device.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace
{
void OGSRLogBridge(const char* msg)
{
    if (msg) Msg("%s", msg);
}

std::wstring GetExeDirW()
{
    wchar_t path[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return L".";
    std::wstring s(path, len);
    const size_t pos = s.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? s.substr(0, pos) : L".";
}
} // namespace

struct CXR_DXR::Impl
{
    HMODULE                   hDll{nullptr};
    PFN_DXR_Initialize        fnInit{nullptr};
    PFN_DXR_Shutdown          fnShutdown{nullptr};
    PFN_DXR_OnBeforeResize    fnResize{nullptr};
    PFN_DXR_OnLevelUnload     fnUnload{nullptr};
    PFN_DXR_UploadLevelVB     fnUploadVB{nullptr};
    PFN_DXR_UploadLevelIB     fnUploadIB{nullptr};
    PFN_DXR_UploadGrassModels fnUploadGrass{nullptr};
    PFN_DXR_SubmitLevelMeshes fnSubmitMeshes{nullptr};
    PFN_DXR_IsAvailable       fnAvail{nullptr};
    PFN_DXR_IsEnabled         fnEnabled{nullptr};
    PFN_DXR_SetEnabled        fnSetEnabled{nullptr};
    PFN_DXR_PollHotkeys       fnPoll{nullptr};
    PFN_DXR_ReloadShaders         fnReload{nullptr};
    PFN_DXR_RenderFrame           fnRender{nullptr};
    PFN_DXR_HasNativeSwapChain    fnHasSwapChain{nullptr};
    PFN_DXR_GetSharedBackbuffer11 fnGetBackbuf11{nullptr};
    PFN_DXR_ResizeSwapChain       fnResizeSwapChain{nullptr};
    PFN_DXR_WaitFrameLatency      fnWaitLatency{nullptr};
    PFN_DXR_Present               fnPresent{nullptr};
    PFN_DXR_LatencyMarker         fnLatencyMarker{nullptr};
    PFN_DXR_IsFrameGenActive      fnIsFgActive{nullptr};
};

CXR_DXR& CXR_DXR::Get()
{
    static CXR_DXR s_instance;
    return s_instance;
}

bool CXR_DXR::Initialize(ID3D11Device* d3d11Device, ID3D11DeviceContext* d3d11ImmCtx, IDXGIAdapter1* adapter,
                         HWND hwnd, u32 width, u32 height, u32 bufferCount)
{
    if (m_initialized) return true;
    m_impl = xr_new<Impl>();

    const std::wstring dllPath = GetExeDirW() + L"\\xrDXR.dll";
    m_impl->hDll = LoadLibraryW(dllPath.c_str());
    if (!m_impl->hDll)
    {
        Msg("! [DXR] Failed to load %S (err=%lu)", dllPath.c_str(), static_cast<unsigned long>(GetLastError()));
        xr_delete(m_impl);
        return false;
    }

    auto load = [&](auto& fn, const char* name) -> bool {
        fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(m_impl->hDll, name));
        if (!fn) Msg("! [DXR] Missing export %s in xrDXR.dll", name);
        return fn != nullptr;
    };
    auto loadOpt = [&](auto& fn, const char* name) {
        fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(m_impl->hDll, name));
    };

    const bool ok =
        load(m_impl->fnInit, "DXR_Initialize") &&
        load(m_impl->fnShutdown, "DXR_Shutdown") &&
        load(m_impl->fnResize, "DXR_OnBeforeResize") &&
        load(m_impl->fnUnload, "DXR_OnLevelUnload") &&
        load(m_impl->fnUploadVB, "DXR_UploadLevelVB") &&
        load(m_impl->fnUploadIB, "DXR_UploadLevelIB") &&
        load(m_impl->fnUploadGrass, "DXR_UploadGrassModels") &&
        load(m_impl->fnSubmitMeshes, "DXR_SubmitLevelMeshes") &&
        load(m_impl->fnAvail, "DXR_IsAvailable") &&
        load(m_impl->fnEnabled, "DXR_IsEnabled") &&
        load(m_impl->fnSetEnabled, "DXR_SetEnabled") &&
        load(m_impl->fnPoll, "DXR_PollHotkeys") &&
        load(m_impl->fnReload, "DXR_ReloadShaders") &&
        load(m_impl->fnRender, "DXR_RenderFrame");

    if (!ok) { FreeLibrary(m_impl->hDll); xr_delete(m_impl); return false; }

    loadOpt(m_impl->fnHasSwapChain,    "DXR_HasNativeSwapChain");
    loadOpt(m_impl->fnGetBackbuf11,    "DXR_GetSharedBackbuffer11");
    loadOpt(m_impl->fnResizeSwapChain, "DXR_ResizeSwapChain");
    loadOpt(m_impl->fnWaitLatency,     "DXR_WaitFrameLatency");
    loadOpt(m_impl->fnPresent,         "DXR_Present");
    loadOpt(m_impl->fnLatencyMarker,   "DXR_LatencyMarker");
    loadOpt(m_impl->fnIsFgActive,      "DXR_IsFrameGenActive");

    DXRInitParams initP{};
    initP.d3d11Device         = d3d11Device;
    initP.d3d11ImmCtx         = d3d11ImmCtx;
    initP.adapter             = adapter;
    initP.logFn               = &OGSRLogBridge;
    initP.useDebugLayer       = !!strstr(Core.Params, "-dxrdbg");
    initP.startDisabled       = !!strstr(Core.Params, "-nodxr");
    initP.hwnd                = hwnd;
    initP.width               = width;
    initP.height              = height;
    initP.bufferCount         = bufferCount;
    initP.enableDx12SwapChain = !strstr(Core.Params, "-nodx12sc");

    if (!m_impl->fnInit(&initP)) { FreeLibrary(m_impl->hDll); xr_delete(m_impl); return false; }
    m_initialized = true;
    m_enabled = m_impl->fnEnabled();
    return true;
}

void CXR_DXR::Shutdown()
{
    if (!m_impl) return;
    if (m_impl->fnShutdown) m_impl->fnShutdown();
    if (m_impl->hDll) FreeLibrary(m_impl->hDll);
    xr_delete(m_impl);
    m_initialized = false;
    m_enabled = false;
}

void CXR_DXR::OnBeforeResize() { if (m_impl && m_impl->fnResize) m_impl->fnResize(); }
void CXR_DXR::OnLevelUnload()  { if (m_impl && m_impl->fnUnload) m_impl->fnUnload(); }

bool CXR_DXR::HasNativeSwapChain() const
{
    return m_initialized && m_impl && m_impl->fnHasSwapChain && m_impl->fnHasSwapChain();
}

ID3D11Texture2D* CXR_DXR::GetSharedBackbuffer11() const
{
    return (m_initialized && m_impl && m_impl->fnGetBackbuf11) ? m_impl->fnGetBackbuf11() : nullptr;
}

bool CXR_DXR::ResizeSwapChain(u32 width, u32 height, u32 bufferCount)
{
    return (m_initialized && m_impl && m_impl->fnResizeSwapChain)
        ? m_impl->fnResizeSwapChain(width, height, bufferCount)
        : false;
}

void CXR_DXR::WaitFrameLatency()
{
    if (m_initialized && m_impl && m_impl->fnWaitLatency)
        m_impl->fnWaitLatency();
}

bool CXR_DXR::Present(bool vsync, bool isMenuOrLoading)
{
    return (m_initialized && m_impl && m_impl->fnPresent)
        ? m_impl->fnPresent(vsync, isMenuOrLoading)
        : false;
}

void CXR_DXR::LatencyMarker(u32 markerType, u64 frameId)
{
    if (m_initialized && m_impl && m_impl->fnLatencyMarker)
        m_impl->fnLatencyMarker(markerType, frameId);
}

bool CXR_DXR::IsFrameGenActive() const
{
    return m_initialized && m_impl && m_impl->fnIsFgActive && m_impl->fnIsFgActive();
}

void CXR_DXR::UploadLevelVB(u32 vbIdx, const D3DVERTEXELEMENT9* dcl, const BYTE* rawData, u32 vertCount, u32 vertStride)
{
    if (!m_impl || !m_impl->fnUploadVB || !dcl || !rawData || vertCount == 0 || vertStride == 0) return;

    int posOff = -1, nrmOff = -1, tanOff = -1, binOff = -1, uvOff = -1;
    BYTE posType = 0, nrmType = 0, tanType = 0, binType = 0, uvType = 0;

    for (u32 e = 0; e < 32; ++e)
    {
        const D3DVERTEXELEMENT9& el = dcl[e];
        if (el.Stream == 0xFF || el.Type == D3DDECLTYPE_UNUSED) break;
        if (el.Stream != 0) continue;

        if (el.Usage == D3DDECLUSAGE_POSITION && el.UsageIndex == 0) { posOff = el.Offset; posType = el.Type; }
        else if (el.Usage == D3DDECLUSAGE_NORMAL && el.UsageIndex == 0) { nrmOff = el.Offset; nrmType = el.Type; }
        else if (el.Usage == D3DDECLUSAGE_TANGENT && el.UsageIndex == 0) { tanOff = el.Offset; tanType = el.Type; }
        else if (el.Usage == D3DDECLUSAGE_BINORMAL && el.UsageIndex == 0) { binOff = el.Offset; binType = el.Type; }
        else if (el.Usage == D3DDECLUSAGE_TEXCOORD && el.UsageIndex == 0) { uvOff = el.Offset; uvType = el.Type; }
    }
    if (posOff < 0) return;

    std::vector<DXRVertex> out(vertCount);
    constexpr float kTcScale = 32.0f / 32768.0f;

    for (u32 i = 0; i < vertCount; ++i)
    {
        const BYTE* p = rawData + static_cast<size_t>(i) * vertStride;
        DXRVertex& v = out[i];

        if (posType == D3DDECLTYPE_FLOAT3 || posType == D3DDECLTYPE_FLOAT4)
            std::memcpy(v.pos, p + posOff, sizeof(float) * 3);
        else
            v.pos[0] = v.pos[1] = v.pos[2] = 0.0f;

        if (nrmOff >= 0 && (nrmType == D3DDECLTYPE_D3DCOLOR || nrmType == D3DDECLTYPE_UBYTE4N || nrmType == D3DDECLTYPE_UBYTE4))
        {
            const BYTE* b = p + nrmOff;
            float nx = (static_cast<float>(b[2]) / 255.0f) * 2.0f - 1.0f;
            float ny = (static_cast<float>(b[1]) / 255.0f) * 2.0f - 1.0f;
            float nz = (static_cast<float>(b[0]) / 255.0f) * 2.0f - 1.0f;
            const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len > 1e-4f) { nx /= len; ny /= len; nz /= len; }
            else { nx = 0.0f; ny = 1.0f; nz = 0.0f; }
            v.normal[0] = nx; v.normal[1] = ny; v.normal[2] = nz;
        }
        else if (nrmOff >= 0 && (nrmType == D3DDECLTYPE_FLOAT3 || nrmType == D3DDECLTYPE_FLOAT4))
        {
            std::memcpy(v.normal, p + nrmOff, sizeof(float) * 3);
        }
        else
        {
            v.normal[0] = 0.0f; v.normal[1] = 1.0f; v.normal[2] = 0.0f;
        }

        if (uvOff >= 0 && (uvType == D3DDECLTYPE_SHORT2 || uvType == D3DDECLTYPE_SHORT4))
        {
            int16_t tc[2]{};
            std::memcpy(tc, p + uvOff, sizeof(tc));
            float du = 0.0f, dv = 0.0f;
            if (tanOff >= 0 && tanType == D3DDECLTYPE_D3DCOLOR) du = static_cast<float>(p[tanOff + 3]) / 255.0f;
            if (binOff >= 0 && binType == D3DDECLTYPE_D3DCOLOR) dv = static_cast<float>(p[binOff + 3]) / 255.0f;
            v.uv[0] = (static_cast<float>(tc[0]) + du) * kTcScale;
            v.uv[1] = (static_cast<float>(tc[1]) + dv) * kTcScale;
        }
        else if (uvOff >= 0 && (uvType == D3DDECLTYPE_FLOAT2 || uvType == D3DDECLTYPE_FLOAT3 || uvType == D3DDECLTYPE_FLOAT4))
        {
            std::memcpy(v.uv, p + uvOff, sizeof(float) * 2);
        }
        else
        {
            v.uv[0] = 0.0f; v.uv[1] = 0.0f;
        }
    }

    m_impl->fnUploadVB(vbIdx, out.data(), vertCount);
}

void CXR_DXR::UploadLevelIB(u32 ibIdx, const u16* indices, u32 indexCount)
{
    if (m_impl && m_impl->fnUploadIB && indices && indexCount > 0)
        m_impl->fnUploadIB(ibIdx, indices, indexCount);
}

void CXR_DXR::UploadGrassModels(const DXRGrassModel* models, u32 modelCount)
{
    if (m_impl && m_impl->fnUploadGrass && models && modelCount > 0)
        m_impl->fnUploadGrass(models, modelCount);
}

void CXR_DXR::SubmitLevelMeshes(const DXRLevelMesh* meshes, u32 meshCount)
{
    if (m_impl && m_impl->fnSubmitMeshes && meshes && meshCount > 0)
        m_impl->fnSubmitMeshes(meshes, meshCount);
}

void CXR_DXR::SetEnabled(bool enabled)
{
    if (m_impl && m_impl->fnSetEnabled) { m_impl->fnSetEnabled(enabled); m_enabled = m_impl->fnEnabled(); }
}

void CXR_DXR::PollHotkeys()
{
    if (m_impl && m_impl->fnPoll) { m_impl->fnPoll(); m_enabled = m_impl->fnEnabled(); }
}

bool CXR_DXR::ReloadShaders()
{
    return (m_impl && m_impl->fnReload) ? m_impl->fnReload() : false;
}

bool CXR_DXR::RenderFrame(CBackend& /*cmd_list*/, const DXRFrameParams& params)
{
    if (!m_impl || !m_impl->fnRender) return false;
    return m_impl->fnRender(&params);
}
