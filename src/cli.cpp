// HigenisCli: 열려 있는 Higenis Studio에 파이프로 명령을 보낸다(에이전트·스크립트용)
//
//   HigenisCli 명령 낱말…          낱말을 띄어 붙인 한 줄을 보낸다   예) HigenisCli set lbl_title text 안녕
//   HigenisCli < 명령.txt          한 줄에 명령 하나(# 줄과 빈 줄은 건너뜀)
//   HigenisCli --pipe 이름 …       다른 창에 보낼 때(도움말 메뉴의 '에이전트 파이프 이름 복사')
//
// 결과 줄은 그대로, "ok 값"은 값만 찍는다. "error …"는 표준 오류로 찍고 끝 코드 1.
// Higenis Studio가 열려 있지 않으면 끝 코드 2.
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

static std::string utf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
static void put(HANDLE h, const std::string& s) {
    DWORD w = 0;
    if (GetFileType(h) == FILE_TYPE_CHAR) {   // 콘솔: 넓은 글자로 써야 한글이 깨지지 않는다
        int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
        std::wstring ws(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), ws.data(), n);
        WriteConsoleW(h, ws.data(), (DWORD)ws.size(), &w, nullptr);
    } else {
        WriteFile(h, s.data(), (DWORD)s.size(), &w, nullptr);
    }
}

int wmain(int argc, wchar_t** argv) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE), err = GetStdHandle(STD_ERROR_HANDLE), in = GetStdHandle(STD_INPUT_HANDLE);
    std::wstring pipe = L"\\\\.\\pipe\\higenis-studio";
    std::string words;
    for (int i = 1; i < argc; i++) {
        std::wstring a = argv[i];
        if (a == L"--pipe" && i + 1 < argc) {
            pipe = argv[++i];
            if (pipe.rfind(L"\\\\.\\pipe\\", 0) != 0) pipe = L"\\\\.\\pipe\\" + pipe;
            continue;
        }
        if (!words.empty()) words += ' ';
        words += utf8(a);
    }
    std::vector<std::string> lines;
    if (!words.empty()) lines.push_back(words);
    else if (GetFileType(in) != FILE_TYPE_CHAR) {   // 표준 입력에서 여러 줄
        std::string all;
        char b[4096];
        DWORD n = 0;
        while (ReadFile(in, b, sizeof b, &n, nullptr) && n > 0) all.append(b, n);
        if (all.size() >= 3 && (unsigned char)all[0] == 0xEF && (unsigned char)all[1] == 0xBB && (unsigned char)all[2] == 0xBF) all.erase(0, 3);
        size_t st = 0;
        while (st < all.size()) {
            size_t e = all.find('\n', st);
            if (e == std::string::npos) e = all.size();
            std::string ln = all.substr(st, e - st);
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (!ln.empty() && ln[0] != '#') lines.push_back(ln);
            st = e + 1;
        }
    } else {
        lines.push_back("help");
    }
    if (lines.empty()) return 0;

    HANDLE h = INVALID_HANDLE_VALUE;
    for (int tries = 0; tries < 20 && h == INVALID_HANDLE_VALUE; tries++) {
        h = CreateFileW(pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_PIPE_BUSY) break;
        WaitNamedPipeW(pipe.c_str(), 500);   // 다른 에이전트가 쓰는 중
    }
    if (h == INVALID_HANDLE_VALUE) {
        put(err, "Higenis Studio가 열려 있지 않습니다 (" + utf8(pipe) + ")\n");
        return 2;
    }
    std::string req;
    for (auto& l : lines) req += l + "\n";
    DWORD w = 0;
    if (!WriteFile(h, req.data(), (DWORD)req.size(), &w, nullptr)) { put(err, "보내지 못했습니다\n"); CloseHandle(h); return 2; }

    // 답: 명령마다 "> 결과" 줄 몇 개와 "ok…"/"error…" 한 줄
    int done = 0, code = 0;
    std::string buf;
    char b[4096];
    DWORD n = 0;
    while (done < (int)lines.size() && ReadFile(h, b, sizeof b, &n, nullptr) && n > 0) {
        buf.append(b, n);
        size_t e;
        while ((e = buf.find('\n')) != std::string::npos) {
            std::string ln = buf.substr(0, e);
            buf.erase(0, e + 1);
            if (ln.rfind("> ", 0) == 0) put(out, ln.substr(2) + "\n");
            else if (ln == "ok") done++;
            else if (ln.rfind("ok ", 0) == 0) { put(out, ln.substr(3) + "\n"); done++; }
            else if (ln.rfind("error", 0) == 0) {
                put(err, (lines.size() > 1 ? lines[done] + ": " : std::string()) + ln + "\n");
                code = 1;
                done++;
            } else put(out, ln + "\n");
        }
    }
    CloseHandle(h);
    if (done < (int)lines.size()) { put(err, "답이 끊겼습니다\n"); return 2; }
    return code;
}
