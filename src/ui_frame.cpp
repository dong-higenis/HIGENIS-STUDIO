// 한 프레임의 화면 배치: 단축키, 패널 경계선, 영역 그리기
#include "ui.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

// ───────────────────────── 단축키 ─────────────────────────
static void shortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    if (g.sim || ImGui::GetFrameCount() == g.simFrameNo) return;   // 시운전 중(그리고 끝낸 프레임)에는 simFrame이 맡는다
    if (GImGui->OpenPopupStack.Size > 0) {   // 메뉴·창이 열려 있으면 단축키는 쉬고, Esc로 닫기만
        if (!io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::ClosePopupsExceptModals();
        return;
    }
    if (io.WantTextInput || g.drag != Drag::None) return;
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) { simToggle(); return; }
    if (ImGui::IsKeyPressed(ImGuiKey_F6, false)) { logicToggle(); return; }
    if (g.logic && logicShortcuts() && !io.KeyCtrl) return;   // 로직 플로우: 노드 삭제·복제 등. Ctrl 조합은 저장·실행 취소 등이 이어서
    if (g.logic && io.KeyCtrl) {
        auto P0 = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
        if (P0(ImGuiKey_C) || P0(ImGuiKey_X) || P0(ImGuiKey_V) || P0(ImGuiKey_D) || P0(ImGuiKey_A)) return;
    }
    const bool ctrl = io.KeyCtrl, shift = io.KeyShift;
    auto P = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    auto PR = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, true); };
    Widget* w = selWidget();
    if (ctrl) {
        if (P(ImGuiKey_Z)) { if (shift) redo(); else undo(); }
        if (P(ImGuiKey_Y)) redo();
        if (P(ImGuiKey_S)) saveCurrent(shift);
        if (P(ImGuiKey_O)) requestAction(3);
        if (P(ImGuiKey_N)) { if (shift) g.openStd = true; else requestAction(2); }
        if (P(ImGuiKey_E)) openExportDialog();
        if (P(ImGuiKey_D)) duplicateSelected();
        if (P(ImGuiKey_C)) copySelected(false);
        if (P(ImGuiKey_X)) copySelected(true);
        if (P(ImGuiKey_V)) pasteClip();
        if (P(ImGuiKey_A)) selectAll();
        if (P(ImGuiKey_Backslash) && !g.sim) { g.panelsHidden = !g.panelsHidden; g.needFit = true; }   // 패널 숨기기
        if (P(ImGuiKey_Tab)) switchScreen((g.screen + (shift ? -1 : 1) + (int)g.doc.screens.size()) % (int)g.doc.screens.size());
        return;
    }
    if (P(ImGuiKey_Delete) || P(ImGuiKey_Backspace)) deleteSelected();
    if (P(ImGuiKey_Escape)) { if (g.armed >= 0) g.armed = -1; else selectWidget(0); }
    if (P(ImGuiKey_G)) g.snapGrid = !g.snapGrid;
    if (P(ImGuiKey_N)) g.balloons = !g.balloons;
    if (P(ImGuiKey_T)) toggleTrace();
    if (P(ImGuiKey_P)) g.pixelView = !g.pixelView;
    if (P(ImGuiKey_0)) fitView();
    if (P(ImGuiKey_1)) setScale(1, canvasCenter());
    if (P(ImGuiKey_Equal) || P(ImGuiKey_KeypadAdd)) setScale(g.scaleIdx + 1, canvasCenter());
    if (P(ImGuiKey_Minus) || P(ImGuiKey_KeypadSubtract)) setScale(g.scaleIdx - 1, canvasCenter());
    if (P(ImGuiKey_Tab)) {
        Screen& s = curScreen();
        if (!s.widgets.empty()) {
            int i = g.sel ? widgetIndex(s, g.sel) : -1;
            int n = (int)s.widgets.size();
            i = shift ? (i <= 0 ? n - 1 : i - 1) : (i + 1) % n;
            selectWidget(s.widgets[i].id);
        }
    }
    if (!w) return;
    if (P(ImGuiKey_H)) toggleHideSelected();
    if (P(ImGuiKey_L)) toggleLockSelected();
    if (P(ImGuiKey_LeftBracket)) { moveZ(curScreen(), w->id, shift ? -2 : -1); commit(w->name + " 뒤로"); }
    if (P(ImGuiKey_RightBracket)) { moveZ(curScreen(), w->id, shift ? 2 : 1); commit(w->name + " 앞으로"); }
    int step = shift ? 10 : 1, dx = 0, dy = 0;
    if (PR(ImGuiKey_LeftArrow)) dx = -step;
    if (PR(ImGuiKey_RightArrow)) dx = step;
    if (PR(ImGuiKey_UpArrow)) dy = -step;
    if (PR(ImGuiKey_DownArrow)) dy = step;
    if (dx || dy) nudgeSelected(dx, dy);
}

// ───────────────────────── 프레임 ─────────────────────────
static constexpr float kLeftMin = 188.f, kLeftMax = 480.f, kRightMin = 280.f, kRightMax = 640.f;

