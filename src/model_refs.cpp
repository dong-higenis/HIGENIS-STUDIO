// 도면 안의 이름 참조: 공유 스타일, 팔레트 색, 변수, 시트 이름
#include "model.h"

#include <algorithm>


static bool sameStyleVal(const StyleVal& a, const StyleVal& b) { return a.set == b.set && (!a.set || a.v == b.v); }

SharedStyle* findStyle(Document& d, const std::string& name) {
    for (auto& s : d.styles) if (s.name == name) return &s;
    return nullptr;
}

const SharedStyle* findStyle(const Document& d, const std::string& name) {
    for (auto& s : d.styles) if (s.name == name) return &s;
    return nullptr;
}

int styleDiffs(const Document& d, const Widget& w) {
    const SharedStyle* s = w.styleName.empty() ? nullptr : findStyle(d, w.styleName);
    if (!s) return -1;
    int n = 0;
    for (int st = 0; st < ST_COUNT; st++)
        for (int p = 0; p < SP_COUNT; p++) n += !sameStyleVal(w.style[st][p], s->v[st][p]);
    return n;
}

void linkStyle(Document& d, Widget& w, const std::string& name) {
    const SharedStyle* s = findStyle(d, name);
    w.styleName = s ? name : "";
    if (!s) return;
    for (int st = 0; st < ST_COUNT; st++)
        for (int p = 0; p < SP_COUNT; p++)
            w.style[st][p] = s->v[st][p];   // 연결하면 스타일과 똑같은 모양으로
}

void revertToStyle(const Document& d, Widget& w) {
    const SharedStyle* s = findStyle(d, w.styleName);
    if (!s) return;
    for (int st = 0; st < ST_COUNT; st++)
        for (int p = 0; p < SP_COUNT; p++) w.style[st][p] = s->v[st][p];
}

int pushStyle(Document& d, const Widget& src) {
    SharedStyle* s = findStyle(d, src.styleName);
    if (!s) return 0;
    const SharedStyle old = *s;
    for (int st = 0; st < ST_COUNT; st++)
        for (int p = 0; p < SP_COUNT; p++) s->v[st][p] = src.style[st][p];
    int changed = 0;
    for (auto& sc : d.screens)
        for (auto& w : sc.widgets) {
            if (w.styleName != src.styleName || w.id == src.id) continue;
            bool any = false;
            for (int st = 0; st < ST_COUNT; st++)
                for (int p = 0; p < SP_COUNT; p++)
                    if (sameStyleVal(w.style[st][p], old.v[st][p]) && !sameStyleVal(w.style[st][p], s->v[st][p])) {   // 고치지 않은 속성만 따라온다
                        w.style[st][p] = s->v[st][p];
                        any = true;
                    }
            changed += any;
        }
    return changed;
}

int styleUsers(const Document& d, const std::string& name) {
    int n = 0;
    for (auto& sc : d.screens) for (auto& w : sc.widgets) n += w.styleName == name;
    return n;
}

void renameStyleRefs(Document& d, const std::string& from, const std::string& to) {
    for (auto& sc : d.screens) for (auto& w : sc.widgets) if (w.styleName == from) w.styleName = to;
}

const NamedColor* paletteOf(const Document& d, int rgb) {
    for (auto& c : d.colors) if ((c.rgb & 0xFFFFFF) == (rgb & 0xFFFFFF)) return &c;
    return nullptr;
}

std::vector<int*> colorSlots(Document& d, int rgb) {
    std::vector<int*> out;
    auto add = [&](int& v) { if ((v & 0xFFFFFF) == (rgb & 0xFFFFFF)) out.push_back(&v); };
    add(d.primary);
    auto addStyle = [&](StyleVal (&sv)[ST_COUNT][SP_COUNT]) {
        for (int st = 0; st < ST_COUNT; st++)
            for (int p = 0; p < SP_COUNT; p++)
                if (stylePropInfo(p).color && sv[st][p].set) add(sv[st][p].v);
    };
    for (auto& s : d.styles) addStyle(s.v);
    for (auto& sc : d.screens) {
        if (sc.bgSet) add(sc.bg);
        for (auto& w : sc.widgets) {
            addStyle(w.style);
            if (w.type == WType::Led) add(w.color);
            if (w.x2.fx) add(w.x2.fxColor);
        }
    }
    return out;
}

const Var* findVar(const Document& d, const std::string& name) {
    for (auto& v : d.vars) if (v.name == name) return &v;
    return nullptr;
}

void renameVarRefs(Document& d, const std::string& from, const std::string& to) {
    if (from.empty() || from == to) return;
    for (auto& s : d.screens)
        for (auto& w : s.widgets) {
            if (w.bind == from) w.bind = to;
            for (auto& b : w.sb) if (b.var == from) b.var = to;
            for (auto& e : w.events) if (e.var == from) e.var = to;
        }
}

void renameSheetRefs(Document& d, const std::string& from, const std::string& to) {
    if (from.empty() || from == to || screenByName(d, from) >= 0) return;   // 같은 이름의 시트가 남아 있으면 그대로
    for (auto& s : d.screens)
        for (auto& w : s.widgets)
            for (auto& e : w.events) if (e.go == from) e.go = to;
    for (auto& s : d.screens) if (s.next == from) s.next = to;
}

// ── 새 이름: 이미 있으면 _2, _3 … ──
std::string uniqueVarName(const Document& d, std::string base) {
    base = sanitizeIdent(base);
    if (base.empty()) base = "value";
    std::string n = base;
    for (int i = 2; findVar(d, n); i++) n = base + "_" + std::to_string(i);
    return n;
}

std::string addVar(Document& d, const std::string& base) {
    Var v;
    v.name = uniqueVarName(d, base);
    d.vars.push_back(v);
    return v.name;
}

// 위젯의 지금 값으로 변수를 만든다: 이름은 위젯 이름에서 앞의 약어를 뗀 것
std::string addVarFor(Document& d, const Widget& w) {
    std::string base = w.name;
    const std::string ab = std::string(typeInfo(w.type).abbr) + "_";
    if (base.compare(0, ab.size(), ab) == 0 && base.size() > ab.size()) base = base.substr(ab.size());
    Var v;
    v.name = uniqueVarName(d, base);
    switch (w.type) {
    case WType::Slider: case WType::Bar: case WType::Arc: v.init = w.value; v.minv = w.minv; v.maxv = w.maxv; break;
    case WType::Roller: case WType::Dropdown: {
        int n = 1;
        for (char ch : w.text2) n += ch == '\n';
        v.init = w.value; v.minv = 0; v.maxv = std::max(0, n - 1);
        break;
    }
    case WType::Switch: case WType::Checkbox: v.init = w.checked ? 1 : 0; v.minv = 0; v.maxv = 1; break;
    default: break;
    }
    d.vars.push_back(v);
    return v.name;
}

std::string uniqueStyleName(const Document& d, std::string base) {
    base = sanitizeIdent(base);
    if (base.empty()) base = "style";
    std::string n = base;
    for (int i = 2; findStyle(d, n); i++) n = base + "_" + std::to_string(i);
    return n;
}

std::string uniqueColorName(const Document& d, std::string base) {
    base = sanitizeIdent(base);
    if (base.empty()) base = "color";
    std::string n = base;
    auto taken = [&](const std::string& x) { for (auto& c : d.colors) if (c.name == x) return true; return false; };
    for (int i = 2; taken(n); i++) n = base + "_" + std::to_string(i);
    return n;
}
