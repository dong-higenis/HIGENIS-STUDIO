// 컴포넌트: 위젯 묶음을 정의로 두고 여러 곳에 넣는다. 한 곳을 고쳐 반영하면 다른 곳이 따라온다(직접 고친 곳은 지킨다)
#include "model.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

Screen* findComp(Document& d, const std::string& name) {
    for (auto& c : d.comps) if (c.name == name) return &c;
    return nullptr;
}
const Screen* findComp(const Document& d, const std::string& name) {
    for (auto& c : d.comps) if (c.name == name) return &c;
    return nullptr;
}

// 이 위젯이 속한 컴포넌트의 맨 위(없으면 0). 정의의 맨 위 번호는 언제나 1
int compRootOf(const Screen& s, int id) {
    int root = 0;
    for (const Widget* w = findWidget(s, id); w && !w->compName.empty(); w = w->parent ? findWidget(s, w->parent) : nullptr)
        if (w->compId == 1) { root = w->id; break; }
    return root;
}

int compUsers(const Document& d, const std::string& name) {
    int n = 0;
    for (auto& s : d.screens) for (auto& w : s.widgets) n += w.compName == name && w.compId == 1;
    return n;
}

void renameCompRefs(Document& d, const std::string& from, const std::string& to) {
    for (auto& s : d.screens)
        for (auto& w : s.widgets)
            if (w.compName == from) {
                w.compName = to;
                if (to.empty()) w.compId = 0;
            }
}

namespace {
bool sameSV(const StyleVal& a, const StyleVal& b) { return a.set == b.set && (!a.set || a.v == b.v); }
bool sameEv(const EventBind& a, const EventBind& b) {
    return a.code == b.code && a.cb == b.cb && a.go == b.go && a.anim == b.anim && a.animMs == b.animMs && a.act == b.act && a.target == b.target && a.var == b.var && a.val == b.val && a.expr == b.expr &&
           a.animDelay == b.animDelay && a.prop == b.prop && a.dur == b.dur && a.ease == b.ease && a.target2 == b.target2;
}
bool sameEvents(const std::vector<EventBind>& a, const std::vector<EventBind>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) if (!sameEv(a[i], b[i])) return false;
    return true;
}
// 동작 대상 번호를 바꿔 쓴다(문서 번호 ↔ 정의 번호)
std::vector<EventBind> mapTargets(std::vector<EventBind> ev, const std::map<int, int>& m) {
    for (auto& e : ev)
        for (int* t : {&e.target, &e.target2}) {
            if (!*t) continue;
            auto it = m.find(*t);
            *t = it == m.end() ? 0 : it->second;
        }
    return ev;
}

// 위젯 한 개의 속성을 하나씩: old(예전 정의)와 같으면 새 정의를, 다르면(직접 고침) 지금 값을 둔다
struct Merge {
    bool keep;      // 직접 고친 것을 지킬까
    int diffs = 0;  // 세기만 할 때
    template <class T, class Eq>
    void field(T& r, const T& o, const T& n, const T& i, Eq eq) {
        if (keep && !eq(i, o)) r = i;
        else r = n;
    }
    template <class T>
    void field(T& r, const T& o, const T& n, const T& i) { field(r, o, n, i, [](const T& a, const T& b) { return a == b; }); }
};

