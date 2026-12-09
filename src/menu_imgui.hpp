#pragma once

#include "drawlist.h"

struct ImDrawList;
struct ImVec2;

// The one ImGui backend: maps the plain list onto an ImGui draw list. It only
// draws; the menu logic and hit testing already happened in menu::build.
namespace menu {

void replay(const draw::List& list, ImVec2 origin, ImDrawList* out);

} // namespace menu
