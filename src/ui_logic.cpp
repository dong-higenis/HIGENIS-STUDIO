// 로직 플로우: 가운데 노드 캔버스, 왼쪽 노드 목록, 오른쪽 노드 속성.
// 시트마다 노드와 연결선이 있고, 실행은 higenis_logic(시뮬레이터와 내보낸 코드가 함께 쓴다)
#include "ui.h"
#include "expr.h"
#include "lvhost.h"
#include "ui_props.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr float kNodeW = 200.f, kHead = 26.f, kRow = 22.f;   // 노드 크기(px, 배율 1)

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
int nodeRows(const LogicNode& n) {
    if (n.kind == LK_NOTE) return std::max(1, (int)noteLines(n).size());
    const int o = logicOuts(n);
    return 1 + (o > 1 ? o : 0);
}
float nodeH(const LogicNode& n) { return kHead + kRow * nodeRows(n) + 4.f; }
ImVec2 inPort(const LogicNode& n) { return toScr((float)n.x, n.y + kHead * 0.5f); }
ImVec2 outPort(const LogicNode& n, int o) {
    if (logicOuts(n) == 1) return toScr(n.x + kNodeW, n.y + kHead * 0.5f);
    return toScr(n.x + kNodeW, n.y + kHead + kRow * (1 + o) + kRow * 0.5f);
}

// 노드 몸통의 한 줄 요약
std::string summary(const Screen& s, const LogicNode& n) {
    char b[160];
    switch (n.kind) {
    case LK_EVENT: {
        const Widget* w = n.widget ? findWidget(s, n.widget) : nullptr;
        return std::string(n.widget ? (w ? w->name.c_str() : "(없는 위젯)") : "시트") + " · " + eventKo(n.code);
    }
    case LK_TIMER: snprintf(b, sizeof b, n.repeat ? "%d ms마다" : "%d ms 뒤 한 번", n.ms); return b;
    case LK_IF: return n.expr.empty() ? std::string("(조건)") : n.expr;
    case LK_SWITCH: snprintf(b, sizeof b, "갈래 %d개", (int)n.cases.size()); return b;
    case LK_DELAY: snprintf(b, sizeof b, "%d ms", n.ms); return b;
    case LK_LOOP: return (n.expr.empty() ? std::string("?") : n.expr) + "번" + (n.var.empty() ? std::string() : " → " + n.var);
    case LK_COUNTER: snprintf(b, sizeof b, "%d번까지", n.ms); return b;
    case LK_ACTION: {
        std::string t = actKo(n.act.act);
        if (actOnVar(n.act.act)) t += " " + n.act.var;
        else if (const Widget* w = findWidget(s, n.act.target)) t += " " + w->name;
        return t;
    }
    case LK_GOTO: return n.act.go.empty() ? std::string("(시트)") : n.act.go == kGoBack ? std::string("← 이전 시트") : n.act.go;
    case LK_CALL: return n.text + "()";
    case LK_LOG: return "\"" + n.text + "\"";
    case LK_NOTE: return n.text;
    default: return "";
    }
}

void bezier(ImVec2 a, ImVec2 b, ImVec2& c1, ImVec2& c2) {
    const float dx = std::max(40.f * Z(), fabsf(b.x - a.x) * 0.5f);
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
const char* kGroup[] = {"트리거", "판단", "순서", "실행", "메모"};
const char* palLabel(const PalItem& p) { return p.label ? p.label : lkKo(p.kind); }
const char* palWhat(const PalItem& p) { return p.what ? p.what : lkWhat(p.kind); }

int addFromPalette(const PalItem& p, float x, float y) {
    Screen& s = logicScreen();
    const int id = addNode(s, p.kind, (int)roundf(x / 10) * 10, (int)roundf(y / 10) * 10);
    LogicNode* n = findNode(s, id);
    if (p.act == ACT_VAR_SET) {
        n->act.act = ACT_VAR_SET;
        if (!g.doc.vars.empty()) n->act.var = g.doc.vars[0].name;
    }
    if (p.kind == LK_GOTO)
        for (auto& o : g.doc.screens) if (&o != &s) { n->act.go = o.name; break; }
    g.logicSel = id;
    g.logicLink = -1;
    commit(std::string("노드 추가 ") + palLabel(p));
    return id;
}

ImVec2 s_mid{0, 0};    // 지난 프레임의 캔버스 가운데(로직 좌표)
int s_drag = 0;
ImVec2 s_dragOff;
bool s_moved = false;
int s_linkFrom = 0, s_linkOut = 0;
bool s_pan = false;
ImVec2 s_menuAt;
int s_menuNode = 0;
LogicNode s_clip;
bool s_hasClip = false;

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
    const int id = addNode(s, src.kind, src.x + dx, src.y + dy);
    LogicNode* n = findNode(s, id);
    const int keep = n->id;
    *n = src;
    n->id = keep;
    n->x = src.x + dx;
    n->y = src.y + dy;
    if (n->widget && !findWidget(s, n->widget)) n->widget = 0;   // 다른 시트에서 가져온 트리거
    g.logicSel = id;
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

}  // namespace

