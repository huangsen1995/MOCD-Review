# MOCD for Linux · Linux 运行指南

[中文步骤](#中文步骤) · [English instructions](#english-instructions) · [v1.2.0](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.2.0)

## 中文步骤

### 打开中文界面

预编译包面向 **Ubuntu 24.04 x86-64**。请使用含 Python 3 的桌面环境和现代浏览器。下载 [MOCD-Linux-x86_64.tar.gz](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Linux-x86_64.tar.gz)，在下载目录运行下列命令。请保留解压后的隐藏目录 `.work`，里面存放了编译好的程序和运行库。

```bash
tar -xzf MOCD-Linux-x86_64.tar.gz
cd MOCD-Linux-x86_64
./mocd.sh
```

浏览器会打开仅监听 `127.0.0.1` 的本机页面。如果没有自动打开，请在本机浏览器访问终端打印的完整地址。导入的程序和测试数据由本机 C++ 进程处理。每个请求最多运行 60 秒。关闭网页后，在终端按 Ctrl+C 退出服务。

首次运行会载入 001 三数最大值。第 1 和第 4 组测试应失败，诊断区显示 4 组候选。点击 D3，将第 7 行的 `max = b;` 改成 `max = c;`，按 Ctrl+Enter。4 组测试应全部通过。详见[操作指南](UserGuide_CN.md)。

### 无图形界面与复现实验

`./mocd.sh check` 直接运行命令行算法自检，无需浏览器。复现实验需要 Python 3.12、venv 和 pip。首次运行会从 PyPI 安装[指定版本的包](../Experiments/requirements.txt)到 `.work/linux/venv`。Ubuntu 24.04 缺少依赖时可以先运行 `sudo apt install python3-venv python3-pip`。如需中文坐标轴，可安装 `fonts-noto-cjk`。没有对应字体时绘图使用英文轴名。

|命令|作用|
|---|---|
|`./mocd.sh gui --no-browser`|只打印本机页面地址，不自动启动浏览器|
|`./mocd.sh all`|运行论文示例与算法核验，结果写入 `output/`|
|`./mocd.sh run`|重新生成输入，运行六种方法，绘图并核验 220 个样例|
|`./mocd.sh run 314159`|使用另一随机种子更换执行次序|
|`./mocd.sh validate`|使用全部观测和穷举方法核对极小诊断|
|`./mocd.sh plot`|用原始测量数据重画散点图，核对 SVG 与可编辑 PPT 坐标|

每次实验写入 `Reproduced/` 的独立子目录。运行成功时应看到 220 个程序、1,318 组测试、618 组失败观测、30,760 种故障赋值、184,432 项观测核验和 594 组极小诊断。请在同一台机器上比较运行时间。仓库中的原始图表保留了 Windows 主测数据。

### 从源码编译

在 Ubuntu 24.04 x86-64 安装下列工具，然后在仓库根目录构建。构建脚本下载固定版本的 Linux libclang 和 Z3，校验 SHA-256 后提取共享库。可用 `MOCD_JOBS=4 ./mocd.sh build` 调整并行度。修改源码后建议在干净的 Git 工作目录中重新编译。ARM64 尚不支持。

```bash
sudo apt install build-essential cmake binutils zlib1g-dev python3 python3-venv python3-pip
./mocd.sh build
./mocd.sh check
```

## English instructions

Use the [prebuilt archive](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Linux-x86_64.tar.gz) on **Ubuntu 24.04 x86-64**. Keep the hidden `.work` directory. Extract it with `tar -xzf MOCD-Linux-x86_64.tar.gz`, enter `MOCD-Linux-x86_64` and run `./mocd.sh`. The Chinese Studio opens in your browser. It uses the local C++ worker over a private loopback URL. Press Ctrl+C in the terminal to stop it. See the [walkthrough](UserGuide.md) for an example repair.

Use `./mocd.sh check` for headless checks, `./mocd.sh all` for the paper examples, or `./mocd.sh run` for the full six-method experiment. Use Python 3.12 with venv and pip for experiments. Set `MOCD_PYTHON` to a full Python executable path if needed. The first experiment may need network access to install pinned dependencies. Each run writes to a new folder under `Reproduced/`. Compare the diagnosis sets across platforms and timings within a single environment.

To build from a Git checkout on Ubuntu, install the packages listed above and run `./mocd.sh build`. This uses CMake, GCC, zlib and the pinned x86-64 libraries in [native.py](../Linux/native.py). The first build needs internet access. The `--classic` WebView2 interface remains Windows-only. [Automated Linux tests](https://github.com/huangsen1995/MOCD-Review/actions/workflows/linux.yml) exercise a freshly extracted package in Chrome and verify the CLI, plots and all 220 cases.
