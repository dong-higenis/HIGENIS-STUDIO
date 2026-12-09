// 로직 플로우: 가운데 노드 캔버스, 왼쪽 노드 목록, 오른쪽 노드 속성.
// 시트마다 노드와 연결선이 있고, 실행은 higenis_logic(시뮬레이터와 내보낸 코드가 함께 쓴다)
#include "ui.h"
#include "expr.h"
#include "lvhost.h"
#include "ui_props.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>

namespace {

// 노드 크기(px, 배율 1): 머리, 내용 한 줄, 출력 줄, 아래 여백, 주석의 한 줄
constexpr float kNodeW = 210.f, kHead = 30.f, kLine = 26.f, kRow = 24.f, kPad = 6.f, kNoteRow = 20.f;

// 지금 보는 로직: 공통 로직(-1), 아니면 시트(시뮬레이터 중에는 시뮬레이터가 띄운 시트)
int logicSheet() { return g.logicCommon ? -1 : g.sim ? lvhost::simScreen() : g.screen; }
Screen& logicScreen() { return g.logicCommon ? g.doc.common : g.doc.screens[logicSheet()]; }
// 공통 로직에는 위젯·시트가 없어 이벤트와 시트 이동을 쓰지 않는다
bool fitsHere(int kind) { return !g.logicCommon || (kind != LK_EVENT && kind != LK_GOTO); }

ImVec2 s_origin;      // 이 프레임의 캔버스 왼쪽 위(화면 좌표)
ImVec2 s_size;
float Z() { return g.logicZoom * g.S; }
ImVec2 toScr(float x, float y) { return s_origin + g.logicPan * g.S + ImVec2(x, y) * Z(); }
ImVec2 toLogic(ImVec2 p) { return (p - s_origin - g.logicPan * g.S) / Z(); }

std::vector<std::string> noteLines(const LogicNode& n) {
    std::vector<std::string> o;
    for (size_t p = 0, q; p <= n.text.size(); p = q + 1) {
        q = n.text.find('\n', p);
        if (q == std::string::npos) q = n.text.size();
        o.push_back(n.text.substr(p, q - p));
    }
    return o;
}
// 스위치는 갈래가 곧 내용이라 내용 줄이 없다
bool hasLine(const LogicNode& n) { return n.kind != LK_SWITCH || n.cases.empty(); }
float outsTop(const LogicNode& n) { return kHead + (hasLine(n) ? kLine : 4.f); }
float nodeH(const LogicNode& n) {
    if (n.kind == LK_NOTE) return kNoteRow * std::max(1, (int)noteLines(n).size()) + 20.f;
    const int o = logicOuts(n);
    return outsTop(n) + (o > 1 ? kRow * o : 0.f) + kPad;
}
ImVec2 inPort(const LogicNode& n) { return toScr((float)n.x, n.y + kHead * 0.5f); }
ImVec2 outPort(const LogicNode& n, int o) {
    if (logicOuts(n) == 1) return toScr(n.x + kNodeW, n.y + kHead * 0.5f);
    return toScr(n.x + kNodeW, n.y + outsTop(n) + kRow * o + kRow * 0.5f);
}

int kindIcon(int kind, int act) {
    switch (kind) {
    case LK_EVENT: return UI_EVENT;
    case LK_TIMER: return UI_TIMER;
    case LK_IF: return UI_BRANCH;
    case LK_SWITCH: return UI_SWITCH;
    case LK_DELAY: return UI_DELAY;
    case LK_LOOP: return UI_LOOP;
    case LK_COUNTER: return UI_COUNTER;
    case LK_ACTION: return actOnVar(act) ? UI_VAR : UI_ACTION;
    case LK_GOTO: return UI_GOTO;
    case LK_CALL: return UI_CALL;
    case LK_LOG: return UI_LOG;
    default: return UI_NOTE;
    }
}
// 머리에 적는 이름: 동작은 고른 동작의 이름
const char* nodeTitle(const LogicNode& n) { return n.kind == LK_ACTION && n.act.act != ACT_NONE ? actKo(n.act.act) : lkKo(n.kind); }

// 노드 몸통의 한 줄: 무엇에, 어떤 값으로
struct Line { std::string text; bool mono = false, dim = false; };
Line bodyLine(const Screen& s, const LogicNode& n) {
    char b[160];
    switch (n.kind) {
    case LK_EVENT: {
        const Widget* w = n.widget ? findWidget(s, n.widget) : nullptr;
        return {std::string(n.widget ? (w ? w->name.c_str() : "(없는 위젯)") : "시트") + " · " + eventKo(n.code)};
    }
    case LK_TIMER: snprintf(b, sizeof b, n.repeat ? "%d ms마다" : "%d ms 뒤 한 번", n.ms); return {b};
    case LK_IF: return n.expr.empty() ? Line{"조건을 입력하세요", false, true} : Line{n.expr, true};
    case LK_SWITCH: return {"갈래가 없습니다", false, true};
    case LK_DELAY: snprintf(b, sizeof b, "%d ms", n.ms); return {b};
    case LK_LOOP:
        if (n.expr.empty()) return {"횟수를 입력하세요", false, true};
        return {n.expr + "번" + (n.var.empty() ? std::string() : " → " + n.var)};
    case LK_COUNTER: snprintf(b, sizeof b, "%d번까지", n.ms); return {b};
    case LK_ACTION: {
        const EventBind& e = n.act;
        if (e.act == ACT_NONE) return {"동작을 선택하세요", false, true};
        const std::string val = actUsesExpr(e.act) && !e.expr.empty() ? e.expr : std::to_string(e.val);
        if (actOnVar(e.act)) {
            if (e.var.empty()) return {"변수를 선택하세요", false, true};
            return {e.act == ACT_VAR_SET ? e.var + " = " + val : e.act == ACT_VAR_ADD ? e.var + " += " + val : e.var, true};
        }
        if (e.act == ACT_THEME) return {e.val >= 0 && e.val < (int)g.doc.themes.size() ? g.doc.themes[e.val] : std::to_string(e.val)};
        const Widget* w = findWidget(s, e.target);
        if (!w) return {"위젯을 선택하세요", false, true};
        std::string t = w->name;
        if (e.act == ACT_SET_TEXT) t += " · \"" + e.expr + "\"";
        else if (actUsesStyle(e.act)) t += e.var.empty() ? std::string() : " · " + e.var;
        else if (e.act == ACT_SET_PROP || e.act == ACT_ANIM_PROP) t += std::string(" · ") + apKo(e.prop) + " " + val;
        else if (actUsesVal(e.act)) t += " · " + val;
        return {t};
    }
    case LK_GOTO:
        if (n.act.go.empty()) return {"시트를 선택하세요", false, true};
        return {n.act.go == kGoBack ? std::string("← 이전 시트") : n.act.go};
    case LK_CALL: return n.text.empty() ? Line{"함수 이름을 입력하세요", false, true} : Line{n.text + "()", true};
    case LK_LOG: return {"\"" + n.text + "\""};
    default: return {};
    }
}

void bezier(ImVec2 a, ImVec2 b, ImVec2& c1, ImVec2& c2) {
    // 앞으로 가는 선은 사이의 절반만큼만 휘고(가까운 노드 사이에서 꼬이지 않게), 뒤로 돌아가는 선은 크게 돈다
    const float gap = b.x - a.x;
    const float dx = gap > 0 ? std::max(gap * 0.5f, 14.f * Z()) : std::max(40.f * Z(), -gap * 0.5f);
    c1 = a + ImVec2(dx, 0);
    c2 = b - ImVec2(dx, 0);
}

float linkDist(ImVec2 a, ImVec2 b, ImVec2 m) {
    ImVec2 c1, c2;
    bezier(a, b, c1, c2);
    float best = 1e9f;
    ImVec2 prev = a;
    for (int i = 1; i <= 24; i++) {
        const ImVec2 p = ImBezierCubicCalc(a, c1, c2, b, i / 24.f);
        const ImVec2 q = ImLineClosestPoint(prev, p, m);
        best = std::min(best, ImLengthSqr(m - q));
        prev = p;
    }
    return sqrtf(best);
}

// 노드 목록의 항목: 종류 하나, 또는 동작을 미리 고른 것(변수 설정)
struct PalItem { int kind; int act; const char* label; const char* what; };
const PalItem kPal[] = {
    {LK_EVENT, ACT_NONE, nullptr, nullptr}, {LK_TIMER, ACT_NONE, nullptr, nullptr},
    {LK_IF, ACT_NONE, nullptr, nullptr}, {LK_SWITCH, ACT_NONE, nullptr, nullptr},
    {LK_DELAY, ACT_NONE, nullptr, nullptr}, {LK_LOOP, ACT_NONE, nullptr, nullptr}, {LK_COUNTER, ACT_NONE, nullptr, nullptr},
    {LK_ACTION, ACT_VAR_SET, "변수 설정", "변수에 값이나 식의 결과를 넣음"}, {LK_ACTION, ACT_NONE, nullptr, nullptr},
    {LK_GOTO, ACT_NONE, nullptr, nullptr}, {LK_CALL, ACT_NONE, nullptr, nullptr}, {LK_LOG, ACT_NONE, nullptr, nullptr},
    {LK_NOTE, ACT_NONE, nullptr, nullptr},
};
constexpr int kPalCount = (int)(sizeof kPal / sizeof kPal[0]);
const char* kGroup[] = {"트리거", "판단", "순서", "실행", "메모"};
const char* kGroupTip[] = {"로직이 시작되는 곳", "조건에 따라 갈라지는 곳", "기다리거나 되풀이하는 곳", "실제로 하는 일", "실행하지 않는 메모"};
const char* palLabel(const PalItem& p) { return p.label ? p.label : lkKo(p.kind); }
const char* palWhat(const PalItem& p) { return p.what ? p.what : lkWhat(p.kind); }

ImVec2 s_mid{0, 0};    // 지난 프레임의 캔버스 가운데(로직 좌표)
int s_drag = 0;
ImVec2 s_dragOff;
bool s_moved = false;
int s_linkFrom = 0, s_linkOut = 0;
ImVec2 s_linkAt;       // 연결선을 끌기 시작한 자리(화면 좌표)
bool s_pan = false;
ImVec2 s_menuAt;
int s_menuNode = 0, s_menuLink = -1;
int s_menuFrom = 0, s_menuOut = 0;   // 연결선을 빈 곳에 놓아 연 메뉴: 새 노드를 이 출력에 잇는다
int s_palDrag = -1;    // 노드 목록에서 끌고 있는 항목
int s_viewSheet = INT_MIN;
bool s_fit = false, s_check = false;
LogicNode s_clip;
bool s_hasClip = false;

// 다른 노드와 겹치지 않는 자리: 겹치면 그 노드 아래로 내려간다
ImVec2 freeSpot(const Screen& s, float x, float y, float h) {
    for (int guard = 0; guard < 64; guard++) {
        bool hit = false;
        for (auto& o : s.nodes) {
            const float oh = nodeH(o);
            if (x < o.x + kNodeW + 20 && x + kNodeW + 20 > o.x && y < o.y + oh + 20 && y + h + 20 > o.y) {
                y = o.y + oh + 30;
                hit = true;
            }
        }
        if (!hit) break;
    }
    return ImVec2(roundf(x / 10) * 10, roundf(y / 10) * 10);
}
// 아직 아무 데도 잇지 않은 첫 출력(없으면 -1)
int freeOut(const Screen& s, const LogicNode& n) {
    for (int o = 0; o < logicOuts(n); o++) {
        bool used = false;
        for (auto& l : s.links) used = used || (l.from == n.id && l.out == o);
        if (!used) return o;
    }
    return -1;
}
// 노드가 캔버스 밖에 놓였으면 보이게 화면을 옮긴다
void reveal(const LogicNode& n) {
    if (s_size.x <= 0) return;
    const ImVec2 a = toScr((float)n.x, (float)n.y), b = toScr(n.x + kNodeW, n.y + nodeH(n));
    const ImVec2 lo = s_origin + ImVec2(px(24), px(24)), hi = s_origin + s_size - ImVec2(px(24), px(24));
    ImVec2 d(0, 0);
    if (b.x > hi.x) d.x = hi.x - b.x;
    if (a.x + d.x < lo.x) d.x = lo.x - a.x;
    if (b.y > hi.y) d.y = hi.y - b.y;
    if (a.y + d.y < lo.y) d.y = lo.y - a.y;
    g.logicPan += d / g.S;
}
// 전체 보기: 노드가 다 보이게(100%까지만 키운다)
void fitNodes(const Screen& s) {
    if (s.nodes.empty() || s_size.x <= 0) { g.logicPan = ImVec2(48, 48); g.logicZoom = 1.f; return; }
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& n : s.nodes) {
        x0 = std::min(x0, (float)n.x); y0 = std::min(y0, (float)n.y);
        x1 = std::max(x1, n.x + kNodeW); y1 = std::max(y1, n.y + nodeH(n));
    }
    const float vw = s_size.x / g.S, vh = s_size.y / g.S, m = 56.f;
    const float z = std::clamp(std::min((vw - m * 2) / (x1 - x0), (vh - m * 2) / (y1 - y0)), 0.4f, 1.f);
    g.logicZoom = z;
    g.logicPan = ImVec2(floorf((vw - (x1 - x0) * z) * 0.5f - x0 * z), floorf((vh - (y1 - y0) * z) * 0.5f - y0 * z));
}
bool anyVisible(const Screen& s) {
    for (auto& n : s.nodes) {
        const ImVec2 a = toScr((float)n.x, (float)n.y), b = toScr(n.x + kNodeW, n.y + nodeH(n));
        if (b.x > s_origin.x && b.y > s_origin.y && a.x < s_origin.x + s_size.x && a.y < s_origin.y + s_size.y) return true;
    }
    return s.nodes.empty();
}

