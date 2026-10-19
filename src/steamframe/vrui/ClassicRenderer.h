// license:GPLv3+

#pragma once

#include "ui/live/ingameui/InGameUIRenderer.h"

namespace VPX::InGameUI
{

// Steam Frame Edition: the renderer of the in-game UI on the fork's builds. Upstream moved the drawing of the pages into renderers (its desktop
// renderer, cc9634716 and after, 2026-11-22); the fork's pages and its VR UI build on the view upstream had before, which each page draws
// with InGameUIPage::Render (ClassicPage.cpp): the classic view with the fork's tiles and custom rows, or the new VR UI (RenderVRUI). The
// navigation events are declined, so the pages' own navigation applies (the fork's button navigation in InGameUI).
class ClassicRenderer final : public InGameUIRenderer
{
public:
   explicit ClassicRenderer(InGameUI&) { }
   void RenderPages(const vector<InGameUIPage*>& pages, float elapsedS) override;
};

}
