// 도면 캔버스: 자, 시트 테두리, 실제 LVGL 화면, 선택·치수선·스냅·측정, 개정 이력표, 표제란
// 이 파일은 좌표·스냅 도우미, 보기, 그리는 순서. 마우스는 ui_canvas_input.cpp, 표시는 ui_canvas_draw.cpp,
// 자·개정표·표제란은 ui_canvas_hud.cpp
#include "ui_canvas_in.h"
#include "image.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

const float kScales[] = {0.5f, 1.f, 1.25f, 1.5f, 2.f, 3.f, 4.f, 6.f, 8.f};
const char* kScaleTxt[] = {"1 : 2", "1 : 1", "5 : 4", "3 : 2", "2 : 1", "3 : 1", "4 : 1", "6 : 1", "8 : 1"};
const char* kScalePct[] = {"50%", "100%", "125%", "150%", "200%", "300%", "400%", "600%", "800%"};
const int kScaleCount = 9;

namespace canvas {

ImVec2 C0, C1;      // 캔버스 영역
ImVec2 FR0, FR1;    // 시트 테두리 안쪽
float Z = 1.f;      // 척도
ImVec2 O;           // 장치 원점(화면 좌표)
float hudAlphaRev = 1.f, hudAlphaTitle = 1.f;

ImVec2 toScr(float x, float y) { return ImVec2(O.x + x * Z, O.y + y * Z); }
ImVec2 toDev(ImVec2 s) { return ImVec2((s.x - O.x) / Z, (s.y - O.y) / Z); }
void scrRect(const Rect& r, ImVec2& a, ImVec2& b) {
    a = ImFloor(toScr((float)r.x1, (float)r.y1) + ImVec2(0.5f, 0.5f));           // 포함
    b = ImFloor(toScr((float)r.x2 + 1, (float)r.y2 + 1) + ImVec2(0.5f, 0.5f));   // 제외
}
const Rect* rectOf(int id) {
    auto& m = lvhost::coords();
    auto it = m.find(id);
    return it == m.end() ? nullptr : &it->second;
}
bool hiddenChain(const Screen& s, int id) {
    const Widget* w = findWidget(s, id);
    while (w) {
        if (w->hidden) return true;
        w = w->parent ? findWidget(s, w->parent) : nullptr;
    }
    return false;
}
bool folded(const Screen& s, int id) { return !editorShown(s, id, g.sel); }
int holderFor(const Screen& s, int hit, WType t) {
    int p = hit;
    while (p && !canHold(s, p, t)) {
        const Widget* w = findWidget(s, p);
        p = w ? w->parent : 0;
    }
    return canHold(s, p, t) ? p : 0;
}
Rect visibleRect(const Screen& s, int id) {
    const Rect* r0 = rectOf(id);
    if (!r0) return Rect{};
    Rect r = *r0;
    const Widget* w = findWidget(s, id);
    while (w && w->parent) {
        if (const Rect* p = rectOf(w->parent)) {
            r.x1 = std::max(r.x1, p->x1); r.y1 = std::max(r.y1, p->y1);
            r.x2 = std::min(r.x2, p->x2); r.y2 = std::min(r.y2, p->y2);
        }
        w = findWidget(s, w->parent);
    }
    return r;
}
int hitTest(ImVec2 d, bool containersOnly) {
    Screen& s = curScreen();
    for (int i = (int)s.widgets.size() - 1; i >= 0; i--) {
        const Widget& w = s.widgets[i];
        if (containersOnly && !typeInfo(w.type).canParent) continue;
        if (hiddenChain(s, w.id) || folded(s, w.id)) continue;
        Rect r = visibleRect(s, w.id);
        if (d.x >= r.x1 && d.x < r.x2 + 1 && d.y >= r.y1 && d.y < r.y2 + 1) return w.id;
    }
    return 0;
}

// 묶음(x2.group인 컨테이너) 안의 위젯을 클릭했을 때 고를 것.
// 처음에는 가장 바깥 묶음을 고르고(통째로 옮긴다), 더블클릭하거나 이미 그 안의 위젯을 고른 상태면 안의 위젯을 고른다
int groupHit(int hit, bool enter) {
    Screen& s = curScreen();
    int root = 0;
    for (const Widget* w = findWidget(s, hit); w; w = findWidget(s, w->parent))
        if (w->x2.group && w->type == WType::Container) root = w->id;
    if (!root || root == hit || enter) return hit;
    for (const Widget* w = findWidget(s, g.sel); w && w->id != root; w = findWidget(s, w->parent))
        if (w->parent == root || [&] { for (const Widget* p = findWidget(s, w->parent); p; p = findWidget(s, p->parent)) if (p->id == root) return true; return false; }()) return hit;   // 이미 안에 들어와 있다
    return root;
}

// ── 스냅 ──
void gatherCands(int selfId, int parent, bool xAxis, std::vector<EdgeCand>& out) {
    Screen& s = curScreen();
    auto add = [&](const Rect& r) {
        if (xAxis) {
            float a = (float)r.y1, b = (float)r.y2 + 1;
            out.push_back({(float)r.x1, a, b});
            out.push_back({(r.x1 + r.x2 + 1) * 0.5f, a, b});
            out.push_back({(float)r.x2 + 1, a, b});
        } else {
            float a = (float)r.x1, b = (float)r.x2 + 1;
            out.push_back({(float)r.y1, a, b});
            out.push_back({(r.y1 + r.y2 + 1) * 0.5f, a, b});
            out.push_back({(float)r.y2 + 1, a, b});
        }
    };
    // 자에서 끌어낸 안내선이 먼저: 거리가 같으면 사람이 놓은 선에 붙는다
    for (int v : xAxis ? g.doc.guidesV : g.doc.guidesH)
        out.push_back({(float)v, 0.f, (float)(xAxis ? g.doc.resH : g.doc.resW)});
    add(lvhost::contentRect(parent));
    for (auto& w : s.widgets)
        if (w.parent == parent && w.id != selfId && !w.hidden && !folded(s, w.id) && !(g.drag == Drag::Move && isSelected(w.id)))
            if (const Rect* r = rectOf(w.id)) add(*r);
}
bool snapValue(const std::vector<EdgeCand>& c, const float* e, int ne, float& delta) {
    const float thr = px(6) / Z;
    float best = 1e9f;
    for (auto& k : c)
        for (int i = 0; i < ne; i++)
            if (fabsf(k.v - e[i]) < fabsf(best)) best = k.v - e[i];
    if (fabsf(best) <= thr) { delta = best; return true; }
    return false;
}
void addGuides(const std::vector<EdgeCand>& c, const float* e, int ne, bool xAxis, float sa, float sb) {
    for (auto& k : c)
        for (int i = 0; i < ne; i++)
            if (fabsf(k.v - e[i]) < 0.51f) {
                bool dup = false;
                for (auto& gd : g.guides)
                    if (gd.vertical == xAxis && fabsf(gd.pos - k.v) < 0.1f) {
                        gd.a = std::min({gd.a, sa, k.a});
                        gd.b = std::max({gd.b, sb, k.b});
                        dup = true;
                    }
                if (!dup) g.guides.push_back({xAxis, k.v, std::min(sa, k.a), std::max(sb, k.b)});
            }
}
float gridSnap(float v, float origin) { return origin + roundf((v - origin) / g.grid) * g.grid; }

// ── 도면 위에서 바로 글자 고치기(라벨·버튼·체크박스) ──
bool inlineEditable(const Widget& w) {
    return w.type == WType::Label || w.type == WType::Button || w.type == WType::Checkbox;
}

bool inlineEditRect(ImVec2& a, ImVec2& b) {
    if (!g.inlineEdit) return false;
    const Widget* w = findWidget(curScreen(), g.inlineEdit);
    const Rect* r = rectOf(g.inlineEdit);
    if (!w || !r || g.sim || g.sel != g.inlineEdit) { g.inlineEdit = 0; return false; }
    scrRect(*r, a, b);
    b.x = std::max(b.x, a.x + px(120));
    b.y = std::max(b.y, a.y + px(30));
    return true;
}

void drawInlineEdit(ImDrawList* dl) {
    ImVec2 a, b;
    if (!inlineEditRect(a, b)) return;
    Screen& s = curScreen();
    Widget* w = findWidget(s, g.inlineEdit);
    int fs, ff;
    resolveFont(s, *w, ST_DEFAULT, fs, ff);
    const float size = std::clamp(fs * Z / g.S, 11.f, 72.f);
    dl->AddRectFilled(a - ImVec2(px(2), px(2)), b + ImVec2(px(2), px(2)), IM_COL32(255, 255, 255, 240));
    dl->AddRect(a - ImVec2(px(2), px(2)), b + ImVec2(px(2), px(2)), col::red, 0, 1.5f);
    ImGui::SetCursorScreenPos(a);
    if (g.inlineFocus) { ImGui::SetKeyboardFocusHere(); g.inlineFocus = false; }
    pushFont(F.ui, size);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col::ink));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(3), px(2)));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
    // Enter 확정, Ctrl+Enter 줄바꿈, Esc 취소, 바깥을 누르면 확정
    const bool enter = ImGui::InputTextMultiline("##inline", &g.inlineBuf, b - a,
                                                 ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CtrlEnterForNewLine |
                                                 ImGuiInputTextFlags_NoHorizontalScroll);
    if (ImGui::IsItemActivated())   // 여러 줄 칸은 AutoSelectAll을 따르지 않으므로 직접 모두 고른다
        if (ImGuiInputTextState* st = ImGui::GetInputTextState(ImGui::GetItemID())) st->SelectAll();
    const bool done = enter || ImGui::IsItemDeactivated();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    ImGui::PopFont();
    tooltip("Enter 확정 · Ctrl+Enter 줄바꿈 · Esc 취소");
    if (!done) return;
    if (!ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        std::string* t = langText(*w, &w->text);
        if (*t != g.inlineBuf) {
            *t = g.inlineBuf;
            g.needsBuild = true;
            commit(w->name + " 텍스트");
        }
    }
    g.inlineEdit = 0;
}

