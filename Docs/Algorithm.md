# MOCD in v1.1.0

The full **运行 MOCD** command attempts shared projection for small weak-fault programs. The individual algorithm buttons and classic interface retain the original regional path. A run can therefore have different internal statistics from three standalone operations.

## How projection works

1. [Lower.cpp](../MOCD/Frontend/Lower.cpp) lowers a restricted C or C++ function to a Boolean gate network. A component may control several gates. A fault relaxes the corresponding constraints. The fault set is shared across observations, while the wire values are observation-specific.
2. [SharedProjection.h](../MOCD/SharedProjection.h) builds the network once. For every observation it starts with all components healthy, propagates local truth-table implications and records the components needed to derive each assignment. If propagation cannot decide the case, search branches on an unknown wire. If both branches fail, the union of their reasons removes that branch assumption.
3. When the healthy components in a set C imply a contradiction, at least one component in C must be faulty. The resulting positive clause is necessary. Subsumed clauses can be dropped.
4. [Algorithm 2](../MOCD/Algorithm2.cpp) enumerates inclusion-minimal models of the current clauses, with [Algorithm 3](../MOCD/Algorithm3.cpp) choosing splits. Candidates are checked on the gate network. An inconsistent observation adds another clause and starts another round. Each verified witness can also certify its supersets for the same observation under weak-fault semantics.
5. Once all minimal models pass, every set satisfying the projection contains a verified minimal model. Relaxing additional constraints keeps it feasible. Conversely every true diagnosis satisfies all the necessary clauses. This explains the equality of feasible fault sets at termination under the stated assumptions.
6. For the application, [Worker.cpp](../MOCD/Frontend/Worker.cpp) independently rebuilds the uncompressed formula with [Algorithm 1](../MOCD/Algorithm1.cpp). Z3 checks each reported set, excludes feasible proper subsets and searches for missed diagnoses by blocking all reported sets and supersets. An unknown result fails the check.

## Scope and fallback

The fast path is limited to supported acyclic networks with at most 12 fault components, 64 observations, 4,096 gates and 4,096 inputs. Unsupported structures, extra constraints or a search budget limit discard the tentative projection and start the original regional solver. The search budget includes 1.5 million gate visits, depth 96, 32 rounds and 128 active conflicts at the start of a round. The 220 published cases have 1 to 10 components. None required fallback.

The CLI reports `engine` as `shared_projection` or `regional`. For the former, `seconds1` covers preparation and initial conflicts, `seconds2` covers refinement and enumeration except selection, and `seconds3` sums the selection calls. The application excludes its independent verification from the algorithm timer. The benchmark uses its own matched in-memory timing boundary.

## 中文摘要

完整诊断按需提取冲突，保留算法 2 的子集极小诊断枚举和算法 3 的分割选择。候选必须满足所有观测。弱故障模型只放松约束，已验证的故障集合对同一观测的任意超集也可行。程序遇到不适用的结构或预算限制时会丢弃临时投影并重新走区域流程。桌面程序额外从未压缩原式核对可行性、极小性及有无遗漏。单独的算法按钮保留原演示路径。