// 위젯 r(=인스턴스 값으로 시작)에 정의 n을 덮는다. o는 예전 정의, 인스턴스의 동작 대상은 정의 번호로 바꾼 것(ie)
void mergeNode(Widget& r, const Widget& o, const Widget& n, const Widget& i, const std::vector<EventBind>& ie, const std::map<int, int>& toDoc, bool keep, bool root) {
    Merge m{keep};
    m.field(r.text, o.text, n.text, i.text);
    m.field(r.text2, o.text2, n.text2, i.text2);
    m.field(r.text3, o.text3, n.text3, i.text3);
    m.field(r.value, o.value, n.value, i.value);
    m.field(r.minv, o.minv, n.minv, i.minv);
    m.field(r.maxv, o.maxv, n.maxv, i.maxv);
    m.field(r.checked, o.checked, n.checked, i.checked);
    m.field(r.color, o.color, n.color, i.color);
    m.field(r.w, o.w, n.w, i.w);
    m.field(r.h, o.h, n.h, i.h);
    m.field(r.autoSize, o.autoSize, n.autoSize, i.autoSize);
    m.field(r.bind, o.bind, n.bind, i.bind);
    m.field(r.bindMin, o.bindMin, n.bindMin, i.bindMin);
    m.field(r.bindMax, o.bindMax, n.bindMax, i.bindMax);
    m.field(r.bindOpts, o.bindOpts, n.bindOpts, i.bindOpts);
    m.field(r.bindColor, o.bindColor, n.bindColor, i.bindColor);
    m.field(r.bindColorProp, o.bindColorProp, n.bindColorProp, i.bindColorProp);
    for (int k = 0; k < SB_COUNT; k++) m.field(r.sb[k], o.sb[k], n.sb[k], i.sb[k]);
    m.field(r.styleName, o.styleName, n.styleName, i.styleName);
    m.field(r.tr, o.tr, n.tr, i.tr);
    m.field(r.motions, o.motions, n.motions, i.motions);
    if (!root) {   // 맨 위의 자리와 보이기는 인스턴스마다 다르다
        m.field(r.x, o.x, n.x, i.x);
        m.field(r.y, o.y, n.y, i.y);
        m.field(r.align, o.align, n.align, i.align);
        m.field(r.hidden, o.hidden, n.hidden, i.hidden);
    }
    {   // 스타일: 키마다 셋을 견준다
        std::vector<uint32_t> keys = styleKeys(o.style, n.style);
        for (uint32_t k : styleKeys(i.style, r.style)) keys.push_back(k);
        std::sort(keys.begin(), keys.end());
        keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
        StyleSet out;
        for (uint32_t k : keys) {
            auto val = [&](const StyleSet& s) { const StyleSet::Item* it = s.find(k); return it ? *it : StyleSet::Item{k, INT_MIN, "\x01"}; };
            StyleSet::Item rv = val(r.style);
            m.field(rv, val(o.style), val(n.style), val(i.style), [](const StyleSet::Item& a, const StyleSet::Item& b) { return a.v == b.v && a.s == b.s; });
            if (!(rv.v == INT_MIN && rv.s == "\x01")) out.setKey(k, rv.v, rv.s);
        }
        r.style = out;
    }
    for (int k = 0; k < kExtraFieldCount; k++) {
        Extra io = i.x2, oo = o.x2, no = n.x2, ro = r.x2;
        int& rv = kExtraFields[k].get(ro);
        m.field(rv, kExtraFields[k].get(oo), kExtraFields[k].get(no), kExtraFields[k].get(io));
        kExtraFields[k].get(r.x2) = rv;
    }
    std::vector<EventBind> ev;
    m.field(ev, o.events, n.events, ie, sameEvents);
    r.events = mapTargets(ev, toDoc);
}

// 한 위젯이 정의와 몇 군데 다른가
int nodeDiffs(const Widget& o, const Widget& i, const std::vector<EventBind>& ie, bool root) {
    int n = 0;
    n += i.text != o.text; n += i.text2 != o.text2; n += i.text3 != o.text3; n += i.value != o.value; n += i.minv != o.minv; n += i.maxv != o.maxv;
    n += i.checked != o.checked; n += i.color != o.color; n += i.w != o.w; n += i.h != o.h; n += i.autoSize != o.autoSize;
    n += i.bind != o.bind; n += i.bindMin != o.bindMin; n += i.bindMax != o.bindMax; n += i.bindOpts != o.bindOpts;
    n += i.bindColor != o.bindColor || i.bindColorProp != o.bindColorProp;
    for (int k = 0; k < SB_COUNT; k++) n += !(i.sb[k] == o.sb[k]);
    n += i.styleName != o.styleName; n += i.tr != o.tr; n += !(i.motions == o.motions);
    if (!root) { n += i.x != o.x; n += i.y != o.y; n += i.align != o.align; n += i.hidden != o.hidden; }
    for (uint32_t k : styleKeys(i.style, o.style)) n += !sameItem(i.style.find(k), o.style.find(k));
    for (int k = 0; k < kExtraFieldCount; k++) {
        Extra a = i.x2, b = o.x2;
        n += kExtraFields[k].get(a) != kExtraFields[k].get(b);
    }
    n += !sameEvents(ie, o.events);
    return n;
}

// 하위 트리를 부품표 순서(부모 → 자식)로 다시 놓는다
std::vector<Widget> preorder(const std::vector<Widget>& ws, int rootParent) {
    std::vector<Widget> out;
    std::function<void(int)> walk = [&](int p) {
        for (auto& w : ws)
            if (w.parent == p) {
                out.push_back(w);
                walk(w.id);
            }
    };
    walk(rootParent);
    return out;
}

