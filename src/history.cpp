// 히스토리(개정 이력)
#include "model.h"
#include "history.h"

#include <cstdio>
#include <ctime>

// ───────────────────────── 개정 이력 ─────────────────────────
std::string revLabel(int i) {
    std::string s;
    i += 1;
    while (i > 0) { int r = (i - 1) % 26; s.insert(s.begin(), (char)('A' + r)); i = (i - 1) / 26; }
    return s;
}

std::string nowStamp() {
    time_t t = time(nullptr);
    tm lt; localtime_s(&lt, &t);
    char b[32]; snprintf(b, sizeof b, "%02d-%02d %02d:%02d", lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min);
    return b;
}

std::string todayStamp() {
    time_t t = time(nullptr);
    tm lt; localtime_s(&lt, &t);
    char b[32]; snprintf(b, sizeof b, "%04d.%02d.%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
    return b;
}

std::string History::label(int i) const { return i < 0 ? std::string() : revLabel(base + i); }

void History::reset(const Document& d, int screen, int sel, const std::string& note) {
    revs.clear();
    revs.push_back({note, d, screen, sel, nowStamp()});
    cur = base = saved = 0;
}

void History::commit(const Document& d, int screen, int sel, const std::string& note) {
    if (cur + 1 < (int)revs.size()) {
        revs.resize(cur + 1);
        if (saved > cur) saved = -1;   // 저장했던 개정이 갈라져 사라짐
    }
    revs.push_back({note, d, screen, sel, nowStamp()});
    if (revs.size() > 400) {
        revs.erase(revs.begin());
        base++;
        saved = saved < 0 ? -1 : saved - 1;
    }
    cur = (int)revs.size() - 1;
}
