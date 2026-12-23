#include "stdafx.h"
#include "dxr/dxr_device.h"
#include "../xrRender/dxEnvironmentRender.h"
#include "../xrRender/dxRenderDeviceRender.h"
#include "../xrRender/ResourceManager.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/FProgressive.h"
#include "../xrRender/FTreeVisual.h"
#include "../xrRender/FHierrarhyVisual.h"
#include "../xrRender/FSkinned.h"
#include "../xrRender/SkeletonCustom.h"
#include "../xrRender/DetailManager.h"
#include "../xrRender/ParticleEffect.h"
#include "../xrRender/ParticleGroup.h"
#include "../xrRender/WallmarksEngine.h"
#include "../../xr_3da/ps_instance.h"
#include "../../xr_3da/fmesh.h"
#include <unordered_map>
#include <unordered_set>
#include <cstring>
#include <cmath>
#include <cctype>
#include <algorithm>
#include "../../xr_3da/igame_persistent.h"
#include "../xrRender/FBasicVisual.h"
#include "../../xr_3da/customhud.h"
#include "../../xr_3da/xr_object.h"

#include "../xrRender/QueryHelper.h"
#ifdef DX10_FLUID_ENABLE
#include "../xrRenderDX10/3DFluid/dx103DFluidVolume.h"
#endif

#include "FidelityFX/host/ffx_fsr3.h"

IC bool pred_sp_sort(ISpatial* _1, ISpatial* _2)
{
    const float d1 = _1->spatial.sphere.P.distance_to_sqr(Device.vCameraPosition);
    const float d2 = _2->spatial.sphere.P.distance_to_sqr(Device.vCameraPosition);
    return d1 < d2;
}

constexpr float PUDDLES_RENDER_RANGE_SQR{_sqr(150.f)};
constexpr float BASE_FOV{67.f};

// Aproximate, adjusted by fov, distance from camera to position (For right work when looking though binoculars and scopes)

IC float GetDistFromCamera(const Fvector& from_position)
{
    const float distance = Device.vCameraPosition.distance_to(from_position);
    const float fov_K = BASE_FOV / Device.fFOV;
    const float adjusted_distane = distance / fov_K;

    return adjusted_distane;
}

bool CRender::InFieldOfViewR(Fvector pos, float max_dist, bool check_direction)
{
    const float dist = GetDistFromCamera(pos);

    if (dist > max_dist)
        return false;

    //if (check_direction)
    //{
    //    Fvector toObject;
    //    toObject.sub(pos, Device.vCameraPosition);
    //    toObject.normalize();

    //    const Fvector cameraDirection = Device.vCameraDirection;
    //    const float dotProduct = cameraDirection.dotproduct(toObject);
    //    if (dotProduct < 0 && dist > 2)
    //        return false;
    //}

    return true;
}

bool RESET_SECTORS_HACK{}; //После загрузки сейва на той же локе, пока не двинешься с места, сектор не хочет меняться

void CRender::main_pass_static(R_dsgraph_structure& dsgraph)
{
    ZoneScoped;

    bool sectors_added = false;

    if (!ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_SECTORS))
    {
        // Detect camera-sector
        if (RESET_SECTORS_HACK || !Device.vCameraPositionSaved.similar(Device.vCameraPosition, EPS_L))
        {
            //if (RESET_SECTORS_HACK)
            //    Msg("~~Reset sectors after game load!");
            RESET_SECTORS_HACK = false;

            const auto sector_id = detect_sector(main_xrc, Device.vCameraPosition);
            if (sector_id != IRender_Sector::INVALID_SECTOR_ID)
            {
                if (sector_id != last_sector_id)
                {
                    g_pGamePersistent->OnSectorChanged(sector_id);

                    MsgDbg("~ Actor Sector changed! id=%d", sector_id);
                }

                last_sector_id = sector_id;
            }
            else
                MsgDbg("! detect_sector return INVALID_SECTOR_ID!");
        }

        // Save and build new frustum, disable HOM
        if (rmPortals)
        {
            // Check if camera is too near to some portal - if so force DualRender
            constexpr float eps = 1.f;

            Fvector box_radius;
            box_radius.set(eps, eps, eps);

            main_xrc.box_query(CDB::OPT_FULL_TEST, rmPortals, Device.vCameraPosition, box_radius);
            if (main_xrc.r_count() > 0)
            {
                MsgDbg("~ Enable dual render.");

                for (size_t K = 0; K < main_xrc.r_count(); K++)
                {
                    const int id = main_xrc.r_begin()[K].id;
                    const size_t portal_id = rmPortals->get_tris()[id].dummy;

                    CPortal* pPortal = dsgraph.sector_portals_structure.Portals[portal_id];
                    pPortal->bDualRender = TRUE; // this should be set on each frame as PortalTraverser will reset it
                }
            }
        }

        // Calculate sector(s) and their objects
        if (last_sector_id != IRender_Sector::INVALID_SECTOR_ID
            && last_sector_id != largest_sector_id)
        {
            constexpr int options = CPortalTraverser::VQ_HOM + CPortalTraverser::VQ_SSA + CPortalTraverser::VQ_FADE;

            // Traverse sector/portal structure
            CSector* root_sector = dsgraph.sector_portals_structure.Sectors.at(last_sector_id);
            dsgraph.PortalTraverser.traverse(root_sector, ViewBase, Device.vCameraPosition, Device.mFullTransform, options);

            xr_vector<CSector*>& sectors = dsgraph.PortalTraverser.r_sectors;

            static size_t cnt = 0;
            if (cnt != sectors.size())
            {
                MsgDbg("~ PortalTraverser Sector cnt changed = %d", cnt);
                cnt = sectors.size();
            }

            if (!sectors.empty())
            {
                // Determine visibility for static geometry hierrarhy
                for (const auto& r_sector : sectors)
                {
                    dxRender_Visual* root = r_sector->root();
                    for (u32 v_it = 0; v_it < r_sector->r_frustums.size(); v_it++)
                    {
                        const auto& view = r_sector->r_frustums[v_it];
                        dsgraph.add_static(root, view, view.getMask());
                    }
                }

                sectors_added = true;
            }
        }
    }

    if (!sectors_added)
    {
        for (const auto& r_sector : dsgraph.sector_portals_structure.Sectors)
        {
            dsgraph.add_static(r_sector->root(), ViewBase, ViewBase.getMask());
        }
    }
}

void CRender::main_pass_dynamic(R_dsgraph_structure& dsgraph, bool fill_lights)
{
    ZoneScoped;

    // Calculate sector(s) and their objects

    // Traverse object database
    g_SpatialSpace->q_frustum(lstRenderables, 0, STYPE_RENDERABLE, ViewBase);

    // (almost) Exact sorting order (front-to-back)
    std::sort(lstRenderables.begin(), lstRenderables.end(), pred_sp_sort);

    // Determine visibility for dynamic part of scene
    if (dsgraph.phase == PHASE_NORMAL)
    {
        // update light-vis for current entity / actor
        CObject* O = g_pGameLevel->CurrentViewEntity();
        if (O && !O->getDestroy())
        {
            if (CROS_impl* R = smart_cast<CROS_impl*>(O->ROS()))
                R->update(O);
        }

        if (!lstRenderables.empty())
        {
            uLastLTRACK++;

            u32 uID_LTRACK = uLastLTRACK % lstRenderables.size();

            // track lighting environment
            if (IRenderable* renderable = lstRenderables[uID_LTRACK]->dcast_Renderable())
            {
                // track lighting environment
                if (CROS_impl* T = smart_cast<CROS_impl*>(renderable->renderable_ROS()))
                    T->update(renderable);
            }
        }
    }

    // ждем обновление сектора тут же
    update_sectors_awaiter.wait();

    // Traverse frustums
    for (auto spatial : lstRenderables)
    {
        const auto& sector_id = spatial->spatial.sector_id;
        if (sector_id == IRender_Sector::INVALID_SECTOR_ID)
        {
            continue; // disassociated from S/P structure
        }

        if ((spatial->spatial.type & STYPE_RENDERABLE) && !ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_DYNAMIC))
        {
            // renderable
            IRenderable* renderable = spatial->dcast_Renderable();
            R_ASSERT(renderable);

            // Occlusion
            //	casting is faster then using getVis method
            vis_data& v_orig = renderable->renderable.visual->getVisData();
            vis_data v_copy = v_orig;
            v_copy.box.xform(renderable->renderable.xform);
            const bool bVisible = HOM.visible(v_copy);
            v_orig.hom_frame = v_copy.hom_frame;
            v_orig.hom_tested = v_copy.hom_tested;
            if (!bVisible)
                continue; // exit loop on frustums

            if (!renderable->renderable.visual->ignore_optimization)
            {
                Fvector pos;
                renderable->renderable.xform.transform_tiny(pos, v_orig.sphere.P);
                const float distance = Device.vCameraPosition.distance_to(pos);

                if (dsgraph.PortalTraverser.frame() == Device.dwFrame && distance > 15.f)
                {
                    auto* sector = dsgraph.sector_portals_structure.Sectors[sector_id];

                    if (dsgraph.PortalTraverser.marker() != sector->r_marker)
                        continue; // inactive (untouched) sector
                }

                if (!InFieldOfViewR(pos, ps_r__opt_dist, true))
                    continue;
            }

            //for (auto& view : sector->r_frustums)
            {
                //if (!view.testSphere_dirty(spatial->spatial.sphere.P, spatial->spatial.sphere.R))
                //    continue;

                // Rendering
                renderable->renderable_Render(dsgraph.context_id, renderable);

                //break; // exit loop on frustums
            }
        }
    }

    if (g_pGameLevel && g_hud)
    {
        if (dsgraph.phase == PHASE_NORMAL)
        {
            g_hud->Render_MAIN(dsgraph.context_id);
        }
    }
}