// 노드를 놓는다. from이 있으면 그 노드의 out번 출력에 잇는다(히스토리에는 한 번)
int addFromPalette(const PalItem& p, float x, float y, int from = 0, int out = 0) {
    Screen& s = logicScreen();
    const int id = addNode(s, p.kind, (int)roundf(x / 10) * 10, (int)roundf(y / 10) * 10);
    LogicNode* n = findNode(s, id);
    if (p.act == ACT_VAR_SET) {
        n->act.act = ACT_VAR_SET;
        if (!g.doc.vars.empty()) n->act.var = g.doc.vars[0].name;
    }
    if (p.kind == LK_GOTO)
        for (auto& o : g.doc.screens) if (&o != &s) { n->act.go = o.name; break; }
    if (from && lkHasInput(p.kind)) s.links.push_back({from, out, id});
    g.logicSel = id;
    g.logicLink = -1;
    reveal(*n);
    commit(std::string("노드 추가 ") + palLabel(p));
    return id;
}
// 목록에서 클릭: 고른 노드의 빈 출력 뒤에 이어 붙이고, 아니면 화면 가운데의 빈 자리에
void addSmart(const PalItem& p) {
    Screen& s = logicScreen();
    LogicNode probe;
    probe.kind = p.kind;
    const float h = nodeH(probe);
    const LogicNode* sel = findNode(s, g.logicSel);
    const int out = sel && lkHasInput(p.kind) ? freeOut(s, *sel) : -1;
    if (sel && out >= 0) {
        const ImVec2 at = freeSpot(s, sel->x + kNodeW + 70, (float)sel->y, h);
        addFromPalette(p, at.x, at.y, sel->id, out);
    } else {
        const ImVec2 at = freeSpot(s, s_mid.x - kNodeW * 0.5f, s_mid.y - 60, h);
        addFromPalette(p, at.x, at.y);
    }
}

