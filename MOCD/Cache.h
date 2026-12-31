#pragma once
#include "Equivalence.h"

namespace mocd {
using Sources = std::set<std::size_t>; // 观测从 1 开始编号
struct Match {
    Sources sources;
    CNF relation;
    bool mixed = false;
    std::size_t rejected = 0, unknown = 0;
    Assignment witness;
};
bool NeedsJointCheck(const std::vector<Sources>& sources);

// 每个区域分别建表。源组件、位宽（1 位）、接口、门类型在表的生命周期内固定。
class RegionCache {
    struct Entry {
        CNF raw;
        Assignment boundary;
        CNF relation;
        Sources sources;
    };
    std::vector<Entry> entries;
public:
    Match Find(const CNF& raw, const Assignment& boundary, const CNF& local,
               const Variables& retained, const std::vector<Sources>& predecessors,
               std::size_t maxVariables) const;
    void Record(const CNF& raw, const Assignment& boundary, const CNF& relation,
                std::size_t observation);
};
} // namespace mocd
