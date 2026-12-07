// 오른쪽 패널: 위젯 속성(치수·설정·스타일·이벤트·움직임)과 여러 위젯 선택
#include "ui.h"
#include "fontface.h"
#include "fontgen.h"
#include "image.h"
#include "lvhost.h"
#include "platform.h"
#include "ui_props.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

// 위젯 머리 오른쪽: 속한 컴포넌트와 메뉴
static void drawCompLink(Widget& w, ImVec2 hp, float hw) {
    Screen& s = curScreen();
    const int root = compRootOf(s, w.id);
    if (!root) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 back = ImGui::GetCursorScreenPos();
    const Widget* rw = findWidget(s, root);
    const int diffs = compDiffs(g.doc, s, root);
    char b[128];
    if (diffs > 0) snprintf(b, sizeof b, "%s · 변경 %d", rw->compName.c_str(), diffs);
    else snprintf(b, sizeof b, "%s", rw->compName.c_str());
    const float aw = textW(F.ui, 14, b) + px(30);
    const ImVec2 a(hp.x + hw - aw, hp.y);
    ImGui::SetCursorScreenPos(a);
    if (ImGui::InvisibleButton("##comp", ImVec2(aw, px(22)))) ImGui::OpenPopup("##comppop");
    const bool hv = ImGui::IsItemHovered();
    if (hv) { dl->AddRectFilled(a, a + ImVec2(aw, px(22)), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
    const ImU32 c = diffs > 0 ? col::red : col::ink;
    compIcon(dl, a + ImVec2(px(8), px(11)), px(13), hv ? col::ink : c);
    textAt(dl, F.ui, 14, a + ImVec2(px(18), px(2)), hv ? col::ink : c, b);
    tooltip("컴포넌트: 여러 곳에서 재사용하는 위젯 묶음");
    ImGui::SetNextWindowPos(ImVec2(a.x + aw, a.y + px(24)), ImGuiCond_Always, ImVec2(1.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
    if (ImGui::BeginPopup("##comppop")) {
        ImGui::Dummy(ImVec2(px(240), 0));
        pushFont(F.ui, 15);
        const std::string name = rw->compName;
        snprintf(b, sizeof b, "%d곳", compUsers(g.doc, name));
        if (ImGui::MenuItem("변경 사항을 컴포넌트에 반영", b, false, diffs > 0)) {
            const int n = pushComponent(g.doc, s, root);
            commit("컴포넌트 " + name + " 반영");
            showToast("컴포넌트 " + name + " · 다른 곳 " + std::to_string(n) + "개에 반영");
        }
        if (ImGui::MenuItem("컴포넌트 값으로 되돌리기", nullptr, false, diffs > 0)) { revertComponent(g.doc, s, root); commit(name + " 되돌리기"); }
        if (ImGui::MenuItem("최상위 위젯 선택", nullptr, false, root != w.id)) setSelection({root});
        ImGui::Separator();
        if (ImGui::MenuItem("연결 해제")) { unlinkInstance(s, root); commit(rw->name + " 컴포넌트 연결 해제"); }
        ImGui::PopFont();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos(back);
}

// 정렬 단추 줄: 하나만 고르면 부모 안쪽에, 여럿이면 서로에게 맞춘다
static void alignBar(int first, int last, float W) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int n = last - first + 1;
    const float bw = std::min(px(34), (W - px(2) * (n - 1)) / n), bh = px(30);
    for (int op = first; op <= last; op++) {
        if (op > first) ImGui::SameLine(0, px(2));
        ImVec2 a = ImGui::GetCursorScreenPos();
        ImGui::PushID(op);
        const bool ready = alignOpReady(op);
        const bool click = ImGui::InvisibleButton("##al", ImVec2(bw, bh));
        const bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        if (hv && ready) { dl->AddRectFilled(a, a + ImVec2(bw, bh), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        dl->AddRect(a, a + ImVec2(bw, bh), col::hair2);
        alignIcon(dl, a + ImVec2(bw, bh) * 0.5f, op, !ready ? col::hair2 : hv ? col::red : col::ink);
        std::string tip = alignOpKo(op);
        if (op >= AO_DIST_H && op <= AO_DIST_V) tip += " · 셋 이상";
        if (op >= AO_SAME_W) tip += " · 기준은 굵은 테두리";
        tooltip(tip.c_str());
        if (click && ready) alignSelection(op);
    }
}

static void drawMultiProps() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float W = ImGui::GetContentRegionAvail().x;
    const std::vector<int> ids = selection();
    char b[96];
    {
        ImVec2 hp = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 13, hp + ImVec2(0, px(2)), col::ink2, "여러 개 선택");
        gap(22);
        snprintf(b, sizeof b, "위젯 %d개", (int)ids.size());
        textAt(dl, F.med, 24, ImGui::GetCursorScreenPos(), col::ink, b);
        gap(40);
    }
    if (sectionHeader("01", "정렬", selectionRoots().size() == 1 ? "부모 기준" : "선택 기준", true, "크기 맞추기는 굵은 테두리의 위젯이 기준 (Shift+클릭으로 변경)")) {
        alignBar(AO_LEFT, AO_BOTTOM, W);
        gap(6);
        alignBar(AO_DIST_H, AO_SAME_H, W);
    }
    gap(14);
    if (sectionHeader("02", "선택한 위젯")) {
        const Screen& s = curScreen();
        for (int id : ids) {
            const Widget* w = findWidget(s, id);
            if (!w) continue;
            ImVec2 rp = ImGui::GetCursorScreenPos();
            ImGui::PushID(id);
            const bool click = ImGui::InvisibleButton("##one", ImVec2(W, px(24)));
            const bool hv = ImGui::IsItemHovered();
            ImGui::PopID();
            if (hv) dl->AddRectFilled(rp, rp + ImVec2(W, px(24)), col::hover);
            snprintf(b, sizeof b, "%02d", widgetNumber(id));
            textAt(dl, F.mono, 11, rp + ImVec2(px(2), px(5)), col::red, b);
            textAt(dl, id == g.sel ? F.med : F.ui, 15, rp + ImVec2(px(28), px(3)), col::ink, w->name.c_str());
            const char* ab = typeInfo(w->type).abbr;
            textAt(dl, F.mono, 11, ImVec2(rp.x + W - textW(F.mono, 11, ab) - px(4), rp.y + px(5)), col::ink3, ab);
            if (w->locked) lockIcon(dl, ImVec2(rp.x + W - textW(F.mono, 11, ab) - px(18), rp.y + px(12)), px(11), col::ink3, true);
            tooltip("이 위젯만 선택");
            if (click) { setSelection({id}); break; }
        }
    }
    if (!g.doc.styles.empty()) {
        gap(10);
        fieldLabel("공유 스타일");
        pushFont(F.ui, 15);
        if (comboField("##mstyle", "한꺼번에 연결…", ImGui::GetContentRegionAvail().x)) {
            for (auto& st : g.doc.styles)
                if (ImGui::Selectable(st.name.c_str())) {
                    for (int id : ids) if (Widget* w = findWidget(curScreen(), id)) linkStyle(g.doc, *w, st.name);
                    commit("위젯 " + std::to_string(ids.size()) + "개 스타일 " + st.name);
                }
            ImGui::Separator();
            if (ImGui::Selectable("연결 해제")) {
                for (int id : ids) if (Widget* w = findWidget(curScreen(), id)) w->styleName.clear();
                commit("위젯 " + std::to_string(ids.size()) + "개 스타일 연결 해제");
            }
            endComboField();
        }
        ImGui::PopFont();
    }
    gap(14);
    const float half = (W - px(8)) * 0.5f;
    if (lineButton("숨기기 · 표시", ImVec2(half, px(32)), 0, "H")) toggleHideSelected();
    ImGui::SameLine(0, px(8));
    if (lineButton("잠금 · 잠금 해제", ImVec2(half, px(32)), 0, "L")) toggleLockSelected();
    gap(6);
    if (lineButton("복제", ImVec2(half, px(32)), 0, "Ctrl D")) duplicateSelected();
    ImGui::SameLine(0, px(8));
    if (lineButton("삭제", ImVec2(half, px(32)), 0, "Del")) deleteSelected();
}

// 머리: 위젯 번호, 형식, 이름
static void propsHeader(Widget& w, float W) {
    Screen& s = curScreen();
    const TypeInfo& ti = typeInfo(w.type);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[160];
    {
        ImVec2 hp = ImGui::GetCursorScreenPos();
        char num[8];
        snprintf(num, sizeof num, "%02d", widgetNumber(w.id));
        // 말풍선 번호
        ImVec2 c = hp + ImVec2(px(11), px(11));
        dl->AddCircle(c, px(10.5f), col::red, 24, 1.2f);
        float nw = textW(F.mono, 11, num);
        textAt(dl, F.mono, 11, c - ImVec2(nw * 0.5f, px(7)), col::red, num);
        snprintf(b, sizeof b, "%s · %s%s", ti.ko, ti.creator, w.locked ? "  · 잠김" : "");
        textAt(dl, F.mono, 11, hp + ImVec2(px(30), px(4)), col::ink2, b);
        drawCompLink(w, hp, W);
        gap(26);
    }
    {
        static std::string before;
        pushFont(F.med, 24);
        if (g.focusName == w.id && w.type != WType::Label && w.type != WType::Button && w.type != WType::Checkbox) {
            ImGui::SetKeyboardFocusHere();
            g.focusName = 0;
        }
        int r = fieldText("##name", &w.name, W);
        if (ImGui::IsItemActivated()) before = w.name;
        if (r == 1) { g.nameEdit = w.id; g.nameBefore = before; g.needsBuild = true; }
        ImGui::PopFont();
        if (r == 2) {
            std::string nn = identOrWarn(w.name);
            nn = nn.empty() ? before : uniqueName(s, nn, w.id);
            w.name = nn;
            g.live = false;
            if (nn != before) commit(before + " → " + nn);
            else g.needsBuild = true;
        }
        tooltip("C 변수 이름이 됩니다");
    }
}

// 01 치수 (모달은 화면 전체, 탭 페이지는 탭이 정한다)
static void propsSize(Widget& w, float W) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[160];
    snprintf(b, sizeof b, "%s 기준", alignKo(w.align));
    if (w.type == WType::Modal || isPage(w.type)) {
        sectionHeader("01", "위치·크기", w.type == WType::Modal ? "화면 전체" : w.type == WType::TabPage ? "탭이 정함" : w.type == WType::Tile ? "타일 뷰가 정함" : "메뉴가 정함", false);
    } else if (sectionHeader("01", "위치·크기", b)) {
        const Rect* r = nullptr;
        auto it = lvhost::coords().find(w.id);
        if (it != lvhost::coords().end()) r = &it->second;
        const float ub = px(24), half = (W - px(16)) * 0.5f, field = half - ub - px(4);
        const Rect pc = lvhost::contentRect(w.parent);
        // 칸 오른쪽의 단위 단추: px ↔ %(부모 콘텐츠 영역 기준, lv_pct)
        auto unitBtn = [&](const char* id, int& unit, int& pct, int& seen, int pxv, int size, const char* what) {
            ImGui::SameLine(0, px(4));
            ImVec2 p = ImGui::GetCursorScreenPos();
            const bool hit = ImGui::InvisibleButton(id, ImVec2(ub, px(26)));
            const bool hv = ImGui::IsItemHovered();
            const char* t = unit ? "%" : "px";
            ImDrawList* d = ImGui::GetWindowDrawList();
            if (hv) d->AddRectFilled(p, p + ImVec2(ub, px(26)), col::hover);
            textAt(d, F.mono, 12, p + ImVec2((ub - textW(F.mono, 12, t)) * 0.5f, px(6)), unit ? col::red : col::ink3, t);
            tooltip(unit ? "부모 콘텐츠 영역의 % (lv_pct). 누르면 px" : "px. 누르면 부모 콘텐츠 영역의 % (lv_pct)");
            if (!hit) return;
            unit = !unit;
            if (unit) { pct = (int)std::lround(pxv * 100.0 / std::max(1, size)); seen = pxv; }
            commit(w.name + " " + what + (unit ? " %" : " px"));
        };
        // %면 % 값을 고치고, 그린 크기(px)도 함께 맞춘다
        auto pctField = [&](const char* id, const char* label, int& pct, int& pxv, int& seen, int lo, int size, bool dim) {
            const int res = scrubInt(id, label, &pct, lo, 1000, field, dim);
            if (res) { pxv = pct * std::max(1, size) / 100; seen = pxv; }
            return res;
        };
        int res;
        if (w.x2.ux) res = pctField("##x", "X", w.x2.pcx, w.x, w.x2.seenX, -1000, rw(pc), false);
        else res = scrubInt("##x", "X", &w.x, -4096, 4096, field);
        snprintf(b, sizeof b, w.x2.ux ? "%s X %d%%" : "%s X %d", w.name.c_str(), w.x2.ux ? w.x2.pcx : w.x);
        handleField(res, b);
        unitBtn("##ux", w.x2.ux, w.x2.pcx, w.x2.seenX, w.x, rw(pc), "X");
        ImGui::SameLine(0, px(16));
        if (w.x2.uy) res = pctField("##y", "Y", w.x2.pcy, w.y, w.x2.seenY, -1000, rh(pc), false);
        else res = scrubInt("##y", "Y", &w.y, -4096, 4096, field);
        snprintf(b, sizeof b, w.x2.uy ? "%s Y %d%%" : "%s Y %d", w.name.c_str(), w.x2.uy ? w.x2.pcy : w.y);
        handleField(res, b);
        unitBtn("##uy", w.x2.uy, w.x2.pcy, w.x2.seenY, w.y, rh(pc), "Y");
        int ww = (w.autoSize && r) ? rw(*r) : w.w, hh = (w.autoSize && r) ? rh(*r) : w.h;
        if (w.x2.uw && !w.autoSize) res = pctField("##w", "W", w.x2.pcw, w.w, w.x2.seenW, 1, rw(pc), false);
        else {
            res = scrubInt("##w", "W", &ww, 1, 4096, field, w.autoSize);
            if (res) { w.h = hh; w.w = ww; w.autoSize = false; }
        }
        snprintf(b, sizeof b, w.x2.uw ? "%s 너비 %d%%" : "%s 너비 %d", w.name.c_str(), w.x2.uw ? w.x2.pcw : ww);
        handleField(res, b);
        unitBtn("##uw", w.x2.uw, w.x2.pcw, w.x2.seenW, ww, rw(pc), "너비");
        ImGui::SameLine(0, px(16));
        if (w.x2.uh && !w.autoSize) res = pctField("##h", "H", w.x2.pch, w.h, w.x2.seenH, 1, rh(pc), false);
        else {
            res = scrubInt("##h", "H", &hh, 1, 4096, field, w.autoSize);
            if (res) { w.w = ww; w.h = hh; w.autoSize = false; }
        }
        snprintf(b, sizeof b, w.x2.uh ? "%s 높이 %d%%" : "%s 높이 %d", w.name.c_str(), w.x2.uh ? w.x2.pch : hh);
        handleField(res, b);
        unitBtn("##uh", w.x2.uh, w.x2.pch, w.x2.seenH, hh, rh(pc), "높이");
        gap(8);
        int a = w.align;
        if (alignPicker("##align", &a) && a != w.align) {
            Rect c = lvhost::contentRect(w.parent);
            int aw = r ? rw(*r) : w.w, ah = r ? rh(*r) : w.h;
            w.x += alignAnchor(w.align, false, rw(c), aw) - alignAnchor(a, false, rw(c), aw);
            w.y += alignAnchor(w.align, true, rh(c), ah) - alignAnchor(a, true, rh(c), ah);
            w.align = a;
            commit(w.name + " 기준 " + alignKo(a));
        }
        ImGui::SameLine(0, px(14));
        ImGui::BeginGroup();
        ImVec2 gp = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, gp, col::ink3, "기준점");
        textAt(dl, F.med, 15, gp + ImVec2(0, px(16)), col::ink, alignKo(w.align));
        gap(36);
        bool autoOk = w.type == WType::Label || w.type == WType::Checkbox || w.type == WType::Button || w.type == WType::Container;
        if (autoOk) {
            bool v = w.autoSize;
            if (toggleField("##auto", &v)) {
                if (!v && r) { w.w = rw(*r); w.h = rh(*r); }
                w.autoSize = v;
                commit(w.name + (v ? " 내용에 맞춤" : " 고정 크기"));
            }
            ImGui::SameLine(0, px(6));
            ImVec2 tp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 14, tp + ImVec2(0, px(4)), col::ink2, "내용에 맞춤");
            ImGui::Dummy(ImVec2(px(80), px(26)));
        }
        ImGui::EndGroup();
    }
}

// ── 섹션 바로가기 ──
// 속성 패널은 길어서 이벤트·움직임·플래그가 화면 아래로 밀린다. 패널 위에 붙어 있는(스크롤되지 않는) 줄에서
// 섹션 아이콘을 누르면 거기로 간다. 지금 보고 있는 섹션은 굵은 밑줄로 알린다. 이름은 풍선 도움말에(글자를 늘리지 않는다)
namespace {
const int kNavCount = 6;
const char* const kNavNum[kNavCount] = {"01", "02", "03", "04", "05", "06"};
const char* const kNavTitle[kNavCount] = {"위치·크기", "설정", "스타일", "이벤트", "애니메이션", "고급"};   // sectionHeader의 제목과 같아야 한다
const char* const kNavTip[kNavCount] = {"위치와 크기", "이 위젯 고유의 값(텍스트, 범위 등)", "색·글꼴·테두리 등 외형", "이벤트가 발생했을 때의 동작과 콜백", "페이드·슬라이드 등 애니메이션", "LVGL 플래그·시작 상태·스크롤·크기 제한"};
float s_navY[kNavCount] = {};   // 섹션 머리의 y(스크롤과 상관없는 창 안 좌표). 지난 프레임에 잰 것
float s_navScroll = 0;          // 패널의 지금 스크롤
int s_navGo = -1;               // 누른 섹션: 다음에 패널을 그릴 때 거기로 간다
int s_navPick = -1;             // 눌러서 간 섹션. 패널 끝이라 맨 위까지 못 올라와도 그 섹션을 짚어 둔다
int s_navSettle = 0;            // 눌러서 간 뒤 스크롤이 자리 잡을 때까지의 프레임
float s_navPickScroll = 0;

void navMark(int i) {
    s_navY[i] = ImGui::GetCursorPosY();
    if (s_navGo == i) sectionUnfold(kNavNum[i], kNavTitle[i]);   // 접혀 있었으면 편다
}

// 섹션 아이콘(가는 선, 위젯 목록의 그림과 같은 굵기)
void navIcon(ImDrawList* dl, int i, ImVec2 c, ImU32 cc) {
    const float u = g.S, th = ImMax(1.f, px(1.2f));
    c = ImFloor(c) + ImVec2(0.5f, 0.5f);
    switch (i) {
    case 0:   // 치수: 치수선
        dl->AddLine(c + ImVec2(-7 * u, -5 * u), c + ImVec2(-7 * u, 5 * u), cc, th);
        dl->AddLine(c + ImVec2(7 * u, -5 * u), c + ImVec2(7 * u, 5 * u), cc, th);
        dl->AddLine(c + ImVec2(-4 * u, 0), c + ImVec2(4 * u, 0), cc, th);
        dl->AddTriangleFilled(c + ImVec2(-6.5f * u, 0), c + ImVec2(-3 * u, -2.5f * u), c + ImVec2(-3 * u, 2.5f * u), cc);
        dl->AddTriangleFilled(c + ImVec2(6.5f * u, 0), c + ImVec2(3 * u, -2.5f * u), c + ImVec2(3 * u, 2.5f * u), cc);
        break;
    case 1: {   // 설정: 조절 막대 셋
        const float ys[3] = {-5, 0, 5}, ks[3] = {3, -3, 1};
        for (int k = 0; k < 3; k++) {
            dl->AddLine(c + ImVec2(-7 * u, ys[k] * u), c + ImVec2(7 * u, ys[k] * u), cc, th);
            dl->AddCircleFilled(c + ImVec2(ks[k] * u, ys[k] * u), 2.2f * u, cc, 12);
        }
        break;
    }
    case 2:   // 스타일: 반을 칠한 원
        dl->PathArcTo(c, 6.5f * u, -3.14159f * 0.5f, 3.14159f * 0.5f, 16);
        dl->PathFillConvex(cc);
        dl->AddCircle(c, 6.5f * u, cc, 28, th);
        break;
    case 3: {   // 이벤트: 번개
        const ImVec2 pts[6] = {c + ImVec2(1.5f * u, -8 * u), c + ImVec2(-4.5f * u, 1 * u), c + ImVec2(-0.5f * u, 1 * u),
                               c + ImVec2(-1.5f * u, 8 * u), c + ImVec2(4.5f * u, -1.5f * u), c + ImVec2(0.5f * u, -1.5f * u)};
        dl->AddPolyline(pts, 6, cc, th, ImDrawFlags_Closed);
        break;
    }
    case 4:   // 움직임: 지나간 자국과 원
        dl->AddCircle(c + ImVec2(3.5f * u, 0), 4 * u, cc, 20, th);
        dl->AddLine(c + ImVec2(-8 * u, -4 * u), c + ImVec2(-3 * u, -4 * u), cc, th);
        dl->AddLine(c + ImVec2(-9 * u, 0), c + ImVec2(-3.5f * u, 0), cc, th);
        dl->AddLine(c + ImVec2(-8 * u, 4 * u), c + ImVec2(-3 * u, 4 * u), cc, th);
        break;
    default: {   // 플래그: 깃발
        dl->AddLine(c + ImVec2(-5 * u, -8 * u), c + ImVec2(-5 * u, 8 * u), cc, th);
        const ImVec2 pts[5] = {c + ImVec2(-5 * u, -7 * u), c + ImVec2(6 * u, -7 * u), c + ImVec2(3 * u, -3.5f * u), c + ImVec2(6 * u, 0), c + ImVec2(-5 * u, 0)};
        dl->AddPolyline(pts, 5, cc, th);
        break;
    }
    }
}

void drawPropsNav(ImVec2 p, ImVec2 sz) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    int cur = 0;
    for (int i = 0; i < kNavCount; i++) if (s_navY[i] <= s_navScroll + px(48)) cur = i;
    if (s_navPick >= 0) cur = s_navPick;
    const float bw = px(34);
    float x = p.x + px(20) - px(8);   // 첫 아이콘이 패널 내용의 왼쪽 끝과 맞게
    ImGui::PushID("##propsnav");
    for (int i = 0; i < kNavCount; i++) {
        ImGui::SetCursorScreenPos(ImVec2(x, p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##nav", ImVec2(bw, sz.y))) s_navGo = i;
        const bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        char tip[96];
        snprintf(tip, sizeof tip, "%s — %s", kNavTitle[i], kNavTip[i]);
        tooltip(tip);
        const bool on = i == cur;
        if (hv) { dl->AddRectFilled(ImVec2(x, p.y + px(3)), ImVec2(x + bw, p.y + sz.y - px(1)), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        navIcon(dl, i, ImVec2(x + bw * 0.5f, p.y + sz.y * 0.5f - px(1)), on || hv ? col::ink : col::ink3);
        if (on) dl->AddRectFilled(ImVec2(x + px(6), p.y + sz.y - px(3)), ImVec2(x + bw - px(6), p.y + sz.y), col::ink);
        x += bw;
    }
    ImGui::PopID();
    hline(dl, p.x + 1, p.x + sz.x, p.y + sz.y - 1, col::hair2);
}
}  // namespace

static void drawWidgetProps(Widget& w) {
    const float W = ImGui::GetContentRegionAvail().x;
    propsHeader(w, W);
    gap(14);
    navMark(0);
    propsSize(w, W);
    gap(14);
    navMark(1);
    for (int i = 2; i < kNavCount; i++) s_navY[i] = 1e9f;   // 설정에서 위젯 목록이 바뀌어 일찍 나가면 아래 섹션은 이번에 없다
    if (propsSettings(w, W)) return;   // 위젯 목록이 바뀌었다
    gap(14);
    navMark(2);
    propsStyle(w, W);
    gap(14);
    navMark(3);
    propsEvents(w, W);
    gap(14);
    navMark(4);
    propsMotion(w, W);
    gap(14);
    navMark(5);
    propsFlags(w, W);
    gap(24);
}

void drawRight(ImVec2 p, ImVec2 sz) {
    // 위젯 하나를 골랐을 때: 패널 맨 위에 섹션 바로가기 줄(스크롤되지 않는다)
    static int navFor = 0;
    const bool nav = g.extra.empty() && selWidget();
    if (nav) {
        if (navFor != g.sel) { navFor = g.sel; s_navPick = -1; s_navGo = -1; }
        const float navH = px(32);
        drawPropsNav(p, ImVec2(sz.x, navH));
        p.y += navH;
        sz.y -= navH;
    } else navFor = 0;
    ImGui::SetCursorScreenPos(p);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(20), px(16)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(8), px(2)));
    ImGui::BeginChild("##right", sz, ImGuiChildFlags_AlwaysUseWindowPadding, 0);
    pushFont(F.ui, 15);
    if (!g.extra.empty()) {
        drawMultiProps();
    } else if (Widget* w = selWidget()) {
        ImGui::PushID(w->id);
        drawWidgetProps(*w);
        ImGui::PopID();
        // 바로가기: 누른 섹션 머리가 패널 맨 위에 오게
        if (s_navGo >= 0) {
            if (s_navY[s_navGo] < 1e8f) {
                ImGui::SetScrollY(s_navGo == 0 ? 0.f : std::max(0.f, s_navY[s_navGo] - px(10)));   // 첫 섹션은 이름까지 보이게 맨 위로
                s_navPick = s_navGo;
                s_navSettle = 3;
            }
            s_navGo = -1;
        }
        s_navScroll = ImGui::GetScrollY();
        if (s_navSettle > 0) { s_navSettle--; s_navPickScroll = s_navScroll; }
        else if (fabsf(s_navScroll - s_navPickScroll) > 1.f) s_navPick = -1;   // 직접 스크롤했으면 보이는 섹션을 따른다
    } else {
        drawSheetProps();
    }
    ImGui::PopFont();
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}
