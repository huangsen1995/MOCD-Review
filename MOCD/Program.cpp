#include "Program.h"
#include <stdexcept>

namespace mocd {
namespace {
std::size_t Arity(Op op) {
    switch (op) {
    case Op::Copy: case Op::Not: return 1;
    case Op::And: case Op::Or: case Op::Xor: return 2;
    case Op::Mux: return 3;
    }
    throw std::invalid_argument("未知布尔运算");
}
} // namespace

Layout BuildRegions(const Program& p, bool mergeLocalFanout) {
    Layout layout;
    Var next = 1;
    // 第 01 行。同一源组件只领取一个故障标识，与观测号和展开次数无关。
    for (const auto& g : p.gates) {
        if (g.component.empty()) continue;
        if (g.source.empty()) throw std::invalid_argument("缺少组件源位置 " + g.component);
        if (layout.fault.emplace(g.component, next).second) {
            ++next;
            layout.meta.emplace(g.component, g.source);
        } else if (layout.meta.at(g.component) != g.source) {
            throw std::invalid_argument("同一组件给出了不同源位置 " + g.component);
        }
    }
    auto addWire = [&](const Name& s) {
        if (s.empty() || s.front() == '!' || !layout.wire.emplace(s, next).second)
            throw std::invalid_argument("变量名非法或重复定义 " + s);
        ++next;
    };
    for (const auto& s : p.inputs) addWire(s);
    const auto n = p.gates.size();
    // 输出编号紧跟在所有输入后，故可由编号直接得到唯一的生产者。
    const Var first = next;
    layout.ids.resize(n);
    std::vector<std::vector<std::size_t>> uses(n);
    std::vector<bool> cuts(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& g = p.gates[i];
        if (g.args.size() != Arity(g.op)) throw std::invalid_argument("门的参数个数错误 " + g.out);
        auto& ids = layout.ids[i];
        ids.out = next;
        if (!g.component.empty()) ids.fault = layout.fault.at(g.component);
        for (std::size_t j=0; j<g.args.size(); ++j) {
            const auto it = layout.wire.find(g.args[j]);
            if (it == layout.wire.end()) throw std::invalid_argument("使用未定义的 SSA 变量 " + g.args[j]);
            const Var v = ids.args[j] = it->second;
            if (v < first) continue;
            auto& u = uses[v-first];
            if (u.empty() || u.back() != i) u.push_back(i);
            if (g.op == Op::Mux && j == 0) cuts[v-first] = true;
        }
        addWire(g.out);
    }
    auto cut = [&](const Name& s) {
        const auto pos = layout.wire.find(s);
        if (pos == layout.wire.end() || pos->second < first)
            throw std::invalid_argument("区域出口未定义 " + s);
        cuts[pos->second-first] = true;
    };
    for (const auto& s : p.cuts) cut(s);
    for (const auto& s : p.exposed) cut(s);

    // 单一使用者按逆拓扑顺序归并。重复读取同一个变量只记一次。
    std::vector<std::size_t> root(n), index(n);
    for (std::size_t i = n; i-- > 0;) {
        root[i] = i;
        if (uses[i].empty() || cuts[i] || (uses[i].size()!=1 && !mergeLocalFanout)) continue;
        const auto dest = root[uses[i].front()];
        bool same = true;
        for (auto j : uses[i]) if (root[j] != dest) { same = false; break; }
        if (same) root[i] = dest;
    }
    for (std::size_t i=0; i<n; ++i) if (root[i] == i) {
        index[i] = layout.regions.size();
        layout.regions.push_back(Region{p.gates[i].out, {}, {}, {}, {}});
    }
    for (std::size_t i=0; i<n; ++i) {
        auto& r = layout.regions[index[root[i]]];
        r.gates.push_back(i);
        bool boundary = cuts[i];
        for (auto j : uses[i]) if (root[j] != root[i]) boundary = true;
        const auto& item = layout.ids[i];
        if (!boundary) r.internal.insert(item.out);
        for (Var a : item.args) if (a >= first) {
            const auto from = root[a-first];
            if (from != root[i]) {
                r.predecessors.insert(index[from]);
                r.inbound.insert(a);
            }
        }
    }
    return layout;
}
} // namespace mocd
