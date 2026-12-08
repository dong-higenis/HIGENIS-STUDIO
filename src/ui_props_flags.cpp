// 06 고급(플래그·상태): LVGL 객체 플래그, 시작 상태, 상태 조건(변수), 스크롤, 최소·최대 크기
#include "ui.h"
#include "lvhost.h"
#include "ui_props.h"

#include <algorithm>
#include <cstdio>

namespace {

int bits(int v) {
    int n = 0;
    for (; v; v &= v - 1) n++;
    return n;
}

void groupTitle(const char* t, float W) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 gp = ImGui::GetCursorScreenPos();
    textAt(dl, F.med, 14, gp + ImVec2(0, px(4)), col::ink3, t, 1.f);
    hline(dl, gp.x + textW(F.med, 14, t, 1.f) + px(10), gp.x + W, gp.y + px(14), col::hair);
    ImGui::Dummy(ImVec2(W, px(26)));
}

// 켬·끔 칸 하나: 작은 체크 상자와 LVGL 이름(칸 전체를 누른다). changed: 기본값을 바꿈(빨간 글자)
// 칸에 보이는 한글 이름(순서는 kObjFlags·kObjStates와 같다). LVGL 이름은 풍선 도움말에
const char* const kFlagLabel[] = {"클릭 가능", "클릭 시 포커스", "체크 가능", "스크롤 가능", "스크롤 탄성", "스크롤 관성", "한 항목씩 스크롤",
                                  "가로 스크롤 전달", "세로 스크롤 전달", "포커스 시 스크롤", "방향키로 스크롤", "스냅 대상", "누름 유지",
                                  "이벤트 버블링", "제스처 버블링", "정밀 터치 판정", "레이아웃 제외", "플로팅", "넘침 표시",
                                  "사용자 1", "사용자 2", "사용자 3", "사용자 4"};
const char* const kStateLabel[] = {"체크됨", "비활성", "포커스", "키 포커스", "편집", "호버", "눌림", "스크롤", "사용자 1", "사용자 2", "사용자 3", "사용자 4"};

bool flagCell(const char* id, const LvName& n, const char* label, bool* v, bool changed, float w) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = px(24), box = px(11);
    const bool r = ImGui::InvisibleButton(id, ImVec2(w, h));
    const bool hv = ImGui::IsItemHovered();
    if (r) *v = !*v;
    if (hv) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        dl->AddRectFilled(p, p + ImVec2(w, h), alpha(col::hover, 0.7f));
        char tip[200];
        snprintf(tip, sizeof tip, "%s — %s", n.name, n.ko);
        tooltip(tip);
    }
    const ImVec2 a = ImFloor(ImVec2(p.x + px(1), p.y + (h - box) * 0.5f));
    dl->AddRect(a, a + ImVec2(box, box), hv ? col::ink : col::ink2);
    if (*v) dl->AddRectFilled(a + ImVec2(px(3), px(3)), a + ImVec2(box - px(3), box - px(3)), changed ? col::red : col::ink);
    const float tx = px(1) + box + px(5);
    const std::string s = ellipsize(F.ui, 14, label, w - tx);
    textAt(dl, F.ui, 14, p + ImVec2(tx, px(3)), changed ? col::red : *v ? col::ink : col::ink2, s.c_str());
    return r;
}

void pickRow(Widget& w, const char* label, const char* const* items, int n, int* v) {
    fieldLabel(label, *v != 0);
    pushFont(F.ui, 15);
    if (comboField((std::string("##") + label).c_str(), items[std::clamp(*v, 0, n - 1)], ImGui::GetContentRegionAvail().x)) {
        for (int i = 0; i < n; i++)
            if (ImGui::Selectable(items[i], i == *v) && i != *v) { *v = i; commit(w.name + " " + label + " " + items[i]); }
        endComboField();
    }
    ImGui::PopFont();
}

