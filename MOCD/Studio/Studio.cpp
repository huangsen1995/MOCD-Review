#include "Engine.h"
#include "SourceBridge.h"
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <wrl.h>
#include "WebView2/WebView2.h"
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <thread>
#include <stdexcept>

using namespace Microsoft::WRL;
namespace {
HWND windowHandle{};
ComPtr<ICoreWebView2Controller> controller;
ComPtr<ICoreWebView2> web;
constexpr UINT complete = WM_APP + 1, save = WM_APP + 2;
std::thread worker;
std::string report, response, saveText, extension;
bool testing = false, simple = true;
int studioExitCode = 0;

std::string Utf8(const std::wstring& s) {
    const auto n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string data(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), data.data(), n, nullptr, nullptr);
    return data;
}
std::wstring Wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, nullptr, 0);
    if (n <= 0) throw std::runtime_error("文本编码错误");
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, w.data(), n);
    w.pop_back();
    return w;
}

// 界面和讲解所需的源码都编入程序资源，不读取浏览器缓存或旧算例的报告。
std::string Resource(int id) {
    const auto h = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    const auto data = h ? LoadResource(nullptr, h) : nullptr;
    if (!data) throw std::runtime_error("缺少内嵌资源 " + std::to_string(id));
    std::string s(static_cast<const char*>(LockResource(data)), SizeofResource(nullptr, h));
    if (s.find("\xEF\xBB\xBF") == 0) s.erase(0, 3);
    return s;
}

std::wstring Page() {
    if (simple) {
        auto html = Resource(130);
        html.replace(html.find("@STYLE@"),7,Resource(131));
        // 内置静态样例只包含待诊断文本和观测。保留原工作台的命令行入口。
        const std::string data = std::string("const verify = ") + (testing ? "true" : "false")
            + ";\nconst cases = JSON.parse(" + studio::Quote(Resource(133)) + ");\n";
        html.replace(html.find("@SCRIPT@"),8, data + Resource(132) + (testing ? "\n" + Resource(134) : ""));
        return Wide(html);
    }
    auto html = Resource(100);
    std::string code = "[";
    for (int i = 110; i <= 116; ++i)
        code += (i == 110 ? "" : ",") + studio::Quote(Resource(i));
    code += ']';
    html.replace(html.find("@MODULE@"),8,Resource(120));
    html.replace(html.find("@STYLE@"), 7, Resource(101)+"\n"+Resource(121));
    html.replace(html.find("@SCRIPT@"), 8, "const files=" + code + ", selfTest=" +
        (testing ? "true" : "false") + ";\n" + Resource(102) + "\nconst sampleSource="+studio::Quote(Resource(123))+", sampleCSV="+studio::Quote(Resource(124))+";\n"+Resource(122) + (testing ? "\n" + Resource(103) : ""));
    return Wide(html);
}

void Stop(const wchar_t* message) {
    studioExitCode = 1;
    if (testing) std::ofstream(simple ? "obj\\workbench\\quick-check.txt" : "obj\\workbench\\ui-check.txt") << Utf8(message);
    if (!testing) MessageBoxW(windowHandle, message, L"MOCD", MB_ICONERROR);
    PostMessageW(windowHandle, WM_CLOSE, 0, 0);
}
void SizeView() {
    if (controller) {
        RECT bounds{};
        GetClientRect(windowHandle, &bounds);
        // 高 DPI 笔记本在 200% 缩放下可能只有约 450 个逻辑像素的可用高度。
        // 依据所在显示器工作区选择初始视图缩放，普通屏幕保持原有比例。
        if (simple) {
            MONITORINFO monitor{};
            monitor.cbSize=sizeof(monitor);
            if (GetMonitorInfoW(MonitorFromWindow(windowHandle,MONITOR_DEFAULTTONEAREST),&monitor)) {
                const double scale=GetDpiForWindow(windowHandle)/96.0;
                const auto& work=monitor.rcWork;
                const double fitHeight=((work.bottom-work.top)/scale-36.0)/724.0;
                const double fitWidth=((work.right-work.left)/scale-15.0)/1100.0;
                const double zoom=std::clamp(std::min(fitHeight,fitWidth),0.625,1.0);
                double current=1;
                if (SUCCEEDED(controller->get_ZoomFactor(&current)) &&
                    (current-zoom>0.001 || zoom-current>0.001))
                    controller->put_ZoomFactor(zoom);
            }
        }
        controller->put_Bounds(bounds);
    }
}
void Send(const std::string& json) {
    if (web && FAILED(web->PostWebMessageAsJson(Wide(json).c_str()))) Stop(L"无法显示运行结果。");
}
void SaveReport() {
    if (worker.joinable()) return;
    auto ext=std::move(extension); extension.clear();
    auto content=ext.empty() ? report : std::move(saveText);
    if (content.empty()) return;
    wchar_t path[1024] = L"MOCD-诊断记录.txt";
    OPENFILENAMEW dlg{};
    dlg.lStructSize = sizeof(dlg);
    dlg.hwndOwner = windowHandle;
    dlg.lpstrFile = path;
    dlg.nMaxFile = 1024;
    dlg.lpstrFilter = L"文本文件 (*.txt)\0*.txt\0\0";
    dlg.lpstrDefExt = L"txt";
    if (ext=="c" || ext=="cpp") {
        const bool cpp=ext=="cpp";
        wcscpy_s(path,cpp ? L"program.cpp" : L"program.c");
        dlg.lpstrFilter=cpp ? L"C++ (*.cpp)\0*.cpp\0\0" : L"C (*.c)\0*.c\0\0";
        dlg.lpstrDefExt=cpp ? L"cpp" : L"c";
    }
    if (ext=="csv") {
        wcscpy_s(path,L"tests.csv");
        dlg.lpstrFilter=L"CSV (*.csv)\0*.csv\0\0";
        dlg.lpstrDefExt=L"csv";
    }
    dlg.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&dlg)) return;
    std::ofstream file(std::filesystem::path(path), std::ios::binary);
    file << "\xEF\xBB\xBF" << content;
    file.close();
    Send(file ? R"({"saved":true})" : R"({"error":"保存失败，请选择可写目录。"})");
}

