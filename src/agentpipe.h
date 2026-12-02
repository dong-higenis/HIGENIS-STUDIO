// 에이전트 파이프: 다른 프로그램(AI 에이전트, 스크립트)이 지금 열린 도면을 실시간으로 고친다.
// 명령은 자체 점검용 재생 명령과 같은 한 줄 글이다(add, set, setst, select …).
// 파이프 쪽 스레드는 줄을 받아 쌓기만 하고, 실행은 화면 스레드가 프레임마다 한다.
//
// 주고받는 말(UTF-8, 줄 단위):
//   보냄  명령 한 줄
//   받음  "> "로 시작하는 결과 줄 0개 이상, 끝에 "ok", "ok 값", "error 까닭" 중 한 줄
#pragma once
#include <string>

namespace agentpipe {

// name: L"higenis-studio" 같은 이름(앞의 \\.\pipe\ 없이). 이미 다른 창이 쓰고 있으면 뒤에 프로세스 번호를 붙인다
bool start(void* wakeHwnd, const std::wstring& name);
void stop();
bool pending();                          // 실행할 줄이 기다리는가
bool next(std::string& line);            // 기다리는 줄 하나 꺼내기
void reply(const std::string& text);     // 꺼낸 순서대로 답하기(여러 줄이면 결과 줄은 "> "를 붙여 둔다)
bool connected();
std::wstring pipeName();                 // 실제로 연 이름(\\.\pipe\…)

}  // namespace agentpipe
