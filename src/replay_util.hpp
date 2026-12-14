#pragma once

#include <string>

namespace app {

std::string escapeHtml(const std::string& text);
std::string hpText(double value);
std::string signedHp(double value);
std::string escapeScript(std::string text);

} // namespace app
