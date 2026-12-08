// 여러 위젯 선택, 정렬·간격·크기 맞추기, 복사·붙여넣기, 잠금
#include "fontface.h"
#include "image.h"
#include "ui.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <map>

// ───────────────────────── 선택 ─────────────────────────
std::vector<int> selection() {
    std::vector<int> v;
    if (!g.sel) return v;
    v.push_back(g.sel);
    for (int id : g.extra) v.push_back(id);
    return v;
}

bool isSelected(int id) {
    return id && (id == g.sel || std::find(g.extra.begin(), g.extra.end(), id) != g.extra.end());
}

std::vector<int> selectionRoots() {
    const Screen& s = curScreen();
    std::vector<int> out;
    for (const Widget& w : s.widgets) {
        if (!isSelected(w.id)) continue;
        bool under = false;
        for (int p = w.parent; p && !under; ) {
            if (isSelected(p)) under = true;
            const Widget* pw = findWidget(s, p);
            p = pw ? pw->parent : 0;
        }
        if (!under) out.push_back(w.id);
    }
    return out;
}

void setSelection(const std::vector<int>& ids) {
    std::vector<int> v;
    for (int id : ids)
        if (id && findWidget(curScreen(), id) && std::find(v.begin(), v.end(), id) == v.end()) v.push_back(id);
    if (v.empty()) { selectWidget(0); g.extra.clear(); g.selSeen = 0; return; }
    if (g.sel != v[0]) selectWidget(v[0]);
    g.extra.assign(v.begin() + 1, v.end());
    g.selSeen = g.sel;
    g.needsBuild = true;
}

void toggleSelected(int id) {
    if (!id) return;
    std::vector<int> v = selection();
    auto it = std::find(v.begin(), v.end(), id);
    if (it != v.end()) v.erase(it);
    else v.insert(v.begin(), id);   // 새로 더한 것이 기준(sel)이 된다: 크기 맞추기의 기준
    setSelection(v);
}

void syncSelection() {
    if (g.sel != g.selSeen) { g.extra.clear(); g.selSeen = g.sel; }
    if (!g.sel) { g.extra.clear(); return; }
    const Screen& s = curScreen();
    g.extra.erase(std::remove_if(g.extra.begin(), g.extra.end(), [&](int id) { return id == g.sel || !findWidget(s, id); }), g.extra.end());
}

void selectAll() {
    std::vector<int> v;
    for (const Widget& w : curScreen().widgets)
        if (!w.parent) v.push_back(w.id);
    setSelection(v);
}

// ───────────────────────── 정렬 ─────────────────────────
static const char* kAlignOpKo[AO_COUNT] = {"왼쪽 맞춤", "가로 가운데 맞춤", "오른쪽 맞춤", "위 맞춤", "세로 가운데 맞춤", "아래 맞춤",
                                           "가로 간격 같게", "세로 간격 같게", "같은 너비", "같은 높이"};
const char* alignOpKo(int op) { return kAlignOpKo[std::clamp(op, 0, AO_COUNT - 1)]; }

static const Rect* absRect(int id) {
    auto& m = lvhost::coords();
    auto it = m.find(id);
    return it == m.end() ? nullptr : &it->second;
}

bool alignOpReady(int op) {
    const size_t n = selectionRoots().size();
    if (op <= AO_BOTTOM) return n >= 1;
    if (op <= AO_DIST_V) return n >= 3;
    return n >= 2;
}

// 위젯의 바깥 모습을 장치 좌표 (L, T)·크기 (W, H)로 옮긴다
static void placeWidget(Widget& w, const Rect& now, int L, int T, int W, int H) {
    if (W == rw(now) && H == rh(now)) {
        w.x += L - now.x1;
        w.y += T - now.y1;
        return;
    }
    const Rect c = lvhost::contentRect(w.parent);
    w.w = W; w.h = H; w.autoSize = false;
    w.x = L - c.x1 - alignAnchor(w.align, false, rw(c), W);
    w.y = T - c.y1 - alignAnchor(w.align, true, rh(c), H);
}