namespace
{
bool StrContainsCI(const char* hay, const char* needle)
{
    if (!hay || !needle || !*needle) return false;
    const size_t nLen = std::strlen(needle);
    for (const char* p = hay; *p; ++p)
    {
        size_t i = 0;
        while (i < nLen && p[i] &&
               std::tolower(static_cast<unsigned char>(p[i])) == std::tolower(static_cast<unsigned char>(needle[i])))
            ++i;
        if (i == nLen) return true;
    }
    return false;
}

ID3D11Resource* EnsureTexSurface(CTexture* ct)
{
    if (!ct) return nullptr;
    if (!ct->surface_get())
        ct->Load();
    return ct->surface_get();
}

ID3D11Resource* FindLoadedTex(const char* name)
{
    if (!name || !*name || !DEV) return nullptr;
    auto list = DEV->FindTexture(name);
    for (ITexture* it : list)
    {
        if (auto* ct = smart_cast<CTexture*>(it))
            if (auto* surf = EnsureTexSurface(ct))
                return surf;
    }
    return nullptr;
}

CTexture* GetBoundCTexBySampler(const SPass* pass, const char* samplerName)
{
    if (!pass || !pass->T._get() || !pass->constants._get()) return nullptr;
    ref_constant c = pass->constants->get(samplerName);
    if (!c._get()) return nullptr;
    const u32 stage = c->samp.index;
    const STextureList& tl = *pass->T._get();
    for (size_t i = 0; i < tl.size(); ++i)
    {
        if (tl[i].first == stage && tl[i].second._get())
            return tl[i].second._get();
    }
    return nullptr;
}

ID3D11Resource* GetBoundTexBySampler(const SPass* pass, const char* samplerName)
{
    return EnsureTexSurface(GetBoundCTexBySampler(pass, samplerName));
}

static std::unordered_set<std::string> g_dxrLoggedSkips;

void LogSkippedOnce(const char* tag, const char* shName, const char* texName, const char* reason)
{
    std::string key = std::string(tag) + "|" + (shName ? shName : "") + "|" + (texName ? texName : "") + "|" + (reason ? reason : "");
    if (g_dxrLoggedSkips.size() < 256 && g_dxrLoggedSkips.insert(key).second)
        Msg("* [DXR][%s] shader='%s' | tex='%s' | reason=%s", tag, shName ? shName : "", texName ? texName : "", reason ? reason : "");
}

void ExtractMaterialFromShader(Shader* sh, DXRMaterialTex& outMat, bool& outSkip)
{
    outSkip = false;
    outMat.detailScale    = 16.0f;
    outMat.materialId     = 0.0f;
    outMat.dbgShaderName  = nullptr;
    outMat.dbgTextureName = nullptr;
    if (!sh) return;

    const char* shName  = sh->dbg_shader_name.c_str()  ? sh->dbg_shader_name.c_str()  : "";
    const char* texName = sh->dbg_texture_name.c_str() ? sh->dbg_texture_name.c_str() : "";
    outMat.dbgShaderName  = shName;
    outMat.dbgTextureName = texName;

    const bool isOpticalCloak   = StrContainsCI(shName, "xdistort") || StrContainsCI(shName, "xanomaly");
    const bool isKeydoorGlow    = StrContainsCI(texName, "hud_keydoor");
    const bool isGhostGlow      = StrContainsCI(texName, "glow_ghost");
    if (StrContainsCI(shName, "shadow_world") || StrContainsCI(shName, "portal") || StrContainsCI(shName, "occ") ||
        (StrContainsCI(shName, "lightplanes") && !isKeydoorGlow) || StrContainsCI(shName, "xlight") ||
        StrContainsCI(texName, "lights_ray") || StrContainsCI(texName, "glow_torch") ||
        (StrContainsCI(texName, "glow_") && !isGhostGlow))
    {
        // Skip fake volumetric cones & lamp glow sprites (preserve optical-cloak Bloodsucker/anomalies, glow_ghost & hud_keydoor!)
        LogSkippedOnce("MatSkip", shName, texName, "name_filter");
        outSkip = true;
        return;
    }
    if (isOpticalCloak)
        outMat.flags |= DXR_MESH_GLASS | DXR_MESH_CLOAK;
    if (isKeydoorGlow)
        outMat.flags |= DXR_MESH_TRANSPARENT | DXR_MESH_EMISSIVE;
    if (StrContainsCI(shName, "aref") || StrContainsCI(shName, "flora") || StrContainsCI(shName, "tree") ||
        StrContainsCI(shName, "bush") || StrContainsCI(shName, "fence") || StrContainsCI(texName, "setka") ||
        StrContainsCI(texName, "grid") || StrContainsCI(texName, "wire") || StrContainsCI(texName, "leaf") ||
        StrContainsCI(texName, "branch"))
        outMat.flags |= DXR_MESH_ALPHA_TEST;
    if (StrContainsCI(shName, "water")) outMat.flags |= DXR_MESH_WATER;
    // effects\waterstuden is used for murky radioactive swamp ponds (Garbage/Yantar/Agroprom) -> real reflective rippled water, NOT neon emissive!
    if (StrContainsCI(shName, "studen") || StrContainsCI(texName, "studen") || StrContainsCI(texName, "kisel"))
        outMat.flags |= DXR_MESH_WATER;
    if (StrContainsCI(shName, "glass") || StrContainsCI(shName, "window") || StrContainsCI(texName, "glass"))
        outMat.flags |= DXR_MESH_GLASS;
    // Tag ONLY the translucent outer Monolith crystal shells (models\xmonolith and models\window + artifact_cristall)
    // as Monolith glass; NEVER tag models\selflight (the opaque glowing white inner core column)!
    if (StrContainsCI(shName, "xmonolith") ||
        (((outMat.flags & DXR_MESH_GLASS) != 0) && (StrContainsCI(texName, "cristall") || StrContainsCI(texName, "artifact_crystal"))))
        outMat.flags |= DXR_MESH_GLASS | DXR_MESH_EMISSIVE;
    if (!isOpticalCloak && (StrContainsCI(shName, "selflight") || StrContainsCI(shName, "emissive")))
        outMat.flags |= DXR_MESH_EMISSIVE;
    if (StrContainsCI(shName, "terrain") || StrContainsCI(texName, "terrain")) outMat.flags |= DXR_MESH_TERRAIN;

    CTexture* baseCTex   = nullptr;
    CTexture* bumpCTex   = nullptr;
    CTexture* detailCTex = nullptr;

    ShaderElement* se = sh->E[0]._get() ? sh->E[0]._get() : sh->E[1]._get();
    if (se)
    {
        if (se->flags.bDistort && !(outMat.flags & (DXR_MESH_WATER | DXR_MESH_EMISSIVE | DXR_MESH_GLASS)))
        {
            // Any remaining pure distortion-only mesh becomes refractive optical cloak instead of glowing opaque!
            outMat.flags |= DXR_MESH_GLASS | DXR_MESH_CLOAK;
        }
        if (se->flags.bEmissive && (outMat.flags & DXR_MESH_CLOAK) == 0u) outMat.flags |= DXR_MESH_EMISSIVE;
        if (se->flags.bStrictB2F)  outMat.flags |= DXR_MESH_TRANSPARENT;
        if (se->flags.bWmark || StrContainsCI(shName, "wallmark") || StrContainsCI(shName, "def_trans"))
            outMat.flags |= DXR_MESH_TRANSPARENT;
        if (se->flags.bTreeBranch) outMat.flags |= DXR_MESH_ALPHA_TEST;

        if (!se->passes.empty() && se->passes[0]._get())
        {
            const SPass* pass = se->passes[0]._get();
            // Skip additive fake light-cone / volumetric-plane meshes on NPCs & lamps (e.g. headlamp beams)
            // while preserving genuine emissive/selflight streams (selflight.s, radioactive streams, energy beams)
            // and detecting real alpha-blend / MUL_2X wall & floor decals (blood, grime, bullet holes)!
            if (pass->state._get() && !(outMat.flags & (DXR_MESH_GLASS | DXR_MESH_WATER)))
            {
                D3D_BLEND_DESC bd{};
                bd.RenderTarget[0].BlendEnable = FALSE;
                bd.RenderTarget[0].SrcBlend    = D3D11_BLEND_ONE;
                bd.RenderTarget[0].DestBlend   = D3D11_BLEND_ZERO;
                pass->state->state_code.UpdateDesc(bd);
                if (bd.RenderTarget[0].BlendEnable)
                {
                    if (bd.RenderTarget[0].DestBlend == D3D11_BLEND_ONE)
                    {
                        const bool isAdditiveGlow =
                            ((outMat.flags & DXR_MESH_EMISSIVE) != 0) ||
                            StrContainsCI(shName, "energy") || StrContainsCI(shName, "laser") ||
                            StrContainsCI(shName, "anomaly") || StrContainsCI(texName, "studen") ||
                            StrContainsCI(texName, "acid") || StrContainsCI(texName, "rad") ||
                            StrContainsCI(texName, "plasma") || StrContainsCI(texName, "electro") ||
                            StrContainsCI(texName, "fire") || StrContainsCI(texName, "flame");
                        if (!isAdditiveGlow)
                        {
                            LogSkippedOnce("MatSkip", shName, texName, "additive_non_glow");
                            outSkip = true;
                            return;
                        }
                        outMat.flags |= DXR_MESH_EMISSIVE;
                        // selflight.s uses SrcBlend=ZERO, DestBlend=ONE (dumb pass) -> keep opaque emissive;
                        // true additive energy/radiation streams (SrcBlend=SRC_ALPHA/ONE) render as glowing transparent!
                        if (bd.RenderTarget[0].SrcBlend != D3D11_BLEND_ZERO)
                            outMat.flags |= DXR_MESH_TRANSPARENT;
                    }
                    else if (!(outMat.flags & DXR_MESH_ALPHA_TEST))
                    {
                        if (bd.RenderTarget[0].SrcBlend == D3D11_BLEND_DEST_COLOR ||
                            bd.RenderTarget[0].DestBlend == D3D11_BLEND_SRC_COLOR)
                        {
                            // Multiplicative wall/road decal:
                            // - DEST_COLOR / SRC_COLOR => MUL_2X (neutral 0.5 -> detailScale > 0)
                            // - DEST_COLOR / ZERO      => pure MUL (neutral 1.0 -> detailScale < 0)
                            outMat.flags   |= DXR_MESH_TRANSPARENT;
                            outMat.uvScale  = -1.0f;
                            if (bd.RenderTarget[0].DestBlend == D3D11_BLEND_ZERO)
                                outMat.detailScale = -1.0f;
                        }
                        else if (bd.RenderTarget[0].DestBlend == D3D11_BLEND_INV_SRC_ALPHA)
                        {
                            outMat.flags |= DXR_MESH_TRANSPARENT;
                        }
                    }
                }
            }
            // Exact OGSR lookup by HLSL sampler name (loads lazy textures via EnsureTexSurface!)
            baseCTex   = GetBoundCTexBySampler(pass, "s_base");
            bumpCTex   = GetBoundCTexBySampler(pass, "s_bump");
            if (!bumpCTex) bumpCTex = GetBoundCTexBySampler(pass, "s_tbump");
            detailCTex = GetBoundCTexBySampler(pass, "s_detail");

            outMat.albedoTex      = EnsureTexSurface(baseCTex);
            outMat.bumpTex        = EnsureTexSurface(bumpCTex);
            outMat.bumpXTex       = GetBoundTexBySampler(pass, "s_bumpX");
            if (!outMat.bumpXTex) outMat.bumpXTex = GetBoundTexBySampler(pass, "s_tbumpX");
            outMat.detailTex      = EnsureTexSurface(detailCTex);
            outMat.detailBumpTex  = GetBoundTexBySampler(pass, "s_detailBump");
            outMat.detailBumpXTex = GetBoundTexBySampler(pass, "s_detailBumpX");
            if (!outMat.detailBumpXTex) outMat.detailBumpXTex = GetBoundTexBySampler(pass, "s_tdetailBumpX");
            outMat.maskTex        = GetBoundTexBySampler(pass, "s_mask");
            CTexture* dtCTex[4]   = {
                GetBoundCTexBySampler(pass, "s_dt_r"),
                GetBoundCTexBySampler(pass, "s_dt_g"),
                GetBoundCTexBySampler(pass, "s_dt_b"),
                GetBoundCTexBySampler(pass, "s_dt_a"),
            };
            outMat.dnTex[0]       = GetBoundTexBySampler(pass, "s_dn_r");
            outMat.dnTex[1]       = GetBoundTexBySampler(pass, "s_dn_g");
            outMat.dnTex[2]       = GetBoundTexBySampler(pass, "s_dn_b");
            outMat.dnTex[3]       = GetBoundTexBySampler(pass, "s_dn_a");
            ID3D11Resource* pudMaskTex = GetBoundTexBySampler(pass, "s_puddles_mask");

            // Defensive multi-pass scan: if a terrain blender pushed detail/mask bindings into a later pass, pick them up!
            for (size_t pi = 1; pi < se->passes.size(); ++pi)
            {
                const SPass* pExtra = se->passes[pi]._get();
                if (!pExtra) continue;
                if (!outMat.maskTex) outMat.maskTex = GetBoundTexBySampler(pExtra, "s_mask");
                if (!dtCTex[0]) dtCTex[0] = GetBoundCTexBySampler(pExtra, "s_dt_r");
                if (!dtCTex[1]) dtCTex[1] = GetBoundCTexBySampler(pExtra, "s_dt_g");
                if (!dtCTex[2]) dtCTex[2] = GetBoundCTexBySampler(pExtra, "s_dt_b");
                if (!dtCTex[3]) dtCTex[3] = GetBoundCTexBySampler(pExtra, "s_dt_a");
                if (!outMat.dnTex[0]) outMat.dnTex[0] = GetBoundTexBySampler(pExtra, "s_dn_r");
                if (!outMat.dnTex[1]) outMat.dnTex[1] = GetBoundTexBySampler(pExtra, "s_dn_g");
                if (!outMat.dnTex[2]) outMat.dnTex[2] = GetBoundTexBySampler(pExtra, "s_dn_b");
                if (!outMat.dnTex[3]) outMat.dnTex[3] = GetBoundTexBySampler(pExtra, "s_dn_a");
                if (!pudMaskTex) pudMaskTex = GetBoundTexBySampler(pExtra, "s_puddles_mask");
            }

            static const uint32_t kTerrainHardBits[4] = {
                DXR_MESH_TERRAIN_HARD_R, DXR_MESH_TERRAIN_HARD_G,
                DXR_MESH_TERRAIN_HARD_B, DXR_MESH_TERRAIN_HARD_A
            };
            for (int k = 0; k < 4; ++k)
            {
                outMat.dtTex[k] = EnsureTexSurface(dtCTex[k]);
                if (dtCTex[k] && dtCTex[k]->GetName())
                {
                    const char* dn = dtCTex[k]->GetName();
                    if (StrContainsCI(dn, "asphalt") || StrContainsCI(dn, "asfalt") ||
                        StrContainsCI(dn, "concrete") || StrContainsCI(dn, "beton") ||
                        StrContainsCI(dn, "plate") || StrContainsCI(dn, "stone") ||
                        StrContainsCI(dn, "cobble") || StrContainsCI(dn, "tile") ||
                        StrContainsCI(dn, "brick") || StrContainsCI(dn, "paving") ||
                        StrContainsCI(dn, "cracks") || StrContainsCI(dn, "metal") ||
                        StrContainsCI(dn, "road"))
                    {
                        outMat.flags |= kTerrainHardBits[k];
                    }
                }
            }
            if ((outMat.maskTex != nullptr || (outMat.flags & DXR_MESH_TERRAIN) != 0) && pudMaskTex)
                outMat.bumpXTex = pudMaskTex;

            // Fallback scan of STextureList (skipping lightmaps lmap#, $null, $user$, and terrain s_dn_*)
            if (pass->T._get())
            {
                const bool isTerrainMask = (outMat.maskTex != nullptr) || ((outMat.flags & DXR_MESH_TERRAIN) != 0);
                const STextureList& tl = *pass->T._get();
                for (size_t t = 0; t < tl.size(); ++t)
                {
                    CTexture* tex = tl[t].second._get();
                    if (!tex) continue;
                    const char* tn = tex->GetName();
                    if (tn && (StrContainsCI(tn, "lmap#") || StrContainsCI(tn, "$null") || StrContainsCI(tn, "$user$")))
                        continue;
                    ID3D11Resource* surf = EnsureTexSurface(tex);
                    if (!surf) continue;
                    if (!outMat.albedoTex && tl[t].first == 0)
                    {
                        outMat.albedoTex = surf;
                        baseCTex = tex;
                    }
                    else if (tn)
                    {
                        const bool isDetailName = StrContainsCI(tn, "detail\\") || StrContainsCI(tn, "detail/");
                        if (isDetailName)
                        {
                            if (!isTerrainMask)
                            {
                                if (!outMat.detailBumpXTex && StrContainsCI(tn, "_bump#")) outMat.detailBumpXTex = surf;
                                else if (!outMat.detailBumpTex && StrContainsCI(tn, "_bump")) outMat.detailBumpTex = surf;
                                else if (!outMat.detailTex && !StrContainsCI(tn, "_bump")) { outMat.detailTex = surf; detailCTex = tex; }
                            }
                        }
                        else
                        {
                            if (!isTerrainMask && !outMat.bumpXTex && StrContainsCI(tn, "_bump#")) outMat.bumpXTex = surf;
                            else if (!isTerrainMask && !outMat.bumpTex && StrContainsCI(tn, "_bump")) { outMat.bumpTex = surf; bumpCTex = tex; }
                            else if (!outMat.maskTex && StrContainsCI(tn, "_mask")) outMat.maskTex = surf;
                        }
                    }
                }
                if (!outMat.albedoTex && !tl.empty() && tl[0].second._get())
                {
                    baseCTex = tl[0].second._get();
                    outMat.albedoTex = EnsureTexSurface(baseCTex);
                }
            }
        }
    }

    // Build clean base texture key (NEVER use raw dbg_texture_name containing ",lmap#1_1,lmap#1_2"!)
    string256 cleanKeyBuf{};
    if (baseCTex && baseCTex->GetName() && *baseCTex->GetName())
    {
        xr_strcpy(cleanKeyBuf, sizeof(cleanKeyBuf), baseCTex->GetName());
        outMat.dbgTextureName = baseCTex->GetName();
        if (((outMat.flags & DXR_MESH_GLASS) != 0) &&
            (StrContainsCI(cleanKeyBuf, "cristall") || StrContainsCI(cleanKeyBuf, "artifact_crystal")))
            outMat.flags |= DXR_MESH_GLASS | DXR_MESH_EMISSIVE;
    }
    else if (texName && *texName)
    {
        xr_strcpy(cleanKeyBuf, sizeof(cleanKeyBuf), texName);
        if (char* comma = std::strchr(cleanKeyBuf, ','))
            *comma = '\0';
    }

    if (DEV && cleanKeyBuf[0])
    {
        for (char* p = cleanKeyBuf; *p; ++p)
            *p = static_cast<char>(std::tolower(static_cast<unsigned char>(*p)));

        shared_str key(cleanKeyBuf);

        // Real OGSR detail scale from CTexture::m_detail_scale or CTextureDescrMngr
        if (outMat.detailScale >= 0.0f)
        {
            float sc = (baseCTex && baseCTex->m_detail_scale > 1.01f)
                ? baseCTex->m_detail_scale
                : DEV->m_textures_description.GetScale(key);
            if (sc > 1.01f)
                outMat.detailScale = sc;
            else if (outMat.maskTex || (outMat.flags & DXR_MESH_TERRAIN))
                outMat.detailScale = 40.0f;
        }

        // Real OGSR X-Ray material ID [0..4] (metal >= 2.5)
        float matId = (baseCTex && baseCTex->m_material > 0.0f)
            ? baseCTex->m_material
            : DEV->m_textures_description.GetMaterial(key);
        outMat.materialId = matId;

        // Resolve bump + bumpX via clean key if not bound directly on the pass
        if (!outMat.bumpTex && !(outMat.flags & DXR_MESH_TERRAIN))
        {
            shared_str bn = (baseCTex && baseCTex->m_bumpmap.c_str() && *baseCTex->m_bumpmap.c_str())
                ? baseCTex->m_bumpmap
                : DEV->m_textures_description.GetBumpName(key);
            if (bn.c_str() && *bn.c_str())
            {
                outMat.bumpTex = FindLoadedTex(bn.c_str());
                if (!outMat.bumpXTex)
                {
                    string256 bx;
                    xr_strcpy(bx, sizeof(bx), bn.c_str());
                    xr_strcat(bx, sizeof(bx), "#");
                    outMat.bumpXTex = FindLoadedTex(bx);
                }
            }
        }
        else if (outMat.bumpTex && !outMat.bumpXTex && bumpCTex && bumpCTex->GetName() && *bumpCTex->GetName())
        {
            string256 bx;
            xr_strcpy(bx, sizeof(bx), bumpCTex->GetName());
            xr_strcat(bx, sizeof(bx), "#");
            outMat.bumpXTex = FindLoadedTex(bx);
        }

        // Resolve detail + detailBump + detailBumpX via clean key
        LPCSTR dtName = nullptr;
        if (!outMat.detailTex && !(outMat.flags & DXR_MESH_TERRAIN) &&
            DEV->m_textures_description.GetDetailTexture(key, dtName) && dtName && *dtName)
        {
            outMat.detailTex = FindLoadedTex(dtName);
        }

        const char* resolvedDetName = (detailCTex && detailCTex->GetName() && *detailCTex->GetName()) ? detailCTex->GetName() : dtName;
        if (outMat.detailTex && resolvedDetName && *resolvedDetName && !(outMat.flags & DXR_MESH_TERRAIN))
        {
            shared_str dbn = DEV->m_textures_description.GetBumpName(shared_str(resolvedDetName));
            if (dbn.c_str() && *dbn.c_str())
            {
                if (!outMat.detailBumpTex)
                    outMat.detailBumpTex = FindLoadedTex(dbn.c_str());
                if (!outMat.detailBumpXTex)
                {
                    string256 dbx;
                    xr_strcpy(dbx, sizeof(dbx), dbn.c_str());
                    xr_strcat(dbx, sizeof(dbx), "#");
                    outMat.detailBumpXTex = FindLoadedTex(dbx);
                }
            }
        }
    }
}

void PackMatrix3x4(const Fmatrix& M, float s, float out[12])
{
    out[0] = M._11 * s; out[1] = M._21 * s; out[2] = M._31 * s; out[3] = M._41;
    out[4] = M._12 * s; out[5] = M._22 * s; out[6] = M._32 * s; out[7] = M._42;
    out[8] = M._13 * s; out[9] = M._23 * s; out[10] = M._33 * s; out[11] = M._43;
}

struct DXRCachedMat
{
    DXRMaterialTex mat{};
    bool           skip{false};
};

static std::unordered_map<const Shader*, DXRCachedMat> g_dxrShaderMatCache;

struct DXRParticleMatKey
{
    const Shader*     sh{nullptr};
    const PS::CPEDef* def{nullptr};
    bool              isHud{false};
    bool operator==(const DXRParticleMatKey& o) const noexcept
    {
        return sh == o.sh && def == o.def && isHud == o.isHud;
    }
};

struct DXRParticleMatKeyHash
{
    size_t operator()(const DXRParticleMatKey& k) const noexcept
    {
        size_t h = reinterpret_cast<uintptr_t>(k.sh) * 0x9E3779B97F4A7C15ULL;
        h ^= reinterpret_cast<uintptr_t>(k.def) * 0xBF58476D1CE4E5B9ULL;
        if (k.isHud) h ^= 0x94D049BB133111EBULL;
        return h ^ (h >> 33);
    }
};

struct DXRParticleCachedMat
{
    bool           hasNormalMat{false};
    bool           hasDistortMat{false};
    bool           isAnomalyLight{false};
    float          anomColor[3]{0.0f, 0.0f, 0.0f};
    DXRMaterialTex normMat{};
    DXRMaterialTex distMat{};
};

static std::unordered_map<DXRParticleMatKey, DXRParticleCachedMat, DXRParticleMatKeyHash> g_dxrParticleMatCache;
static std::unordered_set<const void*> g_dxrBonesCalcSet;

template <typename TKin>
inline void EnsureBonesUpdatedDXR(TKin* kin, bool isAnimated, bool isHud, float distSq)
{
    if (!kin)
        return;
    const void* key = dynamic_cast<const void*>(kin);
    if (!g_dxrBonesCalcSet.insert(key ? key : static_cast<const void*>(kin)).second)
        return;
    const BOOL forceExact = isHud || (isAnimated && distSq < 35.0f * 35.0f);
    kin->CalculateBones(forceExact);
}

void ExtractMaterialCached(Shader* sh, DXRMaterialTex& outMat, bool& outSkip)
{
    if (!sh) { outSkip = false; return; }
    auto it = g_dxrShaderMatCache.find(sh);
    if (it == g_dxrShaderMatCache.end())
    {
        DXRCachedMat cm{};
        cm.mat.uvScale = 1.0f;
        ExtractMaterialFromShader(sh, cm.mat, cm.skip);
        it = g_dxrShaderMatCache.emplace(sh, cm).first;
    }
    const uint32_t keepFlags = outMat.flags;
    const float    keepUv    = outMat.uvScale;
    outMat        = it->second.mat;
    outMat.flags |= keepFlags;
    if (keepUv != 1.0f) outMat.uvScale = keepUv;
    outSkip       = it->second.skip;
}

struct DXRSkinJob
{
    const CSkeletonX* sx{nullptr};
    uint32_t          vStart{0};
    uint32_t          vCount{0};
    uint32_t          bonePosOffset{0};
    uint32_t          boneNormOffset{0};
    u16               boneCount{0};
    u16               rm{0};
};

void PrecomputeBoneMatrices(
    CKinematics* kin,
    const Fmatrix& worldM,
    bool isHud,
    const Fmatrix& invMainView,
    std::vector<Fmatrix>& bonePool,
    uint32_t& outPosOff,
    uint32_t& outNormOff,
    u16& outBoneCount)
{
    outBoneCount = kin->LL_BoneCount();
    if (outBoneCount == 0) { outPosOff = outNormOff = 0; return; }

    if (!isHud)
    {
        outPosOff = static_cast<uint32_t>(bonePool.size());
        outNormOff = outPosOff;
        bonePool.resize(outPosOff + outBoneCount);
        for (u16 b = 0; b < outBoneCount; ++b)
            bonePool[outPosOff + b].mul_43(worldM, kin->LL_GetBoneInstance(b).mRenderTransform);
    }
    else
    {
        const float hudFovX = (std::fabs(Device.mProject._11) > EPS) ? (Device.mProject_hud._11 / Device.mProject._11) : 1.0f;
        const float hudFovY = (std::fabs(Device.mProject._22) > EPS) ? (Device.mProject_hud._22 / Device.mProject._22) : 1.0f;
        constexpr float kHudDepth = 0.28f;
        Fmatrix hudScale; hudScale.scale(hudFovX * kHudDepth, hudFovY * kHudDepth, kHudDepth);
        Fmatrix hudNormM; hudNormM.mul_43(Device.mView_hud, worldM);
        Fmatrix hudPosM;  hudPosM.mul_43(hudScale, hudNormM);
        hudPosM.mulA_43(invMainView);
        hudNormM.mulA_43(invMainView);

        outPosOff = static_cast<uint32_t>(bonePool.size());
        outNormOff = outPosOff + outBoneCount;
        bonePool.resize(outNormOff + outBoneCount);
        for (u16 b = 0; b < outBoneCount; ++b)
        {
            const Fmatrix& bm = kin->LL_GetBoneInstance(b).mRenderTransform;
            bonePool[outPosOff  + b].mul_43(hudPosM,  bm);
            bonePool[outNormOff + b].mul_43(hudNormM, bm);
        }
    }
}

void RunSkinJob(const DXRSkinJob& job, const Fmatrix* bonePool, DXRVertex* dstVerts)
{
    const CSkeletonX* sx = job.sx;
    const Fmatrix* posM  = bonePool + job.bonePosOffset;
    const Fmatrix* normM = bonePool + job.boneNormOffset;
    const u16 boneCount  = job.boneCount;
    const u32 vCount     = job.vCount;
    const u16 rm         = job.rm;
    DXRVertex* out       = dstVerts + job.vStart;

    auto finishNorm = [](Fvector& wn) {
        const float l2 = wn.square_magnitude();
        if (l2 > EPS) { const float inv = 1.0f / std::sqrt(l2); wn.x *= inv; wn.y *= inv; wn.z *= inv; }
        else wn.set(0.f, 1.f, 0.f);
    };

    if ((rm == CSkeletonX::DXR_RM_SINGLE || rm == CSkeletonX::DXR_RM_1B) && sx->DXR_GetV1W())
    {
        const vertBoned1W* sv = sx->DXR_GetV1W();
        for (u32 i = 0; i < vCount; ++i)
        {
            const u16 bid = (static_cast<u16>(sv[i].matrix) < boneCount) ? static_cast<u16>(sv[i].matrix) : 0;
            Fvector wp, wn;
            posM[bid].transform_tiny(wp, sv[i].P);
            normM[bid].transform_dir(wn, sv[i].N);
            finishNorm(wn);
            out[i] = {{wp.x, wp.y, wp.z}, {wn.x, wn.y, wn.z}, {sv[i].u, sv[i].v}};
        }
    }
    else if (rm == CSkeletonX::DXR_RM_2B && sx->DXR_GetV2W())
    {
        const vertBoned2W* sv = sx->DXR_GetV2W();
        for (u32 i = 0; i < vCount; ++i)
        {
            const u16 b0 = (sv[i].matrix0 < boneCount) ? sv[i].matrix0 : 0;
            const u16 b1 = (sv[i].matrix1 < boneCount) ? sv[i].matrix1 : 0;
            Fvector p0, n0, p1, n1, wp, wn;
            posM[b0].transform_tiny(p0, sv[i].P); normM[b0].transform_dir(n0, sv[i].N);
            posM[b1].transform_tiny(p1, sv[i].P); normM[b1].transform_dir(n1, sv[i].N);
            const float w1 = sv[i].w;
            wp.lerp(p0, p1, w1);
            wn.lerp(n0, n1, w1);
            finishNorm(wn);
            out[i] = {{wp.x, wp.y, wp.z}, {wn.x, wn.y, wn.z}, {sv[i].u, sv[i].v}};
        }
    }
    else if (rm == CSkeletonX::DXR_RM_3B && sx->DXR_GetV3W())
    {
        const vertBoned3W* sv = sx->DXR_GetV3W();
        for (u32 i = 0; i < vCount; ++i)
        {
            Fvector p[3], n[3], wp, wn;
            for (int k = 0; k < 3; ++k)
            {
                const u16 b = (sv[i].m[k] < boneCount) ? sv[i].m[k] : 0;
                posM[b].transform_tiny(p[k], sv[i].P);
                normM[b].transform_dir(n[k], sv[i].N);
            }
            const float w0 = sv[i].w[0], w1 = sv[i].w[1], w2 = 1.f - w0 - w1;
            wp.set(p[0].x * w0 + p[1].x * w1 + p[2].x * w2,
                   p[0].y * w0 + p[1].y * w1 + p[2].y * w2,
                   p[0].z * w0 + p[1].z * w1 + p[2].z * w2);
            wn.set(n[0].x * w0 + n[1].x * w1 + n[2].x * w2,
                   n[0].y * w0 + n[1].y * w1 + n[2].y * w2,
                   n[0].z * w0 + n[1].z * w1 + n[2].z * w2);
            finishNorm(wn);
            out[i] = {{wp.x, wp.y, wp.z}, {wn.x, wn.y, wn.z}, {sv[i].u, sv[i].v}};
        }
    }
    else if (rm == CSkeletonX::DXR_RM_4B && sx->DXR_GetV4W())
    {
        const vertBoned4W* sv = sx->DXR_GetV4W();
        for (u32 i = 0; i < vCount; ++i)
        {
            Fvector p[4], n[4], wp, wn;
            for (int k = 0; k < 4; ++k)
            {
                const u16 b = (sv[i].m[k] < boneCount) ? sv[i].m[k] : 0;
                posM[b].transform_tiny(p[k], sv[i].P);
                normM[b].transform_dir(n[k], sv[i].N);
            }
            const float w0 = sv[i].w[0], w1 = sv[i].w[1], w2 = sv[i].w[2], w3 = 1.f - w0 - w1 - w2;
            wp.set(p[0].x * w0 + p[1].x * w1 + p[2].x * w2 + p[3].x * w3,
                   p[0].y * w0 + p[1].y * w1 + p[2].y * w2 + p[3].y * w3,
                   p[0].z * w0 + p[1].z * w1 + p[2].z * w2 + p[3].z * w3);
            wn.set(n[0].x * w0 + n[1].x * w1 + n[2].x * w2 + n[3].x * w3,
                   n[0].y * w0 + n[1].y * w1 + n[2].y * w2 + n[3].y * w3,
                   n[0].z * w0 + n[1].z * w1 + n[2].z * w2 + n[3].z * w3);
            finishNorm(wn);
            out[i] = {{wp.x, wp.y, wp.z}, {wn.x, wn.y, wn.z}, {sv[i].u, sv[i].v}};
        }
    }
}

void QueueSkinnedChild(
    dxRender_Visual* child,
    CKinematics* kin,
    const Fmatrix& worldM,
    bool isHud,
    uint64_t ownerKey,
    const Fmatrix& invMainView,
    uint32_t prePosOff,
    uint32_t preNormOff,
    u16 preBoneCount,
    std::vector<DXRVertex>& outVerts,
    std::vector<uint16_t>& outIndices,
    std::vector<DXRDynamicMesh>& outMeshes,
    std::vector<DXRSkinJob>& outJobs,
    std::vector<Fmatrix>& bonePool)
{
    if (!child || !kin || !child->getRZFlag()) return;
    if (child->Type != MT_SKELETON_GEOMDEF_ST && child->Type != MT_SKELETON_GEOMDEF_PM) return;

    Fvisual* fv = nullptr;
    CSkeletonX* sx = nullptr;
    u32 vCount = 0, iOff = 0, iCount = 0;

    if (child->Type == MT_SKELETON_GEOMDEF_ST)
    {
        auto* st = static_cast<CSkeletonX_ST*>(child);
        fv = st; sx = st;
        vCount = st->vCount; iOff = 0; iCount = st->iCount;
    }
    else
    {
        auto* pm = static_cast<CSkeletonX_PM*>(child);
        fv = pm; sx = pm;
        const FSlideWindowItem& swi = pm->DXR_GetNSWI();
        if (swi.count > 0 && swi.sw)
        {
            u32 lod = 0;
            if (!isHud && swi.count > 1)
            {
                const float distSq = worldM.c.distance_to_sqr(Device.vCameraPosition);
                // Keep nearby NPCs & weapons (<32m) on LOD 0 so vertex count & Motion Vectors NEVER reset!
                if (distSq > 75.0f * 75.0f)      lod = (std::min)(3u, swi.count - 1u);
                else if (distSq > 55.0f * 55.0f) lod = (std::min)(2u, swi.count - 1u);
                else if (distSq > 32.0f * 32.0f) lod = (std::min)(1u, swi.count - 1u);
            }
            vCount = swi.sw[lod].num_verts;
            iOff   = swi.sw[lod].offset;
            iCount = swi.sw[lod].num_tris * 3u;
        }
        else { vCount = pm->vCount; iOff = 0; iCount = pm->iCount; }
    }

    if (!fv || !sx || !sx->get_simple_visible() || !sx->has_visible_bones() || vCount == 0 || iCount < 3) return;
    const u16* srcIdx = sx->DXR_GetIndices();
    if (!srcIdx) return;

    const u16 rm = sx->DXR_GetRenderMode();
    const bool hasVerts =
        ((rm == CSkeletonX::DXR_RM_SINGLE || rm == CSkeletonX::DXR_RM_1B) && sx->DXR_GetV1W()) ||
        (rm == CSkeletonX::DXR_RM_2B && sx->DXR_GetV2W()) ||
        (rm == CSkeletonX::DXR_RM_3B && sx->DXR_GetV3W()) ||
        (rm == CSkeletonX::DXR_RM_4B && sx->DXR_GetV4W());
    if (!hasVerts) return;

    DXRMaterialTex mat{};
    mat.uvScale = 1.0f;
    mat.flags = DXR_MESH_DYNAMIC | (isHud ? DXR_MESH_HUD : 0u);
    bool skip = false;
    ExtractMaterialCached(child->shader._get(), mat, skip);
    if (skip) return;

    uint32_t bonePosOff = prePosOff;
    uint32_t boneNormOff = preNormOff;
    u16 boneCount = preBoneCount;
    if (boneCount == 0)
    {
        PrecomputeBoneMatrices(kin, worldM, isHud, invMainView, bonePool, bonePosOff, boneNormOff, boneCount);
        if (boneCount == 0) return;
    }

    const uint32_t vStart = static_cast<uint32_t>(outVerts.size());
    const uint32_t iStart = static_cast<uint32_t>(outIndices.size());
    outVerts.resize(vStart + vCount);
    outIndices.resize(iStart + iCount);
    std::memcpy(outIndices.data() + iStart, srcIdx + iOff, iCount * sizeof(uint16_t));

    DXRSkinJob job{};
    job.sx             = sx;
    job.vStart         = vStart;
    job.vCount         = vCount;
    job.bonePosOffset  = bonePosOff;
    job.boneNormOffset = boneNormOff;
    job.boneCount      = boneCount;
    job.rm             = rm;
    outJobs.push_back(job);

    DXRDynamicMesh dm{};
    dm.meshKey = ownerKey ^ (reinterpret_cast<uintptr_t>(kin) * 0x9E3779B97F4A7C15ULL)
                          ^ (reinterpret_cast<uintptr_t>(child) * 0xBF58476D1CE4E5B9ULL)
                          ^ (isHud ? 1ULL : 0ULL);
    dm.vOffset = vStart;
    dm.vCount  = vCount;
    dm.iOffset = iStart;
    dm.iCount  = iCount;
    dm.mat     = mat;
    outMeshes.push_back(dm);
}

void AppendParticleEffectToDXR(
    PS::CParticleEffect* pe,
    bool isHud,
    uint64_t ownerKey,
    const Fmatrix& invMainView,
    std::vector<DXRVertex>& outVerts,
    std::vector<uint16_t>& outIndices,
    std::vector<DXRDynamicMesh>& outMeshes,
    std::vector<DXRLightData>* outPartLights = nullptr)
{
    if (!pe || !pe->m_Def || !pe->m_Def->m_Flags.is(PS::CPEDef::dfSprite))
        return;

    PAPI::Particle* particles = nullptr;
    u32 p_cnt = 0;
    PAPI::ParticleManager()->GetParticles(pe->GetHandleEffect(), particles, p_cnt);
    if (p_cnt == 0 || !particles)
        return;

    Shader* sh = pe->shader._get() ? pe->shader._get() : pe->m_Def->m_CachedShader._get();
    if (!sh)
        return;

    const DXRParticleMatKey pmKey{ sh, pe->m_Def, isHud };
    auto pmIt = g_dxrParticleMatCache.find(pmKey);
    if (pmIt == g_dxrParticleMatCache.end())
    {
        DXRParticleCachedMat cm{};
        const char* pDefName = (pe->m_Def && pe->m_Def->m_Name.c_str()) ? pe->m_Def->m_Name.c_str() : "";
        const bool isWeaponFx = isHud ||
                                StrContainsCI(pDefName, "weapon") ||
                                StrContainsCI(pDefName, "muzzle") ||
                                StrContainsCI(pDefName, "shoot")  ||
                                StrContainsCI(pDefName, "shot")   ||
                                StrContainsCI(pDefName, "bullet") ||
                                StrContainsCI(pDefName, "shell")  ||
                                StrContainsCI(pDefName, "gun");

        ShaderElement* seNorm = sh->E[0]._get() ? sh->E[0]._get() : sh->E[1]._get();
        ShaderElement* seDist = isWeaponFx ? nullptr : sh->E[4]._get();
        if (seDist && (!seDist->flags.bDistort || seDist->passes.empty() || !seDist->passes[0]._get()))
            seDist = nullptr;
        if (seNorm && seNorm->flags.bDistort)
        {
            // particles_xadd.s / particles_laser.s set :distort(true) on normal() even though normal() renders
            // visible additive fire/glow/explosions (s_base only, NO s_distort)! Only drop seNorm when it is a
            // pure distortion-only pass that binds s_distort.
            const bool isPureDistortNorm = (!seNorm->passes.empty() && seNorm->passes[0]._get() &&
                                            GetBoundCTexBySampler(seNorm->passes[0]._get(), "s_distort") != nullptr);
            if (isPureDistortNorm)
            {
                if (!seDist && !isWeaponFx)
                    seDist = seNorm;
                seNorm = nullptr;
            }
        }
        if (seNorm && (seNorm->passes.empty() || !seNorm->passes[0]._get()))
            seNorm = nullptr;

        if (seNorm)
        {
            const SPass* pass = seNorm->passes[0]._get();
            CTexture* baseCTex = GetBoundCTexBySampler(pass, "s_base");
            if (!baseCTex && pass->T._get() && !pass->T->empty())
                baseCTex = (*pass->T)[0].second._get();
            ID3D11Resource* albedoTex = EnsureTexSurface(baseCTex);
            if (albedoTex)
            {
                D3D_BLEND_DESC bd{};
                bd.RenderTarget[0].BlendEnable = FALSE;
                bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
                bd.RenderTarget[0].DestBlend = D3D11_BLEND_ZERO;
                bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
                if (pass->state._get())
                    pass->state->state_code.UpdateDesc(bd);

                const bool blendEn  = (bd.RenderTarget[0].BlendEnable != FALSE);
                const auto srcBlend = bd.RenderTarget[0].SrcBlend;
                const auto dstBlend = bd.RenderTarget[0].DestBlend;

                cm.normMat.albedoTex   = albedoTex;
                cm.normMat.uvScale     = 1.0f;
                cm.normMat.detailScale = 1.0f;
                cm.normMat.flags       = DXR_MESH_DYNAMIC | (isHud ? DXR_MESH_HUD : 0u);

                if (!blendEn || (srcBlend == D3D11_BLEND_ONE && dstBlend == D3D11_BLEND_ZERO))
                {
                    cm.normMat.flags |= DXR_MESH_ALPHA_TEST;
                    cm.hasNormalMat = true;
                }
                else if (dstBlend == D3D11_BLEND_ONE || dstBlend == D3D11_BLEND_INV_SRC_COLOR)
                {
                    cm.normMat.flags |= DXR_MESH_PARTICLE;
                    cm.normMat.uvScale = (srcBlend == D3D11_BLEND_SRC_ALPHA) ? 1.0f : 0.0f;
                    cm.hasNormalMat = true;
                }
                else if (dstBlend == D3D11_BLEND_INV_SRC_ALPHA)
                {
                    cm.normMat.flags |= DXR_MESH_PARTICLE_ALPHA;
                    cm.normMat.uvScale = 1.0f;
                    cm.hasNormalMat = true;
                }
                else if (srcBlend == D3D11_BLEND_DEST_COLOR)
                {
                    cm.normMat.flags |= DXR_MESH_PARTICLE_ALPHA;
                    cm.normMat.uvScale = -1.0f;
                    cm.hasNormalMat = true;
                }
            }
        }

        if (seDist)
        {
            const SPass* dpass = seDist->passes[0]._get();
            CTexture* distCTex = GetBoundCTexBySampler(dpass, "s_distort");
            if (!distCTex) distCTex = GetBoundCTexBySampler(dpass, "s_base");
            if (!distCTex && dpass->T._get() && !dpass->T->empty())
                distCTex = (*dpass->T)[0].second._get();
            ID3D11Resource* distTex = EnsureTexSurface(distCTex);
            if (distTex)
            {
                cm.distMat.albedoTex   = distTex;
                cm.distMat.uvScale     = 1.0f;
                cm.distMat.detailScale = 1.0f;
                cm.distMat.flags       = DXR_MESH_DYNAMIC | (isHud ? DXR_MESH_HUD : 0u) | DXR_MESH_PARTICLE | DXR_MESH_PARTICLE_ALPHA;
                cm.hasDistortMat       = true;
            }
        }

        if (cm.hasNormalMat && !isHud && ((cm.normMat.flags & DXR_MESH_PARTICLE) != 0u))
        {
            const bool isAnomaly = !isWeaponFx &&
                                   StrContainsCI(pDefName, "anomaly") &&
                                   !StrContainsCI(pDefName, "hit_") &&
                                   !StrContainsCI(pDefName, "smoke") &&
                                   !StrContainsCI(pDefName, "dust") &&
                                   !StrContainsCI(pDefName, "leaf") &&
                                   !StrContainsCI(pDefName, "leaves");
            if (isAnomaly)
            {
                if (StrContainsCI(pDefName, "electr") || StrContainsCI(pDefName, "lightn"))
                {
                    cm.anomColor[0] = 0.35f; cm.anomColor[1] = 0.68f; cm.anomColor[2] = 1.00f;
                    cm.isAnomalyLight = true;
                }
                else if (StrContainsCI(pDefName, "zharka") || StrContainsCI(pDefName, "heat") ||
                         StrContainsCI(pDefName, "fire")   || StrContainsCI(pDefName, "burn") ||
                         StrContainsCI(pDefName, "flame")  || StrContainsCI(pDefName, "torrid"))
                {
                    cm.anomColor[0] = 1.00f; cm.anomColor[1] = 0.42f; cm.anomColor[2] = 0.08f;
                    cm.isAnomalyLight = true;
                }
                else if (StrContainsCI(pDefName, "studen") || StrContainsCI(pDefName, "buzz") ||
                         StrContainsCI(pDefName, "acid")   || StrContainsCI(pDefName, "ameba") ||
                         StrContainsCI(pDefName, "green"))
                {
                    cm.anomColor[0] = 0.22f; cm.anomColor[1] = 1.00f; cm.anomColor[2] = 0.25f;
                    cm.isAnomalyLight = true;
                }
            }
        }
        if (!cm.hasNormalMat && !cm.hasDistortMat)
        {
            const char* shN = (sh && sh->dbg_shader_name.c_str()) ? sh->dbg_shader_name.c_str() : "";
            const char* txN = (sh && sh->dbg_texture_name.c_str()) ? sh->dbg_texture_name.c_str() : "";
            LogSkippedOnce("PartSkip", shN, txN, pDefName);
        }
        pmIt = g_dxrParticleMatCache.emplace(pmKey, cm).first;
    }

    const DXRParticleCachedMat& pMat = pmIt->second;
    if (!pMat.hasNormalMat && !pMat.hasDistortMat)
        return;

    const u32 maxQuads = (std::min)(p_cnt, 1024u);
    const u32 vStart = static_cast<u32>(outVerts.size());
    const u32 iStart = static_cast<u32>(outIndices.size());
    outVerts.resize(vStart + maxQuads * 4u);
    outIndices.resize(iStart + maxQuads * 6u);
    DXRVertex* dstV = outVerts.data() + vStart;
    uint16_t*  dstI = outIndices.data() + iStart;

    const bool useXform    = pe->m_RT_Flags.is(PS::CParticleEffect::flRT_XFORM);
    const bool isFramed    = pe->m_Def->m_Flags.is(PS::CPEDef::dfFramed) && (pe->m_Def->m_Frame.m_iFrameDimX > 0);
    const bool isVelScale  = pe->m_Def->m_Flags.is(PS::CPEDef::dfVelocityScale);
    const bool isAlignPath = pe->m_Def->m_Flags.is(PS::CPEDef::dfAlignToPath);
    const bool isWorldAlgn = pe->m_Def->m_Flags.is(PS::CPEDef::dfWorldAlign);
    const bool isFaceAlign = pe->m_Def->m_Flags.is(PS::CPEDef::dfFaceAlign);

    Fmatrix hudPartM = Fidentity;
    if (isHud)
    {
        const float hudFovX = (std::fabs(Device.mProject._11) > EPS) ? (Device.mProject_hud._11 / Device.mProject._11) : 1.0f;
        const float hudFovY = (std::fabs(Device.mProject._22) > EPS) ? (Device.mProject_hud._22 / Device.mProject._22) : 1.0f;
        constexpr float kHudDepth = 0.28f;
        Fmatrix hudScale; hudScale.scale(hudFovX * kHudDepth, hudFovY * kHudDepth, kHudDepth);
        hudPartM.mul_43(hudScale, Device.mView_hud);
        hudPartM.mulA_43(invMainView);
    }

    const Fvector& camPos   = Device.vCameraPosition;
    const Fvector& camDir   = Device.vCameraDirection;
    const Fvector& camTop   = Device.vCameraTop;
    const Fvector& camRight = Device.vCameraRight;
    const uint32_t peSalt   = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pe) >> 4);
    const float    zScale   = isHud ? 0.0004f : 0.0012f;

    u32 quadCount = 0;
    const bool trackEmitLight = (outPartLights != nullptr) && pMat.isAnomalyLight && (outPartLights->size() < 48);
    double sumLX = 0.0, sumLY = 0.0, sumLZ = 0.0;
    double sumLW = 0.0;
    float  maxLRad = 0.0f;

    for (u32 i = 0; i < maxQuads; ++i)
    {
        const PAPI::Particle& m = particles[i];
        if (m.colorA <= 0.005f && (m.colorR + m.colorG + m.colorB) <= 0.01f) continue;

        float r_x = m.size.x * 0.5f;
        float r_y = m.size.y * 0.5f;
        float speed = 0.0f;
        if (isVelScale || isAlignPath)
            speed = m.vel.magnitude();
        if (isVelScale)
        {
            r_x += speed * pe->m_Def->m_VelocityScale.x;
            r_y += speed * pe->m_Def->m_VelocityScale.y;
        }
        if (r_x <= 1e-4f || r_y <= 1e-4f) continue;

        Fvector pos = m.pos;
        if (useXform) pe->m_XFORM.transform_tiny(pos, m.pos);
        if (!isHud)
        {
            Fvector toP;
            toP.sub(pos, camPos);
            const float dSq = toP.square_magnitude();
            if (dSq > 80.0f * 80.0f) continue;
            if (dSq > 18.0f * 18.0f && (toP.dotproduct(camDir) + (std::max)(r_x, r_y) + 3.0f) < 0.0f)
                continue;
        }

        Fvector2 lt{0.f, 0.f}, rb{1.f, 1.f};
        if (isFramed)
            pe->m_Def->m_Frame.CalculateTC(iFloor(float(m.frame) * (1.0f / 255.0f)), lt, rb);

        const float angle = m.rot.x;
        float sina = 0.0f, cosa = 1.0f;
        if (std::fabs(angle) > 1e-4f)
        {
            sina = std::sinf(angle);
            cosa = std::cosf(angle);
        }

        Fvector T = camTop;
        Fvector R = camRight;

        if (isAlignPath)
        {
            if (speed < EPS_S && isWorldAlgn)
            {
                Fmatrix M;
                M.setXYZ(pe->m_Def->m_APDefaultRotation);
                if (useXform) M.mulA_43(pe->m_XFORM);
                T = M.k; R = M.i;
            }
            else if (speed >= EPS_S && isFaceAlign)
            {
                Fmatrix M;
                M.identity();
                M.k.div(m.vel, speed);
                M.j.set(0.f, 1.f, 0.f);
                if (_abs(M.j.dotproduct(M.k)) > 0.99f) M.j.set(0.f, 0.f, 1.f);
                M.i.crossproduct(M.j, M.k); M.i.normalize();
                M.j.crossproduct(M.k, M.i); M.j.normalize();
                if (useXform) M.mulA_43(pe->m_XFORM);
                T = M.j; R = M.i;
            }
            else
            {
                Fvector dir;
                if (speed >= EPS_S) dir.div(m.vel, speed);
                else dir.setHP(-pe->m_Def->m_APDefaultRotation.y, -pe->m_Def->m_APDefaultRotation.x);
                if (useXform) pe->m_XFORM.transform_dir(dir, dir);
                T = dir;
                R.crossproduct(T, camDir);
                if (R.square_magnitude() > EPS) R.normalize();
                else R = camRight;
            }
        }

        Fvector Vr, Vt;
        Vr.set((T.x * sina + R.x * cosa) * r_x,
               (T.y * sina + R.y * cosa) * r_x,
               (T.z * sina + R.z * cosa) * r_x);
        Vt.set((T.x * cosa - R.x * sina) * r_y,
               (T.y * cosa - R.y * sina) * r_y,
               (T.z * cosa - R.z * sina) * r_y);

        Fvector pA, pB, pC, pD;
        pA.sub(Vt, Vr); pA.add(pos);
        pB.add(Vt, Vr); pB.add(pos);
        pC.sub(Vr, Vt); pC.add(pos);
        pD.sub(pos, Vt); pD.sub(Vr);
        if (isHud)
        {
            hudPartM.transform_tiny(pA);
            hudPartM.transform_tiny(pB);
            hudPartM.transform_tiny(pC);
            hudPartM.transform_tiny(pD);
        }

        const uint32_t zSalt = peSalt & 31u;
        const float zMicroBias = (static_cast<float>(zSalt) - 15.5f) * zScale;
        pA.mad(camDir, zMicroBias);
        pB.mad(camDir, zMicroBias);
        pC.mad(camDir, zMicroBias);
        pD.mad(camDir, zMicroBias);

        const float cR = std::clamp(m.colorR, 0.0f, 1.0f);
        const float cG = std::clamp(m.colorG, 0.0f, 1.0f);
        const float cB = std::clamp(m.colorB, 0.0f, 1.0f);
        const float cA = std::clamp(m.colorA, 0.0f, 0.996f);
        if (trackEmitLight)
        {
            const float lum = cR * 0.299f + cG * 0.587f + cB * 0.114f;
            const float area = (std::min)(r_x * r_y, 2.25f);
            const float lw = lum * (0.25f + 0.75f * cA) * (0.15f + area);
            if (lw > 1e-4f)
            {
                sumLX += static_cast<double>(pos.x) * lw;
                sumLY += static_cast<double>(pos.y) * lw;
                sumLZ += static_cast<double>(pos.z) * lw;
                sumLW += lw;
                maxLRad = (std::max)(maxLRad, (std::max)(r_x, r_y));
            }
        }
        const float packedBA = 256.0f + std::floor(cB * 255.0f + 0.5f) + cA;

        const u16 baseV = static_cast<u16>(quadCount * 4u);
        DXRVertex* qv = dstV + baseV;
        qv[0] = {{pD.x, pD.y, pD.z}, {cR, cG, packedBA}, {lt.x, rb.y}};
        qv[1] = {{pA.x, pA.y, pA.z}, {cR, cG, packedBA}, {lt.x, lt.y}};
        qv[2] = {{pC.x, pC.y, pC.z}, {cR, cG, packedBA}, {rb.x, rb.y}};
        qv[3] = {{pB.x, pB.y, pB.z}, {cR, cG, packedBA}, {rb.x, lt.y}};

        uint16_t* qi = dstI + quadCount * 6u;
        qi[0] = baseV + 0;
        qi[1] = baseV + 1;
        qi[2] = baseV + 2;
        qi[3] = baseV + 2;
        qi[4] = baseV + 1;
        qi[5] = baseV + 3;
        ++quadCount;
    }

    outVerts.resize(vStart + quadCount * 4u);
    outIndices.resize(iStart + quadCount * 6u);
    if (quadCount == 0) return;

    if (trackEmitLight && sumLW > 0.025)
    {
        const double invW = 1.0 / sumLW;
        const float lx = static_cast<float>(sumLX * invW);
        const float ly = static_cast<float>(sumLY * invW) + 0.25f;
        const float lz = static_cast<float>(sumLZ * invW);
        const float intensity = std::clamp(static_cast<float>(std::sqrt(sumLW)) * 0.50f, 0.22f, 1.15f);

        DXRLightData pl{};
        pl.pos[0] = lx; pl.pos[1] = ly; pl.pos[2] = lz;
        pl.range  = std::clamp(3.8f + maxLRad * 2.0f + intensity * 2.2f, 4.2f, 9.0f);
        pl.color[0] = pMat.anomColor[0] * intensity;
        pl.color[1] = pMat.anomColor[1] * intensity;
        pl.color[2] = pMat.anomColor[2] * intensity;
        pl.radius = std::clamp(0.35f + maxLRad * 0.30f, 0.35f, 0.85f);
        pl.dir[0] = 0.0f; pl.dir[1] = -1.0f; pl.dir[2] = 0.0f;
        pl.cosHalfCone = -1.0f;
        pl.isSpot = 0u;
        pl.flags  = 1u | 16u;
        outPartLights->push_back(pl);
    }

    const uint64_t baseKey = ownerKey ^ (reinterpret_cast<uintptr_t>(pe) * 0x9E3779B97F4A7C15ULL) ^ 0x5041525449434C45ULL;
    if (pMat.hasNormalMat)
    {
        DXRDynamicMesh dm{};
        dm.meshKey = baseKey;
        dm.vOffset = vStart;
        dm.vCount  = quadCount * 4u;
        dm.iOffset = iStart;
        dm.iCount  = quadCount * 6u;
        dm.mat     = pMat.normMat;
        outMeshes.push_back(dm);
    }
    if (pMat.hasDistortMat)
    {
        DXRDynamicMesh dm{};
        dm.meshKey = baseKey ^ 0x444953544F5254ULL;
        dm.vOffset = vStart;
        dm.vCount  = quadCount * 4u;
        dm.iOffset = iStart;
        dm.iCount  = quadCount * 6u;
        dm.mat     = pMat.distMat;
        outMeshes.push_back(dm);
    }
}