// 인스턴스 하나를 정의 n에 맞춘다(o: 예전 정의). keep이면 직접 고친 것을 지킨다
void syncInstance(Document& d, Screen& s, int rootId, const Screen& o, const Screen& n, bool keep) {
    const int i0 = widgetIndex(s, rootId);
    if (i0 < 0 || n.widgets.empty()) return;
    const int e = subtreeEnd(s, i0);
    std::vector<Widget> inst(s.widgets.begin() + i0, s.widgets.begin() + e);
    const int rootParent = inst[0].parent;
    std::map<int, const Widget*> byLocal;   // 정의 번호 → 인스턴스 위젯
    std::map<int, int> toLocal;              // 문서 번호 → 정의 번호
    for (auto& w : inst)
        if (w.compName == inst[0].compName && w.compId) { byLocal[w.compId] = &w; toLocal[w.id] = w.compId; }
    std::map<int, int> toDoc;
    for (auto& nw : n.widgets) toDoc[nw.id] = byLocal.count(nw.id) ? byLocal[nw.id]->id : d.nextId++;
    // 이름 겹침 검사: 이 인스턴스 밖의 위젯만
    Screen others = s;
    others.widgets.erase(others.widgets.begin() + i0, others.widgets.begin() + e);
    std::vector<Widget> out;
    for (auto& nw : n.widgets) {
        const Widget* ow = findWidget(o, nw.id);
        Widget r;
        if (byLocal.count(nw.id)) {
            const Widget& iw = *byLocal[nw.id];
            r = iw;
            const std::vector<EventBind> ie = mapTargets(iw.events, toLocal);
            mergeNode(r, ow ? *ow : nw, nw, iw, ie, toDoc, keep && ow, nw.id == 1);
        } else {   // 정의에 새로 생긴 위젯
            r = nw;
            r.events = mapTargets(nw.events, toDoc);
            r.name = uniqueName(others, nw.name);
            r.locked = false;
        }
        r.id = toDoc[nw.id];
        r.parent = nw.parent ? toDoc[nw.parent] : rootParent;
        r.compName = n.name;
        r.compId = nw.id;
        others.widgets.push_back(r);
        out.push_back(r);
    }
    // 인스턴스에만 더한 위젯(정의 번호 없음)은 남긴다. 부모가 사라졌으면 맨 위 밑으로
    std::set<int> alive;
    for (auto& w : out) alive.insert(w.id);
    for (auto& w : inst)
        if (w.compId == 0 || w.compName != inst[0].compName) {
            Widget x = w;
            if (!alive.count(x.parent) && x.parent != rootParent) x.parent = toDoc[1];
            out.push_back(x);
            alive.insert(x.id);
        }
    // 고아(부모가 정의에서 빠진 인스턴스 전용 위젯의 자식 등)까지 정리해 부품표 순서로
    for (auto& w : out) if (w.id != toDoc[1] && !alive.count(w.parent)) w.parent = toDoc[1];
    std::vector<Widget> flat;
    for (auto& w : out) if (w.id == toDoc[1]) flat.push_back(w);
    for (auto& w : preorder(out, toDoc[1])) flat.push_back(w);
    s.widgets.erase(s.widgets.begin() + i0, s.widgets.begin() + e);
    s.widgets.insert(s.widgets.begin() + i0, flat.begin(), flat.end());
}

// 인스턴스(하위 트리)를 정의로 옮긴다: 번호는 정의 번호(없으면 새로)
Screen defFromInstance(const Screen& s, int rootId, const std::string& name, Screen* inst) {
    Screen def;
    def.name = name;
    const int i0 = widgetIndex(s, rootId);
    if (i0 < 0) return def;
    const int e = subtreeEnd(s, i0);
    std::map<int, int> toLocal;
    int next = 2;   // 1은 맨 위
    for (int i = i0; i < e; i++) {
        const Widget& w = s.widgets[i];
        if (w.compName == name && w.compId) next = std::max(next, w.compId + 1);
    }
    for (int i = i0; i < e; i++) {
        const Widget& w = s.widgets[i];
        const bool linked = w.compName == name && w.compId;
        toLocal[w.id] = i == i0 ? 1 : linked ? w.compId : next++;
    }
    if (toLocal[s.widgets[i0].id] != 1) toLocal[s.widgets[i0].id] = 1;
    for (int i = i0; i < e; i++) {
        Widget w = s.widgets[i];
        w.events = mapTargets(w.events, toLocal);
        w.id = toLocal[s.widgets[i].id];
        w.parent = i == i0 ? 0 : toLocal[w.parent];
        w.compName.clear();
        w.compId = 0;
        w.locked = false;
        def.widgets.push_back(w);
    }
    if (inst)   // 인스턴스에 정의 번호를 붙인다
        for (int i = i0; i < e; i++) {
            Widget& w = inst->widgets[i];
            w.compName = name;
            w.compId = toLocal[w.id];
        }
    return def;
}
}  // namespace

