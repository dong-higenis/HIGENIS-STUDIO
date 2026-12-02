// Higenis Studio 진입점: Win32 창, Direct3D 11, 파일 대화상자
//
//   HigenisStudio.exe [도면.hg]                         도면 열기
//   HigenisStudio.exe 도면.hg --export 폴더              창 없이 C 코드 내보내기 (빌드 스크립트용)
//   HigenisStudio.exe --script 파일 [--size 1600x1000]   입력을 재생하고 화면을 PNG로 저장 (자체 점검용)
#include "automation.h"
#include "agentpipe.h"
#include "docio.h"
#include "export.h"
#include "fontface.h"
#include "fontgen.h"
#include "lvhost.h"
#include "platform.h"
#include "ui.h"
#include "win32host.h"

#include <objbase.h>
#include <shellapi.h>

#include <string>
#include <vector>

// ───────────────────────── 시작 ─────────────────────────
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring openPath, exportDir, scriptPath, logPath, pipeName;
    int winW = 1520, winH = 940;
    float dpi = 0;
    bool arduino = false;
    for (int i = 1; i < argc; i++) {
        std::wstring a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::wstring(argv[++i]) : std::wstring(); };
        if (a == L"--export") exportDir = next();
        else if (a == L"--arduino") { exportDir = next(); arduino = true; }
        else if (a == L"--script") scriptPath = next();
        else if (a == L"--log") logPath = next();
        else if (a == L"--pipe") pipeName = next();
        else if (a == L"--dpi") dpi = (float)_wtof(next().c_str());
        else if (a == L"--size") swscanf_s(next().c_str(), L"%dx%d", &winW, &winH);
        else openPath = a;
    }
    LocalFree(argv);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    fontface::setDir(win32::exeDir() + L"\\assets\\fonts");
    Document doc = makeDemoDocument();
    if (!openPath.empty()) {
        std::string err;
        if (!loadDocument(doc, openPath, err)) {
            if (exportDir.empty()) MessageBoxW(nullptr, (L"도면을 열 수 없습니다.\n" + openPath + L"\n" + utf8ToWide(err)).c_str(), L"Higenis Studio", MB_ICONWARNING);
            return 2;
        }
    }
    std::wstring assets = win32::exeDir() + L"\\assets";
    const bool fontOk = fontgen::load(assets + L"\\fonts\\IBMPlexSansKR-Regular.ttf");
    fontface::setDir(assets + L"\\fonts");
    fontgen::loadView(assets + L"\\fonts\\Montserrat-Medium.ttf", assets + L"\\fonts\\HigenisSymbols.ttf");
    if (!exportDir.empty()) {   // 창 없이 내보내기
        if (!fontOk) return 4;  // 한글 글꼴 없이 내보내면 장치에서 글자가 빈다
        if (arduino) {
            const std::vector<GenFile> fs = generateArduino(doc, "A");
            int kept = 0;
            const std::wstring sk = exportDir + L"\\" + utf8ToWide(sketchName(doc));
            if (writeFiles(fs, sk, kept) != (int)fs.size()) return 3;
            removeStale(fs, sk);
            return 0;
        }
        const std::vector<GenFile> fs = generateCode(doc, "A");
        int kept = 0;
        if (writeFiles(fs, exportDir, kept) != (int)fs.size()) return 3;
        removeStale(fs, exportDir);
        return 0;
    }

    if (!fontOk || GetFileAttributesW((assets + L"\\fonts\\BarlowCondensed-Regular.ttf").c_str()) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(nullptr, (L"글꼴을 찾을 수 없습니다. HigenisStudio.exe 옆에 assets 폴더가 있어야 합니다.\n" + assets).c_str(), L"Higenis Studio", MB_ICONERROR);
        return 1;
    }

    const bool scripted = !scriptPath.empty();
    if (scripted) automation::loadScript(scriptPath, logPath);

    if (!win32::open(inst, winW, winH, dpi, scripted)) return 1;
    uiInit(g.S, wideToUtf8(assets));

    if (scripted) lvhost::manualClock();
    lvhost::init(doc.resW, doc.resH, doc.depth);
    g.doc = doc;
    g.path = openPath;
    g.hist.reset(g.doc, 0, 0, openPath.empty() ? "예제 도면" : "도면 열기");

    win32::show(!scripted);
    // 에이전트 파이프: 보통은 켜고, 재생(자체 점검)에서는 --pipe로 이름을 줄 때만
    if (!scripted || !pipeName.empty()) agentpipe::start(win32::window(), pipeName.empty() ? L"higenis-studio" : pipeName);
    win32::run();

    agentpipe::stop();
    const int fails = automation::finish();
    win32::close();
    CoUninitialize();
    return fails ? 1 : 0;
}