// 플래그: 미리보기가 알려 준 LVGL 기본 위에 켬·끔을 덧씌운다. 기본과 같게 돌리면 덧씌우기를 지운다
void flagGrid(Widget& w, float W) {
    const int base = std::max(0, lvhost::baseFlags(w.id));
    const float cw = (W - px(6)) * 0.5f;
    for (int i = 0; i < kObjFlagCount; i++) {
        const int bit = 1 << i;
        const bool def = (base & bit) != 0;
        bool v = ((w.x2.flagsOn & bit) || def) && !(w.x2.flagsOff & bit);
        if (i % 2) ImGui::SameLine(0, px(6));
        ImGui::PushID(i);
        if (flagCell("##f", kObjFlags[i], i < (int)(sizeof kFlagLabel / sizeof kFlagLabel[0]) ? kFlagLabel[i] : kObjFlags[i].name, &v, v != def, cw)) {
            w.x2.flagsOn &= ~bit;
            w.x2.flagsOff &= ~bit;
            if (v != def) (v ? w.x2.flagsOn : w.x2.flagsOff) |= bit;
            commit(w.name + " " + kObjFlags[i].name + (v ? " 켬" : " 끔"));
        }
        ImGui::PopID();
    }
}

void stateGrid(Widget& w, float W) {
    const float cw = (W - px(6)) * 0.5f;
    int k = 0;
    for (int i = 0; i < kObjStateCount; i++) {
        if (i == OS_CHECKED && checkedIsField(w.type)) continue;   // 설정의 "체크됨"이 정한다
        const int bit = 1 << i;
        bool v = (w.x2.states & bit) != 0;
        if (k++ % 2) ImGui::SameLine(0, px(6));
        ImGui::PushID(100 + i);
        if (flagCell("##s", kObjStates[i], i < (int)(sizeof kStateLabel / sizeof kStateLabel[0]) ? kStateLabel[i] : kObjStates[i].name, &v, v, cw)) {
            w.x2.states = v ? (w.x2.states | bit) : (w.x2.states & ~bit);
            commit(w.name + " " + kObjStates[i].name + (v ? " 켬" : " 끔"));
        }
        ImGui::PopID();
    }
}

// 상태 조건: HIDDEN·CLICKABLE·CHECKED·DISABLED을 변수 값에 묶는다
void conditionRows(Widget& w) {
    static const char* names[SB_COUNT] = {"HIDDEN", "CLICKABLE", "CHECKED", "DISABLED"};
    if (g.doc.vars.empty()) {
        noteText("변수를 만들면 변수 값에 따라 HIDDEN·CLICKABLE·CHECKED·DISABLED를 켜고 끌 수 있습니다.");
        return;
    }
    for (int k = 0; k < SB_COUNT; k++) {
        StateBind& b = w.sb[k];
        ImGui::PushID(200 + k);
        fieldLabel(names[k], !b.var.empty());
        const float avail = ImGui::GetContentRegionAvail().x;
        const float opW = px(46), valW = px(58), varW = std::max(px(40), avail - opW - valW - px(8));
        pushFont(F.mono, 13);
        const bool ok = b.var.empty() || findVar(g.doc, b.var);
        if (comboField("##var", b.var.empty() ? "없음" : b.var.c_str(), varW)) {
            if (ImGui::Selectable("없음", b.var.empty()) && !b.var.empty()) { b.var.clear(); commit(w.name + " " + names[k] + " 조건 없음"); }
            for (const Var& v : g.doc.vars)
                if ((v.kind == VK_INT || v.kind == VK_BOOL) && ImGui::Selectable(v.name.c_str(), v.name == b.var) && v.name != b.var) {
                    b.var = v.name;
                    commit(w.name + " " + names[k] + " 조건 " + v.name);
                }
            endComboField();
        }
        if (!ok) tooltip("도면에 없는 변수");
        if (!b.var.empty()) {
            ImGui::SameLine(0, px(4));
            if (comboField("##op", sboSym(b.op), opW)) {
                for (int o = 0; o < SBO_COUNT; o++)
                    if (ImGui::Selectable(sboSym(o), o == b.op) && o != b.op) { b.op = o; commit(w.name + " " + names[k] + " 조건 " + sboSym(o)); }
                endComboField();
            }
            ImGui::SameLine(0, px(4));
            char nb[96];
            const int r = scrubInt("##val", "", &b.val, -100000, 100000, valW);
            snprintf(nb, sizeof nb, "%s %s 조건 %d", w.name.c_str(), names[k], b.val);
            handleField(r, nb);
        }
        ImGui::PopFont();
        ImGui::PopID();
    }
    tooltip("변수 값이 조건에 맞으면 켜고 아니면 끕니다. 편집 화면에서는 HIDDEN 조건을 걸지 않습니다.");
}