bool makeComponent(Document& d, Screen& s, int rootId, const std::string& name) {
    if (findComp(d, name) || widgetIndex(s, rootId) < 0) return false;
    d.comps.push_back(defFromInstance(s, rootId, name, &s));
    return true;
}

int insertComponent(Document& d, Screen& s, const std::string& name, int parent, int x, int y) {
    const Screen* def = findComp(d, name);
    if (!def || def->widgets.empty()) return 0;
    std::map<int, int> toDoc;
    for (auto& w : def->widgets) toDoc[w.id] = d.nextId++;
    int at = (int)s.widgets.size();
    if (parent) {
        const int pi = widgetIndex(s, parent);
        if (pi >= 0) at = subtreeEnd(s, pi);
        else parent = 0;
    }
    for (auto& dw : def->widgets) {
        Widget w = dw;
        w.id = toDoc[dw.id];
        w.parent = dw.parent ? toDoc[dw.parent] : parent;
        w.events = mapTargets(dw.events, toDoc);
        w.compName = name;
        w.compId = dw.id;
        if (dw.id == 1) { w.x = x; w.y = y; w.align = 0; }
        w.name = uniqueName(s, w.name);
        s.widgets.insert(s.widgets.begin() + at, w);
        at++;
    }
    return toDoc[1];
}

int compDiffs(const Document& d, const Screen& s, int rootId) {
    const int i0 = widgetIndex(s, rootId);
    if (i0 < 0) return -1;
    const Screen* def = findComp(d, s.widgets[i0].compName);
    if (!def) return -1;
    const int e = subtreeEnd(s, i0);
    std::map<int, int> toLocal;
    for (int i = i0; i < e; i++) if (s.widgets[i].compId) toLocal[s.widgets[i].id] = s.widgets[i].compId;
    int n = 0;
    std::set<int> seen;
    for (int i = i0; i < e; i++) {
        const Widget& w = s.widgets[i];
        const Widget* o = w.compId && w.compName == def->name ? findWidget(*def, w.compId) : nullptr;
        if (!o) { n++; continue; }   // 인스턴스에만 있는 위젯
        seen.insert(w.compId);
        n += nodeDiffs(*o, w, mapTargets(w.events, toLocal), w.compId == 1);
    }
    for (auto& dw : def->widgets) n += !seen.count(dw.id);   // 인스턴스에서 지운 위젯
    return n;
}

int pushComponent(Document& d, Screen& s, int rootId) {
    const int i0 = widgetIndex(s, rootId);
    if (i0 < 0) return 0;
    Screen* def = findComp(d, s.widgets[i0].compName);
    if (!def) return 0;
    const Screen old = *def;
    *def = defFromInstance(s, rootId, old.name, &s);
    int n = 0;
    for (auto& sc : d.screens) {
        std::vector<int> roots;
        for (auto& w : sc.widgets)
            if (w.compName == old.name && w.compId == 1 && !(&sc == &s && w.id == rootId)) roots.push_back(w.id);
        for (int r : roots) { syncInstance(d, sc, r, old, *def, true); n++; }
    }
    return n;
}

void revertComponent(Document& d, Screen& s, int rootId) {
    const int i0 = widgetIndex(s, rootId);
    if (i0 < 0) return;
    const Screen* def = findComp(d, s.widgets[i0].compName);
    if (!def) return;
    const Screen copy = *def;
    syncInstance(d, s, rootId, copy, copy, false);
}

void unlinkInstance(Screen& s, int rootId) {
    const int i0 = widgetIndex(s, rootId);
    if (i0 < 0) return;
    const int e = subtreeEnd(s, i0);
    const std::string name = s.widgets[i0].compName;
    for (int i = i0; i < e; i++)
        if (s.widgets[i].compName == name) { s.widgets[i].compName.clear(); s.widgets[i].compId = 0; }
}

std::string uniqueCompName(const Document& d, std::string base) {
    base = sanitizeIdent(base);
    if (base.empty()) base = "comp";
    std::string n = base;
    for (int i = 2; findComp(d, n); i++) n = base + "_" + std::to_string(i);
    return n;
}
