#include "Cache.h"
#include <algorithm>
#include <iterator>

namespace mocd {
bool NeedsJointCheck(const std::vector<Sources>& sources) {
    if (sources.size() < 2) return false;
    Sources common = sources.front();
    for (const auto& s : sources) {
        if (s.empty()) return false;
        Sources intersection;
        std::set_intersection(common.begin(), common.end(), s.begin(), s.end(),
                              std::inserter(intersection, intersection.end()));
        common.swap(intersection);
    }
    return common.empty();   // 式（4）。没有一项历史观测能同时匹配全部前驱。
}

Match RegionCache::Find(const CNF& raw, const Assignment& boundary, const CNF& local,
                        const Variables& retained, const std::vector<Sources>& predecessors,
                        std::size_t maxVariables) const {
    Match hit;
    hit.mixed = NeedsJointCheck(predecessors);
    for (const auto& e : entries) {
        const bool same = e.raw == raw && e.boundary == boundary;
        // 第 06 行。相同区域、相同规范化约束与硬边界，仅实例编号不同。
        if (!hit.mixed && !same) continue;
        // 第 07 行。新组合不继承历史正常输出。逐项比较所有保留赋值的可扩展性。
        if (hit.mixed) {
            const auto check = CheckEquivalence(local, e.relation, retained, maxVariables);
            if (check.verdict == Verdict::Unknown) { ++hit.unknown; continue; }
            if (check.verdict == Verdict::Different) {
                if (!hit.rejected) hit.witness = check.counterexample;
                ++hit.rejected;
                continue;
            }
        }
        if (hit.sources.empty()) hit.relation = e.relation;
        hit.sources.insert(e.sources.begin(), e.sources.end());
    }
    return hit;
}

void RegionCache::Record(const CNF& raw, const Assignment& boundary, const CNF& relation,
                         std::size_t observation) {
    for (auto& e : entries) if (e.raw == raw && e.boundary == boundary) {
        e.sources.insert(observation);
        return;
    }
    entries.push_back({raw, boundary, relation, {observation}});
}
} // namespace mocd