// 패널 경계선 손잡이: 끌면 폭이 바뀌고 두 번 누르면 처음 폭. sign: 오른쪽으로 끌 때 폭이 느는 쪽이 +1
// 패널과 도면 위에 얹은 작은 창이라 어느 쪽이 그 자리를 그려도 먼저 잡힌다. 반환: 손잡이에 올렸거나 끄는 중
static bool panelSplitter(const char* id, float x, float y0, float y1, float* w, float sign, float wmin, float wmax, float wdef) {
    static float w0 = 0, mx0 = 0;
    const float a = x - (sign > 0 ? px(2) : px(5)), hw = px(7);
    ImGui::SetCursorScreenPos(ImVec2(a, y0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild(id, ImVec2(hw, y1 - y0), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav);
    ImGui::InvisibleButton("##grip", ImVec2(hw, y1 - y0));
    const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    const float mx = ImGui::GetIO().MousePos.x;
    if (ImGui::IsItemActivated()) { w0 = *w; mx0 = mx; }
    if (act) *w = std::clamp(w0 + sign * (mx - mx0) / g.S, wmin, std::max(wmin, wmax));
    if (hv && ImGui::IsMouseDoubleClicked(0)) *w = std::clamp(wdef, wmin, std::max(wmin, wmax));
    if (hv || act) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (hv && !act) tooltip("드래그해서 너비 조절 · 더블클릭하면 기본 너비");
    ImGui::EndChild();
    ImGui::PopStyleVar();
    return hv || act;
}

bool uiWantsAnimation() {
    return g.now - g.selAnimT < 0.4 || fabsf(g.zoom - g.zoomTarget) > 1e-4f || g.now - g.stampT < 0.5 ||
           g.now - g.toastT < 2.7 || g.now - g.flashSheetT < 0.7 || g.drag != Drag::None || g.now - g.revAnimT < 0.6 ||
           !g.ghosts.empty() || g.fontsPending || (g.sim && (g.simDown || g.now < g.simBusy)) || platformAgentIdle() < kAgentHold;
}

void uiFrame() {
    ImGuiIO& io = ImGui::GetIO();
    g.now = ImGui::GetTime();
    g.dt = io.DeltaTime;
    syncSelection();
    lvhost::update();
    if (g.sim) simFrame();
    syncPreview();

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::Begin("##root", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavFocus);
    pushFont(F.ui, 15);
    shortcuts();
    const float W = vp->Size.x, H = vp->Size.y;
    const float topH = px(48), stH = px(30);
    // 창이 좁아져도 도면이 가려지지 않게: 패널을 먼저 줄인다
    const float minCanvas = 320.f;
    g.leftW = std::clamp(g.leftW, kLeftMin, kLeftMax);
    g.rightW = std::clamp(g.rightW, kRightMin, kRightMax);
    const float room = W / g.S - minCanvas;
    if (g.leftW + g.rightW > room) {
        g.rightW = std::max(kRightMin, room - g.leftW);
        g.leftW = std::max(kLeftMin, room - g.rightW);
    }
    const bool noPanels = g.panelsHidden && !g.sim;   // 시뮬레이터의 패널(시트·이벤트 로그)은 늘 보인다
    const float leftW = noPanels ? 0.f : floorf(px(g.leftW)), rightW = noPanels ? 0.f : floorf(px(g.rightW));
    ImVec2 o = vp->Pos;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    if (g.sim) {
        drawSimTop(o, ImVec2(W, topH));
        drawSimLeft(o + ImVec2(0, topH), ImVec2(leftW, H - topH - stH));
    } else {
        drawTopBar(o, ImVec2(W, topH));
        if (!noPanels) {
            if (g.logic) drawLogicLeft(o + ImVec2(0, topH), ImVec2(leftW, H - topH - stH));
            else drawLeft(o + ImVec2(0, topH), ImVec2(leftW, H - topH - stH));
        }
    }
    const float shH = px(34);   // 도면 바로 위 시트 탭 줄
    drawSheetBar(o + ImVec2(leftW, topH), ImVec2(W - leftW - rightW, shH));
    ImVec2 cp = o + ImVec2(leftW, topH + shH), cs(W - leftW - rightW, H - topH - shH - stH);
    ImGui::SetCursorScreenPos(cp);
    ImGui::BeginChild("##canvaswin", cs, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (g.logic) drawLogicCanvas(cp, cs);
    else drawCanvas(cp, cs);
    ImGui::EndChild();
    if (g.sim) {
        drawSimRight(o + ImVec2(W - rightW, topH), ImVec2(rightW, H - topH - stH));
        drawSimStatus(o + ImVec2(0, H - stH), ImVec2(W, stH));
    } else {
        if (!noPanels) drawRight(o + ImVec2(W - rightW, topH), ImVec2(rightW, H - topH - stH));
        drawStatus(o + ImVec2(0, H - stH), ImVec2(W, stH));
    }
    if ((g.live || g.nameEdit || g.sheetEdit >= 0) && !ImGui::IsAnyItemActive() && GImGui->OpenPopupStack.Size == 0) flushLive();
    if (!noPanels) {
        const bool hotL = panelSplitter("##splitL", o.x + leftW - 1, o.y + topH, o.y + H - stH, &g.leftW, +1.f, kLeftMin, std::min(kLeftMax, W / g.S - minCanvas - g.rightW), 260.f);
        const bool hotR = panelSplitter("##splitR", o.x + W - rightW, o.y + topH, o.y + H - stH, &g.rightW, -1.f, kRightMin, std::min(kRightMax, W / g.S - minCanvas - g.leftW), 292.f);
        vline(dl, o.x + leftW - 1, o.y + topH, o.y + H - stH, hotL ? col::ink : col::hair2, hotL ? 3.f : 1.f);   // 구획선은 옅게: 창이 한 면으로 읽힌다
        vline(dl, o.x + W - rightW, o.y + topH, o.y + H - stH, hotR ? col::ink : col::hair2, hotR ? 3.f : 1.f);
    }
    drawModals();
    ImGui::PopFont();
    ImGui::End();

    static std::wstring lastTitle;
    std::wstring t = utf8ToWide(g.doc.project) + (g.dirty ? L" ●" : L"") + L" — Higenis Studio";
    if (t != lastTitle) { platformSetTitle(t); lastTitle = t; }
}
