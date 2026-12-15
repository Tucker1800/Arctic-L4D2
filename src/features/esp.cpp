#include "esp.h"
#include <cstdio>
#include "imgui.h"
namespace esp {
bool enabled = false, names = true, boxes = true;

void Draw() {
    if (!enabled) return;
    void* lp = gm::LocalPlayer();
    if (!lp) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    for (int i = 1; i <= gm::MaxClients(); ++i) {
        void* e = gm::Entity(i);
        if (!e || e == lp || !gm::Alive(e)) continue;

        Vec3 o = gm::Origin(e);
        Vec3 feet{ o.x, o.y, o.z }, head{ o.x, o.y, o.z + 72.f };
        Vec3 sf, sh;
        if (!gm::WorldToScreen(feet, sf) || !gm::WorldToScreen(head, sh)) continue;

        ImU32 col = (gm::Team(e) == gm::Team(lp)) ? IM_COL32(80,200,255,220)
                                                  : IM_COL32(245,20,110,220);
        if (boxes) {
            float h = sf.y - sh.y, w = h * 0.45f;
            dl->AddRect({ sh.x - w/2, sh.y }, { sh.x + w/2, sf.y }, col, 0.f, 0, 1.5f);
        }
        if (names) {
            char buf[64]; snprintf(buf, sizeof buf, "%d hp", gm::Health(e));
            dl->AddText({ sh.x - 18, sh.y - 15 }, col, buf);
        }
    }
}
}