bool logicHasSel() { return g.logic && findNode(logicScreen(), g.logicSel) != nullptr; }

void logicToggle() {
    g.logic = !g.logic;
    g.logicSel = 0;
    g.logicLink = -1;
    s_drag = s_linkFrom = 0;
    s_pan = false;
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
        if (P(ImGuiKey_V)) { if (s_hasClip) pasteNode(s_clip, 30, 30); s_clip.x += 30; s_clip.y += 30; used = true; }
        if (P(ImGuiKey_D)) { if (n) pasteNode(*n, 30, 30); used = true; }
        if (P(ImGuiKey_A)) used = true;
        return used;
    }
    if (g.sim) return true;
    if (P(ImGuiKey_Delete) || P(ImGuiKey_Backspace)) deleteSel();
    if (P(ImGuiKey_Escape)) { g.logicSel = 0; g.logicLink = -1; }
    if (P(ImGuiKey_0)) { g.logicPan = ImVec2(48, 48); g.logicZoom = 1.f; }
    return true;
}

void drawLogicCanvas(ImVec2 pos, ImVec2 size) {
    Screen& s = logicScreen();
    const int sheet = logicSheet();
    const bool ro = g.sim;   // 시뮬레이터 중에는 보기만(실행한 노드를 강조)
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    s_origin = pos;
    s_size = size;
    dl->AddRectFilled(pos, pos + size, col::paper);
    dl->PushClipRect(pos, pos + size, true);
    {   // 모눈 점(20px)
        const float step = 20.f * Z();
        if (step >= 8.f) {
            const ImVec2 o = toScr(0, 0);
            float x0 = o.x - floorf((o.x - pos.x) / step) * step, y0 = o.y - floorf((o.y - pos.y) / step) * step;
            for (float x = x0; x < pos.x + size.x; x += step)
                for (float y = y0; y < pos.y + size.y; y += step) dl->AddRectFilled(ImVec2(floorf(x), floorf(y)), ImVec2(floorf(x) + 1, floorf(y) + 1), col::hair2);
        }
    }
    ImGui::SetCursorScreenPos(pos);
    ImGui::InvisibleButton("##logiccanvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hov = ImGui::IsItemHovered() || ImGui::IsItemActive();
    const ImVec2 m = io.MousePos;
    s_mid = toLogic(pos + size * 0.5f);

    // 마우스 아래: 출력 포트, 노드, 연결선
    int hNode = 0, hOutNode = 0, hOut = -1, hLink = -1;
    for (int i = (int)s.nodes.size() - 1; i >= 0 && !hOutNode; i--) {
        const LogicNode& n = s.nodes[i];
        for (int o = 0; o < logicOuts(n); o++)
            if (ImLengthSqr(m - outPort(n, o)) < px(8) * px(8)) { hOutNode = n.id; hOut = o; break; }
    }
    for (int i = (int)s.nodes.size() - 1; i >= 0 && !hNode; i--) {
        const LogicNode& n = s.nodes[i];
        const ImVec2 a = toScr((float)n.x, (float)n.y), b = toScr(n.x + kNodeW, n.y + nodeH(n));
        if (m.x >= a.x && m.x < b.x && m.y >= a.y && m.y < b.y) hNode = n.id;
    }
    if (!hNode && !hOutNode)
        for (int i = 0; i < (int)s.links.size(); i++) {
            const LogicNode* f = findNode(s, s.links[i].from);
            const LogicNode* t = findNode(s, s.links[i].to);
            if (f && t && linkDist(outPort(*f, s.links[i].out), inPort(*t), m) < px(5)) { hLink = i; break; }
        }
    if (!hov) { hNode = hOutNode = 0; hOut = hLink = -1; }

    // 휠: 마우스 자리를 축으로 확대·축소
    if (hov && io.MouseWheel != 0) {
        const ImVec2 before = toLogic(m);
        g.logicZoom = std::clamp(g.logicZoom * powf(1.15f, io.MouseWheel), 0.4f, 2.f);
        g.logicPan = (m - pos) / g.S - before * g.logicZoom;
    }
    // 누르기: 출력 포트는 연결선, 노드는 선택·이동, 연결선은 선택, 빈 곳은 화면 이동
    if (hov && ImGui::IsMouseClicked(0)) {
        if (hOutNode && !ro) { s_linkFrom = hOutNode; s_linkOut = hOut; }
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
        } else {
            if (s_moved) commit("노드 이동");
            s_drag = 0;
        }
    }
    // 오른쪽 클릭: 빈 곳은 노드 추가, 노드는 복제·삭제
    if (hov && ImGui::IsMouseClicked(1) && !ro) {
        s_menuAt = toLogic(m);
        s_menuNode = hNode;
        if (hNode) g.logicSel = hNode;
        ImGui::OpenPopup("##logicmenu");
    }
    if (ImGui::BeginPopup("##logicmenu")) {
        if (s_menuNode) {
            if (ImGui::MenuItem("복제", "Ctrl+D")) if (const LogicNode* n = findNode(s, s_menuNode)) pasteNode(*n, 30, 30);
            if (ImGui::MenuItem("삭제", "Del")) { g.logicSel = s_menuNode; deleteSel(); }
        } else {
            int prev = -1;
            for (const PalItem& p : kPal) {
                if (!fitsHere(p.kind)) continue;
                const int gr = lkGroup(p.kind);
                if (prev >= 0 && gr != prev) ImGui::Separator();
                prev = gr;
                if (ImGui::MenuItem(palLabel(p))) addFromPalette(p, s_menuAt.x, s_menuAt.y);
            }
        }
        ImGui::EndPopup();
    }

    const double now = g.sim ? lvhost::simTime() : 0;
    auto glow = [&](int id) {
        if (!g.sim) return 0.f;
        const double t = lvhost::logicHit(sheet, id);
        return t < 0 ? 0.f : 1.f - (float)std::clamp((now - t) / 0.8, 0.0, 1.0);
    };
    // 연결선
    for (int i = 0; i < (int)s.links.size(); i++) {
        const LogicLink& l = s.links[i];
        const LogicNode* f = findNode(s, l.from);
        const LogicNode* t = findNode(s, l.to);
        if (!f || !t || l.out >= logicOuts(*f)) continue;
        const ImVec2 a = outPort(*f, l.out), b = inPort(*t);
        ImVec2 c1, c2;
        bezier(a, b, c1, c2);
        const bool lit = std::min(glow(f->id), glow(t->id)) > 0.f && lvhost::logicHit(sheet, t->id) >= lvhost::logicHit(sheet, f->id);
        const ImU32 c = g.logicLink == i || lit ? col::red : hLink == i ? col::ink : col::ink2;
        dl->AddBezierCubic(a, c1, c2, b, c, g.logicLink == i || lit ? px(2.f) : px(1.3f));
        arrowHead(dl, b, ImVec2(1, 0), c);
    }
    // 끌고 있는 새 연결선
    if (s_linkFrom) {
        const LogicNode* f = findNode(s, s_linkFrom);
        if (f) {
            const ImVec2 a = outPort(*f, s_linkOut);
            ImVec2 c1, c2;
            bezier(a, m, c1, c2);
            dl->AddBezierCubic(a, c1, c2, m, col::red, px(1.6f));
        }
        if (!ImGui::IsMouseDown(0)) {
            const LogicNode* t = hNode ? findNode(s, hNode) : nullptr;
            if (f && t && hNode != s_linkFrom && lkHasInput(t->kind)) {
                bool dup = false;
                for (auto& l : s.links) dup = dup || (l.from == s_linkFrom && l.out == s_linkOut && l.to == hNode);
                if (!dup) {
                    s.links.push_back({s_linkFrom, s_linkOut, hNode});
                    g.logicLink = -1;
                    commit("연결선 추가");
                }
            }
            s_linkFrom = 0;
        }
    }
    // 노드
    const float zk = g.logicZoom;
    for (int i = 0; i < (int)s.nodes.size(); i++) {
        const LogicNode& n = s.nodes[i];
        const ImVec2 a = toScr((float)n.x, (float)n.y), b = toScr(n.x + kNodeW, n.y + nodeH(n));
        if (b.x < pos.x || b.y < pos.y || a.x > pos.x + size.x || a.y > pos.y + size.y) continue;
        const bool sel = g.logicSel == n.id, hv = hNode == n.id;
        const float gl = glow(n.id);
        dl->AddRectFilled(a, b, n.kind == LK_NOTE ? col::well : col::sheet);
        if (n.kind != LK_NOTE) dl->AddRectFilled(a, ImVec2(b.x, a.y + kHead * Z()), col::plate);
        if (gl > 0) dl->AddRectFilled(a, b, alpha(col::red, 0.18f * gl));
        if (lkGroup(n.kind) == 0) dl->AddRectFilled(a, ImVec2(a.x + px(3), a.y + kHead * Z()), col::red);   // 트리거: 시작점
        dl->AddRect(a, b, sel || gl > 0.5f ? col::red : hv ? col::ink2 : col::hair2, 0, sel ? px(1.6f) : 1.f);
        char num[16];
        snprintf(num, sizeof num, "%02d", i + 1);
        textAt(dl, F.med, 14 * zk, a + ImVec2(10, 5) * Z(), col::ink, lkKo(n.kind));
        textAt(dl, F.mono, 11 * zk, ImVec2(b.x - (6 * Z()) - textW(F.mono, 11 * zk, num), a.y + 7 * Z()), col::red, num);
        if (n.kind == LK_NOTE) {   // 주석: 줄마다
            const std::vector<std::string> ls = noteLines(n);
            for (size_t k = 0; k < ls.size(); k++)
                textAt(dl, F.ui, 14 * zk, a + ImVec2(10, kHead + 3 + kRow * k) * Z(), col::ink, ellipsize(F.ui, 14 * zk, ls[k], (kNodeW - 22) * Z()).c_str());
        } else {
            const std::string sm = ellipsize(F.ui, 14 * zk, summary(s, n), (kNodeW - 22) * Z());
            textAt(dl, F.ui, 14 * zk, a + ImVec2(10, kHead + 3) * Z(), col::ink2, sm.c_str());
        }
        const int outs = logicOuts(n);
        if (outs > 1)
            for (int o = 0; o < outs; o++) {
                const std::string lb = ellipsize(F.ui, 13 * zk, logicOutLabel(n, o), (kNodeW - 30) * Z());
                const ImVec2 p = outPort(n, o);
                textAt(dl, F.ui, 13 * zk, ImVec2(p.x - 12 * Z() - textW(F.ui, 13 * zk, lb.c_str()), p.y - 9 * Z()), col::ink3, lb.c_str());
            }
        if (lkHasInput(n.kind)) {
            const ImVec2 p = inPort(n);
            const bool target = s_linkFrom && hNode == n.id && hNode != s_linkFrom;
            dl->AddCircleFilled(p, 4.5f * Z(), target ? col::red : col::paper);
            dl->AddCircle(p, 4.5f * Z(), target ? col::red : col::ink2, 12, 1.2f);
        }
        for (int o = 0; o < outs; o++) {
            const bool hot = (hOutNode == n.id && hOut == o) || (s_linkFrom == n.id && s_linkOut == o);
            dl->AddCircleFilled(outPort(n, o), (hot ? 5.5f : 4.5f) * Z(), hot ? col::red : col::ink2);
        }
    }
    if (hOutNode && !ro) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); tooltip("드래그해서 다른 노드에 연결"); }
    else if (hNode && !ro) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    if (s.nodes.empty()) {
        const char* t1 = ro ? "이 시트에는 로직 플로우가 없습니다" : "노드가 없습니다";
        const char* t2 = "왼쪽 목록에서 클릭하거나, 빈 곳을 오른쪽 클릭해서 추가합니다";
        const ImVec2 c = pos + size * 0.5f;
        textAt(dl, F.med, 16, ImVec2(c.x - textW(F.med, 16, t1) * 0.5f, c.y - px(22)), col::ink2, t1);
        if (!ro) textAt(dl, F.ui, 14, ImVec2(c.x - textW(F.ui, 14, t2) * 0.5f, c.y + px(2)), col::ink3, t2);
    }
    dl->PopClipRect();
}