Frame::Frame(ImDrawList* dl_, Screen& s_) : io(ImGui::GetIO()), dl(dl_), s(s_), m(io.MousePos), md(toDev(m)) {}

void Frame::layout(ImVec2 size) {
    // HUD 위치
    revW = px(kRevW);
    tbW = px(kTitleW);
    revP = ImVec2(FR1.x - px(14) - revW, FR0.y + px(14));
    const ImVec2 tbP0 = ImFloor(ImVec2(FR1.x - px(14) - tbW, FR1.y - px(14) - px(114)));
    revP = ImFloor(revP);
    // 장치 화면을 가리면 줄 수를 줄이고, 그래도 가리면 한 줄로 접는다
    const ImVec2 dv0 = C0 + g.org, dv1 = dv0 + ImVec2(g.doc.resW * g.zoom, g.doc.resH * g.zoom);
    revRows = std::min(5, (int)g.hist.revs.size());
    if (dv1.x > revP.x - px(8)) {
        float room = dv0.y - px(34) - revP.y;   // 시트 이름표까지 비워 둔다
        revRows = std::min(revRows, (int)floorf((room - px(25)) / px(22)) - 1);
        if (revRows < 1) revRows = 0;
    }
    revH = revRows ? px(25) + px(22) * (revRows + 1) : px(26);
    tbMini = dv1.x > tbP0.x - px(8) && dv1.y > tbP0.y - px(24);
    tbH = tbMini ? px(kMiniTitle) : px(114);
    tbP = ImVec2(tbP0.x, FR1.y - px(14) - tbH);
    auto inHud = [&](ImVec2 p) {
        if (g.sim || !g.hud) return false;
        return (p.x >= revP.x && p.x <= revP.x + revW && p.y >= revP.y && p.y <= revP.y + revH && hudAlphaRev > 0.5f) ||
               (p.x >= tbP.x && p.x <= tbP.x + tbW && p.y >= tbP.y && p.y <= tbP.y + tbH && hudAlphaTitle > 0.5f);
    };

    // 입력 영역
    ImGui::SetCursorScreenPos(C0);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##canvas", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    // 도면 위 글자 고치기 칸: 그 안을 누르는 것은 칸의 몫
    ImVec2 inA, inB;
    const bool inlineOn = inlineEditRect(inA, inB);
    const bool inInline = inlineOn && m.x >= inA.x && m.y >= inA.y && m.x < inB.x && m.y < inB.y;
    canvasHover = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                             m.x > FR0.x && m.y > FR0.y && m.x < FR1.x && m.y < FR1.y && !inHud(m) && !inInline;
    space = ImGui::IsKeyDown(ImGuiKey_Space) && !io.WantTextInput && !lvhost::simWantsText();
    alt = !g.sim && (io.KeyAlt || g.fakeAlt);
}

