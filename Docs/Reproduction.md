# Reproducing the 220-program experiment

## Linux x86-64

Extract the [Linux package](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Linux-x86_64.tar.gz) including `.work`. Use `./mocd.sh run` on Ubuntu 24.04 with Python 3.12, venv and pip. The optional seed, validation and plotting commands are in the [Linux guide](Linux.md).

## Windows x64

- **Run the app.** Extract [MOCD-Windows-x64.zip](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Windows-x64.zip) to a writable folder. Open `启动MOCD.cmd`. Windows x64, the Visual C++ x64 runtime and Edge WebView2 Runtime are required. No Python or compiler is needed for the prebuilt app.
- **Reproduce with prebuilt helpers.** Extract [MOCD-Windows-x64.zip](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Windows-x64.zip), including its .work directory. Use 64-bit CPython 3.12 with pip. The first run checks and installs pinned packages in a private environment when needed. No Visual Studio build is required with this package.
- **Rebuild from source.** Clone this repository or extract [the source archive](https://github.com/huangsen1995/MOCD-Review/archive/refs/tags/v1.2.0.tar.gz). Install Visual Studio 2026 with Desktop development with C++ and the Windows SDK. The build locates MSVC using vswhere. An x64 Native Tools prompt or VCVARS64 pointing to vcvars64.bat also works. The first run downloads the two native runtime DLLs from pinned wheels and verifies them. The C++ project, headers, import libraries and baseline sources are included.

Use an ordinary writable directory with a short path. Internet access is required for missing Python packages or runtime DLLs. To choose a Python executable, set MOCD_PYTHON to the full path to its python.exe. Otherwise the launcher tries the Windows Python launcher for 3.12, then python.exe. The virtual environment lives under .work/venv and never modifies the global environment.

## Commands from the extracted root

|Command|Purpose|
|---|---|
|`build_studio.cmd`|Restore native libraries and build the desktop application and CLI.|
|`build.cmd`|Rebuild the application, model exporter, timing DLL and tests from a source checkout.|
|`run_all.cmd`|Run all six methods with seed 20261231, create the plots, then run validation.|
|`run_all.cmd 314159`|Repeat in a different order.|
|`validate.cmd`|Run the CLI and independent checks without collecting new timing measurements.|
|`plot.cmd`|Redraw the published main run without a compiler. Recheck the point positions in the SVG and archived editable PPTX.|

Each analysis creates a new folder under Reproduced. The original [Results](../Results) remain unchanged. The program verifies [their checksums](../Results/SHA256SUMS) before analysis. Each new benchmark generates figures from its own measurements. The editable slide in the archive is the original measurement snapshot and does not change with a rerun.

The script checks exact baseline source hashes before use. For changes to baseline implementations, record the new versions separately. To change C++ code, work from the source checkout so the runner recompiles it. The experiment bundle checks its prebuilt inputs and refuses mismatches.

## Expected checks

The full run prepares 220 programs and 618 failed observations from 1,318 tests. The key checks are 6,600 timed calls plus 1,320 warmups, 1,100 plotted point pairs, 30,760 fault assignments and 594 minimal diagnoses. See [measurement boundaries](Experimental_Setup.md). The unmodified CFaults helper may issue a Python warning about an escape sequence in a regular expression.

## 中文复现步骤

Linux 请参阅 [Linux 运行指南](Linux.md)。Windows 用户可按以下步骤操作。

1. 只使用软件时，完整解压 Windows 包，双击根目录的启动脚本。第一例可按[中文指南](UserGuide_CN.md)操作。
2. 复现实验时请完整解压 Windows 包，保留 .work 目录。安装 64 位 Python 3.12 和 pip，双击 run_all.cmd。首次运行可能联网安装锁定版本的 Python 包。用命令行运行可以保留控制台记录。
3. 从源码重新编译时安装 Visual Studio 2026 的 C++ 桌面开发工作负载及 Windows SDK。根目录执行 build.cmd 或直接运行 run_all.cmd。若只编译桌面程序，执行 build_studio.cmd。
4. 在 Reproduced 的新目录查看本次结果。plot.cmd 重画已发表的主测数据。validate.cmd 单独核对诊断、投影和穷举结果。计算机及负载差异会影响计时，请优先比较完整集合和相同口径下的逐例读数。
