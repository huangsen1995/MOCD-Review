#pragma once
#include "Diagnosis.h"
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <limits>

namespace mocd::detail {
// 算法2第11行的块内增量 DPLL。每个块仅构造一次，监视位置可跨查询复用。
// 超过工作量/空间限制就放弃整块的局部状态，由原 MinDiag 从头计算。
struct RetryOriginal {};
class BlockSat {
    using Value = signed char; // -1 假，0 未定，1 真
    std::vector<Value> values;
    std::vector<std::vector<int>> watches;
    CNF clauses;
    std::vector<int> trail, units, faults;
    std::int64_t budget = 4000000;
    bool inconsistent = false;

    static int index(int l) { return 2 * std::abs(l) + (l < 0); }
    int value(int l) const { return l > 0 ? values[l] : -values[-l]; }
    bool assign(int l) {
        if (value(l)) return value(l) > 0;
        values[std::abs(l)] = l > 0 ? 1 : -1;
        trail.push_back(l);
        return true;
    }
    void add(Clause c) {
        if (c.empty()) { inconsistent = true; return; }
        if (c.size() == 1) { units.push_back(c[0]); return; }
        const int id = static_cast<int>(clauses.size());
        watches[index(c[0])].push_back(id);
        watches[index(c[1])].push_back(id);
        clauses.push_back(std::move(c));
    }
    bool propagate(std::size_t head) {
        while (head < trail.size()) {
            const int dead = -trail[head++];
            auto& list = watches[index(dead)];
            for (std::size_t i = 0; i < list.size();) {
                if (--budget < 0) throw RetryOriginal{};
                auto& c = clauses[list[i]];
                if (c[0] == dead) std::swap(c[0], c[1]);
                if (value(c[0]) > 0) { ++i; continue; }
                std::size_t k = 2;
                while (k < c.size() && value(c[k]) < 0) ++k;
                if (k < c.size()) {
                    std::swap(c[1], c[k]);
                    watches[index(c[1])].push_back(list[i]);
                    list[i] = list.back(); list.pop_back();
                } else {
                    if (!assign(c[0])) return false;
                    ++i;
                }
            }
        }
        return true;
    }
    bool search(std::size_t head, unsigned depth, std::size_t first = 0) {
        if (depth > 160) throw RetryOriginal{};
        if (!propagate(head)) return false;
        int pick = 0;
        // 先尝试让故障变量为假，减少候选缩减次数。仍然执行严格子集检验。
        for (int v : faults) if (!values[v]) { pick = v; break; }
        if (!pick) {
            // 只需要一个可扩展模型，无须枚举同一诊断的所有状态补全。
            for (; first < clauses.size(); ++first) {
                const auto& c = clauses[first];
                if (--budget < 0) throw RetryOriginal{};
                bool sat = false;
                for (int l : c) {
                    if (value(l) > 0) { sat = true; break; }
                    if (!value(l) && (!pick || std::abs(l) < pick)) pick = std::abs(l);
                }
                if (!sat) {
                    if (!pick) return false;
                    break;
                }
                pick = 0;
            }
            if (!pick) return true;
        }
        const auto mark = trail.size();
        for (int l : {-pick, pick}) {
            if (assign(l) && search(mark, depth + 1, first)) return true;
            while (trail.size() > mark) {
                values[std::abs(trail.back())] = 0;
                trail.pop_back();
            }
        }
        return false;
    }
public:
    BlockSat(const CNF& f, const FaultIndex& index) {
        if (f.size() > 200000) throw RetryOriginal{};
        int n = 0;
        for (const auto& c : f) for (int l : c) {
            if (l < -200000 || l > 200000 || !l) throw RetryOriginal{};
            n = std::max(n, std::abs(l));
        }
        if (n > 4096 && n > 32 * f.size()) throw RetryOriginal{};
        values.resize(n + 1);
        watches.resize(2 * n + 2);
        clauses.reserve(f.size());
        // MinDiag 也可独立调用，故障集合必须与本块支持集取交集。
        for (const auto& c : f) {
            for (int l : c) values[std::abs(l)] = 1;
            add(c);
        }
        for (const auto& kv : index)
            if (kv.first > 0 && kv.first <= n && values[kv.first]) faults.push_back(kv.first);
    }
    std::optional<Diagnosis> solve(const Diagnosis* within = nullptr) {
        if (inconsistent) return std::nullopt;
        trail.clear();
        std::fill(values.begin(), values.end(), 0);
        for (int l : units) if (!assign(l)) return std::nullopt;
        if (within) for (int v : faults)
            if (!within->count(v) && !assign(-v)) return std::nullopt;
        if (!search(0, 0)) return std::nullopt;
        Diagnosis d;
        for (int v : faults) if (values[v] > 0) d.insert(v);
        return d;
    }
    void exclude(const Diagnosis& d) { add(Block(d)); }
};
} // namespace mocd::detail
