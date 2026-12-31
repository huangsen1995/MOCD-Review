#pragma once
#include "CNF.h"
#include <cstddef>
#include <array>

namespace mocd {
using Name = std::string;
using Values = std::map<Name, bool>;
enum class Op { Copy, Not, And, Or, Xor, Mux };
struct Gate {
    Name out;
    Op op;
    std::vector<Name> args;       // Mux 参数顺序为 条件、真分支、假分支
    Name component;               // 空字符串表示不可放松的硬约束
    std::string source;           // 同一源语句的不同展开使用相同 component 和 source
};
struct Program {
    std::vector<Name> inputs;
    std::vector<Gate> gates;      // 布尔 SSA，按拓扑序排列
    std::set<Name> cuts;          // 可指定额外的区域出口
    std::set<Name> exposed;       // 外部可见的状态，必须保留
};
struct Observation {
    Values input;
    Values expected;              // 属于区域内部的输出断言
    std::vector<std::vector<Name>> external; // 区域外 CNF，文字如 "p"、"!q"
};
struct Region {
    Name name;
    std::vector<std::size_t> gates;
    std::set<std::size_t> predecessors;
    Variables internal;
    Variables inbound;
};
struct GateIds {
    std::array<Var,3> args{};     // 0 表示没有这个参数
    Var out = 0, fault = 0;
};
struct Layout {
    std::map<Name, Var> fault, wire;
    std::map<Name, std::string> meta;
    std::vector<Region> regions;
    std::vector<GateIds> ids;     // 门序号与 Program::gates 一一对应
};
Layout BuildRegions(const Program& p, bool mergeLocalFanout = false);
} // namespace mocd
