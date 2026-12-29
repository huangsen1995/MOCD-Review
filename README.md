# MOCD · Software fault diagnosis

**[Download MOCD_TXT.zip for Windows x64](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.0.0/MOCD_TXT.zip)** · [Release page](https://github.com/huangsen1995/MOCD-Review/releases/tag/v1.0.0)

The reviewer package contains the desktop application, C++ source code, 220 faulty programs, 1,318 tests, and English and Chinese guides. Use the **MOCD_TXT.zip** asset on the release page. GitHub’s automatic source archives contain only the files in this repository.

1. Extract the whole ZIP and open `README_EN.md`. Double-click `启动MOCD.cmd` or launch `MOCD_Studio\MOCD_Studio\bin\x64\Release\MOCD_Studio.exe`.
2. The first example finds the maximum of three integers. Two of four tests should fail. Choose **D3** to highlight line 7.
3. Change only line 7 from `max = b;` to `max = c;` and press **Ctrl + Enter**. All four tests should pass.

The interface is in Chinese. The English guide identifies each control by its on-screen label. The prebuilt application requires the Microsoft Visual C++ x64 Redistributable and Microsoft Edge WebView2 Runtime.

## 中文说明

**[下载 Windows x64 完整评审包](https://github.com/huangsen1995/MOCD-Review/releases/download/v1.0.0/MOCD_TXT.zip)**

完整解压后，双击 `启动MOCD.cmd`。程序会自动运行 001 三数最大值示例，预期 2 组通过、2 组失败。点击 D3，仅将第 7 行改为 `max = c;`，按 Ctrl + Enter 复查，预期 4 组全部通过。算法操作、样例导入和自检方法见压缩包内的 `README.md`。

## Availability · 公开期限

This release is scheduled to become a draft one year after publication, on **29 December 2027**. The public download will then close. Previously downloaded copies will continue to work.

本次发行计划于 **2027 年 12 月 29 日** 公开满一年后转为草稿，届时停止公开下载。已下载的副本可继续使用。

**SHA-256** · `MOCD_TXT.zip`

```text
bcd9a7ec378b0c8504d8a1d3b9a2ea66674339d71946f4c617febf9917809f3c
```
