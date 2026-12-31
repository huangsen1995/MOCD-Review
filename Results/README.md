# Published data

|Folder|Contents|
|---|---|
|[RawData](RawData)|Native nanosecond measurements and local environment, seed 20261231|
|[Runtime](Runtime)|Per-program medians, individual rounds, dispersion and totals|
|[Diagnoses](Diagnoses)|All six methods, normalized candidate families and agreement indicators|
|[Figures](Figures)|Five panels, publication formats and editable slide. The historical slide notes refer to benchmark_Shared/out. Its CSVs are in Runtime and RawData here.|
|[Repeat](Repeat)|Independent order check with seed 314159|
|[Validation](Validation)|Exhaustive and randomized tests and the paired CLI checks|
|[History](History)|Earlier timings and profiling, including the separate three-way HSD study|
|[ReleaseCheck](ReleaseCheck)|Separate clean checkout verification of the v1.1.0 build, excluded from the headline comparison|

[Protocol](../Docs/Experimental_Setup.md) · [Optimization stages](../Docs/Optimization.md) · [File digests](SHA256SUMS)

Each program has a three-digit ID. A point in panel (b), for example, uses the MOCD and HSD columns from the same row in the per-program file. Round 0 is a warmup. Totals are sums of per-program medians.