// 값 말고 다른 것을 변수에: 범위, 선택지, 색. 고를 수 있는 것은 맞는 종류의 변수만

void varPick(Widget& w, const char* label, const char* id, std::string* v, int kind, float width) {
    pushFont(F.mono, 13);
    const bool ok = v->empty() || findVar(g.doc, *v);
    if (comboField(id, v->empty() ? "없음" : v->c_str(), width)) {
        if (ImGui::Selectable("없음", v->empty()) && !v->empty()) { v->clear(); commit(w.name + " " + label + " 바인딩 해제"); }
        for (const Var& x : g.doc.vars)
            if (x.kind == kind && ImGui::Selectable(x.name.c_str(), x.name == *v) && x.name != *v) { *v = x.name; commit(w.name + " " + label + " " + x.name); }
        endComboField();
    }
    ImGui::PopFont();
    if (!ok) tooltip("도면에 없는 변수");
}

void bindRows(Widget& w) {
    if (rangeBindable(w.type)) {
        fieldLabel("최소", !w.bindMin.empty());
        varPick(w, "최소", "##bmin", &w.bindMin, VK_INT, ImGui::GetContentRegionAvail().x);
        tooltip("범위의 최소를 이 정수 변수로 (higenis_bind_range)");
        fieldLabel("최대", !w.bindMax.empty());
        varPick(w, "최대", "##bmax", &w.bindMax, VK_INT, ImGui::GetContentRegionAvail().x);
        tooltip("범위의 최대를 이 정수 변수로 (higenis_bind_range)");
    }
    if (optsBindable(w.type)) {
        fieldLabel("선택지", !w.bindOpts.empty());
        varPick(w, "선택지", "##bopts", &w.bindOpts, VK_STRING, ImGui::GetContentRegionAvail().x);
        tooltip("선택지를 이 문자열 변수로. 줄마다 하나 (higenis_bind_options)");
    }
    fieldLabel("색", !w.bindColor.empty());
    const float avail = ImGui::GetContentRegionAvail().x;
    const float pw = w.bindColor.empty() ? 0.f : px(96);
    varPick(w, "색", "##bcol", &w.bindColor, VK_COLOR, avail - (pw > 0 ? pw + px(4) : 0.f));
    tooltip("이 색 변수가 바뀌면 스타일 색도 바뀝니다 (higenis_bind_style_color)");
    if (pw > 0) {
        ImGui::SameLine(0, px(4));
        pushFont(F.ui, 14);
        if (comboField("##bcolp", bindColorKo(w.bindColorProp), pw)) {
            for (int k = 0; k < 3; k++)
                if (ImGui::Selectable(bindColorKo(k), k == w.bindColorProp) && k != w.bindColorProp) { w.bindColorProp = k; commit(w.name + " 색 바인딩 " + bindColorKo(k)); }
            endComboField();
        }
        ImGui::PopFont();
        tooltip(bindColorLv(w.bindColorProp));
    }
}

