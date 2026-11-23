// license:GPLv3+

// Desktop display of the simulated headset (see XRSim.h): the eye chosen by the VR desktop display setting (left by default), drawn
// once the UI panel and its pointer are in it. RenderView::ApplyStereo mirrors the eyes before the UI, which is fine for a headset
// (the desktop display is a preview) but not for the simulator, where the desktop display is all there is to see.

#include "core/stdafx.h"
#include "renderer/Renderer.h"
#include "renderer/RenderView.h"

void RenderView::RenderXRSimMirror(RenderTarget* eyes)
{
   Renderer* const r = m_renderer;
   RenderDevice* const rd = r->m_renderDevice;
   if (rd->m_outputWnd.size() < 2 || rd->m_outputWnd[1]->GetBackBuffer() == nullptr || r->NeedsDesktopSceneRender())
      return;
   RenderTarget* const desktopRT = rd->m_outputWnd[1]->GetBackBuffer();
   rd->SetRenderTarget("XR simulator display"s, desktopRT, false, true);
   rd->AddRenderTargetDependency(eyes);
   rd->ResetRenderState();
   rd->SetRenderState(RenderState::ALPHABLENDENABLE, RenderState::RS_FALSE);
   rd->SetRenderState(RenderState::CULLMODE, RenderState::CULL_NONE);
   rd->SetRenderState(RenderState::ZWRITEENABLE, RenderState::RS_FALSE);
   rd->SetRenderState(RenderState::ZENABLE, RenderState::RS_FALSE);

   // Fill the display, cropping the eye to its aspect ratio
   const float w = static_cast<float>(eyes->GetWidth()), h = static_cast<float>(eyes->GetHeight());
   const float ar = w / h, desktopAr = static_cast<float>(desktopRT->GetWidth()) / static_cast<float>(desktopRT->GetHeight());
   float x = 0.f, y = 0.f, fw = w, fh = h;
   if (ar > desktopAr)
   {
      fw = h * desktopAr;
      x = (w - fw) * 0.5f;
   }
   else
   {
      fh = w / desktopAr;
      y = (h - fh) * 0.5f;
   }
   const Vertex3D_TexelOnly verts[4] = {
      { -1.0f, 1.0f, 0.0f, x / w, y / h },
      { 1.0f, 1.0f, 0.0f, (x + fw) / w, y / h },
      { -1.0f, -1.0f, 0.0f, x / w, (y + fh) / h },
      { 1.0f, -1.0f, 0.0f, (x + fw) / w, (y + fh) / h },
   };
   rd->m_FBShader->SetTechnique(ShaderTechnique::fb_mirror);
   // VPX_REC_ALPHA: the alpha of the eye is kept (transparent where the passthrough is seen), for the recorder (RenderDevice.cpp)
   static const bool keepAlpha = getenv("VPX_REC_ALPHA") != nullptr;
   rd->m_FBShader->SetVector(ShaderUniform::w_h_height, 1.f, 1.f, 1.f, keepAlpha ? 2.f : 1.f);
   rd->m_FBShader->SetTexture(ShaderUniform::tex_fb_unfiltered, eyes->GetColorSampler(), SamplerFilter::SF_BILINEAR);
   rd->m_FBShader->SetInt(ShaderUniform::layer, r->m_vrDesktop == VRDesktopMode::Right ? 1 : 0);
   rd->DrawTexturedQuad(rd->m_FBShader, verts);
}
