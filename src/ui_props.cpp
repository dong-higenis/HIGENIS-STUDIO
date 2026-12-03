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
    if (diffs > 0) snprintf(b, sizeof b, "%s · 고침 %d", rw->compName.c_str(), diffs);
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
    tooltip("컴포넌트: 여러 곳에 넣은 같은 위젯 묶음");
    ImGui::SetNextWindowPos(ImVec2(a.x + aw, a.y + px(24)), ImGuiCond_Always, ImVec2(1.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
    if (ImGui::BeginPopup("##comppop")) {
        ImGui::Dummy(ImVec2(px(240), 0));
        pushFont(F.ui, 15);
        const std::string name = rw->compName;
        snprintf(b, sizeof b, "%d곳", compUsers(g.doc, name));
        if (ImGui::MenuItem("고친 것을 컴포넌트에 반영", b, false, diffs > 0)) {
            const int n = pushComponent(g.doc, s, root);
            commit("컴포넌트 " + name + " 반영");
            showToast("컴포넌트 " + name + " · 다른 곳 " + std::to_string(n) + "개에 반영");
        }
        if (ImGui::MenuItem("컴포넌트대로 되돌리기", nullptr, false, diffs > 0)) { revertComponent(g.doc, s, root); commit(name + " 되돌리기"); }
        if (ImGui::MenuItem("맨 위 고르기", nullptr, false, root != w.id)) setSelection({root});
        ImGui::Separator();
        if (ImGui::MenuItem("연결 끊기")) { unlinkInstance(s, root); commit(rw->name + " 컴포넌트 끊기"); }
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
    if (sectionHeader("01", "정렬", selectionRoots().size() == 1 ? "부모 기준" : "선택 기준", true, "크기 맞추기는 굵은 테두리의 위젯이 기준 (Shift+클릭으로 바꿈)")) {
        alignBar(AO_LEFT, AO_BOTTOM, W);
        gap(6);
        alignBar(AO_DIST_H, AO_SAME_H, W);
    }
    gap(14);
    if (sectionHeader("02", "고른 위젯")) {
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
            tooltip("이 위젯만 고르기");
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
            if (ImGui::Selectable("연결 끊기")) {
                for (int id : ids) if (Widget* w = findWidget(curScreen(), id)) w->styleName.clear();
                commit("위젯 " + std::to_string(ids.size()) + "개 스타일 끊기");
            }
            endComboField();
        }
        ImGui::PopFont();
    }
    gap(14);
    const float half = (W - px(8)) * 0.5f;
    if (lineButton("숨기기 · 보이기", ImVec2(half, px(32)), 0, "H")) toggleHideSelected();
    ImGui::SameLine(0, px(8));
    if (lineButton("잠그기 · 풀기", ImVec2(half, px(32)), 0, "L")) toggleLockSelected();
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
        sectionHeader("01", "치수", w.type == WType::Modal ? "화면 전체" : w.type == WType::TabPage ? "탭이 정함" : w.type == WType::Tile ? "타일 뷰가 정함" : "메뉴가 정함", false);
    } else if (sectionHeader("01", "치수", b)) {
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
        snprintf(b, sizeof b, w.x2.uw ? "%s 폭 %d%%" : "%s 폭 %d", w.name.c_str(), w.x2.uw ? w.x2.pcw : ww);
        handleField(res, b);
        unitBtn("##uw", w.x2.uw, w.x2.pcw, w.x2.seenW, ww, rw(pc), "폭");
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
                commit(w.name + (v ? " 내용 크기" : " 고정 크기"));
            }
            ImGui::SameLine(0, px(6));
            ImVec2 tp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 14, tp + ImVec2(0, px(4)), col::ink2, "내용에 맞춤");
            ImGui::Dummy(ImVec2(px(80), px(26)));
        }
        ImGui::EndGroup();
    }
}

static void drawWidgetProps(Widget& w) {
    const float W = ImGui::GetContentRegionAvail().x;
    propsHeader(w, W);
    gap(14);
    propsSize(w, W);
    gap(14);
    if (propsSettings(w, W)) return;   // 위젯 목록이 바뀌었다
    gap(14);
    propsStyle(w, W);
    gap(14);
    propsEvents(w, W);
    gap(14);
    propsMotion(w, W);
    gap(14);
    propsFlags(w, W);
    gap(24);
}

void drawRight(ImVec2 p, ImVec2 sz) {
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
    } else {
        drawSheetProps();
    }
    ImGui::PopFont();
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}
