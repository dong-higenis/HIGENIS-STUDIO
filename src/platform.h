// Higenis Studio for LVGL — 플랫폼(Win32) 함수
#pragma once
#include <cstdint>
#include <string>

void platformUploadCanvas(const uint32_t* bgra, int w, int h, int prescale, int slot = 0);   // 0 화면, 1 비침, 2 표준도 견본, 3 그림 견본, 4 글꼴 견본, 5 스톡 견본
void* platformCanvasTexture(int slot = 0);
std::wstring platformAssetsDir();
void platformSetTitle(const std::wstring& t);
bool platformSaveDialog(std::wstring& path);
bool platformOpenDialog(std::wstring& path);
bool platformOpenImage(std::wstring& path);
bool platformOpenFont(std::wstring& path);
void platformOpenNotices();            // 라이선스 고지 파일을 연다
bool platformPickFolder(std::wstring& path, const wchar_t* title);
void platformRequestClose();
double platformAgentIdle();             // 에이전트 파이프의 마지막 활동 뒤 지난 초(연결 중이면 0)
std::string platformAgentPipe();        // 파이프 이름(\\.\pipe\…), 꺼져 있으면 빈 글
bool replaceFile(const std::wstring& from, const std::wstring& to);
std::wstring utf8ToWide(const std::string& s);
std::string  wideToUtf8(const std::wstring& s);