// --verify-ui 供工程自检，截图只包含本程序的 WebView 内容。
void Capture(const std::wstring& name) {
    ComPtr<IStream> stream;
    if (FAILED(SHCreateStreamOnFileEx((L"obj\\workbench\\" + name + L".png").c_str(),
        STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE, FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &stream))) {
        Stop(L"无法创建自检截图。"); return;
    }
    const HRESULT captured = web->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, stream.Get(),
        Callback<ICoreWebView2CapturePreviewCompletedHandler>([stream](HRESULT hr) -> HRESULT {
            if (FAILED(hr)) Stop(L"截图失败。");
            else Send(R"({"captured":true})");
            return S_OK;
        }).Get());
    if (FAILED(captured)) Stop(L"无法开始预览。");
}

void Request(const std::wstring& message) {
    if (message == L"save") { PostMessageW(windowHandle, save, 0, 0); return; }
    if (testing && (message == L"home" || message == L"guide" || message == L"rounds" || message == L"branches" || message == L"source" || message == L"fixed" || message == L"selected" || message == L"quick" || message == L"library" || message == L"quick3" || message == L"compact")) {
        Capture(message);
        return;
    }
    if (testing && message.rfind(L"test ", 0) == 0) {
        std::ofstream result(simple ? "obj\\workbench\\quick-check.txt" : "obj\\workbench\\ui-check.txt");
        result << Utf8(message);
        studioExitCode = message == L"test PASS" ? 0 : 2;
        PostMessageW(windowHandle, WM_CLOSE, 0, 0);
        return;
    }
    if (message==L"cancel") { studio::cancel=true; return; }
    if (worker.joinable()) return;
    if (message.rfind(L"export ",0)==0) {
        auto pos=message.find(L'\n');
        if (pos==std::wstring::npos) return;
        extension=Utf8(message.substr(7,pos-7)); saveText=Utf8(message.substr(pos+1));
        PostMessageW(windowHandle,save,0,0); return;
    }
    studio::cancel=false;
    if (message.rfind(L"program ",0)==0) {
        worker=std::thread([request=Utf8(message)]{
            try { response=studio::Analyze(request); }
            catch(const std::exception& e) {
                response="{\"sourceJob\":true,\"error\":"+studio::Quote(e.what())+"}";
            }
            PostMessageW(windowHandle,complete,0,0);
        });
        return;
    }
    if (message.size()>200) return;
    // 所有 C++ 求解均在工作线程执行。完成后在窗口线程更新 WebView。
    const auto request = Utf8(message);
    worker = std::thread([request] {
        try {
            if (request == "lesson") {
                const auto real = studio::Run("run 9 stage 1 0.25 0.1 0 1 10000 -");
                const auto demo = studio::Run("run 9 stage 1 0.25 0.1 1 1 10000 -");
                response = "{\"lesson\":true,\"real\":" + real.json + ",\"demo\":" + demo.json + "}";
            } else {
                auto value = studio::Run(request);
                report = std::move(value.report);
                response = std::move(value.json);
            }
        } catch (const std::exception& e) {
            response = "{\"error\":" + studio::Quote(e.what()) + "}";
        }
        PostMessageW(windowHandle, complete, 0, 0);
    });
}

