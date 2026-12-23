#pragma once

#include <cstdint>
#include "dxr_api.h"

class CBackend;

class CXR_DXR
{
public:
    static CXR_DXR& Get();

    bool Initialize(ID3D11Device* d3d11Device, ID3D11DeviceContext* d3d11ImmCtx, IDXGIAdapter1* adapter,
                    HWND hwnd, u32 width, u32 height, u32 bufferCount);
    void Shutdown();
    void OnBeforeResize();

    bool             HasNativeSwapChain() const;
    ID3D11Texture2D* GetSharedBackbuffer11() const;
    bool             ResizeSwapChain(u32 width, u32 height, u32 bufferCount);
    void             WaitFrameLatency();
    bool             Present(bool vsync, bool isMenuOrLoading);
    void             LatencyMarker(u32 markerType, u64 frameId);
    bool             IsFrameGenActive() const;

    void OnLevelUnload();
    void UploadLevelVB(u32 vbIdx, const D3DVERTEXELEMENT9* dcl, const BYTE* rawData, u32 vertCount, u32 vertStride);
    void UploadLevelIB(u32 ibIdx, const u16* indices, u32 indexCount);
    void UploadGrassModels(const DXRGrassModel* models, u32 modelCount);
    void SubmitLevelMeshes(const DXRLevelMesh* meshes, u32 meshCount);

    bool IsAvailable() const { return m_initialized; }
    bool IsEnabled() const { return m_initialized && m_enabled; }
    void SetEnabled(bool enabled);

    void PollHotkeys();
    bool ReloadShaders();
    bool RenderFrame(CBackend& cmd_list, const DXRFrameParams& params);

private:
    CXR_DXR() = default;
    ~CXR_DXR() = default;

    struct Impl;
    Impl* m_impl{nullptr};
    bool  m_initialized{false};
    bool  m_enabled{false};
};