void alignSelection(int op) {
    if (!alignOpReady(op)) return;
    flushLive();
    Screen& s = curScreen();
    struct It { Widget* w; Rect r; };
    std::vector<It> items;
    int locked = 0;
    for (int id : selectionRoots()) {
        Widget* w = findWidget(s, id);
        const Rect* r = absRect(id);
        if (!w || !r) continue;
        if (pinned(*w)) { locked++; continue; }
        items.push_back({w, *r});
    }
    if (items.empty()) { if (locked) showToast("잠긴 위젯은 이동하지 않습니다"); return; }
    const int total = (int)items.size() + locked;
    // 기준: 하나면 부모의 안쪽, 여럿이면 모두를 감싸는 상자(잠긴 것도 기준에는 넣는다)
    Rect box;
    if (total == 1) box = lvhost::contentRect(items[0].w->parent);
    else {
        box = Rect{1 << 30, 1 << 30, -(1 << 30), -(1 << 30)};
        for (int id : selectionRoots())
            if (const Rect* r = absRect(id)) {
                box.x1 = std::min(box.x1, r->x1); box.y1 = std::min(box.y1, r->y1);
                box.x2 = std::max(box.x2, r->x2); box.y2 = std::max(box.y2, r->y2);
            }
    }
    const Rect* key = absRect(g.sel);   // 크기 맞추기의 기준: 마지막에 더해 고른 위젯
    if (!key) key = &items[0].r;
    if (op == AO_DIST_H || op == AO_DIST_V) {
        const bool h = op == AO_DIST_H;
        std::sort(items.begin(), items.end(), [&](const It& a, const It& b) { return h ? a.r.x1 < b.r.x1 : a.r.y1 < b.r.y1; });
        if (items.size() < 3) { showToast("간격을 맞추려면 잠기지 않은 위젯이 셋 이상 필요합니다"); return; }
        const It& first = items.front();
        const It& last = items.back();
        float span = h ? (float)(last.r.x2 + 1 - first.r.x1) : (float)(last.r.y2 + 1 - first.r.y1);
        float sum = 0;
        for (auto& it : items) sum += h ? rw(it.r) : rh(it.r);
        const float gapv = (span - sum) / (items.size() - 1);
        float cur = h ? (float)first.r.x1 : (float)first.r.y1;
        for (auto& it : items) {
            const int p = (int)lroundf(cur);
            if (h) placeWidget(*it.w, it.r, p, it.r.y1, rw(it.r), rh(it.r));
            else placeWidget(*it.w, it.r, it.r.x1, p, rw(it.r), rh(it.r));
            cur += (h ? rw(it.r) : rh(it.r)) + gapv;
        }
    } else {
        for (auto& it : items) {
            const Rect& r = it.r;
            int L = r.x1, T = r.y1, W = rw(r), H = rh(r);
            switch (op) {
            case AO_LEFT: L = box.x1; break;
            case AO_HCENTER: L = box.x1 + (rw(box) - W) / 2; break;
            case AO_RIGHT: L = box.x2 + 1 - W; break;
            case AO_TOP: T = box.y1; break;
            case AO_VCENTER: T = box.y1 + (rh(box) - H) / 2; break;
            case AO_BOTTOM: T = box.y2 + 1 - H; break;
            case AO_SAME_W: W = rw(*key); break;
            case AO_SAME_H: H = rh(*key); break;
            }
            placeWidget(*it.w, r, L, T, W, H);
        }
    }
    std::string note = total == 1 ? items[0].w->name : "위젯 " + std::to_string(total) + "개";
    commit(note + " " + alignOpKo(op));
    if (locked) showToast("잠긴 위젯 " + std::to_string(locked) + "개는 그대로 두었습니다");
}