// 자동 정렬: 트리거부터 연결선을 따라 왼쪽에서 오른쪽으로 줄을 세운다. 주석은 맨 아래에
void arrange() {
    Screen& s = logicScreen();
    const int N = (int)s.nodes.size();
    if (!N) return;
    auto at = [&](int id) { return nodeIndex(s, id); };
    std::vector<int> depth(N, -1), order;
    std::vector<char> seen(N, 0);
    std::vector<int> ins(N, 0);
    for (auto& l : s.links) { const int t = at(l.to); if (t >= 0 && at(l.from) >= 0) ins[t]++; }
    // 깊이 우선으로 돌며 열(시작에서 몇 걸음)을 정한다. 한 번 지난 노드는 다시 가지 않는다(순환)
    struct Step { int i, c; };
    auto walk = [&](int root) {
        std::vector<Step> st{{root, 0}};
        while (!st.empty()) {
            const Step t = st.back();
            st.pop_back();
            if (seen[t.i]) continue;
            seen[t.i] = 1;
            depth[t.i] = t.c;
            order.push_back(t.i);
            const LogicNode& n = s.nodes[t.i];
            for (int o = logicOuts(n) - 1; o >= 0; o--)   // 첫 출력이 먼저 나오게 뒤에서부터 쌓는다
                for (int k = (int)s.links.size() - 1; k >= 0; k--) {
                    const LogicLink& l = s.links[k];
                    const int to = at(l.to);
                    if (l.from == n.id && l.out == o && to >= 0 && !seen[to]) st.push_back({to, t.c + 1});
                }
        }
    };
    std::vector<int> roots;
    for (int i = 0; i < N; i++) if (s.nodes[i].kind != LK_NOTE && ins[i] == 0) roots.push_back(i);
    std::stable_sort(roots.begin(), roots.end(), [&](int a, int b) {   // 트리거 먼저, 그다음 지금 놓인 위아래 순서
        const int ga = lkGroup(s.nodes[a].kind) != 0, gb = lkGroup(s.nodes[b].kind) != 0;
        return ga != gb ? ga < gb : s.nodes[a].y < s.nodes[b].y;
    });
    float top = 0;
    std::vector<float> colY;
    auto place = [&](size_t fromOrder) {   // 방금 돈 노드들을 열마다 위에서부터 쌓는다
        float bottom = top;
        colY.assign(colY.size(), top);
        for (size_t k = fromOrder; k < order.size(); k++) {
            LogicNode& n = s.nodes[order[k]];
            const int c = depth[order[k]];
            if ((int)colY.size() <= c) colY.resize(c + 1, top);
            n.x = (int)(c * (kNodeW + 70));
            n.y = (int)(roundf(colY[c] / 10) * 10);
            colY[c] = n.y + nodeH(n) + 30;
            bottom = std::max(bottom, colY[c]);
        }
        top = bottom + 20;
    };
    for (int r : roots) { const size_t k = order.size(); walk(r); place(k); }
    for (int i = 0; i < N; i++)   // 순환만 있어 시작이 없는 묶음
        if (!seen[i] && s.nodes[i].kind != LK_NOTE) { const size_t k = order.size(); walk(i); place(k); }
    float nx = 0;
    for (auto& n : s.nodes)
        if (n.kind == LK_NOTE) { n.x = (int)nx; n.y = (int)(roundf(top / 10) * 10); nx += kNodeW + 30; }
    s_fit = true;
    commit("노드 자동 정렬");
}

void deleteSel() {
    Screen& s = logicScreen();
    if (g.logicSel && findNode(s, g.logicSel)) {
        removeNode(s, g.logicSel);
        g.logicSel = 0;
        commit("노드 삭제");
    } else if (g.logicLink >= 0 && g.logicLink < (int)s.links.size()) {
        s.links.erase(s.links.begin() + g.logicLink);
        g.logicLink = -1;
        commit("연결선 삭제");
    }
}

void pasteNode(const LogicNode& src, int dx, int dy) {
    Screen& s = logicScreen();
    const ImVec2 at = freeSpot(s, (float)src.x + dx, (float)src.y + dy, nodeH(src));
    const int id = addNode(s, src.kind, (int)at.x, (int)at.y);
    LogicNode* n = findNode(s, id);
    const int keep = n->id;
    *n = src;
    n->id = keep;
    n->x = (int)at.x;
    n->y = (int)at.y;
    if (n->widget && !findWidget(s, n->widget)) n->widget = 0;   // 다른 시트에서 가져온 트리거
    g.logicSel = id;
    reveal(*n);
    commit("노드 붙여넣기");
}

// 식을 적는 칸: 틀리면 풍선 도움말에 까닭
void exprField(const char* id, std::string* e, float w, const std::string& note) {
    pushFont(F.mono, 14);
    const int r = fieldText(id, e, w, "식");
    ImGui::PopFont();
    handleField(r, note + " " + *e);
    std::string err;
    if (!e->empty() && !expr::check(*e, varLookup(g.doc), err)) tooltip(("식 오류: " + err).c_str());
    else if (!e->empty()) tooltip(e->c_str());
    else tooltip("식: 변수 이름, + - * / %, 비교, && ||, ?:, min max abs round");
}

