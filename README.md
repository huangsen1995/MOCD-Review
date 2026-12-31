# MOCD · Software fault diagnosis

[中文说明](README_CN.md) · [v1.2.0 release](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.2.0) · [Version history](CHANGELOG.md)

MOCD finds **inclusion-minimal sets of statements** whose relaxation allows a program to satisfy all observations. This release includes a Linux application, a Windows desktop application, C++ source and a reproducible comparison of six implementations on 220 faulty programs. These are generated single-statement variants of 44 functions from the reviewer kit. They provide evidence for this corpus only.

[Linux x86-64](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Linux-x86_64.tar.gz) · [Windows x64](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Windows-x64.zip) · [Source](https://github.com/huangsen1995/MOCD-Review/archive/refs/tags/v1.2.0.tar.gz) · [Checksums](AVAILABILITY.md)

Both packages include Studio, the command-line tools, the 220 examples and the experiment kit. Keep the hidden `.work` directory when extracting.

## Linux quick start

Tested on Ubuntu 24.04 x86-64. Python 3 and a browser are sufficient for the prebuilt Studio. Run these commands from the download directory.

```bash
tar -xzf MOCD-Linux-x86_64.tar.gz
cd MOCD-Linux-x86_64
./mocd.sh
```

The interface opens in your browser on the local machine. Press Ctrl+C in the terminal to stop it. For a headless check use `./mocd.sh check`. For the full comparison use `./mocd.sh run` with Python 3.12, venv and pip. [Linux guide and build instructions](Docs/Linux.md)

## Try a diagnosis

1. On Linux, start Studio as shown above. On Windows, extract the **Windows x64** package and double-click [启动MOCD.cmd](启动MOCD.cmd). The interface is in Chinese. The [English walkthrough](Docs/UserGuide.md) identifies each control.
2. Example 001 computes the maximum of three integers. Two of the four tests fail. The application displays four minimal diagnoses. Select **D3** to highlight line 7.
3. Change only line 7 from `max = b;` to `max = c;` and press **Ctrl + Enter**. All four tests should pass.

The Windows desktop app requires the Microsoft Visual C++ x64 Redistributable and Edge WebView2 Runtime. The prebuilt app needs no compiler or Python.

## Reproduce the comparison

On Windows, extract the **Windows x64** package, keep the .work folder, and use 64-bit Python 3.12. Run the following commands from the extracted root in PowerShell. Each command writes to a new directory under Reproduced. For a source checkout, install the Visual Studio C++ tools first.

```powershell
.\run_all.cmd
.\run_all.cmd 314159
```

The first command rebuilds the inputs, benchmarks all six methods, draws the plots and checks the diagnoses. The second changes the order. Run `plot.cmd` to reproduce just the published figures or `validate.cmd` to run the checks. [Build and reproduction guide](Docs/Reproduction.md)

## Archived Windows results on 220 programs

MOCD, HSD and DC returned identical sets of **594 minimal diagnoses** across the corpus. MOCD took less time than each comparison implementation on every program in both the main and reordered runs.

|Method|Cumulative time (ms)|Mean per program (ms)|Time / MOCD|Programs with the same diagnosis sets as MOCD|
|---|---:|---:|---:|---:|
|**MOCD**|**22.30**|**0.1014**|**1.00×**|220|
|CFaults|442.21|2.0100|19.83×|108|
|HSD|153.35|0.6971|6.88×|220|
|BugAssist|505.64|2.2983|22.68×|165|
|SNIPER|514.15|2.3371|23.06×|87|
|DC|355.61|1.6164|15.95×|220|

![Runtime of each comparison method versus MOCD, in milliseconds](Results/Figures/预览.png)

Each panel plots 220 paired medians on logarithmic axes. The horizontal axis is MOCD time and the vertical axis is the named method's time. Points above the diagonal favor MOCD. Each method ran once for warmup and five times for measurement per program. Cumulative times sum the 220 medians. These are modeling and solving times, excluding process startup, parsing and independent auditing.

All methods used the same 618 failing observations from 1,318 tests. The separate exhaustive check used all tests. The corpus has 1 to 10 components per program. Timings depend on the host, implementation and output objective. BugAssist and SNIPER use the CFaults reproductions. Their outputs and CFaults outputs need not match the full family of minimal diagnoses. The final column measures agreement, not accuracy.

[Protocol](Docs/Experimental_Setup.md) · [Raw measurements](Results/RawData/runs.csv) · [Per-program times](Results/Runtime/逐例耗时_ms.csv) · [Diagnoses](Results/Diagnoses/诊断核对.csv) · [PDF](Results/Figures/MOCD_运行时间散点图.pdf) · [Editable PowerPoint](Results/Figures/MOCD_运行时间散点图_可编辑版.pptx)

## Code and experimental materials

|Directory|Contents|
|---|---|
|[MOCD](MOCD)|C++ project, desktop UI and CLI. [Shared projection](Docs/Algorithm.md) retains the regional path as a fallback.|
|[Benchmarks](Benchmarks)|Programs, tests, injected faults and reference results|
|[Baselines](Baselines)|Pinned sources for the five comparisons and upstream notices|
|[Experiments](Experiments)|Build, timing, validation and figure generation|
|[Results](Results)|Main measurements, reordered trial, verification and historical runs|
|[Docs](Docs)|User guides, [optimization history](Docs/Optimization.md), source patches and reproducibility notes|

[Distribution notice](LICENSE) · [Third-party notices](THIRD_PARTY.md) · [Original v1.0.0 package](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.0.0) · [Pre-upgrade repository](https://github.com/huangsen1995/MOCD-Review/tree/backup/pre-v1.2.0)
