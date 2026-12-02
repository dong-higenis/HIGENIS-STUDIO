// 도면 안의 이름 참조: 공유 스타일, 팔레트 색, 변수, 시트 이름
#include "model.h"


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