void Frame::hoverTargets() {
    // 휠: 척도
    if (canvasHover && io.MouseWheel != 0 && g.drag == Drag::None)
        setScale(g.scaleIdx + (io.MouseWheel > 0 ? 1 : -1), m);

    // 호버
    g.hover = (canvasHover && g.drag == Drag::None && !g.sim) ? groupHit(hitTest(md, false), false) : 0;

    // 선택 손잡이
    selR = g.sel ? rectOf(g.sel) : nullptr;
    selW = selWidget();
    multi = !g.extra.empty();
    if (selR) scrRect(*selR, sa, sb);
    if (selR) {
        ImVec2 c = (sa + sb) * 0.5f;
        handles[0] = sa; handles[1] = ImVec2(c.x, sa.y); handles[2] = ImVec2(sb.x, sa.y); handles[3] = ImVec2(sb.x, c.y);
        handles[4] = sb; handles[5] = ImVec2(c.x, sb.y); handles[6] = ImVec2(sa.x, sb.y); handles[7] = ImVec2(sa.x, c.y);
        if (canvasHover && g.drag == Drag::None && g.armed < 0 && !multi && selW && !pinned(*selW))
            for (int i = 0; i < 8; i++) {
                bool edge = i % 2 == 1;
                if (edge && ((i == 1 || i == 5) ? (sb.x - sa.x) < px(26) : (sb.y - sa.y) < px(26))) continue;
                if (fabsf(m.x - handles[i].x) <= px(5) && fabsf(m.y - handles[i].y) <= px(5)) handleHover = i;
            }
    }

    // 자에서 끌어낸 안내선: 가까이 가면 잡을 수 있다
    if (canvasHover && g.drag == Drag::None && g.armed < 0 && handleHover < 0 && !g.sim && !alt) {
        float best = px(3.5f);
        for (int i = 0; i < (int)g.doc.guidesV.size(); i++) {
            const float d = fabsf(toScr((float)g.doc.guidesV[i], 0).x - m.x);
            if (d <= best) { best = d; guideHover = i; guideHoverV = true; }
        }
        for (int i = 0; i < (int)g.doc.guidesH.size(); i++) {
            const float d = fabsf(toScr(0, (float)g.doc.guidesH[i]).y - m.y);
            if (d <= best) { best = d; guideHover = i; guideHoverV = false; }
        }
    }
    // 자: 위 자에서 끌면 가로 안내선, 왼쪽 자에서 끌면 세로 안내선
    const bool winHover = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    onTopRuler = winHover && m.y >= C0.y && m.y < FR0.y && m.x > FR0.x && m.x < FR1.x;
    onLeftRuler = winHover && m.x >= C0.x && m.x < FR0.x && m.y > FR0.y && m.y < FR1.y;
}

