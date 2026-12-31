# Experimental protocol

## Population and timing

The corpus includes 220 single-statement fault variants of 44 functions, with 1,318 tests and 618 failing observations. All six methods use the same 32-bit model, statement-level components with unit weights and the same failing observations. Passing tests are satisfiable with every component healthy. Under weak-fault semantics, relaxing components cannot invalidate those tests. The separate application check includes all tests.

For each call the clock starts with a parsed, lowered in-memory program. It counts fresh modeling plus diagnosis, including enumeration, hypothesis checks and required combinations. Both C++ backends include generation of their in-memory diagnosis text. Reading files, parsing and lowering, process startup, one-time calibration, cross-language copying, independent validation and plotting are outside this interval. Reported times are elapsed wall time, not CPU cycles or desktop startup time.

- **MOCD** uses [shared projection](Algorithm.md), with the regional path available on fallback. TwoStage selects splits with smax = 5, ε = 0.25 and τ = 0.1. The reference regional settings are budget 512 and variable limit 7.
- **HSD** calls C++ solve with the equivalent of `-e all -c -s`. **DC** uses the Python LBX implementation and its default combination strategy.
- **CFaults** uses RC2Stratified on the joint observations. **BugAssist** and **SNIPER** use the CFaults reproductions with individual observation formulas. SNIPER includes the Cartesian product. The three methods have different candidate objectives. They are compared to their own saved outputs, not judged incorrect solely for differing from MOCD. DC and these three methods include Python overhead.
- Each baseline builds an uncompressed model. [prepare.py](../Experiments/prepare.py) regenerates WCNF and checks its digest against [the manifest of models and results](../Benchmarks/GroundTruth/reference.json). [benchmark.py](../Experiments/benchmark.py) checks the freshly emitted clauses and observations against that WCNF. The answers in the manifest are used only after solving.

## Measurement and aggregation

Windows 11 x64, Intel Core Ultra 7 270K Plus, logical processor 12, MSVC x64 /O2, Python 3.12.16 and PySAT 1.9.dev28. The runner selects one available logical processor on the current host. Runs are serial. Each round independently shuffles the program order and method order. The published run uses seed 20261231. A separate order check uses 314159.

For each batch, round 0 warms up all 1,320 case-method pairs. Rounds 1 to 5 give 6,600 measurements. For every pair, compute the median of the five totals in nanoseconds. Divide by 1,000,000 for milliseconds. Each method's cumulative time sums its 220 medians, and each relative time divides by MOCD's unrounded cumulative time. Do not sum separate phase medians to recover total time. Variations across hosts and runs are expected.

[Raw data](../Results/RawData/runs.csv) · [five rounds](../Results/Runtime/五轮计时_ms.csv) · [main table](../Results/Runtime/运行时间汇总.csv) · [order check](../Results/Repeat/运行时间汇总.csv) · [diagnoses](../Results/Diagnoses/诊断核对.csv)

## Validation

All runs compare full sets of component sets after sorting. Across the 220 programs, MOCD, HSD and DC all produced the same 594 inclusion-minimal diagnoses. For CFaults, BugAssist and SNIPER the corresponding exact-match counts were 108, 165 and 87 programs. These counts measure agreement, not fault-localization accuracy.

The [exhaustive checker](../Experiments/validate.py) runs the compiled CLI on all tests. It then checks 30,760 fault assignments and 184,432 observation-assignment pairs with MiniSat22 on the uncompressed CNF. It compares the entire feasible region against the projection and independently extracts all minimal diagnoses. [Randomized checks](../Experiments/check.cpp) cover 16,000 small circuits and a 13-component fallback. The [audit tests](../Experiments/proof_test.cpp) include six deliberately incorrect outputs.

## 中文说明

每轮先随机排列样例和方法，绑定一个逻辑处理器串行运行。每批预热 1 轮，正式计时 5 轮。每次重新建模，计入求解、枚举及必要的候选组合。程序启动、源码解析、一次性标定、跨语言传输、文件操作以及独立复核不计入核心时间。按程序取五轮总时间的中位数，再对 220 个中位数求和。主测和换序复测分别保存。

图中横轴为 MOCD，纵轴为相应方法，单位均为毫秒，范围为 0.02 到 10。虚线上方表示 MOCD 更快。每幅图的 220 个点全部来自主测，没有移动或补点。PPT 是可独立调整点位的静态快照。
