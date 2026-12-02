// Higenis Studio for LVGL — 검사
#pragma once
#include <map>
#include "model.h"

struct Issue { int widget = 0; bool error = false; std::string msg; };
std::vector<Issue> runLint(const Document& d, const Screen& s, const std::map<int, Rect>& coords);
