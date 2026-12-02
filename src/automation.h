// Higenis Studio for LVGL — 입력 재생(자체 점검)과 에이전트 파이프 명령
#pragma once
#include <string>

namespace automation {
void loadScript(const std::wstring& path, const std::wstring& logPath);   // --script: 한 프레임에 한 줄씩 재생
bool scripted();
void beforeFrame();                   // ImGui::NewFrame 바로 전에: 재생 한 줄, 에이전트 명령
std::wstring takeShot();              // 이번 프레임에 저장할 그림 경로(없으면 빈 것)
void shotSaved(const std::wstring& path, bool ok);
bool busy();                          // 에이전트가 답을 기다린다(창이 잠들면 안 된다)
int  finish();                        // 결과를 로그에 적는다. 돌려주는 값: 실패한 expect 수
}
