#pragma once
#include "Algorithm1.h"
#include <cstdint>
#include <stdexcept>

namespace source {
using namespace mocd;
// 偏移按原始 UTF-8 字节保存。交给编辑器前转换成 UTF-16 下标。
struct Node {
    std::string kind, name, op, text, type;
    unsigned line = 0, begin = 0, end = 0;
    std::vector<Node> children;
    [[noreturn]] void Fail(const std::string& reason) const {
        throw std::invalid_argument("第 " + std::to_string(line) + " 行：" + reason);
    }
};
Node Parse(const std::string& code, bool cpp);

using Word = std::vector<Name>;          // 第 0 项为最低位，bool 仅含 1 位
struct Parameter { std::string name; Word bits; };
struct Location {
    Name id, kind, statement;
    unsigned line, begin, end;
    bool trusted;
};
struct Model {
    Program program;
    std::vector<Parameter> params;
    std::vector<Location> locations;
    std::vector<std::pair<Name, unsigned>> violations;
    Word output;
    Name emitted, multiple, function;
    std::string ssa;
    int width = 32;
    bool stream = false;
};
Model Lower(const Node& fn, int width, const std::set<Name>& trusted);
void CheckRange(std::int64_t value, int bits);
Observation MakeTest(const Model& m, const std::vector<std::int64_t>& row);
std::string Actual(const Model& m, const Observation& test);
std::string Process(const std::string& request);
int Worker();
} // namespace source
