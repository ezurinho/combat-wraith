#pragma once

// Key names for the menu chips. Numbers are the Windows virtual-key values, so
// the table is valid on every platform without including windows.h.
#include <string>
#include <vector>

namespace keys {

const char* label(int vk);

// 1.52.0: what a key press does while a chip waits for a key. 0 cancels the
// wait (escape), -1 clears the bind (delete) and any other value is the new
// key code. The menu note says "delete clears", so a bind can reach none.
int captureAction(int vk);

// 1.53.0: one action and its key for the key list panel. A key of 0 is not
// bound and hides the line, so the panel only shows keys in use.
struct KeyEntry {
    const char* action = nullptr;
    int vk = 0;
};

// 1.53.0: lines for the key list, e.g. "menu  INSERT". Entries with no
// action or no key are skipped, and the order is kept.
std::vector<std::string> listLines(const KeyEntry* entries, int count);

} // namespace keys