void CollectVisualToDXR(
    dxRender_Visual* vis,
    const Fmatrix& worldM,
    bool isHud,
    uint64_t ownerKey,
    const Fmatrix& invMainView,
    std::vector<DXRVertex>& outVerts,
    std::vector<uint16_t>& outIndices,
    std::vector<DXRDynamicMesh>& outMeshes,
    std::vector<DXRSkinJob>& outJobs,
    std::vector<Fmatrix>& bonePool,
    std::vector<DXRLightData>* outPartLights = nullptr)
{
    if (!vis || !vis->getRZFlag()) return;
    if (vis->Type == MT_SKELETON_ANIM || vis->Type == MT_SKELETON_RIGID)
    {
        if (auto* kin = smart_cast<CKinematics*>(vis))
        {
            EnsureBonesUpdatedDXR(kin, vis->Type == MT_SKELETON_ANIM, isHud, worldM.c.distance_to_sqr(Device.vCameraPosition));
            uint32_t posOff = 0, normOff = 0;
            u16 boneCount = 0;
            PrecomputeBoneMatrices(kin, worldM, isHud, invMainView, bonePool, posOff, normOff, boneCount);
            if (boneCount == 0) return;

            for (dxRender_Visual* ch : kin->children)
            {
                if (!ch || !ch->getRZFlag()) continue;
                if (ch->Type == MT_SKELETON_GEOMDEF_ST || ch->Type == MT_SKELETON_GEOMDEF_PM)
                    QueueSkinnedChild(ch, kin, worldM, isHud, ownerKey, invMainView, posOff, normOff, boneCount, outVerts, outIndices, outMeshes, outJobs, bonePool);
                else
                    CollectVisualToDXR(ch, worldM, isHud, ownerKey, invMainView, outVerts, outIndices, outMeshes, outJobs, bonePool, outPartLights);
            }
        }
    }
    else if (vis->Type == MT_SKELETON_GEOMDEF_ST || vis->Type == MT_SKELETON_GEOMDEF_PM)
    {
        CSkeletonX* sx = (vis->Type == MT_SKELETON_GEOMDEF_ST)
            ? static_cast<CSkeletonX*>(static_cast<CSkeletonX_ST*>(vis))
            : static_cast<CSkeletonX*>(static_cast<CSkeletonX_PM*>(vis));
        if (sx && sx->DXR_GetParent())
            QueueSkinnedChild(vis, sx->DXR_GetParent(), worldM, isHud, ownerKey, invMainView, 0u, 0u, 0u, outVerts, outIndices, outMeshes, outJobs, bonePool);
    }
    else if (vis->Type == MT_HIERRARHY)
    {
        for (dxRender_Visual* ch : static_cast<FHierrarhyVisual*>(vis)->children)
            CollectVisualToDXR(ch, worldM, isHud, ownerKey, invMainView, outVerts, outIndices, outMeshes, outJobs, bonePool, outPartLights);
    }
    else if (vis->Type == MT_PARTICLE_EFFECT)
    {
        if (!ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_PARTICLES))
            AppendParticleEffectToDXR(static_cast<PS::CParticleEffect*>(vis), isHud, ownerKey, invMainView, outVerts, outIndices, outMeshes, outPartLights);
    }
    else if (vis->Type == MT_PARTICLE_GROUP)
    {
        if (!ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_PARTICLES))
        {
            auto* pg = static_cast<PS::CParticleGroup*>(vis);
            static xr_vector<dxRender_Visual*> s_subVis;
            for (auto& item : pg->items)
            {
                s_subVis.clear();
                item.GetVisuals(s_subVis);
                for (dxRender_Visual* sv : s_subVis)
                {
                    if (!sv) continue;
                    if (sv->Type == MT_PARTICLE_EFFECT)
                        AppendParticleEffectToDXR(static_cast<PS::CParticleEffect*>(sv), isHud, ownerKey, invMainView, outVerts, outIndices, outMeshes, outPartLights);
                    else if (sv->Type != MT_PARTICLE_GROUP)
                        CollectVisualToDXR(sv, worldM, isHud, ownerKey, invMainView, outVerts, outIndices, outMeshes, outJobs, bonePool, outPartLights);
                }
            }
        }
    }
    else
    {
        Shader* sh = vis->shader._get();
        char typeBuf[32];
        std::snprintf(typeBuf, sizeof(typeBuf), "vis_type_%u", vis->Type);
        LogSkippedOnce("DynUnhandled", sh && sh->dbg_shader_name.c_str() ? sh->dbg_shader_name.c_str() : "",
                       sh && sh->dbg_texture_name.c_str() ? sh->dbg_texture_name.c_str() : "", typeBuf);
    }
}
} // namespace

