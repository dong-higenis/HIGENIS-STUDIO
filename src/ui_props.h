// Higenis Studio for LVGL — 오른쪽 패널(ui_props.cpp, ui_props_doc.cpp)이 함께 쓰는 것
#pragma once
#include "ui.h"

std::string addVar(Document& d, const std::string& base);          // 새 변수를 만들고 이름을 돌려준다
std::string addVarFor(Document& d, const Widget& w);               // 위젯 값에 맞춘 새 변수
std::string uniqueStyleName(const Document& d, std::string base);
void drawSheetProps();                                             // 위젯을 고르지 않았을 때: 시트·도면 속성
