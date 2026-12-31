#pragma once
#include "Algorithm2.h"

namespace mocd {
// 控制台与可视化工程共享同一份输入。构造输入时不读取任何预期诊断或输出文件。
struct Sample {
    Program program;
    std::vector<Observation> observations;
    Options options;
};
Sample Input2();
Sample Input4();
Sample Input7();
Sample Input8();
Sample InputFigure3();
Sample InputShared();
Result Input9();   // 例9从四条 CNF 子句开始，不经过算法1
Algorithm2Options TeachingOptions();
} // namespace mocd
