// Higenis Studio for LVGL — 오른쪽 패널(ui_props*.cpp)이 함께 쓰는 것
#pragma once
#include "ui.h"

void drawSheetProps();                     // 위젯을 고르지 않았을 때: 시트·도면 속성 (ui_props_doc.cpp)

// 위젯 속성의 묶음. W는 패널 안쪽 폭
bool propsSettings(Widget& w, float W);    // 02 설정 (ui_props_settings.cpp). 위젯 목록이 바뀌어 w를 더 쓸 수 없으면 true
void propsStyle(Widget& w, float W);       // 03 스타일 (ui_props_style.cpp)
void propsEvents(Widget& w, float W);      // 04 이벤트 (ui_props_events.cpp)
void eventList(std::vector<EventBind>& evs, const std::string& owner, bool sheet, float W);   // 이벤트 줄들과 추가(위젯, 시트)
void eventFields(EventBind& e, const std::string& owner, float W, float ind, int go, bool act);   // 이동·전환·동작 칸
void transCombo(const char* id, int* anim, float w, const std::string& what);   // 화면 전환 효과 목록(설명 달린)
const char* flagLabel(int i);              // 플래그의 한글 이름 (ui_props_flags.cpp)
const char* stateLabel(int i);             // 상태의 한글 이름
void propsMotion(Widget& w, float W);      // 05 움직임 (ui_props_events.cpp)
void propsFlags(Widget& w, float W);       // 06 플래그·상태 (ui_props_flags.cpp)