static std::vector<DXRFogVolume> g_dxrFogVolumes;

void CRender::SubmitLevelToDXR()
{
    g_dxrShaderMatCache.clear();
    g_dxrParticleMatCache.clear();
    g_dxrLoggedSkips.clear();
    g_dxrFogVolumes.clear();

#ifdef DX10_FLUID_ENABLE
    // Extract OGSR 3DFluid volumetric fog/smoke boxes (MT_3DFLUIDVOLUME, e.g. Lab X-18 level.fog_vol)
    {
        auto& sectors = get_imm_context().sector_portals_structure.Sectors;
        std::unordered_set<const dxRender_Visual*> seenVols;
        for (CSector* sec : sectors)
        {
            if (!sec) continue;
            dxRender_Visual* root = sec->root();
            if (!root || root->getType() != MT_HIERRARHY) continue;
            auto* hv = smart_cast<FHierrarhyVisual*>(root);
            if (!hv) continue;
            for (dxRender_Visual* child : hv->children)
            {
                if (!child || child->Type != MT_3DFLUIDVOLUME || !seenVols.insert(child).second)
                    continue;
                auto* fv = static_cast<dx103DFluidVolume*>(child);
                const dx103DFluidData& fd = fv->getFluidData();
                Fmatrix invM;
                if (!invM.invert_b(fd.GetTransform()))
                    continue;
                DXRFogVolume v{};
                // Row-vector X-Ray Fmatrix -> HLSL dot(float4(wp, 1), invRowK) maps volume box into [-0.5, +0.5]^3
                v.invRow0[0] = invM._11; v.invRow0[1] = invM._21; v.invRow0[2] = invM._31; v.invRow0[3] = invM._41;
                v.invRow1[0] = invM._12; v.invRow1[1] = invM._22; v.invRow1[2] = invM._32; v.invRow1[3] = invM._42;
                v.invRow2[0] = invM._13; v.invRow2[1] = invM._23; v.invRow2[2] = invM._33; v.invRow2[3] = invM._43;
                float avgDens = 0.0f, avgSpeed = 0.0f;
                const auto& emitters = fd.GetEmittersList();
                for (const auto& em : emitters)
                {
                    if (em.m_bApplyDensity) avgDens += em.m_fDensity;
                    avgSpeed += (std::max)(0.05f, em.m_vFlowVelocity.magnitude());
                }
                const float cnt = (emitters.empty()) ? 1.0f : static_cast<float>(emitters.size());
                v.params[0] = (emitters.empty()) ? 0.65f : std::clamp(avgDens / cnt, 0.20f, 1.50f);
                v.params[1] = (emitters.empty()) ? 0.18f : std::clamp(avgSpeed / cnt * 3.0f, 0.08f, 0.80f);
                v.params[2] = std::clamp(fd.GetSettings().m_fHemi, 0.0f, 1.0f);
                v.params[3] = (fd.GetSettings().m_SimulationType == dx103DFluidData::ST_FIRE) ? 1.0f : 0.0f;
                g_dxrFogVolumes.push_back(v);
                if (g_dxrFogVolumes.size() >= 4u)
                    break;
            }
            if (g_dxrFogVolumes.size() >= 4u)
                break;
        }
        if (!g_dxrFogVolumes.empty())
            Msg("* [DXR] Extracted %zu 3DFluid volumetric fog volume(s) from level", g_dxrFogVolumes.size());
    }
#endif
    std::unordered_map<ID3DVertexBuffer*, u32> vbMap;
    vbMap.reserve(nVB.size());
    for (u32 i = 0; i < static_cast<u32>(nVB.size()); ++i)
        if (nVB[i]) vbMap[nVB[i]] = i;

    std::unordered_map<ID3DIndexBuffer*, u32> ibMap;
    ibMap.reserve(nIB.size());
    for (u32 i = 0; i < static_cast<u32>(nIB.size()); ++i)
        if (nIB[i]) ibMap[nIB[i]] = i;

    std::vector<DXRLevelMesh> meshes;
    meshes.reserve(Visuals.size());

    for (dxRender_Visual* V : Visuals)
    {
        if (!V) continue;
        const u32 type = V->Type;
        if (type != MT_NORMAL && type != MT_PROGRESSIVE && type != MT_TREE_ST && type != MT_TREE_PM)
            continue;

        IRender_Mesh* meshPtr = nullptr;
        u32 vBase = 0, vCount = 0, iBase = 0, iCount = 0;
        DXRMaterialTex mat{};
        mat.uvScale = 1.0f;
        float xform[12] = { 1.f,0.f,0.f,0.f, 0.f,1.f,0.f,0.f, 0.f,0.f,1.f,0.f };

        if (type == MT_NORMAL)
        {
            auto* fv = static_cast<Fvisual*>(V);
            meshPtr = fv; vBase = fv->vBase; vCount = fv->vCount; iBase = fv->iBase; iCount = fv->iCount;
        }
        else if (type == MT_PROGRESSIVE)
        {
            auto* fp = static_cast<FProgressive*>(V);
            meshPtr = fp;
            const FSlideWindowItem& swi = fp->GetNSWI();
            if (swi.count > 0 && swi.sw) { vBase = fp->vBase; vCount = swi.sw[0].num_verts; iBase = fp->iBase + swi.sw[0].offset; iCount = swi.sw[0].num_tris * 3u; }
            else { vBase = fp->vBase; vCount = fp->vCount; iBase = fp->iBase; iCount = fp->iCount; }
        }
        else
        {
            auto* ft = static_cast<FTreeVisual*>(V);
            meshPtr = ft;
            mat.flags |= DXR_MESH_IS_TREE | DXR_MESH_ALPHA_TEST;
            mat.uvScale = 0.5f;
            std::memcpy(xform, V->tree_data.data, sizeof(float) * 12);
            if (type == MT_TREE_PM)
            {
                auto* ftpm = static_cast<FTreeVisual_PM*>(V);
                const FSlideWindowItem* swi = ftpm->GetSWI();
                if (swi && swi->count > 0 && swi->sw) { vBase = ft->vBase; vCount = swi->sw[0].num_verts; iBase = ft->iBase + swi->sw[0].offset; iCount = swi->sw[0].num_tris * 3u; }
                else { vBase = ft->vBase; vCount = ft->vCount; iBase = ft->iBase; iCount = ft->iCount; }
            }
            else { vBase = ft->vBase; vCount = ft->vCount; iBase = ft->iBase; iCount = ft->iCount; }
        }

        if (!meshPtr || !meshPtr->p_rm_Vertices || !meshPtr->p_rm_Indices || vCount == 0 || iCount < 3) continue;
        const auto vbIt = vbMap.find(meshPtr->p_rm_Vertices);
        const auto ibIt = ibMap.find(meshPtr->p_rm_Indices);
        if (vbIt == vbMap.end() || ibIt == ibMap.end()) continue;

        bool skip = false;
        ExtractMaterialFromShader(V->shader._get(), mat, skip);
        if (skip) continue;

        DXRLevelMesh dm{};
        dm.vbIdx = vbIt->second; dm.vBase = vBase; dm.vCount = vCount;
        dm.ibIdx = ibIt->second; dm.iBase = iBase; dm.iCount = iCount;
        std::memcpy(dm.transform3x4, xform, sizeof(xform));
        dm.mat = mat;
        meshes.push_back(dm);
    }

    // Upload 3D grass detail models once per level
    if (Details)
    {
        const auto& objs = Details->DXR_GetObjects();
        std::vector<std::vector<DXRVertex>> grassVertsStorage(objs.size());
        std::vector<DXRGrassModel> grassModels;
        grassModels.reserve(objs.size());
        for (size_t i = 0; i < objs.size(); ++i)
        {
            const CDetail& d = objs[i];
            DXRGrassModel gm{};
            if (d.vertices && d.indices && d.number_vertices > 0 && d.number_indices >= 3)
            {
                auto& gv = grassVertsStorage[i];
                gv.resize(d.number_vertices);
                for (u32 v = 0; v < d.number_vertices; ++v)
                    gv[v] = {{d.vertices[v].P.x, d.vertices[v].P.y, d.vertices[v].P.z}, {0.f, 1.f, 0.f}, {d.vertices[v].u, d.vertices[v].v}};
                gm.verts = gv.data();
                gm.vertCount = d.number_vertices;
                gm.indices = d.indices;
                gm.indexCount = d.number_indices;
                gm.mat.uvScale = 1.0f;
                gm.mat.flags = DXR_MESH_DETAIL | DXR_MESH_ALPHA_TEST;
                bool skip = false;
                ExtractMaterialFromShader(d.shader._get(), gm.mat, skip);
            }
            grassModels.push_back(gm);
        }
        if (!grassModels.empty())
            CXR_DXR::Get().UploadGrassModels(grassModels.data(), static_cast<u32>(grassModels.size()));
    }

    Msg("* [DXR] Submitting %zu level meshes to xrDXR.dll...", meshes.size());
    CXR_DXR::Get().SubmitLevelMeshes(meshes.data(), static_cast<u32>(meshes.size()));
}