// 오른쪽 클릭 메뉴
void Frame::contextMenu() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
    if (ImGui::BeginPopup("##ctx")) {
        ImGui::Dummy(ImVec2(px(170), 0));
        if (Widget* w = selWidget()) {
            const bool many = !g.extra.empty();
            if (many) {
                pushFont(F.med, 15);
                ImGui::Text("위젯 %d개", (int)selection().size());
                ImGui::PopFont();
            } else {
                pushFont(F.mono, 12);
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(col::red), "%02d", widgetNumber(w->id));
                ImGui::PopFont();
                ImGui::SameLine();
                pushFont(F.med, 15);
                ImGui::TextUnformatted(w->name.c_str());
                ImGui::PopFont();
            }
            ImGui::Separator();
            pushFont(F.ui, 15);
            if (ImGui::MenuItem("잘라내기", "Ctrl+X")) copySelected(true);
            if (ImGui::MenuItem("복사", "Ctrl+C")) copySelected(false);
            if (ImGui::MenuItem("붙여넣기", "Ctrl+V", false, !clipEmpty())) pasteClip();
            if (ImGui::MenuItem("복제", "Ctrl+D")) duplicateSelected();
            ImGui::Separator();
            if (ImGui::MenuItem(w->hidden ? "표시" : "숨기기", "H")) toggleHideSelected();
            if (ImGui::MenuItem(w->locked ? "잠금 해제" : "잠금", "L")) toggleLockSelected();
            compMenuItems(g.ctxDev);
            if (ImGui::BeginMenu("정렬")) {
                for (int op = 0; op < AO_COUNT; op++) {
                    if (op == AO_DIST_H || op == AO_SAME_W) ImGui::Separator();
                    if (ImGui::MenuItem(alignOpKo(op), nullptr, false, alignOpReady(op))) alignSelection(op);
                }
                ImGui::EndMenu();
            }
            if (!many) {
                ImGui::Separator();
                if (ImGui::MenuItem("앞으로", "]")) { moveZ(s, w->id, 1); commit(w->name + " 앞으로"); }
                if (ImGui::MenuItem("뒤로", "[")) { moveZ(s, w->id, -1); commit(w->name + " 뒤로"); }
                if (ImGui::MenuItem("맨 앞으로", "Shift+]")) { moveZ(s, w->id, 2); commit(w->name + " 맨 앞으로"); }
                if (ImGui::MenuItem("맨 뒤로", "Shift+[")) { moveZ(s, w->id, -2); commit(w->name + " 맨 뒤로"); }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("삭제", "Del")) deleteSelected();
            ImGui::PopFont();
        } else {
            pushFont(F.ui, 15);
            if (ImGui::MenuItem("붙여넣기", "Ctrl+V", false, !clipEmpty())) pasteClip();
            if (ImGui::MenuItem("모두 선택", "Ctrl+A", false, !s.widgets.empty())) selectAll();
            compMenuItems(g.ctxDev);
            ImGui::Separator();
            const bool anyGuide = !g.doc.guidesV.empty() || !g.doc.guidesH.empty();
            if (ImGui::MenuItem("스톡 에셋…")) g.openStock = true;
            if (ImGui::MenuItem("안내선 모두 삭제", nullptr, false, anyGuide)) {
                g.doc.guidesV.clear();
                g.doc.guidesH.clear();
                commit("안내선 모두 삭제");
            }
            ImGui::PopFont();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

}  // namespace canvas

