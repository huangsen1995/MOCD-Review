# MOCD Studio · 程序故障诊断

默认打开简洁版，使用内置样例 001 三数最大值。选择 D3 查看第 7 行，将该行改成 max = c; 后按 Ctrl + Enter，四组测试应当全部通过。点击样例库即可载入其他程序和配套测试，也可以分别导入两个 TXT 文件，详见[中文说明](../Docs/UserGuide_CN.md)。

## Linux 编译与运行

在仓库根目录运行 `./mocd.sh build`，然后执行 `./mocd.sh` 打开浏览器界面。请参阅 [Linux 指南](../Docs/Linux.md)。

## Windows 编译与运行

请先运行根目录的 build_studio.cmd 恢复依赖。用已安装“使用 C++ 的桌面开发”的 Visual Studio 2026 打开 MOCD_Source_V2.sln，选 Release 和 x64，启动项目为 MOCD_Studio。按 Ctrl + F5 运行。构建时先生成分析进程并复制 DLL，再生成图形程序。需要 Windows x64、Visual C++ 运行库和 Edge WebView2 运行时。

工程根目录下运行 StartStudio.cmd 启动简洁版。运行 bin\x64\Release\MOCD_Studio.exe --classic 打开原界面。

## 代码导读

四个候选解释分别为 {c1}、{c2,c3}、{c5}、{c6}。它们表示放松相应组件后可满足全部观测，并不代表四处都需要修改。第 7 行的修复来自函数规格。组件编号按源码次序分配。

- `Frontend/SourceParser.cpp` 使用 libclang 读取语法树，`Frontend/Lower.cpp` 建立路径守卫与位级 SSA，`Frontend/Worker.cpp` 连接原算法和 Z3 查询。
- `Algorithm1.cpp` 实现区域压缩和原式构建，`Algorithm2.cpp` 负责自然分解与枚举，`Algorithm3.cpp` 实现两阶段分割选择，`MinDiag.cpp` 缩减候选并阻塞其超集。`Verify2.cpp` 在原始公式上检查诊断。
- 仅支持受限的 int / bool 单函数、条件分支、赋值、加减和常用输入输出。界面对导入源码进行解析和电路模拟，不直接执行用户程序。暂不支持循环、数组和任意函数调用。
- `ThirdParty` 在执行 build_studio.cmd 后包含 libclang 18.1.1 和 Z3 4.13.4 的 Windows x64 DLL、链接库、头文件、来源和许可证。`Studio/WebView2` 包含 SDK 头文件、静态加载库和随附许可。预编译依赖仅供 Windows 版使用。

- Studio/Quick.html、Quick.css、Quick.js 实现简洁版，Studio/Cases.json 是内置的 220 组程序和测试。源码及测试在本地处理。
- Frontend/Worker.cpp 识别 alg1、alg2、alg3 和 mocd 四种模式。算法 2 单独运行只使用自然分解。完整运行时算法 2 调用算法 3，采用排除重叠的计时方式，三个阶段的秒数相加得到总时间。
- Studio/QuickCheck.js 自检 TXT 导入、错误输入、四种运行、样例切换、可疑行、修复和取消。

## 开发者自检

在工程根目录运行，等待程序退出后查看相应的文本报告。

    bin\x64\Release\MOCD_Studio.exe --verify-simple
    bin\x64\Release\MOCD_Studio.exe --verify-ui

简洁版报告位于 obj\workbench\quick-check.txt，原版报告位于 obj\workbench\ui-check.txt。

如需重新生成样例，在 VS 2026 的 x64 Native Tools 命令行中，从工程根目录依次运行以下命令。需要 Python 3 和 MSVC。生成器将更新 Studio\Cases.json 并在 obj\corpus 中写入校验依据。重新生成后请重新构建解决方案，以更新内嵌资源。

    python Samples\GenerateCases.py Cases
    python Samples\VerifyCases.py Cases

核验脚本读取 Release 版分析进程和生成的校验依据，逐例检查四种运行方式、原生执行输出、极小诊断集合的一致性与注入语句的命中情况，结果位于 obj\corpus\check.csv。脚本只编译生成器自身定义的样例。桌面版使用现有样例无需安装 Python 或 Visual Studio。

本包用于功能演示和算法核验。算法 3 的本机微计时仅用于分割选择，不能据此复现论文的大规模实验耗时。
