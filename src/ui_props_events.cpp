// 오른쪽 패널: 위젯 속성 04 이벤트, 05 움직임
#include "ui.h"
#include "expr.h"
#include "fontface.h"
#include "fontgen.h"
#include "image.h"
#include "lvhost.h"
#include "platform.h"
#include "ui_props.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

// 움직임: 시트가 뜰 때 부품이 움직이는 순서. 도면은 움직임 없이 놓인 모습이고 시운전과 내보낸 코드에서 움직인다
static void drawMotions(Widget& w, float W) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[128];
    int remove = -1;
    const float ind = px(24), iw = W - ind;
    auto indent = [&] { ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(ind, 0)); };
    for (int k = 0; k < (int)w.motions.size(); k++) {
        Motion& m = w.motions[k];
        const MotionInfo& mi = motionInfo(m.kind);
        ImGui::PushID(5000 + k);
        ImVec2 rp = ImGui::GetCursorScreenPos();
        snprintf(b, sizeof b, "%d.", k + 1);
        textAt(dl, F.mono, 13, rp + ImVec2(0, px(5)), col::red, b);
        ImGui::SetCursorScreenPos(rp + ImVec2(ind, 0));
        pushFont(F.ui, 15);
        if (comboField("##kind", mi.ko, iw - px(26))) {
            for (int c = 0; c < MO_COUNT; c++) {
                if (!motionApplies(c, w.type)) continue;
                const MotionInfo& ci = motionInfo(c);
                snprintf(b, sizeof b, "%s  · %s", ci.ko, ci.enter ? "등장" : ci.exit ? "퇴장" : "반복");
                if (ImGui::Selectable(b, c == m.kind) && c != m.kind) {
                    Motion nm = defaultMotion(c);
                    nm.delay = m.delay;
                    m = nm;
                    commit(w.name + " 애니메이션 " + ci.ko);
                }
            }
            endComboField();
        }
        ImGui::PopFont();
        ImGui::SameLine(0, px(4));
        ImVec2 xp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##del", ImVec2(px(22), px(26)))) remove = k;
        const bool dh = ImGui::IsItemHovered();
        const ImVec2 c = xp + ImVec2(px(11), px(13));
        const float kk = px(3.5f);
        dl->AddLine(c - ImVec2(kk, kk), c + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
        dl->AddLine(c + ImVec2(-kk, kk), c + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
        if (dh) tooltip("애니메이션 삭제");

        const float hw = (iw - px(12)) * 0.5f;
        indent();
        int r1 = scrubInt("##delay", "지연 ms", &m.delay, 0, 600000, hw);
        ImGui::SameLine(0, px(12));
        int r2 = scrubInt("##dur", "재생 시간 ms", &m.dur, 1, 60000, hw);
        handleField(std::max(r1, r2), w.name + " 애니메이션 시간");

        indent();
        {
            ImVec2 gp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 14, gp + ImVec2(0, px(4)), col::ink3, "이징");
            ImGui::SetCursorScreenPos(gp + ImVec2(px(38), 0));
            pushFont(F.ui, 15);
            if (comboField("##ease", motionEaseKo(m.ease), iw - px(38))) {
                for (int e = 0; e < ME_COUNT; e++)
                    if (ImGui::Selectable(motionEaseKo(e), e == m.ease) && e != m.ease) { m.ease = e; commit(w.name + " 애니메이션 " + motionEaseKo(e)); }
                endComboField();
            }
            ImGui::PopFont();
        }
        if (mi.usesDir) {
            indent();
            ImVec2 gp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 14, gp + ImVec2(0, px(4)), col::ink3, m.kind == MO_SLIDE_OUT ? "방향" : m.kind == MO_WIPE ? "방향" : "방향");
            ImGui::SetCursorScreenPos(gp + ImVec2(px(58), 0));
            const char* dirs[4] = {"왼쪽", "오른쪽", "위", "아래"};
            int dsel = m.dir;
            if (segTabs("##dir", dirs, 4, &dsel) && dsel != m.dir) { m.dir = dsel; commit(w.name + " 애니메이션 " + motionDirKo(m.kind, dsel)); }
        }
        if (mi.amountKo) {
            indent();
            handleField(scrubInt("##amt", mi.amountKo, &m.amount, mi.amountMin, mi.amountMax, hw), w.name + " 애니메이션 " + mi.amountKo);
            ImGui::SameLine(0, px(12));
        } else indent();
        {
            ImVec2 gp = ImGui::GetCursorScreenPos();
            if (toggleField("##rep", &m.repeat)) commit(w.name + (m.repeat ? " 애니메이션 반복" : " 애니메이션 1회"));
            textAt(dl, F.ui, 14, gp + ImVec2(px(40), px(4)), m.repeat ? col::ink : col::ink3, "반복");
        }
        gap(8);
        ImGui::PopID();
    }
    if (remove >= 0) { w.motions.erase(w.motions.begin() + remove); commit(w.name + " 애니메이션 삭제"); }
    if (textLink("+ 애니메이션 추가")) {
        int end = 0;
        for (auto& m : w.motions) end = std::max(end, motionEnd(m));
        Motion nm = defaultMotion(w.motions.empty() ? MO_FADE_IN : MO_FADE_OUT);
        nm.delay = w.motions.empty() ? 0 : end + 1500;   // 두 번째부터는 잠시 머물렀다가 나간다
        w.motions.push_back(nm);
        commit(w.name + " 애니메이션 추가");
    }
}