void CRender::Render()
{
    ZoneScoped;

    TracyD3D11Zone(HW.profiler_ctx, "Render");

    auto& dsgraph = get_imm_context();
    auto& cmd_list = dsgraph.cmd_list;

    PIX_EVENT(CRender_Render);

    VERIFY(0 == mapDistort.size());

    Target->BeginTemporalUpscaleInput();
    Target->u_setrt(cmd_list, Target->GetRenderWidth(), Target->GetRenderHeight(), nullptr, nullptr, nullptr, nullptr);
    rmNormal(cmd_list);

    if (ShouldSkipRender())
    {
        Target->ResetTemporalHistory();
        Target->EndTemporalUpscaleInput();
        Target->u_setrt(cmd_list, Device.dwWidth, Device.dwHeight, Target->get_base_rt(), nullptr, nullptr, nullptr);
        rmNormal(cmd_list);
        return;
    }

    if (m_bFirstFrameAfterReset)
    {
        m_bFirstFrameAfterReset = false;
        Target->EndTemporalUpscaleInput();
        Target->u_setrt(cmd_list, Device.dwWidth, Device.dwHeight, Target->get_base_rt(), nullptr, nullptr, nullptr);
        rmNormal(cmd_list);
        return;
    }

    // [StalkerRT] DX12 Path Tracing Entry
    if (m_dxrFrameActive)
    {
        calculate_particles_wait();
        calculate_bones_wait();
        if (update_sectors_awaiter.valid()) update_sectors_awaiter.wait();
        if (light_waiter.valid())           light_waiter.wait();
        if (Details)                        Details->DXR_WaitAsync();

        if (m_dxrLevelDirty && b_loaded)
        {
            SubmitLevelToDXR();
            m_dxrLevelDirty = false;
        }

        DXRFrameParams fp{};
        Fmatrix invVP;
        invVP.invert(Device.mFullTransform);
        std::memcpy(fp.invViewProj, &invVP, sizeof(float) * 16);
        std::memcpy(fp.viewProj, &Device.mFullTransform, sizeof(float) * 16);
        std::memcpy(fp.viewMat,  &Device.mView, sizeof(float) * 16);
        // Use mProjectNear (zNear=0.005m, identical FOV/aspect/far to mProject) for DLSS-RR so ADS HUD weapons
        // at linDepth=0.03..0.10m stay strictly inside [zNear, zFar] (prevents negative clip-Z & ADS jitter!)
        const Fmatrix& projForDlss = (std::fabs(Device.mProjectNear._11) > EPS) ? Device.mProjectNear : Device.mProject;
        std::memcpy(fp.projMat,  &projForDlss, sizeof(float) * 16);

        fp.camPos[0] = Device.vCameraPosition.x; fp.camPos[1] = Device.vCameraPosition.y; fp.camPos[2] = Device.vCameraPosition.z;
        fp.camDir[0] = Device.vCameraDirection.x; fp.camDir[1] = Device.vCameraDirection.y; fp.camDir[2] = Device.vCameraDirection.z;

        fp.sunDir[0] = 0.35f; fp.sunDir[1] = 0.72f; fp.sunDir[2] = 0.59f;
        fp.sunColor[0] = 1.0f; fp.sunColor[1] = 0.96f; fp.sunColor[2] = 0.88f;
        if (Lights.sun_adapted._get())
        {
            if (const light* sun = smart_cast<light*>(Lights.sun_adapted._get()))
            {
                Fvector toSun;
                toSun.invert(sun->direction);
                if (toSun.square_magnitude() > EPS) { toSun.normalize(); fp.sunDir[0] = toSun.x; fp.sunDir[1] = toSun.y; fp.sunDir[2] = toSun.z; }
                fp.sunColor[0] = sun->color.r; fp.sunColor[1] = sun->color.g; fp.sunColor[2] = sun->color.b;
            }
        }

        fp.skyColor[0] = 1.f; fp.skyColor[1] = 1.f; fp.skyColor[2] = 1.f;
        fp.ambientColor[0] = 0.1f; fp.ambientColor[1] = 0.1f; fp.ambientColor[2] = 0.1f;
        fp.hemiColor[0] = 0.6f; fp.hemiColor[1] = 0.6f; fp.hemiColor[2] = 0.6f; fp.hemiColor[3] = 1.0f;
        fp.cloudsColor[0] = 0.f; fp.cloudsColor[1] = 0.f; fp.cloudsColor[2] = 0.f; fp.cloudsColor[3] = 0.f;
        fp.fogColor[0] = 0.5f; fp.fogColor[1] = 0.5f; fp.fogColor[2] = 0.5f;
        fp.fogNear = 10.f; fp.fogFar = 350.f; fp.fogDensity = 0.5f;
        fp.rainDensity = 0.f;
        fp.rainColor[0] = 0.75f; fp.rainColor[1] = 0.80f; fp.rainColor[2] = 0.85f;
        fp.windDir[0] = 0.80f; fp.windDir[1] = 0.60f; fp.windSpeed = 0.30f;
        if (g_pGamePersistent)
        {
            CEnvironment& env = g_pGamePersistent->Environment();
            fp.wetness = env.wetness_factor;
            if (CEnvDescriptorMixer* envdesc = env.CurrentEnv)
            {
                const float ambScale  = (std::max)(0.0f, ps_r2_sun_lumscale_amb);
                const float hemiScale = (std::max)(0.0f, ps_r2_sun_lumscale_hemi);
                fp.skyColor[0] = envdesc->sky_color.x; fp.skyColor[1] = envdesc->sky_color.y; fp.skyColor[2] = envdesc->sky_color.z;
                fp.ambientColor[0] = envdesc->ambient.x * ambScale;
                fp.ambientColor[1] = envdesc->ambient.y * ambScale;
                fp.ambientColor[2] = envdesc->ambient.z * ambScale;
                // True time-of-day / weather sky-irradiance color (hemi_color drives ambient sky darkening in S.T.A.L.K.E.R.!)
                const Fvector4& hc = env.USED_COP_WEATHER ? envdesc->hemi_color_unmodded : envdesc->hemi_color;
                if (hc.x + hc.y + hc.z > 1e-4f)
                {
                    fp.hemiColor[0] = hc.x;
                    fp.hemiColor[1] = hc.y;
                    fp.hemiColor[2] = hc.z;
                }
                else
                {
                    fp.hemiColor[0] = envdesc->sky_color.x;
                    fp.hemiColor[1] = envdesc->sky_color.y;
                    fp.hemiColor[2] = envdesc->sky_color.z;
                }
                fp.hemiColor[3] = (hemiScale > 1e-3f) ? hemiScale : 1.0f;
                fp.cloudsColor[0] = envdesc->clouds_color.x; fp.cloudsColor[1] = envdesc->clouds_color.y;
                fp.cloudsColor[2] = envdesc->clouds_color.z; fp.cloudsColor[3] = envdesc->clouds_color.w;
                fp.skyWeight = envdesc->weight;
                fp.skyRotation = envdesc->sky_rotation;
                fp.fogColor[0] = envdesc->fog_color.x; fp.fogColor[1] = envdesc->fog_color.y; fp.fogColor[2] = envdesc->fog_color.z;
                fp.fogNear = envdesc->fog_near; fp.fogFar = envdesc->fog_far; fp.fogDensity = envdesc->fog_density;
                fp.rainDensity = envdesc->rain_density;
                fp.rainColor[0] = envdesc->rain_color.x; fp.rainColor[1] = envdesc->rain_color.y; fp.rainColor[2] = envdesc->rain_color.z;
                const float windRad = -envdesc->wind_direction + 1.5707963f;
                fp.windDir[0] = std::cosf(windRad);
                fp.windDir[1] = std::sinf(windRad);
                // Combine weather wind_velocity with engine Perlin gust factor (env.wind_strength_factor)
                const float baseVel = std::clamp(envdesc->wind_velocity * 0.001f, 0.0f, 1.0f);
                const float gustMul = 0.65f + 0.70f * std::clamp(env.wind_strength_factor, 0.0f, 1.0f);
                fp.windSpeed = std::clamp(baseVel * gustMul, 0.06f, 1.25f);

                if (auto* mixRen = smart_cast<dxEnvDescriptorMixerRender*>(&*envdesc->m_pDescriptorMixer))
                {
                    // EnsureTexSurface forces lazy-loaded weather skybox & cloud textures to load cleanly!
                    if (mixRen->sky_r_textures.size() > 0 && mixRen->sky_r_textures[0].second._get())
                        fp.skyTex0 = EnsureTexSurface(mixRen->sky_r_textures[0].second._get());
                    if (mixRen->sky_r_textures.size() > 1 && mixRen->sky_r_textures[1].second._get())
                        fp.skyTex1 = EnsureTexSurface(mixRen->sky_r_textures[1].second._get());
                    if (mixRen->clouds_r_textures.size() > 0 && mixRen->clouds_r_textures[0].second._get())
                        fp.cloudsTex0 = EnsureTexSurface(mixRen->clouds_r_textures[0].second._get());
                    if (mixRen->clouds_r_textures.size() > 1 && mixRen->clouds_r_textures[1].second._get())
                        fp.cloudsTex1 = EnsureTexSurface(mixRen->clouds_r_textures[1].second._get());
                }
            }
        }

        // 1. Lights (persistent containers -> 0 heap allocs/frame, sorted by proximity & capped to keep 100 FPS!)
        static std::vector<DXRLightData> dxrLights;
        static std::unordered_set<const light*> seenLights;
        dxrLights.clear();
        seenLights.clear();
        auto pushLight = [&](const light* L) {
            if (!L || !seenLights.insert(L).second || L->flags.type == IRender_Light::DIRECT) return;
            if (L->color.r + L->color.g + L->color.b <= EPS || L->range <= 0.1f) return;
            const float dx = L->position.x - Device.vCameraPosition.x;
            const float dy = L->position.y - Device.vCameraPosition.y;
            const float dz = L->position.z - Device.vCameraPosition.z;
            const float maxKeep = L->range + 125.0f;
            if (dx * dx + dy * dy + dz * dz > maxKeep * maxKeep) return;
            DXRLightData d{};
            d.pos[0] = L->position.x; d.pos[1] = L->position.y; d.pos[2] = L->position.z;
            d.range = L->range;
            d.color[0] = L->color.r; d.color[1] = L->color.g; d.color[2] = L->color.b;
            d.radius = (std::max)(L->virtual_size, 0.05f);
            Fvector dir = L->direction;
            if (dir.square_magnitude() > EPS) dir.normalize(); else dir.set(0.f, -1.f, 0.f);
            d.dir[0] = dir.x; d.dir[1] = dir.y; d.dir[2] = dir.z;
            d.isSpot = (L->flags.type == IRender_Light::SPOT) ? 1u : 0u;
            d.cosHalfCone = d.isSpot ? std::cos(L->cone * 0.5f) : -1.0f;
            d.flags = (L->flags.bShadow ? 1u : 0u) | (L->flags.bHudMode ? 2u : 0u) |
                      (L->flags.bStatic ? 4u : 0u) | (L->flags.bVolumetric ? 8u : 0u);
            dxrLights.push_back(d);
        };
        for (const light* L : Lights.package.v_shadowed) pushLight(L);
        for (const light* L : Lights.package.v_point)    pushLight(L);
        for (const light* L : Lights.package.v_spot)     pushLight(L);
        g_SpatialSpace->q_sphere(lstLights, 0, STYPE_LIGHTSOURCE, Device.vCameraPosition, 125.0f);
        for (ISpatial* sp : lstLights)
        {
            if (!sp || !(sp->spatial.type & STYPE_LIGHTSOURCE)) continue;
            if (const light* L = smart_cast<light*>(sp->dcast_Light()))
                if (L->flags.bActive) pushLight(L);
        }

        LARGE_INTEGER engFreq{}, engT0{}, engT1{}, engT1a{}, engT1b{}, engT2{}, engT3{};
        QueryPerformanceFrequency(&engFreq);
        QueryPerformanceCounter(&engT0);

        // 2. Visible 3D grass instances (persistent vector)
        static std::vector<DXRGrassInstance> grassInsts;
        grassInsts.clear();
        if (Details)
        {
            if (grassInsts.capacity() < 10000) grassInsts.reserve(10000);
            Details->DXR_ForEachVisibleInstance([&](u32 modelIdx, const Fmatrix& M, float scale) {
                if (grassInsts.size() >= 10000) return;
                DXRGrassInstance gi{};
                gi.modelIdx = modelIdx;
                PackMatrix3x4(M, scale, gi.transform3x4);
                grassInsts.push_back(gi);
            });
        }
        QueryPerformanceCounter(&engT1);

        // 3. Skinned NPCs, mutants & dynamic objects (smart culling: 20m full 360 deg + 20..85m front hemisphere!)
        static std::vector<DXRVertex> dynVerts;
        static std::vector<uint16_t> dynIndices;
        static std::vector<DXRDynamicMesh> dynMeshes;
        static std::vector<DXRSkinJob> skinJobs;
        static std::vector<Fmatrix> bonePool;
        static std::vector<IRenderable*> dynList;
        dynVerts.clear();
        dynIndices.clear();
        dynMeshes.clear();
        skinJobs.clear();
        bonePool.clear();
        dynList.clear();
        g_dxrBonesCalcSet.clear();
        if (dynVerts.capacity() < 131072)   dynVerts.reserve(131072);
        if (dynIndices.capacity() < 262144) dynIndices.reserve(262144);
        if (bonePool.capacity() < 4096)     bonePool.reserve(4096);

        // 3. First-person HUD hands & active weapon FIRST (offset 0 -> can NEVER be truncated in dense scenes!)
        if (g_pGameLevel && g_hud)
        {
            m_dxrHudItems.clear();
            m_dxrCaptureHud = true;
            g_hud->Render_MAIN(cmd_list.context_id);
            m_dxrCaptureHud = false;

            Fmatrix invMainView;
            invMainView.invert(Device.mView);
            for (const auto& hi : m_dxrHudItems)
                CollectVisualToDXR(hi.visual, hi.xform, true, reinterpret_cast<uintptr_t>(hi.root), invMainView, dynVerts, dynIndices, dynMeshes, skinJobs, bonePool);
        }

        // 3b. Full first-person player body + held 3rd-person weapon (hidden from primary rays via DXR_MESH_ACTOR_SHADOW, casts real 3D shadows & reflects!)
        CObject* viewEnt = g_pGameLevel ? g_pGameLevel->CurrentViewEntity() : nullptr;
        IRenderable* viewRend = viewEnt ? viewEnt->dcast_Renderable() : nullptr;
        const Fvector& camPos = Device.vCameraPosition;
        const Fvector& camDir = Device.vCameraDirection;
        if (viewRend && viewRend->renderable.visual)
        {
            const Fvector& aPos = viewRend->renderable.xform.c;
            const float adx = camPos.x - aPos.x, ady = camPos.y - aPos.y, adz = camPos.z - aPos.z;
            const bool isFirstPerson = (adx * adx + adz * adz < 0.75f * 0.75f) && (std::fabs(ady) < 2.25f);

            IKinematics* akin = nullptr;
            if (auto* avis = smart_cast<dxRender_Visual*>(viewRend->renderable.visual))
            {
                akin = avis->dcast_PKinematics();
                if (akin)
                    EnsureBonesUpdatedDXR(akin, true, true, 0.0f);
            }

            // Compute exact head-bone-to-camera horizontal alignment BEFORE skinning so actor body + held weapon
            // stay locked under the camera with 100% synced Motion Vectors (no opposite-direction shadow swing!)
            Fvector actorAlignXZ{0.f, 0.f, 0.f};
            if (isFirstPerson && akin)
            {
                u16 headBid = akin->LL_BoneID("bip01_head");
                if (headBid == BI_NONE) headBid = akin->LL_BoneID("bip01_neck");
                if (headBid == BI_NONE) headBid = akin->LL_BoneID("bip01_spine2");
                if (headBid != BI_NONE)
                {
                    Fmatrix headW;
                    headW.mul_43(viewRend->renderable.xform, akin->LL_GetBoneInstance(headBid).mTransform);
                    float dx = camPos.x - headW.c.x;
                    float dz = camPos.z - headW.c.z;
                    const float dLen = std::hypot(dx, dz);
                    if (dLen > 0.42f) { const float s = 0.42f / dLen; dx *= s; dz *= s; }
                    actorAlignXZ.set(dx, 0.f, dz);
                }
            }

            m_dxrHudItems.clear();
            m_dxrCaptureHud = true;
            viewRend->renderable_Render(cmd_list.context_id, viewRend);
            m_dxrCaptureHud = false;

            const size_t actorMeshStart = dynMeshes.size();
            const uint64_t actorKey = reinterpret_cast<uintptr_t>(viewRend) ^ 0x4143544F52534844ULL;
            for (const auto& ai : m_dxrHudItems)
            {
                if (ai.visual)
                    if (auto* subKin = ai.visual->dcast_PKinematics())
                        EnsureBonesUpdatedDXR(subKin, true, true, 0.0f);
                Fmatrix alignedXf = ai.xform;
                if (isFirstPerson)
                {
                    alignedXf.c.x += actorAlignXZ.x;
                    alignedXf.c.z += actorAlignXZ.z;
                }
                CollectVisualToDXR(ai.visual, alignedXf, false, actorKey ^ (reinterpret_cast<uintptr_t>(ai.root) * 0x517CC1B727220A95ULL), Fidentity, dynVerts, dynIndices, dynMeshes, skinJobs, bonePool);
            }

            if (isFirstPerson)
            {
                for (size_t mi = actorMeshStart; mi < dynMeshes.size(); ++mi)
                    if ((dynMeshes[mi].mat.flags & (DXR_MESH_PARTICLE | DXR_MESH_PARTICLE_ALPHA)) == 0u)
                        dynMeshes[mi].mat.flags |= DXR_MESH_ACTOR_SHADOW;
            }
        }

        // 4. Dynamic NPCs, weapons, props & 100% COMPLETE active particle set (spatial query + ps_active!)
        static std::unordered_set<IRenderable*> seenDynRend;
        seenDynRend.clear();

        g_SpatialSpace->q_sphere(lstRenderables, 0, STYPE_RENDERABLE | STYPE_PARTICLE, camPos, 85.0f);
        for (ISpatial* sp : lstRenderables)
        {
            if (!sp || !(sp->spatial.type & (STYPE_RENDERABLE | STYPE_PARTICLE))) continue;
            IRenderable* rend = sp->dcast_Renderable();
            if (!rend || rend == viewRend || !rend->renderable.visual) continue;

            const bool isPart = (sp->spatial.type & STYPE_PARTICLE) != 0;
            Fvector toObj;
            toObj.sub(sp->spatial.sphere.P, camPos);
            const float distSq = toObj.square_magnitude();
            if (isPart)
            {
                if (distSq > 80.0f * 80.0f) continue;
                if (distSq > 18.0f * 18.0f && (toObj.dotproduct(camDir) + (sp->spatial.sphere.R + 5.0f) < 0.0f))
                    continue;
            }
            else if (distSq > 20.0f * 20.0f)
            {
                // Beyond 20m: cull objects strictly behind the camera (keeps generous +4m margin for side shadows/reflections)
                if (toObj.dotproduct(camDir) + (sp->spatial.sphere.R + 4.0f) < 0.0f)
                    continue;
            }
            if (seenDynRend.insert(rend).second)
                dynList.push_back(rend);
        }

        // Direct sweep of g_pGamePersistent->ps_active guarantees brand-new anomaly explosions, blowouts,
        // sparks & blast waves are ALWAYS captured from frame 0 even before spatial sphere updates!
        if (g_pGamePersistent)
        {
            for (CPS_Instance* psi : g_pGamePersistent->ps_active)
            {
                if (!psi || !psi->renderable.visual) continue;
                IRenderable* rend = psi->dcast_Renderable();
                if (!rend || rend == viewRend || !seenDynRend.insert(rend).second) continue;

                Fvector wp = psi->spatial.sphere.P;
                float rad  = psi->spatial.sphere.R;
                if (wp.square_magnitude() < 1e-4f)
                {
                    const auto& vs = psi->renderable.visual->getVisData().sphere;
                    psi->renderable.xform.transform_tiny(wp, vs.P);
                    rad = vs.R;
                }
                if (wp.square_magnitude() > 1e-4f)
                {
                    Fvector toObj;
                    toObj.sub(wp, camPos);
                    const float dSq = toObj.square_magnitude();
                    if (dSq > 80.0f * 80.0f)
                        continue;
                    if (dSq > 18.0f * 18.0f && (toObj.dotproduct(camDir) + (rad + 5.0f) < 0.0f))
                        continue;
                }
                dynList.push_back(rend);
            }
        }

        // Sort nearest dynamic objects & anomaly effects first for optimal cache & zero near-field truncation
        std::sort(dynList.begin(), dynList.end(), [&camPos](const IRenderable* a, const IRenderable* b) {
            return a->renderable.xform.c.distance_to_sqr(camPos) < b->renderable.xform.c.distance_to_sqr(camPos);
        });

        m_dxrHudItems.clear();
        m_dxrCaptureHud = true;
        static std::vector<uint64_t> dynItemOwners;
        dynItemOwners.clear();
        if (dynItemOwners.capacity() < 1024) dynItemOwners.reserve(1024);
        for (IRenderable* rend : dynList)
        {
            const float dSq = rend->renderable.xform.c.distance_to_sqr(camPos);
            if (auto* vis = smart_cast<dxRender_Visual*>(rend->renderable.visual))
                if (auto* kin = vis->dcast_PKinematics())
                    EnsureBonesUpdatedDXR(kin, vis->Type == MT_SKELETON_ANIM, false, dSq);
            const size_t beforeCnt = m_dxrHudItems.size();
            rend->renderable_Render(cmd_list.context_id, rend);
            const uint64_t rKey = reinterpret_cast<uintptr_t>(rend);
            for (size_t k = beforeCnt; k < m_dxrHudItems.size(); ++k)
                dynItemOwners.push_back(rKey);
        }
        m_dxrCaptureHud = false;
        QueryPerformanceCounter(&engT1a);

        static std::vector<DXRLightData> partLights;
        partLights.clear();
        for (size_t i = 0; i < m_dxrHudItems.size(); ++i)
        {
            const auto& di = m_dxrHudItems[i];
            const uint64_t ownerKey = (i < dynItemOwners.size() ? dynItemOwners[i] : 0ULL)
                                    ^ (reinterpret_cast<uintptr_t>(di.root) * 0x517CC1B727220A95ULL);
            CollectVisualToDXR(di.visual, di.xform, false, ownerKey, Fidentity, dynVerts, dynIndices, dynMeshes, skinJobs, bonePool, &partLights);
        }
        QueryPerformanceCounter(&engT1b);

        // Merge synthesized glowing anomaly lights (Electra, Zharka, Fruit Punch) without duplicating engine PLs!
        const size_t baseEngineLightCnt = dxrLights.size();
        for (const auto& pl : partLights)
        {
            bool dup = false;
            for (size_t li = 0; li < baseEngineLightCnt; ++li)
            {
                const auto& ex = dxrLights[li];
                const float dx = ex.pos[0] - pl.pos[0], dy = ex.pos[1] - pl.pos[1], dz = ex.pos[2] - pl.pos[2];
                if (dx * dx + dy * dy + dz * dz < 1.35f * 1.35f) { dup = true; break; }
            }
            if (!dup)
                dxrLights.push_back(pl);
        }
        if (dxrLights.size() > 1)
        {
            const Fvector cp = Device.vCameraPosition;
            const Fvector cd = Device.vCameraDirection;
            std::sort(dxrLights.begin(), dxrLights.end(), [&](const DXRLightData& a, const DXRLightData& b) {
                const bool aHud = (a.flags & 2u) != 0u;
                const bool bHud = (b.flags & 2u) != 0u;
                if (aHud != bHud) return aHud;
                auto scoreLight = [&](const DXRLightData& L) -> float {
                    const float dx = L.pos[0] - cp.x, dy = L.pos[1] - cp.y, dz = L.pos[2] - cp.z;
                    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                    float score = dist - L.range;
                    if (dist > L.range + 10.0f)
                    {
                        const float dotF = (dx * cd.x + dy * cd.y + dz * cd.z) / (dist + 1e-4f);
                        if (dotF < -0.15f) score += 45.0f;
                    }
                    return score;
                };
                return scoreLight(a) < scoreLight(b);
            });
            if (dxrLights.size() > 96) dxrLights.resize(96);
        }

        // 4b. Active runtime Wallmarks (bullet holes, fresh blood splatters, grenade scorch marks)
        if (Wallmarks)
        {
            struct WmEmitCtx
            {
                std::vector<DXRVertex>*      verts;
                std::vector<uint16_t>*       indices;
                std::vector<DXRDynamicMesh>* meshes;
                uint64_t                     seq;
            };
            WmEmitCtx wctx{ &dynVerts, &dynIndices, &dynMeshes, 0ULL };
            auto emitWm = [](Shader* sh, const FVF::LIT* srcV, u32 vCount, void* user) {
                auto* ctx = static_cast<WmEmitCtx*>(user);
                if (!sh || !srcV || vCount < 3 || (vCount % 3) != 0) return;
                DXRMaterialTex mat{};
                mat.uvScale = 1.0f;
                mat.flags   = DXR_MESH_DYNAMIC | DXR_MESH_TRANSPARENT;
                bool skip = false;
                ExtractMaterialCached(sh, mat, skip);
                if (skip || !mat.albedoTex) return;
                mat.flags |= DXR_MESH_DYNAMIC | DXR_MESH_TRANSPARENT;

                const u32 nClamped = (std::min)(vCount, 60000u) / 3u * 3u;
                const uint32_t vStart = static_cast<uint32_t>(ctx->verts->size());
                const uint32_t iStart = static_cast<uint32_t>(ctx->indices->size());
                ctx->verts->reserve(vStart + nClamped);
                ctx->indices->reserve(iStart + nClamped);

                for (u32 t = 0; t < nClamped; t += 3u)
                {
                    const Fvector& p0 = srcV[t + 0u].p;
                    const Fvector& p1 = srcV[t + 1u].p;
                    const Fvector& p2 = srcV[t + 2u].p;
                    Fvector e1, e2, fn;
                    e1.sub(p1, p0); e2.sub(p2, p0);
                    fn.crossproduct(e1, e2);
                    const float l2 = fn.square_magnitude();
                    if (l2 > 1e-10f) fn.mul(1.0f / std::sqrt(l2));
                    else             fn.set(0.f, 1.f, 0.f);
                    // Tiny +2.5mm normal lift guarantees wallmark lies cleanly in front of wall in primary RayQuery
                    for (u32 k = 0; k < 3u; ++k)
                    {
                        const FVF::LIT& sv = srcV[t + k];
                        ctx->verts->push_back({
                            { sv.p.x + fn.x * 0.0025f, sv.p.y + fn.y * 0.0025f, sv.p.z + fn.z * 0.0025f },
                            { fn.x, fn.y, fn.z },
                            { sv.t.x, sv.t.y }
                        });
                        ctx->indices->push_back(static_cast<uint16_t>(t + k));
                    }
                }

                DXRDynamicMesh dm{};
                dm.meshKey = 0x57414C4C4D41524BULL ^ (++ctx->seq * 0x9E3779B97F4A7C15ULL);
                dm.vOffset = vStart;
                dm.vCount  = nClamped;
                dm.iOffset = iStart;
                dm.iCount  = nClamped;
                dm.mat     = mat;
                ctx->meshes->push_back(dm);
            };
            Wallmarks->DXR_CollectStaticWallmarks(emitWm, &wctx, 55.0f);
        }

        // 4c. Native DXR 3D Bullet Tracers (100% world-space trajectory & exact depth occlusion against walls/terrain!)
        if (!m_dxrTracers.empty())
        {
            ID3D11Resource* tracerTex = nullptr;
            if (m_dxrTracers[0].texName.c_str() && *m_dxrTracers[0].texName.c_str())
                tracerTex = FindLoadedTex(m_dxrTracers[0].texName.c_str());
            if (!tracerTex)
                tracerTex = FindLoadedTex("fx\\fx_tracer");

            if (tracerTex)
            {
                const uint32_t vStart = static_cast<uint32_t>(dynVerts.size());
                const uint32_t iStart = static_cast<uint32_t>(dynIndices.size());
                uint32_t quadCount = 0;

                const Fvector& camTop   = Device.vCameraTop;
                const Fvector& camRight = Device.vCameraRight;

                auto pushTracerQuad = [&](const Fvector& pD, const Fvector& pA, const Fvector& pC, const Fvector& pB,
                                          float u0, float v0, float u1, float v1, u32 color) {
                    const float cR = std::clamp(static_cast<float>(color_get_R(color)) / 255.0f, 0.0f, 1.0f);
                    const float cG = std::clamp(static_cast<float>(color_get_G(color)) / 255.0f, 0.0f, 1.0f);
                    const float cB = std::clamp(static_cast<float>(color_get_B(color)) / 255.0f, 0.0f, 1.0f);
                    const float packedBA = 256.0f + std::floor(cB * 255.0f + 0.5f) + 0.995f;
                    const u16 baseV = static_cast<u16>(quadCount * 4u);
                    dynVerts.push_back({ { pD.x, pD.y, pD.z }, { cR, cG, packedBA }, { u0, v1 } });
                    dynVerts.push_back({ { pA.x, pA.y, pA.z }, { cR, cG, packedBA }, { u0, v0 } });
                    dynVerts.push_back({ { pC.x, pC.y, pC.z }, { cR, cG, packedBA }, { u1, v1 } });
                    dynVerts.push_back({ { pB.x, pB.y, pB.z }, { cR, cG, packedBA }, { u1, v0 } });
                    dynIndices.push_back(baseV + 0); dynIndices.push_back(baseV + 1); dynIndices.push_back(baseV + 2);
                    dynIndices.push_back(baseV + 2); dynIndices.push_back(baseV + 1); dynIndices.push_back(baseV + 3);
                    ++quadCount;
                };

                for (const auto& tr : m_dxrTracers)
                {
                    if (quadCount + 2u > 4096u) break;
                    const float hw = tr.width * 0.5f;
                    const float hl = tr.length * 0.5f;

                    // 1) Head glow circle at bullet tip (tr.pos)
                    {
                        Fvector Vr, Vt;
                        Vr.mul(camRight, hw);
                        Vt.mul(camTop,   hw);
                        Fvector a, b, c, d;
                        a.sub(Vt, Vr); a.add(tr.pos);
                        b.add(Vt, Vr); b.add(tr.pos);
                        c.sub(Vr, Vt); c.add(tr.pos);
                        d.sub(tr.pos, Vt); d.sub(Vr);
                        pushTracerQuad(d, a, c, b, 32.0f / 64.0f, 0.0f, 1.0f, 32.0f / 512.0f, tr.color);
                    }

                    // 2) Elongated streak quad along tr.dir facing camera ray (never collapses when firing straight ahead!)
                    {
                        Fvector toCam;
                        toCam.sub(camPos, tr.center);
                        Fvector R;
                        R.crossproduct(tr.dir, toCam);
                        if (R.square_magnitude() > 1e-6f) R.normalize();
                        else                              R = camRight;

                        Fvector Vr, Vt;
                        Vr.mul(R,      hw);
                        Vt.mul(tr.dir, hl);
                        Fvector a, b, c, d;
                        a.sub(Vt, Vr); a.add(tr.center);
                        b.add(Vt, Vr); b.add(tr.center);
                        c.sub(Vr, Vt); c.add(tr.center);
                        d.sub(tr.center, Vt); d.sub(Vr);
                        pushTracerQuad(d, a, c, b, 0.0f, 1.0f, 16.0f / 64.0f, 0.0f, tr.color);
                    }
                }

                if (quadCount > 0)
                {
                    DXRDynamicMesh dm{};
                    dm.meshKey         = 0x54524143455253ULL;
                    dm.vOffset         = vStart;
                    dm.vCount          = quadCount * 4u;
                    dm.iOffset         = iStart;
                    dm.iCount          = quadCount * 6u;
                    dm.mat.albedoTex   = tracerTex;
                    dm.mat.uvScale     = 0.0f; // pure additive RGB (effects\bullet_tracer)
                    dm.mat.detailScale = 1.0f;
                    dm.mat.flags       = DXR_MESH_DYNAMIC | DXR_MESH_PARTICLE | DXR_MESH_EMISSIVE;
                    dynMeshes.push_back(dm);
                }
            }
            m_dxrTracers.clear();
        }
        QueryPerformanceCounter(&engT2);

        // 5. Multithreaded CPU skinning across TTAPI worker pool (zero locks, non-overlapping slices of dynVerts!)
        if (!skinJobs.empty())
        {
            const size_t nJobs = skinJobs.size();
            const Fmatrix* bonesPtr = bonePool.data();
            DXRVertex* vertsPtr = dynVerts.data();
            if (nJobs >= 4 && TTAPI)
            {
                constexpr size_t kWorkers = 4;
                size_t ranges[kWorkers + 1]{};
                ranges[0] = 0;
                ranges[kWorkers] = nJobs;
                uint64_t totalV = 0;
                for (const auto& j : skinJobs) totalV += j.vCount;
                uint64_t acc = 0;
                size_t split = 1;
                for (size_t i = 0; i < nJobs && split < kWorkers; ++i)
                {
                    acc += skinJobs[i].vCount;
                    while (split < kWorkers && acc * kWorkers >= totalV * split)
                        ranges[split++] = i + 1;
                }
                while (split < kWorkers) ranges[split++] = nJobs;

                auto runRange = [&](size_t a, size_t b) {
                    for (size_t i = a; i < b; ++i)
                        RunSkinJob(skinJobs[i], bonesPtr, vertsPtr);
                };

                std::future<void> futs[kWorkers - 1];
                for (size_t w = 1; w < kWorkers; ++w)
                {
                    const size_t a = ranges[w], b = ranges[w + 1];
                    if (a < b)
                        futs[w - 1] = TTAPI->submit([&, a, b] { runRange(a, b); });
                }
                runRange(ranges[0], ranges[1]);
                for (size_t w = 1; w < kWorkers; ++w)
                    if (futs[w - 1].valid()) futs[w - 1].wait();
            }
            else
            {
                for (const auto& j : skinJobs)
                    RunSkinJob(j, bonesPtr, vertsPtr);
            }
        }
        QueryPerformanceCounter(&engT3);

        // Rolling 120-frame engine CPU breakdown log
        {
            static double sGrass = 0.0, sCollect = 0.0, sRend = 0.0, sVis = 0.0, sWm = 0.0, sSkin = 0.0;
            static uint32_t sCnt = 0;
            const double invF = (engFreq.QuadPart > 0) ? (1000.0 / static_cast<double>(engFreq.QuadPart)) : 0.0;
            sGrass   += static_cast<double>(engT1.QuadPart  - engT0.QuadPart)  * invF;
            sRend    += static_cast<double>(engT1a.QuadPart - engT1.QuadPart)  * invF;
            sVis     += static_cast<double>(engT1b.QuadPart - engT1a.QuadPart) * invF;
            sWm      += static_cast<double>(engT2.QuadPart  - engT1b.QuadPart) * invF;
            sCollect += static_cast<double>(engT2.QuadPart  - engT1.QuadPart)  * invF;
            sSkin    += static_cast<double>(engT3.QuadPart  - engT2.QuadPart)  * invF;
            if (++sCnt >= 120u)
            {
                const double inv = 1.0 / static_cast<double>(sCnt);
                Msg("* [DXR][EngineCPU] Grass=%.2fms Collect=%.2fms (Rend=%.2f Vis=%.2f Wm=%.2f) Skin=%.2fms (verts=%zu meshes=%zu grass=%zu)",
                    sGrass * inv, sCollect * inv, sRend * inv, sVis * inv, sWm * inv, sSkin * inv, dynVerts.size(), dynMeshes.size(), grassInsts.size());
                sGrass = sCollect = sRend = sVis = sWm = sSkin = 0.0;
                sCnt = 0;
            }
        }

        fp.lights             = dxrLights.empty()  ? nullptr : dxrLights.data();
        fp.lightCount         = static_cast<u32>(dxrLights.size());
        fp.fogVolumes         = g_dxrFogVolumes.empty() ? nullptr : g_dxrFogVolumes.data();
        fp.fogVolumeCount     = static_cast<u32>(g_dxrFogVolumes.size());
        fp.grassInstances     = grassInsts.empty() ? nullptr : grassInsts.data();
        fp.grassInstanceCount = static_cast<u32>(grassInsts.size());
        fp.dynVertices        = dynVerts.empty()   ? nullptr : dynVerts.data();
        fp.dynVertexCount     = static_cast<u32>(dynVerts.size());
        fp.dynIndices         = dynIndices.empty() ? nullptr : dynIndices.data();
        fp.dynIndexCount      = static_cast<u32>(dynIndices.size());
        fp.dynMeshes          = dynMeshes.empty()  ? nullptr : dynMeshes.data();
        fp.dynMeshCount       = static_cast<u32>(dynMeshes.size());
        fp.timeSec            = Device.fTimeGlobal;
        fp.frameIndex         = Device.dwFrame;
        fp.exposure           = ps_r_dxr_exposure;
        fp.contrast           = ps_r_dxr_contrast;
        fp.saturation         = ps_r_dxr_saturation;
        fp.bumpStrength       = ps_r_dxr_bump_strength;
        fp.toe                = ps_r_dxr_toe;
        fp.shoulder           = ps_r_dxr_shoulder;
        fp.tonemapMode        = static_cast<u32>(std::clamp(ps_r_dxr_tonemap, 0, 2));
        fp.giSamples          = static_cast<u32>(std::clamp(ps_r_dxr_gi_samples, 1, 4));
        fp.maxBounces         = static_cast<u32>(std::clamp(ps_r_dxr_bounces, 2, 6));
        fp.dstRTV             = Target->get_base_rt();

        // OGSR Post-Process (Radiation, Damage, Controller, Blowout, Classic NVG via SPPInfo)
        fp.ppDuality[0]   = Target->param_duality_h;
        fp.ppDuality[1]   = Target->param_duality_v;
        fp.ppNoise[0]     = Target->param_noise;
        fp.ppNoise[1]     = Target->param_noise_scale;
        fp.ppNoise[2]     = Target->param_noise_fps;
        fp.ppGray         = Target->param_gray;
        fp.ppBlur         = Target->param_blur;
        fp.ppColorBase[0] = static_cast<float>(color_get_R(Target->param_color_base)) / 255.0f;
        fp.ppColorBase[1] = static_cast<float>(color_get_G(Target->param_color_base)) / 255.0f;
        fp.ppColorBase[2] = static_cast<float>(color_get_B(Target->param_color_base)) / 255.0f;
        fp.ppColorGray[0] = static_cast<float>(color_get_R(Target->param_color_gray)) / 255.0f;
        fp.ppColorGray[1] = static_cast<float>(color_get_G(Target->param_color_gray)) / 255.0f;
        fp.ppColorGray[2] = static_cast<float>(color_get_B(Target->param_color_gray)) / 255.0f;
        fp.ppColorAdd[0]  = Target->param_color_add.x;
        fp.ppColorAdd[1]  = Target->param_color_add.y;
        fp.ppColorAdd[2]  = Target->param_color_add.z;

        // OGSR Beef's Shader NVG (ps_pnv_*)
        {
            extern int ps_pnv_mode;
            extern float ps_pnv_noise, ps_pnv_scanlines, ps_pnv_scintillation, ps_pnv_radius;
            extern float ps_pnv_params_2, ps_pnv_params_3, ps_pnv_params_1_2, ps_pnv_params_4_2;
            fp.pnvMode       = static_cast<uint32_t>(std::clamp(ps_pnv_mode, 0, 3));
            fp.pnvParams0[0] = ps_pnv_radius;
            fp.pnvParams0[1] = ps_pnv_params_1_2; // num tubes (1, 2, 4)
            fp.pnvParams0[2] = ps_pnv_params_2;   // gain
            fp.pnvParams0[3] = ps_pnv_params_3;   // vignette
            fp.pnvParams1[0] = ps_pnv_noise;
            fp.pnvParams1[1] = ps_pnv_scanlines;
            fp.pnvParams1[2] = ps_pnv_scintillation;
            fp.pnvParams1[3] = ps_pnv_params_4_2; // color mode (green / white / blue)
        }

        // OGSR ADS Zoom Factor [0..1] & Engine DoF
        const Fvector4& hudP = shader_exports.get_hud_params();
        const Fvector4& dofP = shader_exports.get_dof_params();
        fp.hudZoomFactor = std::clamp(hudP.x, 0.0f, 1.0f);
        fp.engineDof[0]  = dofP.x;
        fp.engineDof[1]  = dofP.y;
        fp.engineDof[2]  = dofP.z;
        fp.engineDof[3]  = dofP.w;

        Target->EndTemporalUpscaleInput();
        Target->u_setrt(cmd_list, Device.dwWidth, Device.dwHeight, Target->get_base_rt(), nullptr, nullptr, nullptr);
        rmNormal(cmd_list);

        if (CXR_DXR::Get().RenderFrame(cmd_list, fp))
            return;
    }

    constexpr float temporalCameraCutDistance = 5.f;
    constexpr float temporalCameraCutDirectionDot = 0.25f;
    if (Device.vCameraPosition.distance_to_sqr(Device.vCameraPositionSaved) > _sqr(temporalCameraCutDistance) ||
        Device.vCameraDirection.dotproduct(Device.vCameraDirectionSaved) < temporalCameraCutDirectionDot)
    {
        Target->ResetTemporalHistory();
    }

    if (ps_r_pp_aa_mode == DLSS || ps_r_pp_aa_mode == FSR3 || ps_r_pp_aa_mode == TAA || ps_r2_ls_flags.test(R2FLAG_DBG_TAA_JITTER_ENABLE))
    {
        const u32 renderWidth = Target->GetRenderWidth();
        const u32 renderHeight = Target->GetRenderHeight();
        auto jitterPhaseCount = ffxFsr3UpscalerGetJitterPhaseCount(static_cast<int32_t>(renderWidth), static_cast<int32_t>(Target->GetDisplayWidth()));
        ffxFsr3UpscalerGetJitterOffset(&ps_r_taa_jitter_full.x, &ps_r_taa_jitter_full.y, Device.dwFrame, jitterPhaseCount);

        ps_r_taa_jitter.x = 2.0f * ps_r_taa_jitter_full.x / renderWidth;
        ps_r_taa_jitter.y = -2.0f * ps_r_taa_jitter_full.y / renderHeight;
        ps_r_taa_jitter.z = static_cast<float>(Device.dwFrame % jitterPhaseCount) / static_cast<float>(jitterPhaseCount) + EPS;
    }
    else
    {
        ps_r_taa_jitter.set(0.f, 0.f, -1.f);
        ps_r_taa_jitter_full.set(0.f, 0.f);
    }

    {
        PIX_EVENT(SKY_RENDER);

        cmd_list.ClearZB(Target->get_base_zb(), 1.0f, 0);

        const Fcolor color{}; // black

        cmd_list.ClearRT(Target->rt_Generic_0->pRT, color);
        cmd_list.ClearRT(Target->rt_Velocity->pRT, color);

        Target->u_setrt(cmd_list, Target->rt_Generic_0, Target->rt_Velocity, nullptr, nullptr, Target->rt_Base_Depth->pZRT[cmd_list.context_id]);

        cmd_list.set_CullMode(CULL_NONE);
        cmd_list.set_Stencil(FALSE);

        g_pGamePersistent->Environment().RenderSky(cmd_list);
    }

    const Fcolor& sun_color = smart_cast<light*>(Lights.sun_adapted._get())->color;
    const BOOL bSUN = ps_r2_ls_flags.test(R2FLAG_SUN) && (u_diffuse2s(sun_color.r, sun_color.g, sun_color.b) > EPS);

    cmd_list.set_xform_world(Fidentity);
    cmd_list.set_xform_world_old(Fidentity);

    // Main calc start
    // r_main.sync();
    // Main calc end

      // Before every pass that bends grass or bushes: the shadow passes on deferred contexts run after this one (render_PLAN_bend_map.md 2.3)
    Target->phase_benders_map(cmd_list);

    Target->phase_scene_prepare();

    {
        PIX_EVENT(DEFER_PART0_SPLIT);

        r_main.ensure_calculate_static();
        r_main.wait_static();

        r_main.calculate_dynamic();

        Target->phase_scene_begin(cmd_list);
        dsgraph.r_dsgraph_render_graph_static(0);

        r_main.wait_dynamic();

        dsgraph.r_dsgraph_render_graph_dynamic(0);
    }

    // wait light export
    light_waiter.wait();

    const light_Package& LP_normal = Lights.package;

    {
        PIX_EVENT(DEFER_TEST_LIGHT_VIS);

        //******* Occlusion testing of volume-limited light-sources
        Target->phase_occq(cmd_list);

        // stats
        stats.l_shadowed = LP_normal.v_shadowed.size();
        stats.l_unshadowed = LP_normal.v_point.size() + LP_normal.v_spot.size();
        stats.l_total = stats.l_shadowed + stats.l_unshadowed;

        // perform tests
        LP_normal.vis_prepare(cmd_list);
    }

    auto copy_scene_depth = [&](const ref_rt& dest) {
        HW.get_context(cmd_list.context_id)->CopyResource(dest->pSurface, Target->rt_Base_Depth->pSurface);
    };

    //******* Main render :: PART-1 (second)
    {
        PIX_EVENT(DEFER_PART1_SPLIT);

        // level
        Target->phase_scene_begin(cmd_list);

        r_main.wait_lods();
        dsgraph.r_dsgraph_render_lods();

        if (Details)
            Details->Render(cmd_list);

        // Snapshot scene depth without HUD for 3D-scope z-write.
        if (!dsgraph.mapScopeHUD.empty())
        {
            PIX_EVENT(copy_zbuffer_scope);
            copy_scene_depth(Target->rt_tempzb);
        }

        dsgraph.r_dsgraph_render_hud();

        // Snapshot scene+HUD depth for DOF. Same enable check as phase_dof.
        const auto& dof_params = shader_exports.get_dof_params();
        if (!(fis_zero(dof_params.x) && fis_zero(dof_params.y) && fis_zero(dof_params.z) && fis_zero(dof_params.w)))
        {
            PIX_EVENT(copy_zbuffer_scope_depth);
            copy_scene_depth(Target->rt_tempzb_dof);
        }

        dsgraph.r_dsgraph_render_hud_scope_depth();
    }

    {
        PIX_EVENT(copy_zbuffer);
        copy_scene_depth(Target->rt_zbuffer);
    }

    // Wall marks
    if (Wallmarks)
    {
        PIX_EVENT(DEFER_WALLMARKS);

        Target->phase_wallmarks(cmd_list);
        Wallmarks->Render(); // wallmarks has priority as normal geometry
    }

    {
        //	TODO: DX10: Implement DX10 rain.
        PIX_EVENT(DEFER_RAIN);
        r_rain.sync();
    }

    // Directional light - fucking sun
    if (bSUN)
    {
        PIX_EVENT(DEFER_SUN);
        stats.l_visible++;
        {
            r_sun.sync();
        }
        Target->accum_direct_blend(cmd_list);
    }

    {
        PIX_EVENT(DEFER_SELF_ILLUM);
        Target->phase_accumulator(cmd_list);

        // Render emissive geometry, stencil - write 0x0 at pixel pos
        cmd_list.set_xform_project(Device.mProject);
        cmd_list.set_xform_view(Device.mView);

        // Stencil - write 0x1 at pixel pos -
        cmd_list.set_Stencil(TRUE, D3DCMP_ALWAYS, 0x01, 0xff, 0xff, D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE, D3DSTENCILOP_KEEP);

        cmd_list.set_CullMode(CULL_CCW);
        cmd_list.set_ColorWriteEnable();

        if (ps_r2_ls_flags.test(R2FLAG_SSFX_BLOOM))
        {
            dsgraph.r_dsgraph_render_emissive(false);

            // Render Emissive on `rt_ssfx_bloom_emissive`
            cmd_list.ClearRT(Target->rt_ssfx_bloom_emissive->pRT, {}); // black
            Target->u_setrt(cmd_list, Target->rt_ssfx_bloom_emissive, nullptr, nullptr, nullptr, Target->rt_Base_Depth->pZRT[cmd_list.context_id]);
            dsgraph.r_dsgraph_render_emissive(true);
        }
        else
        {
            dsgraph.r_dsgraph_render_emissive(true);
        }
    }

    // Update incremental shadowmap-visibility solver
    if (!Lights_LastFrame.empty() && !ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_SMAPVIS))
    {
        ZoneScopedN("Lights_LastFrame/flushoccq");

        PIX_EVENT(DEFER_FLUSH_OCCLUSION);
        for (auto* it : Lights_LastFrame)
        {
            if (nullptr == it)
                continue;

#pragma todo("SIMP: словил тут какой то краш разок на загрузке, надо иметь ввиду если я снова решу включить smapvis")
            for (auto& svi : it->svis)
                svi.flush();
        }

        // Keep the lights whose query is not ready yet, so it is polled every frame even if the light is not visible: a query nobody polls for 100 frames
        // is freed by R_occlusion::cleanup_lost, and the light would lose that test (a stale handle reads as "not available")
        std::erase_if(Lights_LastFrame, [](light* L) {
            if (!L)
                return true;
            if (std::ranges::any_of(L->svis, [](const smapvis& svi) { return svi.waiting(); }))
                return false;
            L->in_last_frame = false;
            return true;
        });
    }

    // Lighting
    {
        PIX_EVENT(DEFER_LIGHT);

        light_Package LP_normal_copy = LP_normal;

        //LP_normal_copy.vis_update();
        LP_normal_copy.sort();

        Target->phase_accumulator(cmd_list); // init accum here
        render_lights(LP_normal_copy);
    }

    // Postprocess
    {
        PIX_EVENT(DEFER_COMBINE);
        Target->phase_combine(cmd_list); // calls CRender::render_forward()
    }

    HOM.dbg_render(); // rs_dbg_hom_draw

    if (Details)
        Details->Clear();

    // wait occ results for next frame lights
    LP_normal.vis_update();

    VERIFY(0 == mapDistort.size());
}