// 이벤트 목록(LVGL 이름 · 한 줄 설명, 묶음마다 구분선)
void eventCombo(int* code, bool sheet, float w, const std::string& owner) {
    pushFont(F.ui, 15);
    if (comboField("##lcode", eventKo(*code), w)) {
        const char* names[EV_COUNT];
        std::string whats[EV_COUNT];
        const char* wp[EV_COUNT];
        int n = 0;
        for (int i = 0; i < EV_COUNT; i++) {
            const int c = kEventOrder[i];
            if (sheet ? !eventForSheet(c) : !eventForWidget(c)) continue;
            const EventInfo& ei = eventInfo(c);
            names[n] = ei.name;
            whats[n] = ei.what;
            if (ei.minor > 1) whats[n] += " · LVGL 9." + std::to_string(ei.minor) + " 이상";
            n++;
        }
        for (int i = 0; i < n; i++) wp[i] = whats[i].c_str();
        describedItemsWidth(names, wp, n);
        int prev = -1, j = 0;
        for (int i = 0; i < EV_COUNT; i++) {
            const int c = kEventOrder[i];
            if (sheet ? !eventForSheet(c) : !eventForWidget(c)) continue;
            const EventInfo& ei = eventInfo(c);
            if (prev >= 0 && ei.group != prev) ImGui::Separator();
            prev = ei.group;
            if (describedItem(ei.name, wp[j++], false, c == *code) && c != *code) { *code = c; commit(owner + " " + ei.name); }
        }
        endComboField();
    }
    ImGui::PopFont();
    tooltip(eventInfo(*code).what);
}

// 오른쪽 클릭 메뉴의 한 줄: 아이콘(없으면 -1), 이름, 단축키
bool menuRow(int icon, const char* label, const char* hint = nullptr) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = px(icon >= 0 ? 168 : 150), h = px(27);
    ImGui::PushID(label);
    const bool hit = ImGui::Selectable("##row", false, 0, ImVec2(w, h));
    ImGui::PopID();
    const bool hv = ImGui::IsItemHovered();
    if (icon >= 0) uiIcon(dl, icon, p + ImVec2(px(13), h * 0.5f), hv ? col::ink : col::ink2, 0.85f);
    textAt(dl, F.ui, 15, ImVec2(p.x + px(icon >= 0 ? 32 : 10), p.y + (h - textH(F.ui, 15)) * 0.5f), col::ink, label);
    if (hint) textAt(dl, F.mono, 11, ImVec2(p.x + w - px(6) - textW(F.mono, 11, hint), p.y + px(8)), col::ink3, hint);
    return hit;
}
void menuSep() {
    ImGui::Dummy(ImVec2(0, px(3)));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, px(3)));
}

// 노드 하나(머리와 몸통, 포트는 빼고). 목록에서 끌 때의 그림자 노드도 이걸로 그린다
void drawNodeBox(ImDrawList* dl, ImVec2 a, ImVec2 b, const LogicNode& n, const Screen& s, ImU32 edge, float edgeTh, float glow) {
    const float z = Z(), zk = g.logicZoom, rnd = 4.f * z;
    if (n.kind == LK_NOTE) {   // 주석: 귀가 접힌 쪽지
        const float f = 11.f * z;
        const ImVec2 pts[5] = {a, ImVec2(b.x - f, a.y), ImVec2(b.x, a.y + f), b, ImVec2(a.x, b.y)};
        dl->AddConvexPolyFilled(pts, 5, col::wellHi);
        dl->AddPolyline(pts, 5, edge, edgeTh, ImDrawFlags_Closed);
        dl->AddLine(ImVec2(b.x - f, a.y), ImVec2(b.x - f, a.y + f), edge);
        dl->AddLine(ImVec2(b.x - f, a.y + f), ImVec2(b.x, a.y + f), edge);
        if (n.text.empty()) textAt(dl, F.ui, 14 * zk, a + ImVec2(12, 10) * z, col::ink3, "주석");
        const std::vector<std::string> ls = noteLines(n);
        for (size_t k = 0; k < ls.size(); k++)
            textAt(dl, F.ui, 14 * zk, a + ImVec2(12, 10 + kNoteRow * k) * z, col::ink2, ellipsize(F.ui, 14 * zk, ls[k], (kNodeW - 30) * z).c_str());
        return;
    }
    const bool trig = lkGroup(n.kind) == 0;   // 트리거: 흑연으로 채운 머리가 시작점
    const ImVec2 hb(b.x, a.y + kHead * z);
    dl->AddRectFilled(a + ImVec2(0, 2 * z), b + ImVec2(0, 3 * z), alpha(col::ink, 0.07f), rnd);   // 종이에서 살짝 뜬 그림자
    dl->AddRectFilled(a, b, col::sheet, rnd);
    dl->AddRectFilled(a, hb, trig ? col::ink : col::plate, rnd, ImDrawFlags_RoundTop);
    if (!trig) dl->AddLine(ImVec2(a.x, hb.y), ImVec2(b.x, hb.y), col::hair2);
    if (glow > 0) dl->AddRectFilled(a, b, alpha(col::red, 0.20f * glow), rnd);
    dl->AddRect(a, b, edge, rnd, edgeTh);
    uiIcon(dl, kindIcon(n.kind, n.act.act), a + ImVec2(17, kHead * 0.5f) * z, trig ? col::paper : col::ink2, zk * 0.85f);
    const std::string title = ellipsize(F.med, 14 * zk, nodeTitle(n), (kNodeW - 46) * z);
    textAt(dl, F.med, 14 * zk, ImVec2(a.x + 33 * z, a.y + (kHead * z - textH(F.med, 14 * zk)) * 0.5f), trig ? col::paper : col::ink, title.c_str());
    if (hasLine(n)) {
        const Line l = bodyLine(s, n);
        ImFont* f = l.mono ? F.mono : F.ui;
        const float fs = (l.mono ? 13 : 14) * zk;
        const std::string t = ellipsize(f, fs, l.text, (kNodeW - 24) * z);
        textAt(dl, f, fs, ImVec2(a.x + 12 * z, hb.y + (kLine * z - textH(f, fs)) * 0.5f + z), l.dim ? col::ink3 : col::ink, t.c_str());
    }
}

}  // namespace

bool logicHasSel() { return g.logic && findNode(logicScreen(), g.logicSel) != nullptr; }

void logicToggle() {
    g.logic = !g.logic;
    g.logicSel = 0;
    g.logicLink = -1;
    s_drag = s_linkFrom = s_menuFrom = 0;
    s_palDrag = -1;
    s_pan = false;
    s_check = g.logic;   // 들어올 때 노드가 하나도 안 보이면 전체 보기
}

bool logicShortcuts() {
    if (!g.logic) return false;
    ImGuiIO& io = ImGui::GetIO();
    auto P = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    Screen& s = logicScreen();
    const LogicNode* n = findNode(s, g.logicSel);
    if (io.KeyCtrl) {
        bool used = false;
        if (P(ImGuiKey_C) || P(ImGuiKey_X)) {
            if (n) { s_clip = *n; s_hasClip = true; if (P(ImGuiKey_X)) deleteSel(); }
            used = true;
        }
        if (P(ImGuiKey_V)) { if (s_hasClip) pasteNode(s_clip, 30, 30); used = true; }
        if (P(ImGuiKey_D)) { if (n) pasteNode(*n, 30, 30); used = true; }
        if (P(ImGuiKey_A)) used = true;
        return used;
    }
    if (P(ImGuiKey_0)) s_fit = true;
    if (g.sim) return true;
    if (P(ImGuiKey_Delete) || P(ImGuiKey_Backspace)) deleteSel();
    if (P(ImGuiKey_Escape)) { g.logicSel = 0; g.logicLink = -1; s_linkFrom = 0; }
    return true;
}

