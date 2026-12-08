// 도면 안의 이름 참조: 공유 스타일, 팔레트 색, 변수, 시트 이름
#include "model.h"
#include "expr.h"

#include <algorithm>



SharedStyle* findStyle(Document& d, const std::string& name) {
    for (auto& s : d.styles) if (s.name == name) return &s;
    return nullptr;
}

const SharedStyle* findStyle(const Document& d, const std::string& name) {
    for (auto& s : d.styles) if (s.name == name) return &s;
    return nullptr;
}

// 물려받은 것까지 합친 값: 맨 위 부모부터 차례로 덮는다
StyleSet effectiveStyle(const Document& d, const std::string& name) {
    std::vector<const SharedStyle*> chain;
    for (const SharedStyle* s = findStyle(d, name); s && chain.size() < 16; s = s->parent.empty() ? nullptr : findStyle(d, s->parent)) {
        if (std::find(chain.begin(), chain.end(), s) != chain.end()) break;   // 돌고 도는 부모
        chain.push_back(s);
    }
    StyleSet out;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it)
        for (const auto& i : (*it)->v.items) out.setKey(i.key, i.v, i.s);
    return out;
}

bool styleDescends(const Document& d, const std::string& name, const std::string& ancestor) {
    int guard = 0;
    for (const SharedStyle* s = findStyle(d, name); s && guard++ < 16; s = s->parent.empty() ? nullptr : findStyle(d, s->parent))
        if (s->name == ancestor) return true;
    return false;
}

int styleDiffs(const Document& d, const Widget& w) {
    if (w.styleName.empty() || !findStyle(d, w.styleName)) return -1;
    const StyleSet eff = effectiveStyle(d, w.styleName);
    int n = 0;
    for (uint32_t k : styleKeys(w.style, eff)) n += !sameItem(w.style.find(k), eff.find(k));
    return n;
}

void linkStyle(Document& d, Widget& w, const std::string& name) {
    const SharedStyle* s = findStyle(d, name);
    w.styleName = s ? name : "";
    if (s) w.style = effectiveStyle(d, name);   // 연결하면 스타일과 똑같은 모양으로
}

void revertToStyle(const Document& d, Widget& w) {
    if (findStyle(d, w.styleName)) w.style = effectiveStyle(d, w.styleName);
}

std::map<std::string, StyleSet> allEffective(const Document& d) {
    std::map<std::string, StyleSet> m;
    for (const SharedStyle& s : d.styles) m[s.name] = effectiveStyle(d, s.name);
    return m;
}

// 공유 스타일이 바뀐 뒤: 그 스타일(과 물려받는 스타일)을 쓰는 위젯 가운데 고치지 않은 속성만 따라온다
int followStyles(Document& d, const std::map<std::string, StyleSet>& before, int skipId) {
    int changed = 0;
    std::map<std::string, StyleSet> after = allEffective(d);
    for (auto& sc : d.screens)
        for (auto& w : sc.widgets) {
            if (w.id == skipId || w.styleName.empty()) continue;
            auto bo = before.find(w.styleName);
            auto ao = after.find(w.styleName);
            if (bo == before.end() || ao == after.end() || bo->second == ao->second) continue;
            bool any = false;
            for (uint32_t k : styleKeys(bo->second, ao->second)) {
                const StyleSet::Item* was = bo->second.find(k);
                const StyleSet::Item* now = ao->second.find(k);
                if (!sameItem(w.style.find(k), was) || sameItem(was, now)) continue;
                if (now) w.style.setKey(k, now->v, now->s);
                else w.style.unsetKey(k);
                any = true;
            }
            changed += any;
        }
    return changed;
}

int pushStyle(Document& d, const Widget& src) {
    SharedStyle* s = findStyle(d, src.styleName);
    if (!s) return 0;
    const std::map<std::string, StyleSet> before = allEffective(d);
    const StyleSet base = s->parent.empty() ? StyleSet() : effectiveStyle(d, s->parent);
    s->v = StyleSet();
    for (const auto& i : src.style.items)   // 부모와 같은 것은 물려받는다
        if (!sameItem(&i, base.find(i.key))) s->v.setKey(i.key, i.v, i.s);
    return followStyles(d, before, src.id);
}

bool setStyleParent(Document& d, const std::string& name, const std::string& parent) {
    SharedStyle* s = findStyle(d, name);
    if (!s || (!parent.empty() && (!findStyle(d, parent) || styleDescends(d, parent, name)))) return false;
    const std::map<std::string, StyleSet> before = allEffective(d);
    s->parent = parent;
    followStyles(d, before, 0);
    return true;
}

int styleUsers(const Document& d, const std::string& name) {
    int n = 0;
    for (auto& sc : d.screens) for (auto& w : sc.widgets) n += w.styleName == name;
    return n;
}

void renameStyleRefs(Document& d, const std::string& from, const std::string& to) {
    for (auto& sc : d.screens) for (auto& w : sc.widgets) if (w.styleName == from) w.styleName = to;
    for (auto& s : d.styles) if (s.parent == from) s.parent = to;
}

int themeColor(const NamedColor& c, int theme) {
    return theme >= 1 && theme - 1 < (int)c.alt.size() ? c.alt[theme - 1] : c.rgb;
}

Document themedDoc(const Document& d, int theme) {
    Document o = d;
    if (theme <= 0 || theme >= (int)d.themes.size()) return o;
    std::vector<std::pair<int*, int>> to;   // 먼저 모두 찾고 나서 바꾼다(바꾼 값이 다른 색과 같아도 다시 바뀌지 않게)
    for (const NamedColor& c : d.colors) {
        const int v = themeColor(c, theme);
        if ((v & 0xFFFFFF) == (c.rgb & 0xFFFFFF)) continue;
        for (int* s : colorSlots(o, c.rgb)) to.push_back({s, v});
    }
    for (auto& [s, v] : to) *s = v;
    return o;
}