// 정렬 아이콘: 가는 선(기준)과 막대(위젯)
void alignIcon(ImDrawList* dl, ImVec2 c, int op, ImU32 cl) {
    const float u = px(1);
    auto bar = [&](float x0, float y0, float x1, float y1) { dl->AddRectFilled(ImFloor(c + ImVec2(x0, y0) * u), ImFloor(c + ImVec2(x1, y1) * u), cl); };
    auto ln = [&](float x0, float y0, float x1, float y1) { dl->AddLine(ImFloor(c + ImVec2(x0, y0) * u) + ImVec2(0.5f, 0.5f), ImFloor(c + ImVec2(x1, y1) * u) + ImVec2(0.5f, 0.5f), cl); };
    switch (op) {
    case AO_LEFT: ln(-7, -8, -7, 8); bar(-5, -5, 5, -1); bar(-5, 2, 1, 6); break;
    case AO_HCENTER: ln(0, -8, 0, 8); bar(-6, -5, 6, -1); bar(-3, 2, 3, 6); break;
    case AO_RIGHT: ln(7, -8, 7, 8); bar(-5, -5, 5, -1); bar(-1, 2, 5, 6); break;
    case AO_TOP: ln(-8, -7, 8, -7); bar(-5, -5, -1, 5); bar(2, -5, 6, 1); break;
    case AO_VCENTER: ln(-8, 0, 8, 0); bar(-5, -6, -1, 6); bar(2, -3, 6, 3); break;
    case AO_BOTTOM: ln(-8, 7, 8, 7); bar(-5, -5, -1, 5); bar(2, -1, 6, 5); break;
    case AO_DIST_H: ln(-8, -7, -8, 7); ln(8, -7, 8, 7); bar(-6, -4, -3, 4); bar(-1, -4, 2, 4); bar(4, -4, 7, 4); break;
    case AO_DIST_V: ln(-7, -8, 7, -8); ln(-7, 8, 7, 8); bar(-4, -6, 4, -3); bar(-4, -1, 4, 2); bar(-4, 4, 4, 7); break;
    case AO_SAME_W: bar(-7, -6, 7, -3); bar(-7, 3, 7, 6); ln(-7, 0, 7, 0); ln(-7, -1, -7, 1); ln(7, -1, 7, 1); break;
    case AO_SAME_H: bar(-6, -7, -3, 7); bar(3, -7, 6, 7); ln(0, -7, 0, 7); ln(-1, -7, 1, -7); ln(-1, 7, 1, 7); break;
    }
}

// 자물쇠: 몸통과 고리. 풀린 것은 고리 한쪽이 들려 있다
void lockIcon(ImDrawList* dl, ImVec2 c, float sz, ImU32 cl, bool locked) {
    const float u = sz / 12.f;
    const ImVec2 b0 = ImFloor(c + ImVec2(-4.5f, -1) * u), b1 = ImFloor(c + ImVec2(4.5f, 6) * u);
    dl->AddRectFilled(b0, b1, cl, u);
    const float r = 3.f * u;
    const ImVec2 sc = c + ImVec2(locked ? 0.f : 2.5f * u, -2.5f * u - (locked ? 0.f : 1.5f * u));
    dl->PathArcTo(sc, r, 3.14159f, 6.28318f, 12);
    dl->PathStroke(cl, std::max(1.f, 1.4f * u));
    dl->AddLine(sc + ImVec2(-r, 0), ImVec2(sc.x - r, b0.y), cl, std::max(1.f, 1.4f * u));
    if (locked) dl->AddLine(sc + ImVec2(r, 0), ImVec2(sc.x + r, b0.y), cl, std::max(1.f, 1.4f * u));
}

void toggleLockSelected() {
    std::vector<int> ids = selection();
    if (ids.empty()) return;
    Screen& s = curScreen();
    Widget* first = findWidget(s, ids[0]);
    if (!first) return;
    const bool v = !first->locked;
    for (int id : ids)
        if (Widget* w = findWidget(s, id)) w->locked = v;
    std::string note = ids.size() == 1 ? first->name : "위젯 " + std::to_string(ids.size()) + "개";
    commit(note + (v ? " 잠금" : " 잠금 해제"));
}

