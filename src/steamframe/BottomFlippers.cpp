// license:GPLv3+

#include "core/stdafx.h"
#include "BottomFlippers.h"

#include "parts/flipper.h"

#include <cmath>
#include <vector>

namespace VPX::SteamFrame
{

FlipperPoint GetFlipperTip(const Flipper* flipper, float angleDeg)
{
   const float a = ANGTORAD(angleDeg);
   return { flipper->m_d.m_Center.x + flipper->m_d.m_FlipperRadius * sinf(a), flipper->m_d.m_Center.y - flipper->m_d.m_FlipperRadius * cosf(a) };
}

BottomFlippers FindBottomFlippers(const PinTable* table, std::string& reason)
{
   BottomFlippers found;
   const float midX = 0.5f * (table->m_left + table->m_right), midY = 0.5f * (table->m_top + table->m_bottom);
   std::vector<Flipper*> lefts, rights;
   for (IEditable* part : const_cast<PinTable*>(table)->GetParts())
   {
      if (part->GetItemType() != eItemFlipper)
         continue;
      Flipper* const flipper = static_cast<Flipper*>(part);
      const Vertex2D& c = flipper->m_d.m_Center;
      if (c.y < midY || flipper->m_d.m_FlipperRadius < 40.f)
         continue;
      const FlipperPoint tip = GetFlipperTip(flipper, flipper->m_d.m_StartAngle);
      if (c.x < midX && tip.x > c.x)
         lefts.push_back(flipper);
      else if (c.x >= midX && tip.x < c.x)
         rights.push_back(flipper);
   }
   for (Flipper* l : lefts)
      for (Flipper* r : rights)
      {
         const Vertex2D& cl = l->m_d.m_Center;
         const Vertex2D& cr = r->m_d.m_Center;
         if (fabsf(cl.y - cr.y) > 100.f || fabsf((cl.x - midX) + (cr.x - midX)) > 150.f)
            continue; // Not a mirrored pair
         if (found.left == nullptr || cl.y + cr.y > found.left->m_d.m_Center.y + found.right->m_d.m_Center.y)
         {
            found.left = l;
            found.right = r;
         }
      }
   if (!found.Found())
      reason = "no pair of bottom flippers";
   return found;
}

}
