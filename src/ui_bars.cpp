// 막대: 위쪽 메뉴 막대, 시트 탭 줄, 상태 막대
#include "ui.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

// ───────────────────────── 상단 막대 ─────────────────────────
static void iconTurn(ImDrawList* dl, ImVec2 c, ImU32 col, bool redoIcon) {
    const float d = redoIcon ? -1.f : 1.f, r = px(4.f), top = floorf(c.y - r) + 0.5f;
    // 화살촉에서 나와 오른쪽으로 갔다가 반원을 돌아 왼쪽으로 빠지는 선
    dl->PathLineTo(ImVec2(c.x - d * px(5.f), top));
    dl->PathLineTo(ImVec2(c.x + d * px(2.f), top));
    for (int i = 0; i <= 12; i++) {
        float a = -3.14159f * 0.5f + 3.14159f * i / 12;
        dl->PathLineTo(ImVec2(c.x + d * (px(2.f) + cosf(a) * r), top + r + sinf(a) * r));
    }
    dl->PathLineTo(ImVec2(c.x - d * px(2.f), top + r * 2));
    dl->PathStroke(col, ImMax(1.f, px(1.2f)));
    ImVec2 tip(c.x - d * px(7.5f), top);
    dl->AddTriangleFilled(tip, tip + ImVec2(d * px(5.f), -px(3.2f)), tip + ImVec2(d * px(5.f), px(3.2f)), col);
}