void CRender::render_forward()
{
    ZoneScoped;

    auto& dsgraph = get_imm_context();
    CBackend& cmd_list = dsgraph.cmd_list;

    VERIFY(0 == mapDistort.size());

    //******* Main render - second order geometry (the one, that doesn't support deffering)
    //.todo: should be done inside "combine" with estimation of of luminance, tone-mapping, etc.
    {
        auto& Env = g_pGamePersistent->Environment();
        Env.RenderLast(cmd_list); // rain/thunder-bolts

        if (ps_r2_ls_flags_ext.test(R2FLAGEXT_SSLR) && !fis_zero(Env.wetness_factor))
        {
            const Fvector& cam_pos = Device.vCameraPositionSaved;
            for (const auto& puddle : current_level_puddles)
            {
                if (cam_pos.distance_to_sqr(puddle.xform.c) > PUDDLES_RENDER_RANGE_SQR || !ViewBase.testSphere_dirty(puddle.xform.c, puddle.radius))
                    continue;

                cmd_list.set_Shader(Target->s_puddles);
                cmd_list.set_xform_world(puddle.xform);
                cmd_list.set_c("puddle_height", Env.wetness_factor * puddle.height);

                cmd_list.Render(6);
            }
        }

        dsgraph.r_dsgraph_render_graph(1); // normal level, secondary priority
        dsgraph.PortalTraverser.fade_render(cmd_list); // faded-portals
        dsgraph.r_dsgraph_render_sorted(); // strict-sorted geoms
    }
}
