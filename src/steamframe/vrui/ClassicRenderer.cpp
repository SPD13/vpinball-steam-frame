// license:GPLv3+

#include "core/stdafx.h"
#include "ClassicRenderer.h"

#include "ui/live/ingameui/InGameUIPage.h"

namespace VPX::InGameUI
{

void ClassicRenderer::RenderPages(const vector<InGameUIPage*>& pages, float elapsedS)
{
   for (InGameUIPage* const page : pages)
      page->Render(elapsedS);
}

}
