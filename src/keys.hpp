#pragma once

// Key names for the menu chips. Numbers are the Windows virtual-key values, so
// the table is valid on every platform without including windows.h.
namespace keys {

const char* label(int vk);

// 1.52.0: what a key press does while a chip waits for a key. 0 cancels the
// wait (escape), -1 clears the bind (delete) and any other value is the new
// key code. The menu note says "delete clears", so a bind can reach none.
int captureAction(int vk);

} // namespace keys