// 척도: 누르면 고르기
void drawScaleBox(float& rx, float cy) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    {
        float w = textW(F.mono, 12, kScalePct[g.scaleIdx]) + px(26), h = px(22);
        ImVec2 a = ImFloor(ImVec2(rx - w, cy - h * 0.5f));
        ImGui::SetCursorScreenPos(a);
        if (ImGui::InvisibleButton("##scale", ImVec2(w, h))) ImGui::OpenPopup("##scalepop");
        bool hv = ImGui::IsItemHovered();
        if (hv) { dl->AddRectFilled(a, a + ImVec2(w, h), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        textAt(dl, F.mono, 12, a + ImVec2(px(8), px(4)), hv ? col::ink : col::ink2, kScalePct[g.scaleIdx]);
        ImVec2 t(a.x + w - px(11), a.y + h * 0.5f);
        dl->AddTriangleFilled(t + ImVec2(-px(3), -px(1.5f)), t + ImVec2(px(3), -px(1.5f)), t + ImVec2(0, px(2.5f)), hv ? col::ink : col::ink3);
        tooltip("배율 · 휠로도 바꿉니다");
        ImGui::SetNextWindowPos(ImVec2(a.x, a.y + h + px(6)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
        if (ImGui::BeginPopup("##scalepop")) {
            ImGui::Dummy(ImVec2(px(140), 0));
            pushFont(F.mono, 13);
            for (int i = 0; i < kScaleCount; i++)
                if (ImGui::MenuItem(kScalePct[i], i == 1 ? "1" : nullptr, i == g.scaleIdx)) setScale(i, canvasCenter());
            ImGui::PopFont();
            ImGui::Separator();
            pushFont(F.ui, 15);
            if (ImGui::MenuItem("화면에 맞추기", "0")) fitView();
            ImGui::PopFont();
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(2);
        rx = a.x - px(16);
    }
}

// 도면 | 로직: 한 테두리 안의 두 칸. 지금 보는 쪽이 흑연으로 채워진다
void modeSwitch(float& rx, ImVec2 p, ImVec2 sz) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float h = sz.y - px(16), segW = px(78), w = segW * 2;
    const ImVec2 a = ImFloor(ImVec2(rx - w, p.y + px(8)));
    static const char* labels[2] = {"도면", "로직"};
    for (int k = 0; k < 2; k++) {
        const bool on = (k == 1) == g.logic;
        const ImVec2 sa(a.x + k * segW, a.y), sb(sa.x + segW, sa.y + h);
        ImGui::SetCursorScreenPos(sa);
        ImGui::PushID(k);
        if (ImGui::InvisibleButton("##mode", sb - sa) && !on) logicToggle();
        const bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        if (on) dl->AddRectFilled(sa, sb, col::ink);
        else if (hv) { dl->AddRectFilled(sa, sb, col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        const ImU32 c = on ? col::paper : hv ? col::ink : col::ink2;
        const float tw = textW(F.med, 15, labels[k]), cw = px(22) + tw;
        const float x0 = sa.x + (segW - cw) * 0.5f;
        uiIcon(dl, k ? UI_FLOW : UI_SHEET, ImVec2(x0 + px(8), sa.y + h * 0.5f), c);
        textAt(dl, F.med, 15, ImVec2(x0 + px(22), sa.y + (h - textH(F.med, 15)) * 0.5f), c, labels[k]);
        tooltip(k ? (g.sim ? "로직 플로우 보기: 실행한 노드가 빨갛게 표시됩니다" : "로직 플로우: 노드와 연결선으로 동작 만들기")
                  : (g.sim ? "장치 화면 보기" : "도면: 위젯을 배치하고 스타일을 정하기"), "F6");
    }
    dl->AddRect(a, a + ImVec2(w, h), col::ink2);
    rx = a.x - px(10);
}

// 시뮬레이터 시작 / 정지: 이 막대의 주 단추
bool runButton(float& rx, ImVec2 p, ImVec2 sz, bool running) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const char* label = running ? "정지" : "시뮬레이터";
    const char* hint = running ? "Esc" : "F5";
    const float h = sz.y - px(16), tw = textW(F.med, 15, label), hw = textW(F.mono, 11, hint);
    const float w = px(16) + px(20) + tw + px(8) + hw + px(16);
    const ImVec2 a = ImFloor(ImVec2(rx - w, p.y + px(8))), b = a + ImVec2(w, h);
    ImGui::SetCursorScreenPos(a);
    const bool hit = ImGui::InvisibleButton(running ? "##stop" : "##run", b - a);
    const bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    if (hv) { dl->AddRectFilled(a, b, act ? col::press : col::redWash); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
    dl->AddRect(a, b, col::red, 0, px(1.4f));
    uiIcon(dl, running ? UI_STOP : UI_PLAY, ImVec2(a.x + px(16) + px(7), a.y + h * 0.5f), col::red);
    const float ty = a.y + (h - textH(F.med, 15)) * 0.5f;
    textAt(dl, F.med, 15, ImVec2(a.x + px(36), ty), col::red, label);
    textAt(dl, F.mono, 11, ImVec2(a.x + px(36) + tw + px(8), ty + px(3)), col::ink3, hint);
    tooltip(running ? "시뮬레이터 종료" : "장치처럼 동작시켜 보기");
    rx = a.x - px(10);
    return hit;
}

void drawTopBar(ImVec2 p, ImVec2 sz) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, p + sz, col::paper);
    const float cy = p.y + sz.y * 0.5f;
    float x = p.x + px(18);
    {   // 이름표: 누르면 프로그램 정보
        const float w0 = textW(F.med, 15, "HIGENIS", 4.6f), w1 = textW(F.mono, 11, "studio");
        ImGui::SetCursorScreenPos(ImVec2(x - px(6), p.y + px(8)));
        if (ImGui::InvisibleButton("##about", ImVec2(w0 + w1 + px(20), sz.y - px(16)))) g.openAbout = true;
        const bool hv = ImGui::IsItemHovered();
        if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        tooltip("Higenis Studio for LVGL 정보");
        textAt(dl, F.med, 15, ImVec2(x, cy - px(9)), hv ? col::red : col::ink, "HIGENIS", 4.6f);
        x += w0 + px(8);
        textAt(dl, F.mono, 11, ImVec2(x, cy - px(4)), col::ink3, "studio");
        x += w1 + px(16);
    }
    dl->AddLine(ImVec2(x, p.y + px(12)), ImVec2(x, p.y + sz.y - px(12)), col::hair2);
    x += px(10);

    // 파일
    ImGui::SetCursorScreenPos(ImVec2(x, p.y + px(8)));
    if (lineButton("파일", ImVec2(0, sz.y - px(16)), 2)) ImGui::OpenPopup("##file");
    tooltip("새 도면 · 열기 · 저장");
    ImVec2 fileBtnMin = ImGui::GetItemRectMin(), fileBtnMax = ImGui::GetItemRectMax();
    x = fileBtnMax.x + px(10);
    ImGui::SetNextWindowPos(ImVec2(fileBtnMin.x, p.y + sz.y - 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
    if (ImGui::BeginPopup("##file")) {
        ImGui::Dummy(ImVec2(px(220), 0));
        pushFont(F.ui, 15);
        if (ImGui::MenuItem("새 도면", "Ctrl+N")) requestAction(2);
        if (ImGui::MenuItem("템플릿에서 시작…", "Ctrl+Shift+N")) g.openStd = true;
        if (ImGui::MenuItem("열기…", "Ctrl+O")) requestAction(3);
        ImGui::Separator();
        if (ImGui::MenuItem("저장", "Ctrl+S")) saveCurrent(false);
        if (ImGui::MenuItem("다른 이름으로 저장…", "Ctrl+Shift+S")) saveCurrent(true);
        ImGui::Separator();
        if (ImGui::MenuItem("내보내기…", "Ctrl+E")) openExportDialog();
        if (ImGui::MenuItem("예제 도면 열기")) resetTo(makeDemoDocument(), L"", "예제 도면");
        ImGui::Separator();
        if (ImGui::MenuItem("프로그램 정보…")) g.openAbout = true;
        ImGui::Separator();
        if (ImGui::MenuItem("종료", "Alt+F4")) requestAction(1);
        ImGui::PopFont();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);

    // 편집 · 보기 · 도움말: 아래 막대와 단축키로만 닿던 기능을 한곳에
    auto menuButton = [&](const char* label, const char* id, const char* tip) {
        ImGui::SetCursorScreenPos(ImVec2(x, p.y + px(8)));
        if (lineButton(label, ImVec2(0, sz.y - px(16)), 2)) ImGui::OpenPopup(id);
        tooltip(tip);
        const ImVec2 bmin = ImGui::GetItemRectMin();
        x = ImGui::GetItemRectMax().x + px(10);
        ImGui::SetNextWindowPos(ImVec2(bmin.x, p.y + sz.y - 1));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
        const bool open = ImGui::BeginPopup(id);
        if (open) { ImGui::Dummy(ImVec2(px(220), 0)); pushFont(F.ui, 15); }
        else ImGui::PopStyleVar(2);
        return open;
    };
    auto menuEnd = [] { ImGui::PopFont(); ImGui::EndPopup(); ImGui::PopStyleVar(2); };
    if (menuButton("편집", "##edit", "실행 취소 · 복사 · 붙여넣기 · 정렬")) {
        const bool any = !selection().empty();
        if (ImGui::MenuItem("실행 취소", "Ctrl+Z", false, g.hist.canUndo())) undo();
        if (ImGui::MenuItem("다시 실행", "Ctrl+Shift+Z", false, g.hist.canRedo())) redo();
        ImGui::Separator();
        if (ImGui::MenuItem("잘라내기", "Ctrl+X", false, any)) copySelected(true);
        if (ImGui::MenuItem("복사", "Ctrl+C", false, any)) copySelected(false);
        if (ImGui::MenuItem("붙여넣기", "Ctrl+V", false, !clipEmpty())) pasteClip();
        if (ImGui::MenuItem("복제", "Ctrl+D", false, any)) duplicateSelected();
        if (ImGui::MenuItem("삭제", "Del", false, any)) deleteSelected();
        ImGui::Separator();
        if (ImGui::MenuItem("모두 선택", "Ctrl+A", false, !curScreen().widgets.empty())) selectAll();
        if (ImGui::MenuItem("숨기기 · 표시", "H", false, any)) toggleHideSelected();
        if (ImGui::MenuItem("잠금 · 잠금 해제", "L", false, any)) toggleLockSelected();
        if (ImGui::BeginMenu("정렬", any)) {
            for (int op = 0; op < AO_COUNT; op++) {
                if (op == AO_DIST_H || op == AO_SAME_W) ImGui::Separator();
                if (ImGui::MenuItem(alignOpKo(op), nullptr, false, alignOpReady(op))) alignSelection(op);
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("스톡 에셋…")) g.openStock = true;
        if (ImGui::MenuItem("히스토리…")) g.openRevs = true;
        menuEnd();
    }
    if (menuButton("보기", "##viewmenu", "배율 · 격자 · 어니언 스킨 · 시뮬레이터")) {
        if (ImGui::MenuItem("화면에 맞추기", "0")) fitView();
        if (ImGui::BeginMenu("배율")) {
            pushFont(F.mono, 13);
            for (int i = 0; i < kScaleCount; i++)
                if (ImGui::MenuItem(kScalePct[i], i == 1 ? "1" : nullptr, i == g.scaleIdx)) setScale(i, canvasCenter());
            ImGui::PopFont();
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("격자에 스냅", "G", g.snapGrid)) g.snapGrid = !g.snapGrid;
        if (ImGui::MenuItem("픽셀 미리보기", "P", g.pixelView)) g.pixelView = !g.pixelView;
        if (ImGui::MenuItem("어니언 스킨", "T", g.trace)) toggleTrace();
        if (ImGui::MenuItem("위젯 번호 표시", "N", g.balloons)) g.balloons = !g.balloons;
        if (ImGui::MenuItem("도면 테두리 · 표제란", nullptr, g.hud)) { g.hud = !g.hud; g.needFit = true; }
        if (ImGui::MenuItem("패널 숨기기", "Ctrl+\\", g.panelsHidden)) { g.panelsHidden = !g.panelsHidden; g.needFit = true; }
        ImGui::Separator();
        if (ImGui::MenuItem("검사 결과…")) { g.openLint = true; g.lintAnchor = ImVec2(ImGui::GetMainViewport()->Size.x - px(18), ImGui::GetMainViewport()->Size.y - px(34)); }
        if (ImGui::MenuItem("번역 표…", nullptr, false, g.doc.langs.size() > 1)) g.openTr = true;
        ImGui::Separator();
        if (ImGui::MenuItem("시뮬레이터", "F5")) simToggle();
        if (ImGui::MenuItem("로직 플로우", "F6", g.logic)) logicToggle();
        menuEnd();
    }
    if (menuButton("도움말", "##help", "단축키 · 프로그램 정보")) {
        if (ImGui::MenuItem("단축키…")) g.openKeys = true;
        if (ImGui::MenuItem("에이전트 파이프 이름 복사")) {
            const std::string pn = platformAgentPipe();
            if (pn.empty()) showToast("에이전트 파이프가 꺼져 있습니다");
            else { ImGui::SetClipboardText(pn.c_str()); showToast("복사함 · " + pn + " · HigenisCli help"); }
        }
        if (ImGui::MenuItem("프로그램 정보…")) g.openAbout = true;
        menuEnd();
    }
    x += px(8);
    dl->AddLine(ImVec2(x, p.y + px(12)), ImVec2(x, p.y + sz.y - px(12)), col::hair2);
    x += px(16);

    // 도면 이름 + 저장 안 됨 표시
    float pw = textW(F.med, 16, g.doc.project.c_str());
    textAt(dl, F.med, 16, ImVec2(x, cy - px(10)), col::ink, g.doc.project.c_str());
    ImGui::SetCursorScreenPos(ImVec2(x, p.y + px(8)));
    ImGui::InvisibleButton("##proj", ImVec2(pw + px(14), sz.y - px(16)));
    if (ImGui::IsItemClicked()) { selectWidget(0); g.flashSheetT = g.now; }
    tooltip(g.dirty ? "저장하지 않은 변경 사항 있음 · 클릭하면 도면 설정" : "클릭하면 도면 설정", g.dirty ? "Ctrl+S" : nullptr);
    if (g.dirty) dl->AddCircleFilled(ImVec2(x + pw + px(7), cy - px(4)), px(3), col::red);
    x += pw + px(30);

    // 오른쪽: 실행 단추, 도면 | 로직 전환, 되돌리기 / 다시. 내보내기는 파일 메뉴와 Ctrl+E로
    float rx = p.x + sz.x - px(18);
    if (runButton(rx, p, sz, false)) simToggle();
    modeSwitch(rx, p, sz);
    rx -= px(4);
    for (int k = 0; k < 2; k++) {
        bool isRedo = k == 0;
        float s = sz.y - px(16);
        ImVec2 a(rx - s, p.y + px(8));
        ImGui::SetCursorScreenPos(a);
        bool en = isRedo ? g.hist.canRedo() : g.hist.canUndo();
        ImGui::PushID(k);
        if (ImGui::InvisibleButton("##ur", ImVec2(s, s)) && en) { if (isRedo) redo(); else undo(); }
        bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        if (hv && en) { dl->AddRectFilled(a, a + ImVec2(s, s), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        iconTurn(dl, a + ImVec2(s, s) * 0.5f + ImVec2(0, px(1)), en ? (hv ? col::ink : col::ink2) : col::hair2, isRedo);
        if (isRedo) tooltip("다시 실행", "Ctrl+Shift+Z");
        else tooltip("실행 취소", "Ctrl+Z");
        rx -= s + px(2);
    }
    rx -= px(12);
    // 히스토리: 글자로 이름을 밝히고 지금 개정(REV)을 옆 칸에. 누르면 전체 목록
    {
        std::string rv = "REV " + g.hist.label(g.hist.cur);
        const float lw = textW(F.ui, 14, "히스토리"), vw = textW(F.mono, 12, rv.c_str());
        float w = lw + vw + px(30), h = px(24);
        ImVec2 a = ImFloor(ImVec2(rx - w, cy - h * 0.5f));
        ImGui::SetCursorScreenPos(a);
        if (ImGui::InvisibleButton("##revbox", ImVec2(w, h))) g.openRevs = true;
        bool hv = ImGui::IsItemHovered();
        if (hv) { dl->AddRectFilled(a, a + ImVec2(w, h), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        float fresh = 1.f - (float)ImClamp((g.now - g.revAnimT) / 0.8, 0.0, 1.0);
        const ImU32 c = fresh > 0 ? col::red : col::ink;
        dl->AddRect(a, a + ImVec2(w, h), c);
        textAt(dl, F.ui, 14, a + ImVec2(px(8), px(3)), hv ? col::ink : col::ink2, "히스토리");
        const float sx = a.x + lw + px(15);
        dl->AddLine(ImVec2(sx, a.y + px(5)), ImVec2(sx, a.y + h - px(5)), col::hair2);
        textAt(dl, F.mono, 12, ImVec2(sx + px(7), a.y + px(5)), c, rv.c_str());
        tooltip("실행 취소 기록 전체 보기 · 클릭해서 그 시점으로");
        rx = a.x - px(16);
    }
    // 에이전트가 파이프로 고치고 있다: 고친 것은 히스토리에 그대로 남는다.
    // 명령마다 붙었다 끊는 도구(HigenisCli)도 보이게, 마지막 활동 뒤 잠시 남겼다가 흐려진다
    const double agentIdle = platformAgentIdle();
    if (agentIdle < kAgentHold) {
        const float k = (float)ImClamp(kAgentHold - agentIdle, 0.0, 1.0);
        const char* t = "에이전트 연결됨";
        const float tw = textW(F.ui, 14, t);
        const ImVec2 a(rx - tw - px(14), cy - px(9));
        dl->AddCircleFilled(ImVec2(a.x + px(4), cy), px(3.5f), alpha(col::ink, k));
        textAt(dl, F.ui, 14, ImVec2(a.x + px(14), a.y), alpha(col::ink, k), t);
        ImGui::SetCursorScreenPos(a);
        ImGui::InvisibleButton("##agent", ImVec2(tw + px(14), px(18)));
        tooltip("다른 프로그램이 파이프로 이 도면을 수정하고 있습니다. 변경 사항은 히스토리에서 되돌릴 수 있습니다.");
        rx = a.x - px(16);
    }
    hline(dl, p.x, p.x + sz.x, p.y + sz.y - 1, col::hair2);
}

// ───────────────────────── 시트 탭 줄(도면 바로 위) ─────────────────────────
// 위 막대는 프로그램 일(메뉴·되돌리기·시뮬레이터·내보내기), 이 줄은 도면 일(시트·배율)
void drawSheetBar(ImVec2 p, ImVec2 sz) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, p + sz, col::paper);
    const float cy = p.y + sz.y * 0.5f;
    float x = p.x + px(10);
    if (g.sim) {   // 시뮬레이터: 지금 보이는 시트만 알린다(시트 이동은 이벤트로)
        const int si = lvhost::simScreen();
        char num[8];
        snprintf(num, sizeof num, "%02d", si + 1);
        textAt(dl, F.mono, 11, ImVec2(x + px(2), cy - px(6)), col::red, num);
        textAt(dl, F.med, 15, ImVec2(x + px(2) + textW(F.mono, 11, num) + px(6), cy - px(10)), g.logic && g.logicCommon ? col::ink3 : col::ink,
               si >= 0 && si < (int)g.doc.screens.size() ? g.doc.screens[si].name.c_str() : "");
        if (g.logic) {   // 로직 플로우 보기: 시트 ↔ 공통 로직
            const float sx = x + px(2) + textW(F.mono, 11, num) + px(6) + textW(F.med, 15, si >= 0 && si < (int)g.doc.screens.size() ? g.doc.screens[si].name.c_str() : "") + px(20);
            const char* t = "공통";
            const ImVec2 a(sx, p.y), b(sx + textW(F.med, 15, t) + px(24), p.y + sz.y);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##simcommon", b - a)) { g.logicCommon = !g.logicCommon; g.logicSel = 0; }
            const bool hv = ImGui::IsItemHovered();
            if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            tooltip(g.logicCommon ? "시트의 로직 보기" : "공통 로직 보기");
            textAt(dl, F.med, 15, ImVec2(a.x + px(12), cy - px(10)), g.logicCommon ? col::red : hv ? col::ink : col::ink3, t);
            if (g.logicCommon) dl->AddRectFilled(ImVec2(a.x + px(6), b.y - px(3)), ImVec2(b.x - px(6), b.y), col::ink);
        }
    } else {
        // 시트 탭
        Document& d = g.doc;
        static int renameSheet = -1;
        static std::string renameBuf;
        int removeSheet = -1, dupSheet = -1;
        if (g.logic) {   // 로직 플로우: 맨 앞에 공통 로직
            const char* t = "공통";
            const float w = textW(F.med, 15, t) + px(24);
            const ImVec2 a(x, p.y), b(x + w, p.y + sz.y);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##common", b - a)) { g.logicCommon = true; g.logicSel = 0; g.logicLink = -1; }
            const bool hv = ImGui::IsItemHovered();
            if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            tooltip("공통 로직: 어느 시트에 있든 앱이 켜져 있는 동안 도는 로직(시계, 누적 값 등)");
            if (hv && !g.logicCommon) dl->AddRectFilled(a + ImVec2(0, px(6)), b - ImVec2(0, px(6)), col::hover);
            textAt(dl, F.med, 15, ImVec2(x + px(12), cy - px(10)), g.logicCommon ? col::red : hv ? col::ink : col::ink2, t);
            if (g.logicCommon) dl->AddRectFilled(ImVec2(a.x + px(6), b.y - px(3)), ImVec2(b.x - px(6), b.y), col::ink);
            x = b.x + px(4);
            vline(dl, x, p.y + px(9), p.y + sz.y - px(9), col::hair2);
            x += px(4);
        }
        for (int i = 0; i < (int)d.screens.size(); i++) {
            ImGui::PushID(i);
            char num[8];
            snprintf(num, sizeof num, "%02d", i + 1);
            float nw = textW(F.mono, 11, num), tw = textW(F.med, 15, d.screens[i].name.c_str());
            float w = nw + tw + px(26);
            ImVec2 a(x, p.y), b(x + w, p.y + sz.y);
            bool on = i == g.screen && !(g.logic && g.logicCommon);
            if (renameSheet == i) {
                ImGui::SetCursorScreenPos(ImVec2(x + nw + px(14), cy - px(13)));
                pushFont(F.med, 15);
                ImGui::SetKeyboardFocusHere();
                ImGui::SetNextItemWidth(std::max(tw, px(90)));
                bool enter = ImGui::InputText("##rn", &renameBuf, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                ImGui::PopFont();
                w = nw + std::max(tw, px(90)) + px(26);
                b.x = x + w;
                if (enter || ImGui::IsItemDeactivated()) {
                    std::string nn = ImGui::IsKeyPressed(ImGuiKey_Escape) ? std::string() : identOrWarn(renameBuf);
                    if (!nn.empty() && nn != d.screens[i].name) {
                        const std::string old = d.screens[i].name;
                        d.screens[i].name = nn;
                        renameSheetRefs(d, old, nn);
                        commit("시트 이름 " + nn);
                    }
                    renameSheet = -1;
                }
            } else {
                ImGui::SetCursorScreenPos(a);
                if (ImGui::InvisibleButton("##tab", b - a)) {
                    switchScreen(i);
                    if (g.logicCommon) { g.logicCommon = false; g.logicSel = 0; g.logicLink = -1; }
                }
                bool hv = ImGui::IsItemHovered();
                if (hv && ImGui::IsMouseDoubleClicked(0)) { renameSheet = i; renameBuf = d.screens[i].name; }
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
                if (ImGui::BeginPopupContextItem("##tabctx")) {
                    pushFont(F.ui, 15);
                    if (ImGui::MenuItem("이름 바꾸기")) { renameSheet = i; renameBuf = d.screens[i].name; }
                    if (ImGui::MenuItem("복제")) dupSheet = i;
                    if (ImGui::MenuItem("삭제", nullptr, false, d.screens.size() > 1)) removeSheet = i;
                    ImGui::PopFont();
                    ImGui::EndPopup();
                }
                ImGui::PopStyleVar(2);
                if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                tooltip("더블클릭해서 이름 바꾸기 · 오른쪽 클릭 메뉴", "Ctrl+Tab");
                if (hv && !on) dl->AddRectFilled(a + ImVec2(0, px(6)), b - ImVec2(0, px(6)), col::hover);
                textAt(dl, F.mono, 11, ImVec2(x + px(12), cy - px(6)), on ? col::red : col::ink3, num);
                textAt(dl, F.med, 15, ImVec2(x + px(12) + nw + px(6), cy - px(10)), on || hv ? col::ink : col::ink2,
                       d.screens[i].name.c_str());
            }
            if (on) dl->AddRectFilled(ImVec2(a.x + px(6), b.y - px(3)), ImVec2(b.x - px(6), b.y), col::ink);
            x = b.x;
            ImGui::PopID();
        }
        {
            ImGui::SetCursorScreenPos(ImVec2(x + px(4), p.y + px(5)));
            ImVec2 a = ImGui::GetCursorScreenPos();
            float s = sz.y - px(10);
            if (ImGui::InvisibleButton("##addsheet", ImVec2(s, s))) {
                d.screens.push_back({});
                d.screens.back().name = "screen_" + std::to_string(d.screens.size());
                g.prevScreen = g.screen;
                g.screen = (int)d.screens.size() - 1;
                g.sel = 0;
                commit(d.screens.back().name + " 시트 추가");
            }
            bool hv = ImGui::IsItemHovered();
            if (hv) { dl->AddRectFilled(a, a + ImVec2(s, s), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
            ImVec2 c = a + ImVec2(s, s) * 0.5f;
            dl->AddLine(c - ImVec2(px(5), 0), c + ImVec2(px(5), 0), hv ? col::ink : col::ink2, 1.3f);
            dl->AddLine(c - ImVec2(0, px(5)), c + ImVec2(0, px(5)), hv ? col::ink : col::ink2, 1.3f);
            tooltip("시트 추가");
        }
        if (dupSheet >= 0) {
            Screen cp = d.screens[dupSheet];
            for (auto& w : cp.widgets) {
                int old = w.id;
                w.id = d.nextId++;
                for (auto& c : cp.widgets) if (c.parent == old) c.parent = -w.id;
            }
            for (auto& w : cp.widgets) if (w.parent < 0) w.parent = -w.parent;
            cp.name += "_copy";
            d.screens.insert(d.screens.begin() + dupSheet + 1, cp);
            g.screen = dupSheet + 1;
            g.sel = 0;
            commit(cp.name + " 시트 복제");
        }
        if (removeSheet >= 0) {
            std::string n = d.screens[removeSheet].name;
            d.screens.erase(d.screens.begin() + removeSheet);
            g.screen = std::min(g.screen, (int)d.screens.size() - 1);
            g.sel = 0;
            commit(n + " 시트 삭제");
        }
    }
    float rx = p.x + sz.x - px(14);
    if (g.logic) drawLogicZoom(rx, cy);   // 로직 플로우에서는 노드 캔버스의 배율
    else drawScaleBox(rx, cy);
    hline(dl, p.x, p.x + sz.x, p.y + sz.y - 1, col::hair2);
}

// ───────────────────────── 상태 막대 ─────────────────────────
bool statusToggle(const char* id, const char* label, bool on, const char* tip, const char* key) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = textW(F.ui, 14, label) + px(22);
    bool r = ImGui::InvisibleButton(id, ImVec2(w, px(22)));
    bool hv = ImGui::IsItemHovered();
    if (hv) { dl->AddRectFilled(p, p + ImVec2(w, px(22)), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
    ImVec2 b = p + ImVec2(px(5), px(7));
    if (on) dl->AddRectFilled(b, b + ImVec2(px(8), px(8)), col::ink);
    else dl->AddRect(b, b + ImVec2(px(8), px(8)), col::ink2);
    textAt(dl, F.ui, 14, p + ImVec2(px(17), px(2)), on || hv ? col::ink : col::ink2, label);
    tooltip(tip, key);
    return r;
}

void drawStatus(ImVec2 p, ImVec2 sz) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, p + sz, col::paper);
    hline(dl, p.x, p.x + sz.x, p.y, col::hair2);
    const float ty = p.y + px(5);
    char b[160];
    ImVec2 md;
    if (canvasMouseDev(md)) snprintf(b, sizeof b, "x %4d   y %4d", (int)floorf(md.x), (int)floorf(md.y));
    else snprintf(b, sizeof b, "x    —   y    —");
    float x = p.x + px(16);
    textAt(dl, F.mono, 12, ImVec2(x, ty + px(1)), col::ink2, b);
    x += px(132);
    dl->AddLine(ImVec2(x, p.y + px(6)), ImVec2(x, p.y + sz.y - px(6)), col::hair2);
    x += px(12);
    if (!g.extra.empty()) {
        snprintf(b, sizeof b, "위젯 %d개 선택  ·  Shift+클릭으로 추가/제외", (int)selection().size());
        textAt(dl, F.ui, 14, ImVec2(x, ty), col::ink, b);
    } else if (Widget* w = selWidget()) {
        auto it = lvhost::coords().find(w->id);
        int ww = it != lvhost::coords().end() ? rw(it->second) : w->w, hh = it != lvhost::coords().end() ? rh(it->second) : w->h;
        snprintf(b, sizeof b, "%02d", widgetNumber(w->id));
        textAt(dl, F.mono, 12, ImVec2(x, ty + px(1)), col::red, b);
        x += textW(F.mono, 12, b) + px(8);
        snprintf(b, sizeof b, "%s  ·  %d × %d", w->name.c_str(), ww, hh);
        textAt(dl, F.ui, 14, ImVec2(x, ty), col::ink, b);
    } else {
        snprintf(b, sizeof b, "SHT %02d %s  ·  위젯 %d개", g.screen + 1, curScreen().name.c_str(), (int)curScreen().widgets.size());
        textAt(dl, F.ui, 14, ImVec2(x, ty), col::ink2, b);
    }

    // 오른쪽: 격자 · 번호 · 검도
    int errors = 0, advice = 0;
    for (auto& is : g.issues) (is.error ? errors : advice)++;
    float rx = p.x + sz.x - px(12);
    {
        if (errors) snprintf(b, sizeof b, "검사 오류 %d", errors);
        else if (advice) snprintf(b, sizeof b, "검사 통과 · 경고 %d", advice);
        else snprintf(b, sizeof b, "검사 통과");
        float w = textW(F.med, 14, b) + px(16);
        ImVec2 a(rx - w, p.y + px(3));
        ImGui::SetCursorScreenPos(a);
        if (ImGui::InvisibleButton("##lintbtn", ImVec2(w, sz.y - px(6)))) { g.openLint = true; g.lintAnchor = ImVec2(a.x + w, p.y - px(4)); }
        bool hv = ImGui::IsItemHovered();
        if (hv) { dl->AddRectFilled(a, a + ImVec2(w, sz.y - px(6)), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        if (errors) dl->AddRect(a, a + ImVec2(w, sz.y - px(6)), col::red);
        textAt(dl, F.med, 14, a + ImVec2(px(8), px(2)), errors ? col::red : col::ink, b);
        rx = a.x - px(10);
    }
    {
        snprintf(b, sizeof b, "격자 %d", g.grid);
        float w = textW(F.ui, 14, "번호") + px(22);
        ImGui::SetCursorScreenPos(ImVec2(rx - w, p.y + px(3)));
        if (statusToggle("##bal", "번호", g.balloons, "모든 위젯의 번호 표시", "N")) g.balloons = !g.balloons;
        rx -= w + px(4);
        w = textW(F.ui, 14, "어니언 스킨") + px(22);
        ImGui::SetCursorScreenPos(ImVec2(rx - w, p.y + px(3)));
        if (statusToggle("##trace", "어니언 스킨", g.trace, "다른 시트를 밑그림으로 겹쳐 보기", "T")) toggleTrace();
        rx -= w + px(4);
        w = textW(F.ui, 14, "픽셀") + px(22);
        ImGui::SetCursorScreenPos(ImVec2(rx - w, p.y + px(3)));
        if (statusToggle("##pixel", "픽셀", g.pixelView, "장치에 표시될 픽셀을 그대로 확대해서 보기", "P")) g.pixelView = !g.pixelView;
        rx -= w + px(4);
        w = textW(F.ui, 14, b) + px(22);
        ImGui::SetCursorScreenPos(ImVec2(rx - w, p.y + px(3)));
        if (statusToggle("##grid", b, g.snapGrid, "격자에 스냅", "G")) g.snapGrid = !g.snapGrid;
        rx -= w + px(14);
    }
    // 가운데: 지금 할 수 있는 일
    const char* hint;
    if (g.logic) hint = g.sim ? "실행한 노드와 연결선이 빨갛게 표시됩니다" : g.logicSel ? "드래그해서 이동 · Ctrl+D 복제 · Del 삭제 · 오른쪽 점을 드래그해서 연결" : "노드 목록에서 클릭하거나 드래그해서 추가 · 연결선을 빈 곳에 놓으면 새 노드 · 0 전체 보기";
    else if (g.drag == Drag::Move) hint = "Shift 축 고정 · Ctrl 스냅 끄기";
    else if (g.drag == Drag::Resize) hint = "Shift 비율 유지 · Ctrl 스냅 끄기";
    else if (g.drag == Drag::Create || g.armed >= 0) hint = "드래그해서 크기 지정 · 클릭하면 기본 크기 · Shift 도구 유지 · Esc 취소";
    else if (g.drag == Drag::Template) hint = "시트에 놓으면 추가 · 컨테이너 위에 놓으면 안으로";
    else if (g.sel) hint = "Alt 거리 측정 · 방향키 1px · Shift+방향키 10px · Del 삭제";
    else hint = "위젯을 클릭하거나 위젯 목록에서 드래그하세요 · Space+드래그 화면 이동 · 휠 확대/축소";
    float hw = textW(F.ui, 14, hint);
    if (x + textW(F.ui, 14, "                                        ") < rx - hw)
        textAt(dl, F.ui, 14, ImVec2(rx - hw, ty), col::ink3, hint);
}
