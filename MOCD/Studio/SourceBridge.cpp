#include "SourceBridge.h"
#include <windows.h>
#include <filesystem>
#include <stdexcept>
#include <algorithm>

namespace studio {
namespace {
struct Handle {
    HANDLE value=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    void Close() { if (value && value!=INVALID_HANDLE_VALUE) CloseHandle(value); value=nullptr; }
    ~Handle() { Close(); }
};
void Check(bool ok) {
    if (!ok) throw std::runtime_error("无法启动或连接源码引擎，请检查同目录中的程序和 DLL");
}
}
// 仅运行本工程的 --source 分析器，源文本走标准输入，不拼入命令行或交给系统执行。
std::string Analyze(const std::string& request) {
    auto cut=request.find('\n');
    if (cut==std::string::npos) throw std::invalid_argument("缺少分析请求");
    auto limit=std::clamp(std::stoi(request.substr(8,cut-8)),1,600)*1000ULL;
    wchar_t exe[32768]{};
    Check(GetModuleFileNameW(nullptr,exe,32768)!=0);
    auto dir=std::filesystem::path(exe).parent_path();
    auto file=(dir/L"MOCD_Algorithm1.exe").wstring();
    std::wstring cmd=L"\""+file+L"\" --source";
    Handle readIn,writeIn,readOut,writeOut,nullFile,proc,thread;
    SECURITY_ATTRIBUTES sec{sizeof(SECURITY_ATTRIBUTES),nullptr,TRUE};
    Check(CreatePipe(&readIn.value,&writeIn.value,&sec,0)!=0);
    Check(CreatePipe(&readOut.value,&writeOut.value,&sec,0)!=0);
    Check(SetHandleInformation(writeIn.value,HANDLE_FLAG_INHERIT,0)!=0);
    Check(SetHandleInformation(readOut.value,HANDLE_FLAG_INHERIT,0)!=0);
    nullFile.value=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_WRITE|FILE_SHARE_READ,&sec,OPEN_EXISTING,0,nullptr);
    STARTUPINFOW info{};
    info.cb=sizeof(info); info.dwFlags=STARTF_USESTDHANDLES;
    info.hStdInput=readIn.value; info.hStdOutput=writeOut.value; info.hStdError=nullFile.value;
    PROCESS_INFORMATION pi{};
    Check(CreateProcessW(file.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,
                         nullptr,dir.c_str(),&info,&pi)!=0);
    proc.value=pi.hProcess; thread.value=pi.hThread;
    readIn.Close(); writeOut.Close();
    try {
        auto start=GetTickCount64();
        DWORD n=0;
        for (auto i=cut+1;i<request.size();i+=n)
            Check(WriteFile(writeIn.value,request.data()+i,static_cast<DWORD>(request.size()-i),&n,nullptr) && n);
        writeIn.Close();
        std::string result;
        char buf[32768];
        while (true) {
            if (cancel) throw std::runtime_error("已停止，本次未产生完整诊断");
            if (GetTickCount64()-start>limit) throw std::runtime_error("分析超时，请缩小程序规模或延长时限");
            DWORD available=0;
            bool ended=WaitForSingleObject(proc.value,0)==WAIT_OBJECT_0;
            if (!PeekNamedPipe(readOut.value,nullptr,0,nullptr,&available,nullptr) || !available) {
                if (ended) break;
                Sleep(6); continue;
            }
            Check(ReadFile(readOut.value,buf,std::min<DWORD>(available,sizeof(buf)),&n,nullptr)!=0);
            result.append(buf,n);
            if (result.size()>16000000) throw std::runtime_error("结果超过 16 MB，请缩小分析规模");
        }
        DWORD code=1;
        Check(GetExitCodeProcess(proc.value,&code) && code==0 && !result.empty() && result.back()=='}');
        return result;
    } catch (...) {
        // 停止只作用于本窗口创建的子进程，不触碰其他工程或已打开的 VS。
        if (WaitForSingleObject(proc.value,0)==WAIT_TIMEOUT) {
            TerminateProcess(proc.value,2);
            WaitForSingleObject(proc.value,3000);
        }
        throw;
    }
}
} // namespace studio
