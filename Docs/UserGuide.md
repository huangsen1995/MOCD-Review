# MOCD software fault diagnosis | Reviewer guide

> On Linux start with [the Linux guide](Linux.md) and run `./mocd.sh`. The same controls apply to both platforms.

> In v1.2.0 the full MOCD command uses shared projection when eligible. Individual algorithm buttons still demonstrate the regional path. Launch from the extracted package root. For a Git checkout, [restore dependencies](Reproduction.md) before building.

**English** · [中文版](UserGuide_CN.md)

## Quick start on Windows x64

1. Extract the entire `MOCD-Windows-x64.zip` archive. Open the extracted top-level folder.
2. Double-click [启动MOCD.cmd](../启动MOCD.cmd). If you prefer a path with English characters only, open `MOCD\bin\x64\Release\MOCD_Studio.exe` directly.
3. Wait for **001 — Maximum of three integers** to run automatically. **Two passing tests and two failing tests are expected.** The example contains a deliberately faulty assignment.

The prebuilt application requires the Microsoft Visual C++ x64 Redistributable and the Microsoft Edge WebView2 Runtime. You can run it without Visual Studio or Python. The interface is in Chinese. This guide pairs the on-screen labels with English instructions.

## 1. Verify a diagnosis and a repair

The source editor is on the left. In the test table on the right, read the columns from left to right as row number, inputs, expected output, actual output, and status.

| Test | Inputs `(a, b, c)` | Expected (理论输出) | Actual (实际输出) | Status (状态) |
| --- | --- | --- | --- | --- |
| 1 | `3, 5, 8` | 8 | 5 | 失败 · Fail |
| 2 | `9, 6, 2` | 9 | 9 | 通过 · Pass |
| 3 | `2, 8, 6` | 8 | 8 | 通过 · Pass |
| 4 | `7, 2, 10` | 10 | 2 | 失败 · Fail |

The bottom panel should show **原式复核通过** (verified against the original formula) and four **subset-minimal diagnoses**.

| Card | Components | Source lines |
| --- | --- | --- |
| D1 | `{c1}` | 3 |
| D2 | `{c2, c3}` | 4 and 5 |
| D3 | `{c5}` | 7 |
| D4 | `{c6}` | 8 |

Each diagnosis identifies a set of statements whose constraints can be relaxed to make all observations jointly consistent. No proper subset suffices. The highlighted statements are candidates. The function specification helps distinguish them.

1. Select **D3**. The editor highlights line 7 alone. Its guard, `c > max`, means the new maximum must be `c`.
2. On **line 7 only**, change `max = b;` to `max = c;`. Leave the identical assignment on line 5 unchanged.
3. Press **Ctrl + Enter** or click **运行 MOCD** (Run MOCD). All four tests should pass, with outputs `8, 9, 8, 10`. The empty set is now the only subset-minimal diagnosis.
4. To restore the faulty version, click **样例库** (Example library) at the top right, search for `001`, select the row, and click **继续载入** (Continue loading) if prompted. Edits affect only the current window.

## 2. Check the three algorithms

With the original example 001 loaded, use any of the four buttons below the editor. Each button prepares its own inputs.

| Button, left to right | Operation | Expected result for 001 |
| --- | --- | --- |
| 运行算法 1 | Compress the joint formula across observations | The clause count decreases from 3,808 to 3,512. |
| 运行算法 2 | Decompose into connected components and enumerate diagnoses | The four diagnoses listed above. |
| 运行算法 3 | Decide whether to partition each component further | Six mandatory variables exceed the limit of five. The algorithm skips partitioning at line 04 of the pseudocode. |
| 运行 MOCD | Run the full procedure and verify the diagnoses against the original formula | The same diagnosis set as Algorithm 2. All four timers update. |

**To inspect a partitioning decision**, open **样例库**, search for `201` (Dual-channel difference detection), select the row, and click **运行算法 3**. In a reference run, the algorithm partitioned one of 242 connected components and chose the connecting set `W = {c10}`. Local timing measurements can change this decision. For a stable check, run **运行算法 2** and **运行 MOCD** separately. Both should report the two diagnoses `{c4}` and `{c10}`.

**Timing** is in seconds (秒). A standalone run updates only the selected timer. A full MOCD run reports the sum of the three stage times from that run. Algorithm 2 excludes time spent inside Algorithm 3 to avoid double counting. File I/O, parsing, timing calibration, verification against the original formula, and interface rendering are excluded.

## 3. Import a program and its tests

1. Click **导入程序 TXT** (Import program) above the left pane and select a text file containing one complete C or C++ function. Try the [001 source file](../Benchmarks/Programs/001_三数最大值_程序.txt).
2. Click **导入测试 TXT** (Import tests) above the right pane and select the [matching test file](../Benchmarks/Tests/001_三数最大值_测试.txt).
3. Click **运行 MOCD**. For example 001, compare the result with Section 1.

Write one test per line. Put inputs in parameter order to the left of `->` and a single expected output to the right. Use `0` and `1` for Boolean values.

```text
3 5 8 -> 8
9 6 2 -> 9
2 8 6 -> 8
7 2 10 -> 10
```

- UTF-8 is recommended. The limits are 64 KiB per file, 64 tests per run, and 60 seconds per run.
- The supported subset includes signed 32-bit integers, Booleans, assignments, addition, subtraction, comparisons, logical operations, and conditional branches. Loops, arrays, multiplication, division, and calls to user-defined functions are unsupported.

The library contains 220 single-statement fault variants of 44 base functions, with 1,318 tests in total. The [answer key](../Benchmarks/GroundTruth/参考答案.csv) lists each injected fault and its repair. In the [verification report](../Benchmarks/GroundTruth/核验结果.csv), **失败数** counts tests that produced incorrect outputs on the faulty program. **校验** records whether the checks on the diagnostic tool passed. These generated examples support functional verification. Reproducing the paper’s large-scale performance experiments requires a separate setup.

## 4. Troubleshooting and optional self-check

If no window opens, check that you extracted the entire archive and installed both runtimes listed above. Keep `MOCD_Studio.exe`, `MOCD_Algorithm1.exe`, `libclang.dll`, and `libz3.dll` together in the Release directory.

To run the automated interface check, open PowerShell at the extracted root and paste the following block. The check exits automatically. The expected output is **`test PASS`** followed by exit code **`0`**.

```powershell
Push-Location '.\MOCD'
try {
    & .\bin\x64\Release\MOCD_Studio.exe --verify-simple | Out-Null
    $code = $LASTEXITCODE
    Get-Content -LiteralPath '.\obj\workbench\quick-check.txt'
    $code
} finally {
    Pop-Location
}
```

### Optional build from source

Open the [solution](../MOCD/MOCD_Source_V2.sln) in Visual Studio 2026 with the **Desktop development with C++** workload installed. Select **Release** and **x64**, set **MOCD_Studio** as the startup project, and press **Ctrl + F5**.

The implementations are in [Algorithm1.cpp](../MOCD/Algorithm1.cpp), [Algorithm2.cpp](../MOCD/Algorithm2.cpp), and [Algorithm3.cpp](../MOCD/Algorithm3.cpp). [Worker.cpp](../MOCD/Frontend/Worker.cpp) connects the four buttons to the diagnosis engine. The [project notes in Chinese](../MOCD/README.md) also describe how to regenerate and check the sample library.