const NamedColor* paletteOf(const Document& d, int rgb) {
    for (auto& c : d.colors) if ((c.rgb & 0xFFFFFF) == (rgb & 0xFFFFFF)) return &c;
    return nullptr;
}

std::vector<int*> colorSlots(Document& d, int rgb) {
    std::vector<int*> out;
    auto add = [&](int& v) { if ((v & 0xFFFFFF) == (rgb & 0xFFFFFF)) out.push_back(&v); };
    add(d.primary);
    auto addStyle = [&](StyleSet& sv) {
        for (auto& i : sv.items)
            if (stylePropInfo(StyleSet::propOf(i.key)).color) add(i.v);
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

static void renameEvVars(std::vector<EventBind>& evs, const std::string& from, const std::string& to) {
    for (auto& e : evs) {
        if (actOnVar(e.act) && e.var == from) e.var = to;
        if (actUsesExpr(e.act) && !e.expr.empty()) e.expr = expr::rename(e.expr, from, to);   // 식 안의 이름도
    }
}

static int evVarUses(const std::vector<EventBind>& evs, const std::string& name) {
    int n = 0;
    for (auto& e : evs) {
        if (actOnVar(e.act)) n += e.var == name;
        if (actUsesExpr(e.act) && !e.expr.empty() && expr::mentions(e.expr, name)) n++;
    }
    return n;
}

void renameVarRefs(Document& d, const std::string& from, const std::string& to) {
    if (from.empty() || from == to) return;
    for (auto& s : d.screens)
        for (auto& w : s.widgets) {
            for (std::string* b : {&w.bind, &w.bindMin, &w.bindMax, &w.bindOpts, &w.bindColor}) if (*b == from) *b = to;
            for (auto& b : w.sb) if (b.var == from) b.var = to;
            renameEvVars(w.events, from, to);
        }
    std::vector<Screen*> all;
    for (auto& s : d.screens) all.push_back(&s);
    all.push_back(&d.common);
    for (Screen* sp : all) {
        Screen& s = *sp;
        renameEvVars(s.events, from, to);
        for (auto& n : s.nodes) {   // 로직 노드: 식, 갈래 조건, 반복 변수, 동작
            if (!n.expr.empty()) n.expr = expr::rename(n.expr, from, to);
            for (auto& c : n.cases) if (!c.empty()) c = expr::rename(c, from, to);
            if (n.var == from) n.var = to;
            std::vector<EventBind> one{n.act};
            renameEvVars(one, from, to);
            n.act = one[0];
        }
    }
}

std::function<bool(const std::string&, expr::Value&)> varLookup(const Document& d) {
    return [&d](const std::string& n, expr::Value& out) {
        const Var* v = findVar(d, n);
        if (!v || !varNumeric(v->kind)) return false;
        out.isFloat = v->kind == VK_FLOAT;
        out.v = out.isFloat ? v->finit : v->init;
        return true;
    };
}

std::string bindFormatFor(const Document& d, const Widget& w) {
    const Var* v = findVar(d, w.bind);
    return bindFormat(w, v ? v->kind : VK_INT, 1);
}

int varUses(const Document& d, const std::string& name) {
    int n = 0;
    for (auto& s : d.screens)
        for (auto& w : s.widgets) {
            for (const std::string* b : {&w.bind, &w.bindMin, &w.bindMax, &w.bindOpts, &w.bindColor}) n += *b == name;
            for (auto& b : w.sb) n += b.var == name;
            n += evVarUses(w.events, name);
        }
    std::vector<const Screen*> all;
    for (auto& s : d.screens) all.push_back(&s);
    all.push_back(&d.common);
    for (const Screen* sp : all) {
        const Screen& s = *sp;
        n += evVarUses(s.events, name);
        for (auto& ln : s.nodes) {
            if (!ln.expr.empty() && expr::mentions(ln.expr, name)) n++;
            for (auto& c : ln.cases) if (!c.empty() && expr::mentions(c, name)) n++;
            n += ln.var == name;
            n += evVarUses(std::vector<EventBind>{ln.act}, name);
        }
    }
    return n;
}

void renameSheetRefs(Document& d, const std::string& from, const std::string& to) {
    if (from.empty() || from == to || screenByName(d, from) >= 0) return;   // 같은 이름의 시트가 남아 있으면 그대로
    for (auto& s : d.screens)
        for (auto& w : s.widgets)
            for (auto& e : w.events) if (e.go == from) e.go = to;
    for (auto& s : d.screens) {
        if (s.next == from) s.next = to;
        for (auto& e : s.events) if (e.go == from) e.go = to;
        for (auto& n : s.nodes) if (n.act.go == from) n.act.go = to;
    }
    for (auto& n : d.common.nodes) if (n.act.go == from) n.act.go = to;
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
    case WType::Slider: case WType::Bar: case WType::Arc: case WType::Scale: v.init = w.value; v.minv = w.minv; v.maxv = w.maxv; break;
    case WType::Roller: case WType::Dropdown: {
        int n = 1;
        for (char ch : w.text2) n += ch == '\n';
        v.init = w.value; v.minv = 0; v.maxv = std::max(0, n - 1);
        break;
    }
    case WType::Switch: case WType::Checkbox: v.kind = VK_BOOL; v.init = w.checked ? 1 : 0; v.minv = 0; v.maxv = 1; break;
    case WType::Spinbox: v.init = w.value; v.minv = w.minv; v.maxv = w.maxv; break;
    case WType::Textarea: v.kind = VK_STRING; v.sinit = w.text; v.len = std::max(32, (int)w.text.size() + 1); break;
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