HRESULT Attach(HRESULT hr, ICoreWebView2Controller* view) {
    if (FAILED(hr) || !view) { Stop(L"创建 WebView2 窗口失败。"); return S_OK; }
    controller = view;
    if (FAILED(view->get_CoreWebView2(&web))) { Stop(L"获取显示组件失败。"); return S_OK; }
    SizeView();
    ComPtr<ICoreWebView2Settings> settings;
    web->get_Settings(&settings);
    settings->put_AreDefaultContextMenusEnabled(FALSE);
    settings->put_AreDevToolsEnabled(FALSE);
    settings->put_IsStatusBarEnabled(FALSE);
    settings->put_IsZoomControlEnabled(FALSE);
    EventRegistrationToken token{};
    // 唯一页面由 NavigateToString 装入，禁止打开外部站点。
    web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
        [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
            LPWSTR uri = nullptr;
            args->get_Uri(&uri);
            const std::wstring address = uri ? uri : L"";
            // NavigateToString 在不同运行时上以 about:blank 或 data: 开头。
            static bool first = true;
            if (!first || (address != L"about:blank" && address.rfind(L"data:", 0) != 0))
                args->put_Cancel(TRUE);
            first = false;
            CoTaskMemFree(uri);
            return S_OK;
        }).Get(), &token);
    web->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
        [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
            return args->put_Handled(TRUE);
        }).Get(), &token);
    web->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
        [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
            LPWSTR s = nullptr;
            if (SUCCEEDED(args->TryGetWebMessageAsString(&s)) && s) {
                try { Request(s); } catch (...) { Stop(L"无法启动计算。"); }
                CoTaskMemFree(s);
            }
            return S_OK;
        }).Get(), &token);
    try {
        if (FAILED(web->NavigateToString(Page().c_str()))) Stop(L"无法加载界面。");
    } catch (...) { Stop(L"无法加载界面资源。"); }
    return S_OK;
}

LRESULT CALLBACK Proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_GETMINMAXINFO: {
        auto info = reinterpret_cast<MINMAXINFO*>(l);
        info->ptMinTrackSize = {880, 640};
        return 0;
    }
    case WM_SIZE: SizeView(); return 0;
    case WM_SETFOCUS:
        if (controller) controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        return 0;
    case WM_DPICHANGED: {
        const auto rect = reinterpret_cast<RECT*>(l);
        SetWindowPos(h, nullptr, rect->left, rect->top, rect->right-rect->left,
                     rect->bottom-rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case complete:
        if (worker.joinable()) worker.join();
        Send(response);
        return 0;
    case save: SaveReport(); return 0;
    case WM_TIMER: Stop(L"自检超时。"); return 0;
    case WM_DESTROY:
        studio::cancel=true;
        if (worker.joinable()) worker.join();
        if (controller) controller->Close();
        web.Reset(); controller.Reset();
        PostQuitMessage(studioExitCode); return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
} // namespace

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR args, int show) {
    const std::wstring options(args);
    testing = options == L"--verify-ui" || options == L"--verify-simple";
    simple = options != L"--classic" && options != L"--verify-ui";
    if (testing) {
        studioExitCode = 2;
        std::error_code err;
        std::filesystem::create_directories(L"obj\\workbench", err);
        if (err) return 1;
        std::ofstream(simple ? "obj\\workbench\\quick-check.txt" : "obj\\workbench\\ui-check.txt") << "test running";
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    WNDCLASSW wc{};
    wc.lpfnWndProc = Proc; wc.hInstance = app;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
    wc.lpszClassName = simple ? L"MOCD_Studio_TXT" : L"MOCD_Studio_V2";
    RegisterClassW(&wc);
    RECT area{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    const auto width = std::min<LONG>(area.right-area.left, MulDiv(1420, GetDpiForSystem(), 96));
    const auto height = std::min<LONG>(area.bottom-area.top, MulDiv(938, GetDpiForSystem(), 96));
    windowHandle = CreateWindowW(wc.lpszClassName, simple ? L"MOCD  ·  程序故障诊断" : L"MOCD Studio V2  ·  程序故障定位", WS_OVERLAPPEDWINDOW,
        (area.right+area.left-width)/2, (area.bottom+area.top-height)/2, width, height, nullptr, nullptr, app, nullptr);
    if (!windowHandle) return 1;
    if (testing) SetTimer(windowHandle, 1, 100000, nullptr);
    if (testing) {
        // WebView2 隐藏时会暂停绘制。把测试窗口放在虚拟桌面外，避免抢占键盘焦点。
        SetWindowLongPtrW(windowHandle, GWL_EXSTYLE, WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE);
        SetWindowPos(windowHandle, nullptr, GetSystemMetrics(SM_XVIRTUALSCREEN) - width - 30,
            0, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
        ShowWindow(windowHandle, SW_SHOWNOACTIVATE);
    } else ShowWindow(windowHandle, show);
    wchar_t path[MAX_PATH]{};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path);
    const auto dir = std::wstring(path) + (simple ? L"\\MOCD_Studio_TXT\\WebView" : L"\\MOCD_Studio_V2\\WebView");
    const auto hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, dir.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [](HRESULT code, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(code) || !env || FAILED(env->CreateCoreWebView2Controller(windowHandle,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(Attach).Get())))
                    Stop(L"无法初始化 Microsoft Edge WebView2 运行时。");
                return S_OK;
            }).Get());
    if (FAILED(hr)) Stop(L"请检查 Microsoft Edge WebView2 运行时。");
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}
