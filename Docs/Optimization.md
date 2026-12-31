# Optimization history

Each row is a separate paired benchmark on the same 220 programs and 618 failing observations. Use each row's own baseline. The measured ratios cannot be multiplied across experiments.

|Change|Before|After|Before / after|Evidence|
|---|---:|---:|---:|---|
|Original to Fast, optimize Algorithms 2 and 3|14,611.9 ms|1,094.6 ms|13.35×|[Measurements](../Results/History/01-Fast/逐例对比.csv)|
|Fast to Fast-A1, optimize regional encoding|1,104.29 ms|353.84 ms|3.12×|[Measurements](../Results/History/02-Fast-A1/逐例对比.csv)|
|Fast-A1 to Shared, introduce shared projection|365.46 ms|20.88 ms|17.50×|[Measurements](../Results/History/03-Shared/逐例耗时_ms.csv)|

The last paired experiment also measured HSD at 154.99 ms. The later six-way experiment counts diagnosis text generation for both C++ implementations and reruns all six solvers. Its main comparison is 22.30 ms against 153.35 ms. Use [this table](../Results/Runtime/运行时间汇总.csv) for the six-way results.

In a separate full-process measurement on all 1,318 tests, Fast-A1 took 21.89 s and Shared took 10.29 s including process startup and the independent check. [First pass](../Results/Validation/full.csv) and [retests](../Results/Validation/retest.csv) are kept separate. Cases 107 and 188 took longer on the first pass and were repeated six times each without overwriting earlier records.

## Reconstruct source stages

Use a fresh extraction of the [v1.0.0 reviewer archive](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.0.0). From the folder containing its MOCD_Studio directory, apply these patches in order using Git. Stop after the desired stage.

1. [MOCD_Fast.patch](History/MOCD_Fast.patch)
2. [Algorithm1.patch](History/Algorithm1.patch)
3. [MOCD_Shared.patch](History/MOCD_Shared.patch)

Use `git -c core.autocrlf=false apply --whitespace=nowarn PATH_TO_PATCH` for each file. Keep the original CRLF endings. The patches use the original nested layout. After the final patch the code in MOCD_Studio/MOCD_Studio corresponds to [MOCD](../MOCD) in this repository. The current entry points reproduce the latest six-method comparison. The earlier paired studies are archived for inspection.

## 中文说明

三个阶段依次优化枚举与分割、区域编码以及共享投影。每一行都来自独立配对测试，同一版本在不同批次中的读数存在波动。最终六种方法同场对比采用双方均计入内存诊断文本生成的计时口径。历史补丁已按顺序在 v1.0.0 上验证，核心源码与本次发布相同。