// 시트 탭 줄: 로직 캔버스의 배율. 누르면 전체 보기
void drawLogicZoom(float& rx, float cy) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[16];
    snprintf(b, sizeof b, "%d%%", (int)roundf(g.logicZoom * 100));
    const float w = textW(F.mono, 12, "100%") + px(16), h = px(22);
    const ImVec2 a = ImFloor(ImVec2(rx - w, cy - h * 0.5f));
    ImGui::SetCursorScreenPos(a);
    if (ImGui::InvisibleButton("##logiczoom", ImVec2(w, h))) s_fit = true;
    const bool hv = ImGui::IsItemHovered();
    if (hv) { dl->AddRectFilled(a, a + ImVec2(w, h), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
    textAt(dl, F.mono, 12, ImVec2(a.x + w - px(8) - textW(F.mono, 12, b), a.y + px(4)), hv ? col::ink : col::ink2, b);
    tooltip("배율 · 휠로 바꿉니다. 클릭하면 전체 보기", "0");
    rx = a.x - px(16);
}

void drawLogicCanvas(ImVec2 pos, ImVec2 size) {
    Screen& s = logicScreen();
    const int sheet = logicSheet();
    const bool ro = g.sim;   // 시뮬레이터 중에는 보기만(실행한 노드를 강조)
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    s_origin = pos;
    s_size = size;
    // 시트가 바뀌었거나 노드가 하나도 안 보이면 전체 보기
    if (sheet != s_viewSheet || s_fit) fitNodes(s);
    else if (s_check && !anyVisible(s)) fitNodes(s);
    s_viewSheet = sheet;
    s_fit = s_check = false;

    dl->AddRectFilled(pos, pos + size, col::paper);
    dl->PushClipRect(pos, pos + size, true);
    {   // 모눈 점(20px, 다섯째마다 조금 진하게)
        float step = 20.f * Z();
        int major = 5;
        if (step < 9.f) { step *= 5; major = 1; }
        const ImVec2 o = toScr(0, 0);
        const int ix0 = (int)floorf((pos.x - o.x) / step), iy0 = (int)floorf((pos.y - o.y) / step);
        for (int ix = ix0; o.x + ix * step < pos.x + size.x; ix++)
            for (int iy = iy0; o.y + iy * step < pos.y + size.y; iy++) {
                const ImVec2 d(floorf(o.x + ix * step), floorf(o.y + iy * step));
                const bool big = ix % major == 0 && iy % major == 0;
                dl->AddRectFilled(d, d + ImVec2(big ? 2.f : 1.f, big ? 2.f : 1.f), big ? col::hair2 : col::hair);
            }
    }
    ImGui::SetCursorScreenPos(pos);
    ImGui::InvisibleButton("##logiccanvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hov = ImGui::IsItemHovered() || ImGui::IsItemActive();
    const ImVec2 m = io.MousePos;
    const bool inside = m.x >= pos.x && m.y >= pos.y && m.x < pos.x + size.x && m.y < pos.y + size.y;
    s_mid = toLogic(pos + size * 0.5f);

    // 마우스 아래: 출력 포트, 노드, 연결선
    int hNode = 0, hOutNode = 0, hOut = -1, hLink = -1;
    const float grab = std::max(px(9), 7.f * Z());
    for (int i = (int)s.nodes.size() - 1; i >= 0 && !hOutNode; i--) {
        const LogicNode& n = s.nodes[i];
        for (int o = 0; o < logicOuts(n); o++)
            if (ImLengthSqr(m - outPort(n, o)) < grab * grab) { hOutNode = n.id; hOut = o; break; }
    }
    for (int i = (int)s.nodes.size() - 1; i >= 0 && !hNode; i--) {
        const LogicNode& n = s.nodes[i];
        const ImVec2 a = toScr((float)n.x, (float)n.y), b = toScr(n.x + kNodeW, n.y + nodeH(n));
        if (m.x >= a.x - (lkHasInput(n.kind) ? grab : 0) && m.x < b.x && m.y >= a.y && m.y < b.y) hNode = n.id;
    }
    if (!hNode && !hOutNode)
        for (int i = 0; i < (int)s.links.size(); i++) {
            const LogicNode* f = findNode(s, s.links[i].from);
            const LogicNode* t = findNode(s, s.links[i].to);
            if (f && t && linkDist(outPort(*f, s.links[i].out), inPort(*t), m) < px(6)) { hLink = i; break; }
        }
    if (!hov) { hNode = hOutNode = 0; hOut = hLink = -1; }
    if (s_linkFrom) hOutNode = 0;   // 연결선을 끄는 동안에는 받는 쪽(노드)만 본다

    // 휠: 마우스 자리를 축으로 확대·축소
    if (hov && io.MouseWheel != 0) {
        const ImVec2 before = toLogic(m);
        g.logicZoom = std::clamp(g.logicZoom * powf(1.15f, io.MouseWheel), 0.4f, 2.f);
        if (fabsf(g.logicZoom - 1.f) < 0.05f) g.logicZoom = 1.f;
        g.logicPan = (m - pos) / g.S - before * g.logicZoom;
    }
    // 누르기: 출력 포트는 연결선, 노드는 선택·이동, 연결선은 선택, 빈 곳은 화면 이동
    if (hov && ImGui::IsMouseClicked(0)) {
        if (hOutNode && !ro) { s_linkFrom = hOutNode; s_linkOut = hOut; s_linkAt = m; }
        else if (hNode) {
            g.logicSel = hNode;
            g.logicLink = -1;
            if (!ro) {
                const LogicNode* n = findNode(s, hNode);
                s_drag = hNode;
                s_dragOff = toLogic(m) - ImVec2((float)n->x, (float)n->y);
                s_moved = false;
            }
        } else if (hLink >= 0) { g.logicLink = hLink; g.logicSel = 0; }
        else { g.logicSel = 0; g.logicLink = -1; s_pan = true; }
    }
    if (hov && ImGui::IsMouseClicked(2)) s_pan = true;
    if (s_pan) {
        if (ImGui::IsMouseDown(0) || ImGui::IsMouseDown(2)) { g.logicPan += io.MouseDelta / g.S; ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll); }
        else s_pan = false;
    }
    if (s_drag) {
        LogicNode* n = findNode(s, s_drag);
        if (n && ImGui::IsMouseDown(0)) {
            const ImVec2 p = toLogic(m) - s_dragOff;
            const int nx = (int)roundf(p.x / 10) * 10, ny = (int)roundf(p.y / 10) * 10;   // 10px 모눈에 붙인다
            if (nx != n->x || ny != n->y) { n->x = nx; n->y = ny; s_moved = true; }
            if (s_moved) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        } else {
            if (s_moved) commit("노드 이동");
            s_drag = 0;
        }
    }
    // 연결선을 놓는다: 노드 위면 잇고, 빈 곳이면 새 노드를 고르는 메뉴
    if (s_linkFrom && !ImGui::IsMouseDown(0)) {
        const LogicNode* f = findNode(s, s_linkFrom);
        const LogicNode* t = hNode ? findNode(s, hNode) : nullptr;
        if (f && t && hNode != s_linkFrom && lkHasInput(t->kind)) {
            bool dup = false;
            for (auto& l : s.links) dup = dup || (l.from == s_linkFrom && l.out == s_linkOut && l.to == hNode);
            if (!dup) {
                s.links.push_back({s_linkFrom, s_linkOut, hNode});
                g.logicLink = -1;
                commit("연결선 추가");
            }
        } else if (f && !t && inside && ImLengthSqr(m - s_linkAt) > px(14) * px(14)) {
            s_menuAt = toLogic(m);
            s_menuNode = 0;
            s_menuLink = -1;
            s_menuFrom = s_linkFrom;
            s_menuOut = s_linkOut;
            ImGui::OpenPopup("##logicmenu");
        }
        s_linkFrom = 0;
    }
    // 오른쪽 클릭: 빈 곳은 노드 추가, 노드는 복제·삭제, 연결선은 삭제
    if (hov && ImGui::IsMouseClicked(1) && !ro) {
        s_menuAt = toLogic(m);
        s_menuNode = hNode;
        s_menuLink = hNode ? -1 : hLink;
        s_menuFrom = 0;
        if (hNode) { g.logicSel = hNode; g.logicLink = -1; }
        else if (hLink >= 0) { g.logicLink = hLink; g.logicSel = 0; }
        ImGui::OpenPopup("##logicmenu");
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(6), px(6)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    if (ImGui::BeginPopup("##logicmenu")) {
        if (s_menuNode) {
            if (menuRow(-1, "복제", "Ctrl D")) if (const LogicNode* n = findNode(s, s_menuNode)) pasteNode(*n, 30, 30);
            if (menuRow(-1, "삭제", "Del")) { g.logicSel = s_menuNode; deleteSel(); }
        } else if (s_menuLink >= 0) {
            if (menuRow(-1, "연결선 삭제", "Del")) { g.logicLink = s_menuLink; g.logicSel = 0; deleteSel(); }
        } else {
            int prev = -1;
            for (const PalItem& p : kPal) {
                if (!fitsHere(p.kind) || (s_menuFrom && !lkHasInput(p.kind))) continue;
                const int gr = lkGroup(p.kind);
                if (prev >= 0 && gr != prev) menuSep();
                prev = gr;
                if (menuRow(kindIcon(p.kind, p.act), palLabel(p))) {
                    if (s_menuFrom) addFromPalette(p, s_menuAt.x, s_menuAt.y - kHead * 0.5f, s_menuFrom, s_menuOut);
                    else addFromPalette(p, s_menuAt.x, s_menuAt.y);
                }
                if (ImGui::IsItemHovered()) tooltip(palWhat(p));
            }
            if (!s_menuFrom && s.nodes.size() > 1) {
                menuSep();
                if (menuRow(UI_ALIGN, "자동 정렬")) arrange();
                if (ImGui::IsItemHovered()) tooltip("트리거부터 연결선을 따라 왼쪽에서 오른쪽으로 줄을 세웁니다");
            }
        }
        ImGui::EndPopup();
    } else s_menuFrom = 0;
    ImGui::PopStyleVar(2);

    const double now = g.sim ? lvhost::simTime() : 0;
    auto glow = [&](int id) {
        if (!g.sim) return 0.f;
        const double t = lvhost::logicHit(sheet, id);
        return t < 0 ? 0.f : 1.f - (float)std::clamp((now - t) / 0.8, 0.0, 1.0);
    };
    const float z = Z(), zk = g.logicZoom, pr = 4.5f * z;
    // 연결선: 받는 포트 앞에서 화살촉으로 끝난다
    for (int i = 0; i < (int)s.links.size(); i++) {
        const LogicLink& l = s.links[i];
        const LogicNode* f = findNode(s, l.from);
        const LogicNode* t = findNode(s, l.to);
        if (!f || !t || l.out >= logicOuts(*f)) continue;
        const ImVec2 a = outPort(*f, l.out), b = inPort(*t) - ImVec2(pr + 1.f, 0);
        ImVec2 c1, c2;
        bezier(a, b, c1, c2);
        const bool lit = std::min(glow(f->id), glow(t->id)) > 0.f && lvhost::logicHit(sheet, t->id) >= lvhost::logicHit(sheet, f->id);
        const bool on = g.logicLink == i || lit, hv = hLink == i;
        const ImU32 c = on ? col::red : hv ? col::ink : col::ink2;
        dl->AddBezierCubic(a, c1, c2, b, c, on || hv ? px(2.2f) : px(1.5f));
        arrowHead(dl, b + ImVec2(1.f, 0), ImVec2(1, 0), c);
    }
    // 노드
    auto linkedIn = [&](int id) { for (auto& l : s.links) if (l.to == id) return true; return false; };
    auto linkedOut = [&](int id, int o) { for (auto& l : s.links) if (l.from == id && l.out == o) return true; return false; };
    for (int i = 0; i < (int)s.nodes.size(); i++) {
        const LogicNode& n = s.nodes[i];
        const ImVec2 a = toScr((float)n.x, (float)n.y), b = toScr(n.x + kNodeW, n.y + nodeH(n));
        if (b.x < pos.x - 20 || b.y < pos.y - 20 || a.x > pos.x + size.x + 20 || a.y > pos.y + size.y + 20) continue;
        const bool sel = g.logicSel == n.id, hv = hNode == n.id, trig = lkGroup(n.kind) == 0;
        const bool target = s_linkFrom && hv && n.id != s_linkFrom && lkHasInput(n.kind);   // 끌고 온 연결선을 받을 노드
        const float gl = glow(n.id);
        const ImU32 edge = sel || target || gl > 0.5f ? col::red : hv || trig ? col::ink : col::ink3;
        drawNodeBox(dl, a, b, n, s, edge, sel || target ? px(1.8f) : 1.f, gl);
        const int outs = logicOuts(n);
        if (outs > 1)
            for (int o = 0; o < outs; o++) {
                const bool cond = n.kind == LK_SWITCH && o < (int)n.cases.size() && !n.cases[o].empty();   // 갈래의 조건은 식
                ImFont* f = cond ? F.mono : F.ui;
                const float fs = (cond ? 12.5f : 13.5f) * zk;
                const std::string lb = ellipsize(f, fs, logicOutLabel(n, o), (kNodeW - 34) * z);
                const ImVec2 p = outPort(n, o);
                textAt(dl, f, fs, ImVec2(p.x - 13 * z - textW(f, fs, lb.c_str()), p.y - textH(f, fs) * 0.5f), cond ? col::ink : col::ink2, lb.c_str());
            }
        // 포트: 이어져 있으면 채운 점, 비어 있으면 빈 고리
        if (lkHasInput(n.kind)) {
            const ImVec2 p = inPort(n);
            if (target) dl->AddCircleFilled(p, 6.f * z, col::red);
            else if (linkedIn(n.id)) dl->AddCircleFilled(p, pr, trig ? col::ink : col::ink2);
            else { dl->AddCircleFilled(p, pr, col::sheet); dl->AddCircle(p, pr, col::ink3, 16, ImMax(1.f, 1.3f * z)); }
        }
        for (int o = 0; o < outs; o++) {
            const ImVec2 p = outPort(n, o);
            const bool hot = !ro && ((hOutNode == n.id && hOut == o) || (s_linkFrom == n.id && s_linkOut == o) || (s_menuFrom == n.id && s_menuOut == o));
            if (hot) dl->AddCircleFilled(p, 6.f * z, col::red);
            else if (linkedOut(n.id, o)) { dl->AddCircleFilled(p, pr + z, col::sheet); dl->AddCircleFilled(p, pr, col::ink2); }
            else { dl->AddCircleFilled(p, pr, col::sheet); dl->AddCircle(p, pr, col::ink2, 16, ImMax(1.f, 1.3f * z)); }
        }
    }
    // 끌고 있는 새 연결선(메뉴가 열려 있는 동안에는 놓은 자리까지)
    if (s_linkFrom || s_menuFrom) {
        if (const LogicNode* f = findNode(s, s_linkFrom ? s_linkFrom : s_menuFrom)) {
            const ImVec2 a = outPort(*f, s_linkFrom ? s_linkOut : s_menuOut), b = s_linkFrom ? m : toScr(s_menuAt.x, s_menuAt.y);
            ImVec2 c1, c2;
            bezier(a, b, c1, c2);
            dl->AddBezierCubic(a, c1, c2, b, col::red, px(1.8f));
            if (!hNode || !s_linkFrom) dl->AddCircleFilled(b, 3.5f * z, col::red);
        }
    }
    if (hOutNode && !ro && !s_drag) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); tooltip("드래그해서 다른 노드에 연결. 빈 곳에 놓으면 새 노드"); }
    if (s.nodes.empty() && s_palDrag < 0) {
        const char* t = ro ? "이 시트에는 로직 플로우가 없습니다" : "노드 목록에서 이벤트나 타이머를 추가하면 거기서 로직이 시작됩니다";
        const ImVec2 c = pos + size * 0.5f;
        textAt(dl, F.ui, 15, ImVec2(c.x - textW(F.ui, 15, t) * 0.5f, c.y - px(10)), col::ink3, t);
    }
    dl->PopClipRect();

    // 노드 목록에서 끌어온 항목: 마우스를 따라다니다가 캔버스에 놓으면 그 자리에
    if (s_palDrag >= 0) {
        const PalItem& it = kPal[s_palDrag];
        LogicNode ghost;
        ghost.kind = it.kind;
        ghost.act.act = it.act;
        const ImVec2 a = m - ImVec2(kNodeW * 0.5f, kHead * 0.5f) * z, b = a + ImVec2(kNodeW, nodeH(ghost)) * z;
        if (ImGui::IsMouseDown(0) && !ro) {
            ImDrawList* fg = ImGui::GetForegroundDrawList();
            drawNodeBox(fg, a, b, ghost, s, inside ? col::red : col::ink3, px(1.4f), 0);
            ImGui::SetMouseCursor(inside ? ImGuiMouseCursor_Hand : ImGuiMouseCursor_NotAllowed);
        } else {
            if (inside && !ro) {
                const ImVec2 p = toLogic(a);
                addFromPalette(it, p.x, p.y);
            }
            s_palDrag = -1;
        }
    }
}