// 이 동작을 이 위젯에 할 수 있는가
static bool actFits(int act, const Screen& s, int id) {
    const Widget* o = findWidget(s, id);
    if (!o) return false;
    switch (act) {
    case ACT_CHECK: case ACT_UNCHECK: case ACT_TOGGLE_CHECK: return o->type == WType::Switch || o->type == WType::Checkbox;
    case ACT_SET_VALUE: case ACT_ADD_VALUE:
        return o->type == WType::Slider || o->type == WType::Bar || o->type == WType::Arc || o->type == WType::Roller || o->type == WType::Dropdown;
    default: return true;
    }
}

// 이벤트 한 줄: 종류, 콜백, 이동, 전환, 동작. 지우기를 누르면 true
static bool eventRow(Widget& w, int k, float W) {
    Screen& s = curScreen();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool del = false;
    EventBind& e = w.events[k];
    ImGui::PushID(k);
    ImVec2 rp = ImGui::GetCursorScreenPos();
    char nb[16];
    snprintf(nb, sizeof nb, "%d.", k + 1);
    textAt(dl, F.mono, 13, rp + ImVec2(0, px(5)), col::red, nb);
    ImGui::SetCursorScreenPos(rp + ImVec2(px(24), 0));
    pushFont(F.ui, 15);
    if (comboField("##code", eventKo(e.code), W - px(24) - px(26))) {
        for (int c = 0; c < EV_COUNT; c++) {
            char it[64];
            snprintf(it, sizeof it, "%s  %s", eventKo(c), eventLv(c));
            if (ImGui::Selectable(it, c == e.code)) { e.code = c; commit(w.name + " 이벤트 " + eventKo(c)); }
        }
        endComboField();
    }
    ImGui::PopFont();
    ImGui::SameLine(0, px(4));
    ImVec2 xp = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##del", ImVec2(px(22), px(26)))) del = true;
    bool dh = ImGui::IsItemHovered();
    ImVec2 c = xp + ImVec2(px(11), px(13));
    float kk = px(3.5f);
    dl->AddLine(c - ImVec2(kk, kk), c + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
    dl->AddLine(c + ImVec2(-kk, kk), c + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
    if (dh) tooltip("이벤트 삭제");
    ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(px(24), 0));
    ImVec2 ap = ImGui::GetCursorScreenPos();
    textAt(dl, F.mono, 13, ap + ImVec2(0, px(5)), col::ink3, "→");
    ImGui::SetCursorScreenPos(ap + ImVec2(px(18), 0));
    pushFont(F.mono, 13);
    handleField(fieldText("##cb", &e.cb, W - px(24) - px(18), "on_clicked"), w.name + " 콜백 " + e.cb);
    ImGui::PopFont();
    if (g.doc.screens.size() > 1 || !e.go.empty()) {   // 다른 시트로 옮겨 가기
        ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(px(24), 0));
        ImVec2 gp = ImGui::GetCursorScreenPos();
        const char* gl = "이동";
        textAt(dl, F.ui, 14, gp + ImVec2(0, px(4)), col::ink3, gl);
        ImGui::SetCursorScreenPos(gp + ImVec2(px(38), 0));
        pushFont(F.ui, 15);
        if (comboField("##go", e.go.empty() ? "없음" : e.go.c_str(), W - px(24) - px(38))) {
            if (ImGui::Selectable("없음", e.go.empty())) { e.go.clear(); commit(w.name + " 이동 없음"); }
            for (int si = 0; si < (int)g.doc.screens.size(); si++) {
                if (si == g.screen) continue;
                char it[96];
                snprintf(it, sizeof it, "%02d  %s", si + 1, g.doc.screens[si].name.c_str());
                if (ImGui::Selectable(it, g.doc.screens[si].name == e.go)) { e.go = g.doc.screens[si].name; commit(w.name + " 이동 → " + e.go); }
            }
            endComboField();
        }
        ImGui::PopFont();
    }
    const float lw = W - px(24) - px(38);   // 이름표 오른쪽 칸 너비
    auto rowLabel = [&](const char* t) {
        ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(px(24), 0));
        ImVec2 tp = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, tp + ImVec2(0, px(4)), col::ink3, t);
        ImGui::SetCursorScreenPos(tp + ImVec2(px(38), 0));
    };
    if (!e.go.empty()) {   // 시트를 옮길 때의 전환 효과
        rowLabel("전환");
        const float cw = e.anim == TR_NONE ? lw : floorf(lw * 0.58f);
        pushFont(F.ui, 15);
        if (comboField("##anim", transKo(e.anim), cw)) {
            for (int a = 0; a < TR_COUNT; a++)
                if (ImGui::Selectable(transKo(a), a == e.anim)) { e.anim = a; commit(w.name + " 전환 " + transKo(a)); }
            endComboField();
        }
        ImGui::PopFont();
        if (e.anim != TR_NONE) {
            ImGui::SameLine(0, px(8));
            handleField(scrubInt("##ams", "ms", &e.animMs, 0, 5000, lw - cw - px(8)), w.name + " 전환 시간");
        }
    }
    {   // 코드 없이 하는 동작
        rowLabel("동작");
        pushFont(F.ui, 15);
        if (comboField("##act", actKo(e.act), lw)) {
            for (int a = 0; a < ACT_COUNT; a++) {
                if (a == ACT_SHOW || a == ACT_VAR_SET || a == ACT_STYLE_ADD) ImGui::Separator();
                if (ImGui::Selectable(actKo(a), a == e.act) && a != e.act) {
                    e.act = a;
                    if (actOnVar(a) && !findVar(g.doc, e.var) && !g.doc.vars.empty()) e.var = g.doc.vars[0].name;
                    if (!actOnVar(a) && a != ACT_NONE && !actFits(a, s, e.target)) {
                        e.target = 0;
                        for (auto& o : s.widgets) if (actFits(a, s, o.id)) { e.target = o.id; break; }
                    }
                    if (a == ACT_ADD_VALUE || a == ACT_VAR_ADD) e.val = e.val ? e.val : 1;
                    if (actUsesStyle(a) && !findStyle(g.doc, e.var)) e.var = g.doc.styles.empty() ? "" : g.doc.styles[0].name;
                    if (a == ACT_THEME) e.val = g.doc.themes.size() > 1 ? 1 : 0;
                    commit(w.name + " 동작 " + actKo(a));
                }
            }
            endComboField();
        }
        ImGui::PopFont();
        if (e.act == ACT_THEME) {   // 대상 위젯 없이 테마만 고른다
            ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(px(62), 0));
            pushFont(F.ui, 15);
            const std::string pv = e.val >= 0 && e.val < (int)g.doc.themes.size() ? g.doc.themes[e.val] : std::string("테마 선택");
            if (comboField("##theme", pv.c_str(), lw)) {
                for (int t = 0; t < (int)g.doc.themes.size(); t++)
                    if (ImGui::Selectable(g.doc.themes[t].c_str(), t == e.val)) { e.val = t; commit(w.name + " 동작 테마 " + g.doc.themes[t]); }
                if (g.doc.themes.size() < 2) ImGui::TextDisabled("색 테마가 없습니다 (시트 속성의 색에서 만듭니다)");
                endComboField();
            }
            ImGui::PopFont();
        } else if (e.act != ACT_NONE) {
            ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(px(62), 0));
            const bool uv = actUsesVal(e.act) || actUsesStyle(e.act);
            // 변수 동작은 값 칸(식)을 넓게
            const float tw = uv ? floorf(lw * (actOnVar(e.act) ? 0.36f : 0.58f)) : lw;
            const Widget* tg = actOnVar(e.act) ? nullptr : findWidget(s, e.target);
            const std::string pv = actOnVar(e.act) ? (findVar(g.doc, e.var) ? e.var : std::string("변수 선택")) : (tg ? tg->name : std::string("위젯 선택"));
            pushFont(F.ui, 15);
            if (comboField("##tgt", pv.c_str(), tw)) {
                if (actOnVar(e.act)) {
                    for (auto& v : g.doc.vars)
                        if (ImGui::Selectable(v.name.c_str(), v.name == e.var)) {
                            const Var* was = findVar(g.doc, e.var);
                            if (!was || was->kind != v.kind) { e.expr.clear(); e.val = e.act == ACT_VAR_ADD ? 1 : 0; }   // 종류가 바뀌면 값을 비운다
                            e.var = v.name;
                            commit(w.name + " 동작 대상 " + v.name);
                        }
                    if (!g.doc.vars.empty()) ImGui::Separator();
                    if (ImGui::Selectable("+ 새 변수")) { e.var = addVar(g.doc, "value"); commit("변수 " + e.var + " 추가"); }
                } else {
                    for (auto& o : s.widgets)
                        if (actFits(e.act, s, o.id)) {
                            char it[96];
                            snprintf(it, sizeof it, "%02d  %s", widgetNumber(o.id), o.name.c_str());
                            if (ImGui::Selectable(it, o.id == e.target)) { e.target = o.id; commit(w.name + " 동작 대상 " + o.name); }
                        }
                }
                endComboField();
            }
            ImGui::PopFont();
            if (actUsesStyle(e.act)) {   // 붙이거나 뗄 공유 스타일
                ImGui::SameLine(0, px(8));
                pushFont(F.ui, 15);
                if (comboField("##astyle", e.var.empty() ? "스타일" : e.var.c_str(), lw - tw - px(8))) {
                    for (const SharedStyle& ss : g.doc.styles)
                        if (ImGui::Selectable(ss.name.c_str(), ss.name == e.var)) { e.var = ss.name; commit(w.name + " 동작 스타일 " + ss.name); }
                    if (g.doc.styles.empty()) ImGui::TextDisabled("공유 스타일이 없습니다");
                    endComboField();
                }
                ImGui::PopFont();
            } else if (uv && actOnVar(e.act)) {   // 변수: 숫자나 식, 문자열은 글, 색은 색
                ImGui::SameLine(0, px(8));
                const Var* v = findVar(g.doc, e.var);
                const int kind = v ? v->kind : VK_INT;
                const float vw = lw - tw - px(8);
                if (kind == VK_COLOR) {
                    const int r = colorField("##acol", &e.val, true, e.val, vw, false);
                    if (r == 1 || r == 2) handleField(r, w.name + " 동작 값");
                } else {
                    std::string t = kind == VK_STRING || !e.expr.empty() ? e.expr : std::to_string(e.val);
                    pushFont(F.mono, 14);
                    const int r = fieldText("##aexpr", &t, vw, kind == VK_STRING ? "글" : "값 또는 식");
                    ImGui::PopFont();
                    if (r) {
                        int n = 0;
                        if (kind != VK_STRING && expr::plainInt(t, n)) { e.val = n; e.expr.clear(); }
                        else e.expr = t;
                    }
                    handleField(r, w.name + " 동작 값 " + t);
                    std::string err;
                    if (kind == VK_STRING) tooltip("넣을 글. \\n은 줄바꿈");
                    else if (!e.expr.empty() && !expr::check(e.expr, varLookup(g.doc), err)) tooltip(("식 오류: " + err).c_str());
                    else if (!e.expr.empty()) tooltip(e.expr.c_str());   // 칸보다 긴 식도 다 보이게
                    else tooltip("숫자나 식: 변수 이름, + - * / %, 비교, && ||, ?:, min max abs round");
                }
            } else if (uv) {
                ImGui::SameLine(0, px(8));
                const bool add = e.act == ACT_ADD_VALUE || e.act == ACT_VAR_ADD;
                handleField(scrubInt("##aval", add ? "+" : "=", &e.val, -100000, 100000, lw - tw - px(8)), w.name + " 동작 값");
            }
        }
    }
    gap(6);
    ImGui::PopID();
    return del;
}

