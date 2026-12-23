#include "keys.hpp"

#include <cstdio>

namespace keys {

const char* label(int vk)
{
    static char buffer[24];
    switch (vk) {
    case 0: return "none";
    case 0x01: return "MOUSE1";
    case 0x02: return "MOUSE2";
    case 0x04: return "MOUSE3";
    case 0x05: return "MOUSE4";
    case 0x06: return "MOUSE5";
    case 0x2D: return "INSERT";
    case 0x2E: return "DELETE";
    case 0x24: return "HOME";
    case 0x23: return "END";
    case 0x21: return "PGUP";
    case 0x22: return "PGDN";
    case 0x20: return "SPACE";
    case 0xA0: return "LSHIFT";
    case 0xA1: return "RSHIFT";
    case 0xA2: return "LCTRL";
    case 0xA3: return "RCTRL";
    case 0x09: return "TAB";
    case 0x14: return "CAPS";
    default:
        break;
    }
    if (vk >= 0x70 && vk <= 0x7B) {
        std::snprintf(buffer, sizeof(buffer), "F%d", vk - 0x70 + 1);
        return buffer;
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        buffer[0] = static_cast<char>(vk);
        buffer[1] = '\0';
        return buffer;
    }
    std::snprintf(buffer, sizeof(buffer), "VK 0x%02X", vk);
    return buffer;
}

int captureAction(int vk)
{
    if (vk == 0x1B) return 0;
    if (vk == 0x2E) return -1;
    return vk;
}

std::vector<std::string> listLines(const KeyEntry* entries, int count,
    std::vector<bool>* activeOut)
{
    std::vector<std::string> out;
    if (activeOut) activeOut->clear();
    if (!entries || count <= 0) return out;
    for (int i = 0; i < count; ++i) {
        const KeyEntry& entry = entries[i];
        if (!entry.action || !*entry.action || entry.vk <= 0) continue;
        std::string line = entry.action;
        line += "  ";
        line += label(entry.vk);
        out.push_back(line);
        if (activeOut) activeOut->push_back(entry.active);
    }
    return out;
}

} // namespace keys