void drawLogicLeft(ImVec2 p, ImVec2 sz) {
    ImGui::SetCursorScreenPos(p);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    ImGui::BeginChild("##logicleft", sz, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    sectionHeader("01", "노드", g.logicCommon ? "공통 로직" : nullptr, false,
                  g.logicCommon ? "공통 로직: 어느 시트에 있든 앱이 켜져 있는 동안 돕니다. 타이머와 변수·색 테마 동작을 씁니다"
                                : "클릭하면 선택한 노드 뒤에 연결되고, 캔버스로 드래그하면 그 자리에 놓입니다");
    // 자 판 하나에 노드 종류를 묶음별로. 위젯 목록과 같은 문법(아이콘 칸, 올리면 밝아짐)
    const float W = ImGui::GetContentRegionAvail().x;
    const int cols = std::clamp((int)((W - px(20)) / px(66)), 2, 4);
    const float pad = px(10), padTop = px(4), padBot = px(12), cellH = px(62), capH = px(30), rnd = px(3);
    const float cw = (W - pad * 2) / cols;
    int count[5] = {0, 0, 0, 0, 0};
    for (const PalItem& it : kPal) if (fitsHere(it.kind)) count[lkGroup(it.kind)]++;
    float H = padTop + padBot;
    for (int c : count) if (c) H += capH + ((c + cols - 1) / cols) * cellH;
    const ImVec2 pp = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(pp, pp + ImVec2(W, H), col::plate, rnd);
    dl->AddRect(pp, pp + ImVec2(W, H), col::hair2, rnd);
    float y = pp.y + padTop;
    for (int gr = 0; gr < 5; gr++) {
        if (!count[gr]) continue;
        {   // 묶음 이름과 가는 선
            const float tw = textW(F.med, 13, kGroup[gr]);
            textAt(dl, F.med, 13, ImVec2(pp.x + pad + px(4), y + px(10)), col::ink3, kGroup[gr]);
            hline(dl, pp.x + pad + px(4) + tw + px(8), pp.x + W - pad - px(4), y + px(19), col::hair2);
            ImGui::SetCursorScreenPos(ImVec2(pp.x + pad, y + px(6)));
            ImGui::Dummy(ImVec2(tw + px(8), px(20)));
            tooltip(kGroupTip[gr]);
        }
        y += capH;
        int i = 0;
        for (int k = 0; k < kPalCount; k++) {
            const PalItem& it = kPal[k];
            if (lkGroup(it.kind) != gr || !fitsHere(it.kind)) continue;
            const ImVec2 a(pp.x + pad + (i % cols) * cw, y + (i / cols) * cellH);
            i++;
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(k);
            ImGui::InvisibleButton("##pal", ImVec2(cw, cellH));
            const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
            if (act && s_palDrag < 0 && ImGui::IsMouseDragging(0, px(5))) s_palDrag = k;
            if (ImGui::IsItemDeactivated() && s_palDrag < 0 && hv && ImGui::GetIO().MouseDragMaxDistanceSqr[0] < px(5) * px(5)) addSmart(it);
            ImGui::PopID();
            const bool on = s_palDrag == k;
            if (hv || on) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                dl->AddRectFilled(a + ImVec2(px(2), 0), a + ImVec2(cw - px(2), cellH - px(4)), alpha(col::sheet, 0.75f), px(3));
            }
            if (on) dl->AddRect(a + ImVec2(px(2), 0), a + ImVec2(cw - px(2), cellH - px(4)), col::red, px(3));
            const ImU32 c = on ? col::red : hv ? col::ink : col::ink2;
            uiIcon(dl, kindIcon(it.kind, it.act), a + ImVec2(cw * 0.5f, px(21)), c, 1.2f);
            const char* name = palLabel(it);
            const float fs = textW(F.ui, 14, name) <= cw - px(6) ? 14.f : 12.f;
            const std::string lab = ellipsize(F.ui, fs, name, cw - px(4));
            textAt(dl, F.ui, fs, a + ImVec2((cw - textW(F.ui, fs, lab.c_str())) * 0.5f, px(fs > 13 ? 38 : 39)), c, lab.c_str());
            if (hv && s_palDrag < 0) tooltip(palWhat(it));
        }
        y += ((count[gr] + cols - 1) / cols) * cellH;
    }
    ImGui::SetCursorScreenPos(pp);
    ImGui::Dummy(ImVec2(W, H));
    ImGui::EndChild();
}

