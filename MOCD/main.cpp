#include "Frontend/Source.h"
#include "Example2.h"
#include "Example9.h"
#include "Example8.h"
#include "CrossBranch.h"
#include "Verify2.h"
#include "Verify3.h"
#include "Example7.h"
#include "Example4.h"
#include <exception>
#include <iostream>
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
    if (argc==2 && std::string(argv[1])=="--source") return source::Worker();
#ifdef _WIN32
    const UINT oldCP = GetConsoleOutputCP();
    if (oldCP) SetConsoleOutputCP(CP_UTF8);
#endif
    int status = 0;
    try {
        const std::string mode = argc > 1 ? argv[1] : "all";
        const bool suite = mode == "all" || mode == "alg3";
        if (argc > 2 || (!suite && mode != "shared" && mode != "9" && mode != "2" && mode != "4" && mode != "7" &&
                           mode != "8" && mode != "fig3" && mode != "3" && mode != "check")) {
            std::cerr << "用法  MOCD_Algorithm1.exe [all|2|4|7|8|9|fig3|shared|alg3|check]\n";
            status = 2;
        } else {
            if (suite || mode == "2") mocd::RunExample2();
            if (suite || mode == "7") mocd::RunExample7();
            if (suite || mode == "4") mocd::RunExample4();
            if (suite || mode == "8") mocd::RunExample8();
            if (suite || mode == "fig3" || mode == "3") mocd::RunFigure3();
            if (suite || mode == "9") mocd::RunExample9();
            if (suite || mode == "shared") mocd::RunSharedTest();
            if (suite || mode == "check") {
                mocd::RunAlgorithm2Checks();
                mocd::RunAlgorithm3Checks();
            }
            if (mode != "check") std::cout << "结果已写入当前工作目录下的 output 文件夹。\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "[FAIL] " << e.what() << '\n';
        status = 1;
    }
    std::cout.flush();
#ifdef _WIN32
    if (oldCP) SetConsoleOutputCP(oldCP);
#endif
    return status;
}
