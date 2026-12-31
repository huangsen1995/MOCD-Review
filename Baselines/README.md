# Five comparison methods

[CFaults](CFaults/oracle.py) supplies three methods. [BugAssist](BugAssist/README.md) and [SNIPER](SNIPER/README.md) denote the reproductions in this project. [HSD](HSD/README.md) and [DC](DC/README.md) use mbd-mobs. The shared upstream files occur only once.

The runner imports the Python entry points and compiles the C++ solver into the same in-process harness as MOCD. See [benchmark.py](../Experiments/benchmark.py), [hsd_core.cpp](../Experiments/hsd_core.cpp) and [measure.cpp](../Experiments/measure.cpp). Each comparison method gets its own freshly generated, uncompressed clauses. The original sources are checked against [sources.json](sources.json) before building. See [third-party notices](../THIRD_PARTY.md).

五种方法的计时边界相同。CFaults、BugAssist、SNIPER 的求解目标有差异。完整诊断集合应分别与各自的参考记录核对。