using namespace canvas;

// ───────────────────────── 보기 ─────────────────────────
void fitView() {
    ImVec2 sz = C1 - C0;
    if (sz.x <= 0) { g.needFit = true; return; }
    // 시트 테두리 안을 되도록 가득 쓰되, 접은 표제란·개정표와 시트 이름표 자리는 남긴다
    const ImVec2 fr = sz - ImVec2(px(42), px(42));
    const float edge = px(7);
    float top = 0, slack = 0;
    int idx = 0;
    for (int i = kScaleCount - 1; i >= 0; i--) {
        const float w = g.doc.resW * kScales[i], h = g.doc.resH * kScales[i];
        const bool under = g.hud && (fr.x + w) * 0.5f > fr.x - px(kHudGap + kTitleW) - px(8);   // 오른쪽 구석(표제란·히스토리 표)까지 닿는가
        top = under ? px(kHudGap + kMiniRev) + edge : px(40);
        const float bottom = under ? px(kHudGap + kMiniTitle) + edge : px(30);
        slack = fr.y - h - top - bottom;
        idx = i;
        if (w <= fr.x - px(48) && slack >= 0 && w <= fr.x * g.fitFill) break;   // 둘레에 여백을 남긴다
    }
    slack = std::max(0.f, slack);
    g.scaleIdx = idx;
    g.zoom = g.zoomTarget = kScales[idx];
    ImVec2 dev(g.doc.resW * g.zoom, g.doc.resH * g.zoom);
    g.org = ImFloor(ImVec2(px(22) + (fr.x - dev.x) * 0.5f, px(22) + top + slack * 0.48f));
    g.needFit = false;
}

