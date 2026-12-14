#include "replay_util.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace app {

std::string escapeHtml(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        default: out += c;
        }
    }
    return out;
}

std::string hpText(double value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << std::max(0.0, value);
    std::string text = out.str();
    if (text.size() > 2 && text.compare(text.size() - 2, 2, ".0") == 0) {
        text.resize(text.size() - 2);
    }
    return text;
}

std::string signedHp(double value)
{
    if (std::abs(value) < 0.05) return "0";
    return (value > 0.0 ? "+" : "-") + hpText(std::abs(value));
}

std::string escapeScript(std::string text)
{
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '<' && i + 1 < text.size() && text[i + 1] == '/') {
            out += "<\\/";
            ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}


} // namespace app
