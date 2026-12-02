// Higenis Studio for LVGL — 검사
#pragma once
#include <map>
#include "model.h"

struct Issue { int widget = 0; bool error = false; std::string msg; };
// 검사에 쓰는 미리보기 결과(LVGL이 실제로 그린 것). 모델은 렌더러를 직접 부르지 않는다
struct LintView {
    const std::map<int, Rect>& coords;        // 위젯 id → 절대 좌표
    int (*styleValue)(int id, int prop);      // 지금 실제로 적용된 스타일 값
};
std::vector<Issue> runLint(const Document& d, const Screen& s, const LintView& view);
