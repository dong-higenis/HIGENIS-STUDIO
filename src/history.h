// Higenis Studio for LVGL — 히스토리(개정 이력)
#pragma once
#include "model.h"

struct Revision { std::string note; Document doc; int screen = 0; int sel = 0; std::string time; };
struct History {
    std::vector<Revision> revs;
    int cur = -1;
    int base = 0;        // 오래된 개정을 버려도 기호가 밀리지 않게
    int saved = 0;       // 파일에 저장된 개정(-1: 없음)
    std::string label(int i) const;
    void reset(const Document& d, int screen, int sel, const std::string& note);
    void commit(const Document& d, int screen, int sel, const std::string& note);
    bool canUndo() const { return cur > 0; }
    bool canRedo() const { return cur + 1 < (int)revs.size(); }
};
std::string revLabel(int index);   // 0 → A, 25 → Z, 26 → AA
std::string nowStamp();            // "11-24 18:30"
std::string todayStamp();          // "2026.11.24"
