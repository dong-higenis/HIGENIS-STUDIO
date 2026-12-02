// Higenis Studio for LVGL — Win32 창(platform_win32.cpp): 시작 순서와 재생이 쓰는 것
#pragma once
#include <string>
#include <windows.h>

namespace win32 {
bool open(HINSTANCE inst, int winW, int winH, float dpi, bool scripted);   // 창, Direct3D, ImGui 백엔드(dpi 0: 모니터에 맞춤 → g.S). 실패하면 알리고 false
void show(bool visible);             // 이제부터 프레임을 그린다
void run();                          // 끝낼 때까지 메시지와 프레임(할 일이 없으면 잔다)
void close();
HWND window();
bool imeContext();                   // 창에 입력기가 붙어 있는가
std::string imeDebug();              // 재생 로그용 입력기 상태
std::wstring exeDir();
std::string readAll(const std::wstring& path);
}