void limitRows(Widget& w, float W) {
    const float half = (W - px(16)) * 0.5f;
    struct F2 { const char* id; const char* label; int* v; const char* note; };
    const F2 rows[4] = {{"##minw", "최소 W", &w.x2.minW, "최소 너비"}, {"##maxw", "최대 W", &w.x2.maxW, "최대 너비"},
                        {"##minh", "최소 H", &w.x2.minH, "최소 높이"}, {"##maxh", "최대 H", &w.x2.maxH, "최대 높이"}};
    for (int i = 0; i < 4; i++) {
        if (i % 2) ImGui::SameLine(0, px(16));
        const int r = scrubInt(rows[i].id, rows[i].label, rows[i].v, 0, 4096, half, *rows[i].v == 0);
        char nb[96];
        snprintf(nb, sizeof nb, "%s %s %d", w.name.c_str(), rows[i].note, *rows[i].v);
        handleField(r, nb);
        if (ImGui::IsItemHovered()) tooltip("px. 0이면 제한 없음 (min_width·max_width·min_height·max_height 스타일)");
    }
}

}  // namespace

// 플래그·상태의 한글 이름(이벤트 동작의 플래그·상태 추가·제거에서도 쓴다)
const char* flagLabel(int i) { return i >= 0 && i < (int)(sizeof kFlagLabel / sizeof kFlagLabel[0]) ? kFlagLabel[i] : kObjFlags[std::clamp(i, 0, kObjFlagCount - 1)].name; }
const char* stateLabel(int i) { return i >= 0 && i < (int)(sizeof kStateLabel / sizeof kStateLabel[0]) ? kStateLabel[i] : kObjStates[std::clamp(i, 0, kObjStateCount - 1)].name; }

void propsFlags(Widget& w, float W) {
    int n = bits(w.x2.flagsOn) + bits(w.x2.flagsOff) + bits(w.x2.states) + (w.x2.sbMode != 0) + (w.x2.scrDir != 0) + (w.x2.snapX != 0) + (w.x2.snapY != 0) +
            (w.x2.minW != 0) + (w.x2.maxW != 0) + (w.x2.minH != 0) + (w.x2.maxH != 0);
    for (const StateBind& b : w.sb) n += !b.var.empty();
    n += !w.bindMin.empty() + !w.bindMax.empty() + !w.bindOpts.empty() + !w.bindColor.empty();
    char aside[32];
    snprintf(aside, sizeof aside, "%d개 변경", n);
    // 처음 쓰는 사람은 몰라도 되는 설정이라 접힌 채로 시작한다
    if (!sectionHeader("06", "고급", n ? aside : nullptr, true, "LVGL 플래그, 시작 상태, 스크롤, 크기 제한. 보통은 그대로 둡니다. 빨간 글자: 기본값을 바꾼 것", true)) return;
    groupTitle("플래그", W);
    flagGrid(w, W);
    gap(6);
    groupTitle("시작 상태", W);
    stateGrid(w, W);
    gap(6);
    if (!g.doc.vars.empty()) {   // 변수가 있을 때만
        groupTitle("바인딩", W);
        bindRows(w);
        gap(6);
    }
    groupTitle("상태 조건", W);
    conditionRows(w);
    gap(6);
    groupTitle("스크롤", W);
    static const char* sbm[] = {"기본", "OFF", "ON", "ACTIVE", "AUTO"};
    static const char* dirs[] = {"기본", "NONE", "LEFT", "RIGHT", "TOP", "BOTTOM", "HOR", "VER", "ALL"};
    static const char* snap[] = {"기본", "NONE", "START", "END", "CENTER"};
    pickRow(w, "스크롤바 모드", sbm, 5, &w.x2.sbMode);
    pickRow(w, "스크롤 방향", dirs, 9, &w.x2.scrDir);
    pickRow(w, "스냅 X", snap, 5, &w.x2.snapX);
    pickRow(w, "스냅 Y", snap, 5, &w.x2.snapY);
    gap(6);
    groupTitle("최소·최대 크기", W);
    limitRows(w, W);
}