void drawLogicLeft(ImVec2 p, ImVec2 sz) {
    ImGui::SetCursorScreenPos(p);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    ImGui::BeginChild("##logicleft", sz, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    sectionHeader("01", "노드", g.logicCommon ? "공통 로직" : "클릭해서 추가", false,
                  g.logicCommon ? "어느 시트에 있든 앱이 켜져 있는 동안 도는 로직. 타이머와 변수·색 테마 동작을 씁니다" : "트리거에서 시작해 연결선을 따라 실행합니다");
    const float W = ImGui::GetContentRegionAvail().x;
    int prev = -1;
    int k = 0;
    for (const PalItem& it : kPal) {
        if (!fitsHere(it.kind)) continue;
        const int gr = lkGroup(it.kind);
        if (gr != prev) {   // 묶음 이름과 가는 선
            gap(prev < 0 ? 2 : 8);
            const ImVec2 gp = ImGui::GetCursorScreenPos();
            textAt(dl, F.med, 14, gp + ImVec2(0, px(2)), col::ink3, kGroup[gr]);
            hline(dl, gp.x + textW(F.med, 14, kGroup[gr]) + px(10), gp.x + W, gp.y + px(12), col::hair);
            ImGui::Dummy(ImVec2(W, px(22)));
            prev = gr;
        }
        ImGui::PushID(k++);
        const ImVec2 rp = ImGui::GetCursorScreenPos();
        const float h = px(40);
        if (ImGui::InvisibleButton("##pal", ImVec2(W, h))) addFromPalette(it, s_mid.x - kNodeW * 0.5f + (logicScreen().nodes.size() % 5) * 20.f, s_mid.y - 30 + (logicScreen().nodes.size() % 5) * 20.f);
        const bool hv = ImGui::IsItemHovered();
        if (hv) { dl->AddRectFilled(rp, rp + ImVec2(W, h), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        if (gr == 0) dl->AddRectFilled(rp + ImVec2(0, px(6)), rp + ImVec2(px(3), h - px(6)), col::red);
        textAt(dl, F.med, 15, rp + ImVec2(px(10), px(3)), hv ? col::red : col::ink, palLabel(it));
        textAt(dl, F.ui, 13, rp + ImVec2(px(10), px(21)), col::ink3, ellipsize(F.ui, 13, palWhat(it), W - px(14)).c_str());
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void drawLogicProps() {
    Screen& s = logicScreen();
    LogicNode* n = findNode(s, g.logicSel);
    if (!n) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float W = ImGui::GetContentRegionAvail().x;
    char b[96];
    {
        const ImVec2 hp = ImGui::GetCursorScreenPos();
        snprintf(b, sizeof b, "LN %02d", nodeIndex(s, n->id) + 1);
        textAt(dl, F.mono, 12, hp + ImVec2(0, px(4)), col::red, b);
        textAt(dl, F.mono, 11, hp + ImVec2(textW(F.mono, 12, b) + px(10), px(5)), col::ink2, "로직 노드");
        textAt(dl, F.med, 24, hp + ImVec2(0, px(24)), col::ink, lkKo(n->kind));
        textAt(dl, F.ui, 14, hp + ImVec2(0, px(58)), col::ink3, ellipsize(F.ui, 14, lkWhat(n->kind), W).c_str());
        gap(84);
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
