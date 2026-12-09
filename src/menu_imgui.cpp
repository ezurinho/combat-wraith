#include "menu_imgui.hpp"

#include "theme.hpp"

#include <imgui.h>

namespace menu {

namespace {

ImU32 color(const draw::Color& c)
{
    return IM_COL32(c.r, c.g, c.b, c.a);
}

} // namespace

void replay(const draw::List& list, ImVec2 origin, ImDrawList* out)
{
    if (!out) return;

    for (const draw::Rect& r : list.rects) {
        const ImVec2 min(origin.x + r.x, origin.y + r.y);
        const ImVec2 max(min.x + r.w, min.y + r.h);
        if (r.fill.a > 0)
            out->AddRectFilled(min, max, color(r.fill), r.radius);
        if (r.stroke.a > 0 && r.strokeWidth > 0.f)
            out->AddRect(min, max, color(r.stroke), r.radius, 0, r.strokeWidth);
    }

    for (const draw::Line& l : list.lines) {
        out->AddLine(ImVec2(origin.x + l.x1, origin.y + l.y1),
            ImVec2(origin.x + l.x2, origin.y + l.y2), color(l.color), l.width);
    }

    for (const draw::Circle& c : list.circles) {
        if (c.filled)
            out->AddCircleFilled(ImVec2(origin.x + c.x, origin.y + c.y), c.radius, color(c.color), 20);
        else
            out->AddCircle(ImVec2(origin.x + c.x, origin.y + c.y), c.radius, color(c.color), 20, 1.3f);
    }

    for (const draw::Text& t : list.texts) {
        if (t.text.empty()) continue;
        ImFont* font = t.size >= 20.f ? theme::fontTitle
            : (t.bold ? theme::fontBody : theme::fontSmall);
        if (font)
            out->AddText(font, t.size, ImVec2(origin.x + t.x, origin.y + t.y), color(t.color),
                t.text.c_str());
        else
            out->AddText(ImVec2(origin.x + t.x, origin.y + t.y), color(t.color), t.text.c_str());
    }
}

} // namespace menu