ImVec2 canvasDevToScreen(float x, float y) { return toScr(x, y); }
ImVec2 canvasCenter() { return (C0 + C1) * 0.5f; }
ImVec2 canvasTitleLeft() { return ImVec2(FR1.x - px(kHudGap + kTitleW), FR1.y); }
bool canvasMouseDev(ImVec2& out) {
    ImVec2 m = ImGui::GetIO().MousePos;
    if (m.x < FR0.x || m.y < FR0.y || m.x > FR1.x || m.y > FR1.y) return false;
    out = toDev(m);
    return true;
}

void setScale(int idx, ImVec2 anchor) {
    idx = ImClamp(idx, 0, kScaleCount - 1);
    g.scaleIdx = idx;
    g.zoomTarget = kScales[idx];
    g.zoomAnchor = anchor - C0;
}

// 캔버스 자리, 창 크기 변화, 부드러운 척도 변경
static void placeCanvas(ImVec2 pos, ImVec2 size) {
    C0 = pos;
    C1 = pos + size;
    const float RB = px(22);
    FR0 = ImFloor(C0 + ImVec2(RB, RB));
    FR1 = ImFloor(C1 - ImVec2(px(20), px(20)));

    // 창 크기가 바뀌면 화면 중심 유지
    if (g.lastCanvas.x > 0 && (g.lastCanvas.x != size.x || g.lastCanvas.y != size.y))
        g.org += (size - g.lastCanvas) * 0.5f;
    g.lastCanvas = size;
    if (g.needFit) fitView();

    // 부드러운 척도 변경 (기준점 고정)
    if (fabsf(g.zoom - g.zoomTarget) > 1e-4f) {
        float nz = g.zoom + (g.zoomTarget - g.zoom) * std::min(1.f, g.dt * 18.f);
        if (fabsf(nz - g.zoomTarget) < 0.002f) nz = g.zoomTarget;
        ImVec2 dev = (g.zoomAnchor - g.org) / g.zoom;
        g.org = g.zoomAnchor - dev * nz;
        g.zoom = nz;
        if (nz == g.zoomTarget) g.org = ImFloor(g.org + ImVec2(0.5f, 0.5f));
    }
    Z = g.zoom;
    O = C0 + g.org;
}

// ───────────────────────── 캔버스 ─────────────────────────
void drawCanvas(ImVec2 pos, ImVec2 size) {
    placeCanvas(pos, size);
    Frame f(ImGui::GetWindowDrawList(), curScreen());
    f.layout(size);
    f.hoverTargets();
    f.press();
    f.drag();
    f.afterDrag();

    // ───── 그리기 ─────
    f.drawSheet();
    if (g.sim) {   // 시운전: 누름을 LVGL로 보내고 도면 표시는 그리지 않는다
        simCanvas(f.dl, f.canvasHover && !f.space && g.drag == Drag::None, f.md, f.DA, f.DB, Z);
        f.dl->PopClipRect();
        drawRulers(f.dl);
        return;
    }
    f.drawEmptyHint();
    f.drawGuides();
    f.drawMarks();
    f.drawSelection();
    f.drawMeasure();
    f.drawDropHints();
    f.drawTools();
    f.drawHud();
    f.dl->PopClipRect();
    drawRulers(f.dl);
    f.contextMenu();
}