// 04 이벤트
void propsEvents(Widget& w, float W) {
    char b[160];
    snprintf(b, sizeof b, "%d건", (int)w.events.size());
    if (sectionHeader("04", "이벤트", b)) {
        int remove = -1;
        for (int k = 0; k < (int)w.events.size(); k++)
            if (eventRow(w, k, W)) remove = k;
        if (remove >= 0) { w.events.erase(w.events.begin() + remove); commit(w.name + " 이벤트 삭제"); }
        if (textLink("+ 이벤트 추가")) {
            int code = (w.type == WType::Button) ? EV_CLICKED : EV_VALUE_CHANGED;
            w.events.push_back({code, "on_" + w.name + (code == EV_CLICKED ? "_clicked" : "_changed")});
            commit(w.name + " 이벤트 추가");
        }
    }
}

// 05 움직임
void propsMotion(Widget& w, float W) {
    char b[160];
    if (w.motions.empty()) snprintf(b, sizeof b, "없음");
    else snprintf(b, sizeof b, "%d개 · %.1f초", (int)w.motions.size(), [&] { int e = 0; for (auto& m : w.motions) e = std::max(e, motionEnd(m)); return e / 1000.0; }());
    if (sectionHeader("05", "애니메이션", b, true, "도면에는 정지 상태로 표시됩니다. 애니메이션은 시뮬레이터(F5)에서 재생됩니다.")) drawMotions(w, W);
}