void toggleHideSelected() {
    std::vector<int> ids = selection();
    if (ids.empty()) return;
    Screen& s = curScreen();
    Widget* first = findWidget(s, ids[0]);
    if (!first) return;
    const bool v = !first->hidden;
    for (int id : ids)
        if (Widget* w = findWidget(s, id)) w->hidden = v;
    std::string note = ids.size() == 1 ? first->name : "위젯 " + std::to_string(ids.size()) + "개";
    commit(note + (v ? " 숨김" : " 보임"));
}

void nudgeSelected(int dx, int dy) {
    Screen& s = curScreen();
    std::vector<int> roots = selectionRoots();
    int moved = 0;
    Widget* one = nullptr;
    for (int id : roots)
        if (Widget* w = findWidget(s, id))
            if (!w->locked) { w->x += dx; w->y += dy; moved++; one = w; }
    if (!moved) { showToast("잠긴 위젯은 이동하지 않습니다"); return; }
    char b[96];
    if (moved == 1) snprintf(b, sizeof b, "%s 이동 → %d, %d", one->name.c_str(), one->x, one->y);
    else snprintf(b, sizeof b, "위젯 %d개 이동", moved);
    std::string key = "nudge";
    for (int id : roots) key += "," + std::to_string(id);
    commitMerge(b, key);
}

// ───────────────────────── 복사 · 붙여넣기 ─────────────────────────
namespace {
struct Clip {
    std::vector<Widget> ws;                                  // 하위 트리를 이어 붙인 것(부품표 순서)
    std::map<int, Rect> abs;                                 // 맨 위 위젯의 장치 좌표
    std::vector<std::shared_ptr<const ImageAsset>> images;
    std::vector<std::shared_ptr<const FontAsset>> fonts;
    int pastes = 0;                                          // 같은 시트에 거듭 붙일 때 조금씩 비켜 놓는다
};
Clip clip;
}  // namespace

bool clipEmpty() { return clip.ws.empty(); }

void copySelected(bool cut) {
    flushLive();
    Screen& s = curScreen();
    std::vector<int> roots = selectionRoots();
    if (roots.empty()) return;
    Clip c;
    for (int id : roots) {
        const int i = widgetIndex(s, id);
        if (i < 0) continue;
        const int e = subtreeEnd(s, i);
        c.ws.insert(c.ws.end(), s.widgets.begin() + i, s.widgets.begin() + e);
        if (const Rect* r = absRect(id)) c.abs[id] = *r;
    }
    for (const Widget& w : c.ws) {
        for (const std::string& n : imageNames(w))
            if (const auto* a = image::find(g.doc, n)) c.images.push_back(*a);
        for (const auto& i : w.style.items)
            if (StyleSet::propOf(i.key) == SP_FACE)
                if (const auto* f = fontface::find(g.doc, i.v)) c.fonts.push_back(*f);
    }
    clip = std::move(c);
    const Widget* w0 = findWidget(s, roots[0]);
    const std::string note = roots.size() == 1 && w0 ? w0->name : "위젯 " + std::to_string(roots.size()) + "개";
    if (!cut) { showToast(note + " 복사됨"); return; }
    for (int id : roots) {
        if (const Rect* r = absRect(id)) g.ghosts.push_back({*r, g.now});
        deleteWidget(s, id);
    }
    clip.pastes = -1;   // 잘라낸 자리에 바로 붙이면 제자리로
    selectWidget(0);
    commit(note + " 잘라내기");
}

