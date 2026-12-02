#include "agentpipe.h"

#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace agentpipe {
namespace {

std::mutex g_mu;
std::condition_variable g_cv;
std::deque<std::string> g_in;     // 받은 줄(아직 꺼내지 않은 것)
std::string g_out;                // 보낼 답
int g_waiting = 0;                // 이번에 받은 줄 가운데 아직 답하지 않은 수
std::atomic<bool> g_run{false}, g_conn{false};
std::atomic<unsigned long long> g_last{0};   // 마지막으로 연결·명령·끊김이 있었던 때(GetTickCount64, 0은 아직 없음)
HWND g_wake = nullptr;
std::wstring g_name;

void touch() { g_last = GetTickCount64(); }

void serve(HANDLE h) {
    std::string buf;
    char chunk[4096];
    while (g_run) {
        BOOL ok = ConnectNamedPipe(h, nullptr);
        if (!ok && GetLastError() != ERROR_PIPE_CONNECTED) { Sleep(50); continue; }
        if (!g_run) break;
        g_conn = true;
        touch();
        if (g_wake) PostMessageW(g_wake, WM_APP + 7, 0, 0);   // 연결 표시를 바로 그린다
        buf.clear();
        for (;;) {
            DWORD n = 0;
            if (!ReadFile(h, chunk, sizeof chunk, &n, nullptr) || n == 0) break;
            buf.append(chunk, n);
            int got = 0;
            {
                std::lock_guard<std::mutex> lk(g_mu);
                size_t e;
                while ((e = buf.find('\n')) != std::string::npos) {
                    std::string ln = buf.substr(0, e);
                    buf.erase(0, e + 1);
                    if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                    g_in.push_back(ln);
                    got++;
                }
                g_waiting += got;
            }
            if (!got) continue;
            touch();
            if (g_wake) PostMessageW(g_wake, WM_APP + 7, 0, 0);
            std::string out;
            {
                std::unique_lock<std::mutex> lk(g_mu);
                g_cv.wait(lk, [] { return g_waiting == 0 || !g_run; });
                out.swap(g_out);
            }
            DWORD w = 0;
            if (!out.empty() && !WriteFile(h, out.data(), (DWORD)out.size(), &w, nullptr)) break;
            if (!g_run) break;
        }
        {   // 끊긴 연결의 남은 일은 버린다
            std::unique_lock<std::mutex> lk(g_mu);
            g_cv.wait(lk, [] { return g_waiting == 0 || !g_run; });
            g_out.clear();
        }
        FlushFileBuffers(h);
        DisconnectNamedPipe(h);
        touch();
        g_conn = false;
        if (g_wake) PostMessageW(g_wake, WM_APP + 7, 0, 0);
    }
    CloseHandle(h);
}

HANDLE open(const std::wstring& full, bool first) {
    return CreateNamedPipeW(full.c_str(), PIPE_ACCESS_DUPLEX | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
                            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1 << 16, 1 << 16, 0, nullptr);
}

}  // namespace

bool start(void* wakeHwnd, const std::wstring& name) {
    if (g_run) return true;
    g_wake = (HWND)wakeHwnd;
    std::wstring full = L"\\\\.\\pipe\\" + name;
    HANDLE h = open(full, true);
    if (h == INVALID_HANDLE_VALUE) {   // 다른 창이 이미 쓰고 있다
        full += L"-" + std::to_wstring(GetCurrentProcessId());
        h = open(full, true);
    }
    if (h == INVALID_HANDLE_VALUE) return false;
    g_name = full;
    g_run = true;
    std::thread(serve, h).detach();
    return true;
}

void stop() {
    if (!g_run) return;
    g_run = false;
    g_cv.notify_all();
    // 연결을 기다리는 스레드를 깨운다
    HANDLE c = CreateFileW(g_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (c != INVALID_HANDLE_VALUE) CloseHandle(c);
}

bool pending() {
    std::lock_guard<std::mutex> lk(g_mu);
    return !g_in.empty();
}

bool next(std::string& line) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_in.empty()) return false;
    line = g_in.front();
    g_in.pop_front();
    return true;
}

void reply(const std::string& text) {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_out += text;
        if (g_out.empty() || g_out.back() != '\n') g_out += '\n';
        if (g_waiting > 0) g_waiting--;
    }
    g_cv.notify_all();
}

bool connected() { return g_conn; }
double idleSeconds() {
    if (g_conn) return 0;
    const unsigned long long t = g_last;
    return t ? (GetTickCount64() - t) / 1000.0 : 1e9;
}
std::wstring pipeName() { return g_name; }

}  // namespace agentpipe
