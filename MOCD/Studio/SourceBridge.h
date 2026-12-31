#pragma once
#include <atomic>
#include <string>
namespace studio {
inline std::atomic_bool cancel{false};
std::string Analyze(const std::string& request);
}