void pasteClip() {
    if (clip.ws.empty()) return;
    flushLive();
    Screen& s = curScreen();
    // 원본이 이 시트에 남아 있으면 겹치지 않게 비켜 놓는다
    bool origHere = false;
    for (auto& [id, r] : clip.abs)
        if (findWidget(s, id)) origHere = true;
    clip.pastes = origHere ? std::max(0, clip.pastes) + 1 : 0;
    const int off = 12 * clip.pastes;
    // 다른 도면으로 가져가면 그림과 글꼴도 함께
    for (auto& a : clip.images)
        if (!image::find(g.doc, a->name)) g.doc.images.push_back(a);
    std::map<int, int> faceMap;
    bool faceLost = false;
    for (auto& f : clip.fonts) {
        int to = -1;
        for (auto& df : g.doc.fonts) {
            if (df == f) { to = df->id; break; }
            if (to < 0 && df->key == f->key && df->index == f->index) to = df->id;
        }
        faceMap[f->id] = to;
    }
    std::map<int, int> remap;
    for (const Widget& w : clip.ws) remap[w.id] = g.doc.nextId++;
    std::vector<int> newRoots;
    int at = -1;
    for (const Widget& src : clip.ws) {
        Widget w = src;
        const bool root = !remap.count(src.parent);
        w.id = remap[src.id];
        if (root) {
            w.locked = false;
            const Rect r = clip.abs.count(src.id) ? clip.abs[src.id] : Rect{src.x, src.y, src.x + src.w - 1, src.y + src.h - 1};
            if (!findWidget(s, src.parent)) w.parent = 0;
            const Rect c = lvhost::contentRect(w.parent);
            w.x = r.x1 + off - c.x1 - alignAnchor(w.align, false, rw(c), rw(r));
            w.y = r.y1 + off - c.y1 - alignAnchor(w.align, true, rh(c), rh(r));
            if (w.parent) {
                const int pi = widgetIndex(s, w.parent);
                at = pi >= 0 ? subtreeEnd(s, pi) : (int)s.widgets.size();
            } else {
                at = (int)s.widgets.size();
            }
            newRoots.push_back(w.id);
        } else {
            w.parent = remap[src.parent];
        }
        for (auto& e : w.events) {
            if (remap.count(e.target)) e.target = remap[e.target];
            if (remap.count(e.target2)) e.target2 = remap[e.target2];
        }   // 함께 붙인 위젯을 가리키게
        std::vector<uint32_t> lost;
        for (auto& i : w.style.items) {
            if (StyleSet::propOf(i.key) != SP_FACE) continue;
            auto it = faceMap.find(i.v);
            if (it != faceMap.end() && it->second >= 0) i.v = it->second;
            else if (!fontface::find(g.doc, i.v)) { lost.push_back(i.key); faceLost = true; }
        }
        for (uint32_t k : lost) w.style.unsetKey(k);
        if (!w.styleName.empty() && !findStyle(g.doc, w.styleName)) w.styleName.clear();   // 다른 도면에서 온 것
        if (!w.compName.empty() && !findComp(g.doc, w.compName)) { w.compName.clear(); w.compId = 0; }
        w.name = uniqueName(s, w.name);
        s.widgets.insert(s.widgets.begin() + at, w);
        at++;
    }
    for (int r : newRoots) {   // 인스턴스의 일부만 붙였으면 보통 위젯
        const int ri = widgetIndex(s, r);
        if (ri < 0 || s.widgets[ri].compId == 1) continue;
        const std::string cn = s.widgets[ri].compName;
        for (int k = ri; k < subtreeEnd(s, ri); k++)
            if (s.widgets[k].compName == cn) { s.widgets[k].compName.clear(); s.widgets[k].compId = 0; }
    }
    setSelection(newRoots);
    const Widget* w0 = findWidget(s, newRoots[0]);
    commit((newRoots.size() == 1 && w0 ? w0->name : "위젯 " + std::to_string(newRoots.size()) + "개") + " 붙여넣기");
    if (faceLost) showToast("이 도면에 없는 글꼴은 기본 글꼴로 바꿨습니다");
}
