# MOCD 程序故障诊断

[English](README.md) · [v1.2.0 发布页](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.2.0) · [更新记录](CHANGELOG.md)

MOCD 根据多条测试观测，找出放松哪些语句的约束后能满足全部观测。输出为全部子集极小诊断。一组诊断中去掉任意一个组件，剩余集合就无法解释所有观测。

## 下载和运行

两个系统的预编译包都包含中文界面、命令行工具、220 个样例和完整实验。解压时请保留隐藏的 `.work` 目录。

|平台|下载|打开软件|复现实验|
|---|---|---|---|
|Ubuntu 24.04 x86-64|[Linux 版](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Linux-x86_64.tar.gz)|`./mocd.sh`|`./mocd.sh run`|
|Windows x64|[Windows 版](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.2.0/MOCD-Windows-x64.zip)|双击 `启动MOCD.cmd`|`run_all.cmd`|

[跨平台源码](https://github.com/huangsen1995/MOCD-Review/archive/refs/tags/v1.2.0.tar.gz) · [Linux 编译和运行指南](Docs/Linux.md) · [Windows 编译和复现步骤](Docs/Reproduction.md)

### Linux 快速启动

在下载目录执行下列命令。需要 Python 3 和浏览器。界面在本机浏览器打开，按 Ctrl+C 退出服务。无桌面环境时可使用 `./mocd.sh check` 运行命令行自检。

```bash
tar -xzf MOCD-Linux-x86_64.tar.gz
cd MOCD-Linux-x86_64
./mocd.sh
```

### 验证首个样例

Windows 桌面版需要 Microsoft Visual C++ x64 运行库及 Edge WebView2 运行时。首次打开会运行 001 三数最大值，预期 2 组通过、2 组失败，得到 4 组子集极小诊断。选择 D3 查看第 7 行，只把该行的 `max = b;` 改成 `max = c;`，按 Ctrl + Enter 后四组测试应全部通过。

[中文操作指南](Docs/UserGuide_CN.md) · [下载校验值](AVAILABILITY.md) · [算法原理](Docs/Algorithm.md) · [分阶段优化与代码补丁](Docs/Optimization.md)

## 六种方法的统一计时（Windows 原始实验）

这批样例来自原评审包，由 44 个基础函数自动生成单语句故障变体，不能代替独立的真实缺陷数据集。220 个程序共有 1,318 条测试。六种方法使用相同的 618 条失败观测，计入每次重新建模、求解和必要的候选组合。启动、源码解析、文件读写和独立核验不计时。每例预热 1 轮，正式测 5 轮取中位数。累计时间为 220 个中位数之和，相对耗时按未舍入的累计值计算。

|方法|累计时间（毫秒）|单例平均（毫秒）|耗时相对 MOCD|与 MOCD 诊断集合相同的例数|
|---|---:|---:|---:|---:|
|**MOCD**|**22.30**|**0.1014**|**1.00 倍**|220|
|CFaults|442.21|2.0100|19.83 倍|108|
|HSD|153.35|0.6971|6.88 倍|220|
|BugAssist|505.64|2.2983|22.68 倍|165|
|SNIPER|514.15|2.3371|23.06 倍|87|
|DC|355.61|1.6164|15.95 倍|220|

![MOCD 与五种方法的逐例运行时间](Results/Figures/预览.png)

每幅图有 220 个点，横轴为 MOCD，纵轴为对应方法。两轴均为对数刻度，虚线上方表示 MOCD 耗时更短。主测和换序复测中，MOCD 在全部 220 个程序上均比另外五种实现更快。

MOCD、HSD、DC 返回的 594 组子集极小诊断完全一致。BugAssist 和 SNIPER 采用 CFaults 项目中的复现。这两种方法及 CFaults 的候选目标存在差异，表中一致例数不表示准确率。每例包含 1 至 10 个故障组件，结论限于这批程序、实现与测试环境。

## 复现与验证

两种系统均使用 64 位 Python 3.12 和 pip。Linux 还需安装 venv，可用 `./mocd.sh run`、`./mocd.sh validate` 和 `./mocd.sh plot` 完成实验、核验与绘图。下列命令适用于 Windows。

- `run_all.cmd` 重新生成输入并运行六种方法，绘图后执行诊断核验。执行 `run_all.cmd 314159` 可更换顺序复测。
- `validate.cmd` 使用全部测试检查程序输出，并独立穷举 30,760 种故障赋值，对照 184,432 个赋值与观测组合。
- `plot.cmd` 按主测数据重画散点图。输出保存在 Reproduced 新目录，原始结果保持不变。
- 完整诊断采用共享投影，超出适用范围时回退到原区域求解。单独的算法按钮保留原演示流程。

[复现步骤](Docs/Reproduction.md) · [计时说明](Docs/Experimental_Setup.md) · [原始记录](Results/RawData/runs.csv) · [逐例耗时](Results/Runtime/逐例耗时_ms.csv) · [诊断核对](Results/Diagnoses/诊断核对.csv) · [高清图](Results/Figures/MOCD_运行时间散点图.png) · [PDF](Results/Figures/MOCD_运行时间散点图.pdf) · [SVG](Results/Figures/MOCD_运行时间散点图.svg) · [可编辑 PPT](Results/Figures/MOCD_运行时间散点图_可编辑版.pptx)

[原版 v1.0.0](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.0.0) · [更新前备份](https://github.com/huangsen1995/MOCD-Review/tree/backup/pre-v1.2.0) · [分发说明](LICENSE) · [第三方许可](THIRD_PARTY.md)
