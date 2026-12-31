#pragma once
#include <string>
namespace studio {
struct Reply { std::string json, report; };
Reply Run(const std::string& request);
std::string Quote(const std::string& text);
}