void drawLogicProps() {
    Screen& s = logicScreen();
    LogicNode* n = findNode(s, g.logicSel);
    if (!n) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float W = ImGui::GetContentRegionAvail().x;
    char b[96];
    {   // 머리: 종류 아이콘과 이름. 설명은 풍선 도움말에
        const ImVec2 hp = ImGui::GetCursorScreenPos();
        uiIcon(dl, kindIcon(n->kind, n->act.act), hp + ImVec2(px(12), px(17)), col::ink2, 1.3f);
        textAt(dl, F.med, 24, hp + ImVec2(px(32), px(1)), col::ink, lkKo(n->kind));
        ImGui::Dummy(ImVec2(px(32) + textW(F.med, 24, lkKo(n->kind)), px(34)));
        tooltip(lkWhat(n->kind));
        gap(14);
    }
    const std::string owner = std::string("노드 ") + lkKo(n->kind);
    ImGui::PushID(n->id);
    pushFont(F.ui, 15);
    auto avail = [] { return ImGui::GetContentRegionAvail().x; };
    switch (n->kind) {
    case LK_EVENT: {
        fieldLabel("위젯");
        const Widget* w = n->widget ? findWidget(s, n->widget) : nullptr;
        if (comboField("##lw", n->widget ? (w ? w->name.c_str() : "(없는 위젯)") : "시트", avail())) {
            if (ImGui::Selectable("시트", n->widget == 0)) {
                n->widget = 0;
                if (!eventForSheet(n->code)) n->code = EV_SCREEN_LOADED;
                commit(owner + " 시트");
            }
            ImGui::Separator();
            for (auto& o : s.widgets) {
                snprintf(b, sizeof b, "%02d  %s", widgetNumber(o.id), o.name.c_str());
                if (ImGui::Selectable(b, o.id == n->widget)) {
                    n->widget = o.id;
                    if (!eventForWidget(n->code)) n->code = EV_CLICKED;
                    commit(owner + " " + o.name);
                }
            }
            endComboField();
        }
        tooltip("이벤트가 일어나는 위젯. 시트는 화면 객체(SCREEN_LOADED, 스와이프 등)");
        fieldLabel("이벤트");
        eventCombo(&n->code, n->widget == 0, avail(), owner);
        break;
    }
    case LK_TIMER:
        fieldLabel("주기");
        handleField(scrubInt("##lms", "ms", &n->ms, 1, 3600000, avail()), owner + " 주기");
        fieldLabel("반복");
        if (toggleField("##lrep", &n->repeat)) commit(owner + (n->repeat ? " 반복" : " 한 번"));
        tooltip("끄면 시트가 뜬 뒤 한 번만");
        break;
    case LK_IF:
        fieldLabel("조건");
        exprField("##lexpr", &n->expr, avail(), owner + " 조건");
        break;
    case LK_SWITCH: {
        int remove = -1;
        for (int k = 0; k < (int)n->cases.size(); k++) {
            ImGui::PushID(k);
            snprintf(b, sizeof b, "갈래 %d", k + 1);
            fieldLabel(b);
            exprField("##lcase", &n->cases[k], avail() - px(26), owner + " 갈래");
            ImGui::SameLine(0, px(4));
            const ImVec2 xp = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##ldel", ImVec2(px(22), px(26)))) remove = k;
            const bool dh = ImGui::IsItemHovered();
            const ImVec2 c = xp + ImVec2(px(11), px(13));
            const float kk = px(3.5f);
            dl->AddLine(c - ImVec2(kk, kk), c + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
            dl->AddLine(c + ImVec2(-kk, kk), c + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
            if (dh) tooltip("갈래 삭제");
            ImGui::PopID();
        }
        if (remove >= 0) {   // 그 갈래의 연결선은 지우고, 뒤 갈래(그 외 포함)의 연결선은 한 칸 앞으로
            auto& L = s.links;
            L.erase(std::remove_if(L.begin(), L.end(), [&](const LogicLink& l) { return l.from == n->id && l.out == remove; }), L.end());
            for (auto& l : L) if (l.from == n->id && l.out > remove) l.out--;
            n->cases.erase(n->cases.begin() + remove);
            commit(owner + " 갈래 삭제");
        }
        if (textLink("+ 갈래 추가")) {
            for (auto& l : s.links) if (l.from == n->id && l.out == (int)n->cases.size()) l.out++;   // 그 외는 맨 뒤로
            n->cases.push_back("");
            commit(owner + " 갈래 추가");
        }
        break;
    }
    case LK_DELAY:
        fieldLabel("시간");
        handleField(scrubInt("##lms", "ms", &n->ms, 0, 3600000, avail()), owner + " 시간");
        break;
    case LK_LOOP: {
        fieldLabel("횟수");
        exprField("##lexpr", &n->expr, avail(), owner + " 횟수");
        fieldLabel("번호 변수");
        if (comboField("##lvar", n->var.empty() ? "없음" : n->var.c_str(), avail())) {
            if (ImGui::Selectable("없음", n->var.empty())) { n->var.clear(); commit(owner + " 번호 변수 없음"); }
            for (auto& v : g.doc.vars)
                if (v.kind == VK_INT && ImGui::Selectable(v.name.c_str(), v.name == n->var)) { n->var = v.name; commit(owner + " 번호 변수 " + v.name); }
            endComboField();
        }
        tooltip("반복할 때마다 0, 1, 2 …를 담을 정수 변수");
        break;
    }
    case LK_COUNTER:
        fieldLabel("횟수");
        handleField(scrubInt("##lms", "번", &n->ms, 1, 1000000, avail()), owner + " 횟수");
        tooltip("이 횟수까지는 계속, 넘으면 끝으로 가고 처음부터 다시 셉니다");
        break;
    case LK_ACTION:
        eventFields(n->act, owner, W, 0, 0, true);
        break;
    case LK_GOTO:
        eventFields(n->act, owner, W, 0, 1, false);
        break;
    case LK_CALL: {
        fieldLabel("함수");
        pushFont(F.mono, 14);
        handleField(fieldText("##lfn", &n->text, avail(), "on_logic"), owner + " " + n->text);
        ImGui::PopFont();
        tooltip("void 함수(lv_event_t * e). 사용자 코드에서 구현합니다");
        break;
    }
    case LK_LOG:
        fieldLabel("텍스트");
        handleField(fieldText("##ltext", &n->text, avail(), "텍스트"), owner + " 텍스트");
        break;
    case LK_NOTE:
        gap(4);
        handleField(fieldMultiline("##lnote", &n->text, W, px(120)), owner);
        tooltip("캔버스에 그대로 보이는 메모. 내보낸 코드에는 들어가지 않습니다");
        break;
    default: break;
    }
    ImGui::PopFont();
    gap(14);
    if (textLink("노드 삭제")) { g.logicSel = n->id; deleteSel(); }
    tooltip("노드 삭제", "Del");
    ImGui::PopID();
}
