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

// 화면 전환 효과 목록: 이름 · 설명(LVGL 이름), 페이드·슬라이드·오버레이·슬라이드 아웃마다 구분선
void transCombo(const char* id, int* anim, float w, const std::string& what) {
    pushFont(F.ui, 15);
    if (comboField(id, transKo(*anim), w)) {
        const char* names[TR_COUNT];
        const char* whats[TR_COUNT];
        for (int i = 0; i < TR_COUNT; i++) { names[i] = transKo(kTransOrder[i]); whats[i] = transWhat(kTransOrder[i]); }
        describedItemsWidth(names, whats, TR_COUNT);
        for (int i = 0; i < TR_COUNT; i++) {
            const int a = kTransOrder[i];
            if (i == 1 || i == 3 || i == 7 || i == 11) ImGui::Separator();
            if (describedItem(names[i], whats[i], false, a == *anim) && a != *anim) { *anim = a; commit(what + " " + transKo(a)); }
        }
        endComboField();
    }
    ImGui::PopFont();
    tooltip(transWhat(*anim));
}

// 이 동작을 이 위젯에 할 수 있는가
static bool actFits(int act, const Screen& s, int id) {
    const Widget* o = findWidget(s, id);
    return o && actFitsType(act, o->type);
}

// 위젯을 고르는 칸(같은 시트에서 fits가 참인 것만)
template <class Fits>
static void widgetPick(const char* id, int* target, float w, const char* none, const std::string& owner, const char* what, Fits fits) {
    Screen& s = curScreen();
    const Widget* tg = findWidget(s, *target);
    pushFont(F.ui, 15);
    if (comboField(id, tg ? tg->name.c_str() : none, w)) {
        for (auto& o : s.widgets)
            if (fits(o)) {
                char it[96];
                snprintf(it, sizeof it, "%02d  %s", widgetNumber(o.id), o.name.c_str());
                if (ImGui::Selectable(it, o.id == *target)) { *target = o.id; commit(owner + " " + what + " " + o.name); }
            }
        endComboField();
    }
    ImGui::PopFont();
}

// 숫자나 식을 적는 칸(변수 동작, 속성 설정·애니메이션). 정수만이면 val, 아니면 expr
static void numExprField(EventBind& e, const std::string& owner, float w, const char* hint, const char* help) {
    std::string t = !e.expr.empty() ? e.expr : std::to_string(e.val);
    pushFont(F.mono, 14);
    const int r = fieldText("##aexpr", &t, w, hint);
    ImGui::PopFont();
    if (r) {
        int n = 0;
        if (expr::plainInt(t, n)) { e.val = n; e.expr.clear(); }
        else e.expr = t;
    }
    handleField(r, owner + " 동작 값 " + t);
    std::string err;
    if (!e.expr.empty() && !expr::check(e.expr, varLookup(g.doc), err)) tooltip(("식 오류: " + err).c_str());
    else if (!e.expr.empty()) tooltip(e.expr.c_str());   // 칸보다 긴 식도 다 보이게
    else tooltip(help);
}

// 이동·전환·동작 칸(이벤트 줄과 로직 노드가 함께 쓴다). ind: 이름표의 들여쓰기.
// go: 이동 칸을 -1 시트가 여럿이거나 정했을 때만, 0 숨김, 1 늘 보인다. act: 동작 칸을 보인다
void eventFields(EventBind& e, const std::string& owner, float W, float ind, int go, bool act) {
    Screen& s = curScreen();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float lw = W - ind - px(38);   // 이름표 오른쪽 칸 너비
    auto rowLabel = [&](const char* t) {
        ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(ind, 0));
        ImVec2 tp = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, tp + ImVec2(0, px(4)), col::ink3, t);
        ImGui::SetCursorScreenPos(tp + ImVec2(px(38), 0));
    };
    auto indent2 = [&] { ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(ind + px(38), 0)); };
    if (go > 0 || (go < 0 && (g.doc.screens.size() > 1 || !e.go.empty()))) {   // 다른 시트로 이동
        rowLabel("이동");
        pushFont(F.ui, 15);
        const std::string gl = e.go.empty() ? "없음" : e.go == kGoBack ? "← 이전 시트" : e.go;
        if (comboField("##go", gl.c_str(), lw)) {
            if (ImGui::Selectable("없음", e.go.empty())) { e.go.clear(); commit(owner + " 이동 없음"); }
            if (ImGui::Selectable("← 이전 시트", e.go == kGoBack)) { e.go = kGoBack; commit(owner + " 이동 → 이전 시트"); }
            if (ImGui::IsItemHovered()) tooltip("이 시트로 오기 전의 시트 (화면 스택)");
            ImGui::Separator();
            for (int si = 0; si < (int)g.doc.screens.size(); si++) {
                if (si == g.screen) continue;
                char it[96];
                snprintf(it, sizeof it, "%02d  %s", si + 1, g.doc.screens[si].name.c_str());
                if (ImGui::Selectable(it, g.doc.screens[si].name == e.go)) { e.go = g.doc.screens[si].name; commit(owner + " 이동 → " + e.go); }
            }
            endComboField();
        }
        ImGui::PopFont();
    }
    if (!e.go.empty() && go != 0) {   // 시트를 옮길 때의 전환 효과
        rowLabel("전환");
        transCombo("##anim", &e.anim, lw, owner + " 전환");
        if (e.anim != TR_NONE) {   // 시간과 지연
            indent2();
            const float sw = floorf((lw - px(8)) * 0.5f);
            handleField(scrubInt("##ams", "ms", &e.animMs, 0, 5000, sw), owner + " 전환 시간");
            tooltip("전환 시간 (ms)");
            ImGui::SameLine(0, px(8));
            handleField(scrubInt("##adl", "지연 ms", &e.animDelay, 0, 10000, lw - sw - px(8)), owner + " 전환 지연");
            tooltip("전환을 시작하기 전에 기다리는 시간 (ms)");
        }
    }
    if (act) {   // 코드 없이 하는 동작
        rowLabel("동작");
        pushFont(F.ui, 15);
        if (comboField("##act", actKo(e.act), lw)) {
            const char* names[ACT_COUNT];
            const char* whats[ACT_COUNT];
            int n = 0;
            for (int i = 0; i < kActOrderCount; i++) if (kActOrder[i] >= 0) { names[n] = actKo(kActOrder[i]); whats[n] = actWhat(kActOrder[i]); n++; }
            describedItemsWidth(names, whats, n);
            for (int i = 0; i < kActOrderCount; i++) {
                const int a = kActOrder[i];
                if (a < 0) { ImGui::Separator(); continue; }
                if (describedItem(actKo(a), actWhat(a), false, a == e.act) && a != e.act) {
                    e.act = a;
                    if (actOnVar(a) && !findVar(g.doc, e.var) && !g.doc.vars.empty()) e.var = g.doc.vars[0].name;
                    if (!actOnVar(a) && a != ACT_NONE && a != ACT_THEME && !actFits(a, s, e.target)) {
                        e.target = 0;
                        for (auto& o : s.widgets) if (actFits(a, s, o.id)) { e.target = o.id; break; }
                    }
                    e.expr.clear();
                    e.prop = 0;
                    if (a == ACT_ADD_VALUE || a == ACT_VAR_ADD) e.val = e.val ? e.val : 1;
                    if (actUsesStyle(a) && !findStyle(g.doc, e.var)) e.var = g.doc.styles.empty() ? "" : g.doc.styles[0].name;
                    if (a == ACT_THEME) e.val = g.doc.themes.size() > 1 ? 1 : 0;
                    if (a == ACT_STATE_ADD || a == ACT_STATE_REMOVE) e.prop = OS_DISABLED;   // 가장 흔한 것
                    if (a == ACT_SET_PROP || a == ACT_ANIM_PROP) {
                        const Widget* tw = findWidget(s, e.target);
                        e.val = tw ? tw->x : 0;
                    }
                    if (a == ACT_KB_TEXTAREA) {
                        e.target2 = 0;
                        for (auto& o : s.widgets) if (o.type == WType::Textarea) { e.target2 = o.id; break; }
                    }
                    commit(owner + " 동작 " + actKo(a));
                }
            }
            endComboField();
        }
        ImGui::PopFont();
        if (ImGui::IsItemHovered() && e.act != ACT_NONE) tooltip(actWhat(e.act));
        if (e.act == ACT_THEME) {   // 대상 위젯 없이 테마만 고른다
            indent2();
            pushFont(F.ui, 15);
            const std::string pv = e.val >= 0 && e.val < (int)g.doc.themes.size() ? g.doc.themes[e.val] : std::string("테마 선택");
            if (comboField("##theme", pv.c_str(), lw)) {
                for (int t = 0; t < (int)g.doc.themes.size(); t++)
                    if (ImGui::Selectable(g.doc.themes[t].c_str(), t == e.val)) { e.val = t; commit(owner + " 동작 테마 " + g.doc.themes[t]); }
                if (g.doc.themes.size() < 2) ImGui::TextDisabled("색 테마가 없습니다 (시트 속성의 색에서 만듭니다)");
                endComboField();
            }
            ImGui::PopFont();
        } else if (actOnVar(e.act)) {   // 변수: 숫자나 식, 문자열은 텍스트, 색은 색
            indent2();
            const bool uv = actUsesVal(e.act);
            const float tw = uv ? floorf(lw * 0.36f) : lw;
            pushFont(F.ui, 15);
            if (comboField("##tgt", findVar(g.doc, e.var) ? e.var.c_str() : "변수 선택", tw)) {
                for (auto& v : g.doc.vars)
                    if (ImGui::Selectable(v.name.c_str(), v.name == e.var)) {
                        const Var* was = findVar(g.doc, e.var);
                        if (!was || was->kind != v.kind) { e.expr.clear(); e.val = e.act == ACT_VAR_ADD ? 1 : 0; }   // 종류가 바뀌면 값을 비운다
                        e.var = v.name;
                        commit(owner + " 동작 대상 " + v.name);
                    }
                if (!g.doc.vars.empty()) ImGui::Separator();
                if (ImGui::Selectable("+ 새 변수")) { e.var = addVar(g.doc, "value"); commit("변수 " + e.var + " 추가"); }
                endComboField();
            }
            ImGui::PopFont();
            if (uv) {
                ImGui::SameLine(0, px(8));
                const Var* v = findVar(g.doc, e.var);
                const int kind = v ? v->kind : VK_INT;
                const float vw = lw - tw - px(8);
                if (kind == VK_COLOR) {
                    const int r = colorField("##acol", &e.val, true, e.val, vw, false);
                    if (r == 1 || r == 2) handleField(r, owner + " 동작 값");
                } else if (kind == VK_STRING) {
                    std::string t = e.expr;
                    pushFont(F.mono, 14);
                    const int r = fieldText("##atext", &t, vw, "텍스트");
                    ImGui::PopFont();
                    if (r) e.expr = t;
                    handleField(r, owner + " 동작 값 " + t);
                    tooltip("넣을 텍스트. \\n은 줄바꿈");
                } else numExprField(e, owner, vw, "값 또는 식", "숫자나 식: 변수 이름, + - * / %, 비교, && ||, ?:, min max abs round");
            }
        } else if (e.act != ACT_NONE) {   // 위젯 동작: 대상 위젯 + 동작마다 다른 칸
            indent2();
            const bool side = actUsesStyle(e.act) || e.act == ACT_SET_VALUE || e.act == ACT_ADD_VALUE || e.act == ACT_FLAG_ADD || e.act == ACT_FLAG_REMOVE ||
                              e.act == ACT_STATE_ADD || e.act == ACT_STATE_REMOVE || e.act == ACT_SET_PROP || e.act == ACT_ANIM_PROP || e.act == ACT_KB_TEXTAREA;
            const float tw = side ? floorf(lw * 0.5f) : lw;
            const int act = e.act;
            widgetPick("##tgt", &e.target, tw, "위젯 선택", owner, "동작 대상", [&](const Widget& o) { return actFitsType(act, o.type); });
            const float rw = lw - tw - px(8);
            if (side) ImGui::SameLine(0, px(8));
            if (actUsesStyle(e.act)) {   // 추가하거나 제거할 공유 스타일
                pushFont(F.ui, 15);
                if (comboField("##astyle", e.var.empty() ? "스타일" : e.var.c_str(), rw)) {
                    for (const SharedStyle& ss : g.doc.styles)
                        if (ImGui::Selectable(ss.name.c_str(), ss.name == e.var)) { e.var = ss.name; commit(owner + " 동작 스타일 " + ss.name); }
                    if (g.doc.styles.empty()) ImGui::TextDisabled("공유 스타일이 없습니다");
                    endComboField();
                }
                ImGui::PopFont();
            } else if (e.act == ACT_SET_VALUE || e.act == ACT_ADD_VALUE) {
                const bool add = e.act == ACT_ADD_VALUE;
                handleField(scrubInt("##aval", add ? "+" : "=", &e.val, -100000, 100000, rw), owner + " 동작 값");
                const Widget* tg = findWidget(s, e.target);
                if (ImGui::IsItemHovered() && tg && (tg->type == WType::Tabview || tg->type == WType::Tileview)) tooltip(tg->type == WType::Tabview ? "탭 번호 (0부터)" : "타일 번호 (0부터, 부품표 순서)");
            } else if (e.act == ACT_FLAG_ADD || e.act == ACT_FLAG_REMOVE || e.act == ACT_STATE_ADD || e.act == ACT_STATE_REMOVE) {
                const bool fl = e.act == ACT_FLAG_ADD || e.act == ACT_FLAG_REMOVE;
                const int n = fl ? kObjFlagCount : kObjStateCount;
                const int cur = std::clamp(e.prop, 0, n - 1);
                pushFont(F.ui, 15);
                if (comboField("##aflag", fl ? flagLabel(cur) : stateLabel(cur), rw)) {
                    std::vector<const char*> names, whats;
                    for (int i = 0; i < n; i++) { names.push_back(fl ? flagLabel(i) : stateLabel(i)); whats.push_back(fl ? kObjFlags[i].name : kObjStates[i].name); }
                    describedItemsWidth(names.data(), whats.data(), n);
                    for (int i = 0; i < n; i++)
                        if (describedItem(names[i], whats[i], false, i == cur) && i != e.prop) { e.prop = i; commit(owner + " 동작 " + whats[i]); }
                    endComboField();
                }
                ImGui::PopFont();
                if (ImGui::IsItemHovered()) tooltip(fl ? (std::string(kObjFlags[cur].name) + " — " + kObjFlags[cur].ko).c_str()
                                                       : (std::string(kObjStates[cur].name) + " — " + kObjStates[cur].ko).c_str());
            } else if (e.act == ACT_SET_PROP || e.act == ACT_ANIM_PROP) {
                const Widget* tg = findWidget(s, e.target);
                pushFont(F.ui, 15);
                if (comboField("##aprop", apKo(e.prop), rw)) {
                    const char* names[AP_COUNT];
                    const char* whats[AP_COUNT];
                    for (int i = 0; i < AP_COUNT; i++) { names[i] = apKo(i); whats[i] = apWhat(i); }
                    describedItemsWidth(names, whats, AP_COUNT);
                    for (int i = 0; i < AP_COUNT; i++) {
                        if (tg && !apFits(i, tg->type)) continue;
                        if (describedItem(names[i], whats[i], false, i == e.prop) && i != e.prop) {
                            e.prop = i;
                            e.expr.clear();
                            e.val = i == AP_OPA ? 255 : i == AP_SCALE ? 256 : 0;
                            if (tg && i == AP_X) e.val = tg->x;
                            if (tg && i == AP_Y) e.val = tg->y;
                            if (tg && i == AP_WIDTH) e.val = tg->w;
                            if (tg && i == AP_HEIGHT) e.val = tg->h;
                            commit(owner + " 동작 속성 " + names[i]);
                        }
                    }
                    endComboField();
                }
                ImGui::PopFont();
                if (ImGui::IsItemHovered()) tooltip(apWhat(e.prop));
                indent2();
                const char* help = "숫자나 식: 변수 이름, + - * / %, 비교, && ||, ?:, min max abs round";
                if (e.act == ACT_SET_PROP) numExprField(e, owner, lw, "값 또는 식", help);
                else {   // 목표 값, 시간, 이징
                    const float vw = floorf(lw * 0.5f);
                    numExprField(e, owner, vw, "목표 값", help);
                    ImGui::SameLine(0, px(8));
                    handleField(scrubInt("##adur", "ms", &e.dur, 1, 60000, lw - vw - px(8)), owner + " 애니메이션 시간");
                    indent2();
                    pushFont(F.ui, 15);
                    if (comboField("##aease", motionEaseKo(e.ease), lw)) {
                        for (int i = 0; i < ME_COUNT; i++)
                            if (ImGui::Selectable(motionEaseKo(i), i == e.ease) && i != e.ease) { e.ease = i; commit(owner + " 이징 " + motionEaseKo(i)); }
                        endComboField();
                    }
                    ImGui::PopFont();
                    if (ImGui::IsItemHovered()) tooltip("이징");
                }
            } else if (e.act == ACT_KB_TEXTAREA) {
                widgetPick("##ata", &e.target2, rw, "텍스트 영역", owner, "키보드 연결", [](const Widget& o) { return o.type == WType::Textarea; });
            } else if (e.act == ACT_SET_TEXT) {
                indent2();
                std::string t = e.expr;
                pushFont(F.mono, 14);
                const int r = fieldText("##atext", &t, lw, "텍스트");
                ImGui::PopFont();
                if (r) e.expr = t;
                handleField(r, owner + " 동작 텍스트 " + t);
                tooltip("넣을 텍스트. \\n은 줄바꿈");
            }
        }
    }
}

// 이벤트 한 줄: 종류, 콜백, 이동, 전환, 동작. 삭제를 누르면 true. sheet: 시트(화면 객체)의 이벤트
static bool eventRow(std::vector<EventBind>& evs, int k, float W, const std::string& owner, bool sheet) {
    Screen& s = curScreen();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool del = false;
    EventBind& e = evs[k];
    ImGui::PushID(k);
    ImVec2 rp = ImGui::GetCursorScreenPos();
    char nb[16];
    snprintf(nb, sizeof nb, "%d.", k + 1);
    textAt(dl, F.mono, 13, rp + ImVec2(0, px(5)), col::red, nb);
    ImGui::SetCursorScreenPos(rp + ImVec2(px(24), 0));
    pushFont(F.ui, 15);
    if (comboField("##code", eventKo(e.code), W - px(24) - px(26))) {   // LVGL 이벤트 이름 · 한 줄 설명. 묶음마다 구분선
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
        int prevGroup = -1, j = 0;
        for (int i = 0; i < EV_COUNT; i++) {
            const int c = kEventOrder[i];
            if (sheet ? !eventForSheet(c) : !eventForWidget(c)) continue;
            const EventInfo& ei = eventInfo(c);
            if (prevGroup >= 0 && ei.group != prevGroup) ImGui::Separator();
            prevGroup = ei.group;
            if (describedItem(ei.name, wp[j++], false, c == e.code) && c != e.code) { e.code = c; commit(owner + " 이벤트 " + ei.name); }
        }
        endComboField();
    }
    ImGui::PopFont();
    if (ImGui::IsItemHovered()) tooltip(eventInfo(e.code).what);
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
    const std::string cbHint = std::string("on_") + eventKey(e.code);
    handleField(fieldText("##cb", &e.cb, W - px(24) - px(18), cbHint.c_str()), owner + " 콜백 " + e.cb);
    ImGui::PopFont();
    eventFields(e, owner, W, px(24), -1, true);
    gap(6);
    ImGui::PopID();
    return del;
}

// 이벤트 줄들과 "+ 이벤트 추가" (위젯과 시트가 함께 쓴다)
void eventList(std::vector<EventBind>& evs, const std::string& owner, bool sheet, float W) {
    int remove = -1;
    for (int k = 0; k < (int)evs.size(); k++)
        if (eventRow(evs, k, W, owner, sheet)) remove = k;
    if (remove >= 0) { evs.erase(evs.begin() + remove); commit(owner + " 이벤트 삭제"); }
}

// 04 이벤트
void propsEvents(Widget& w, float W) {
    char b[160];
    snprintf(b, sizeof b, "%d건", (int)w.events.size());
    if (sectionHeader("04", "이벤트", b)) {
        eventList(w.events, w.name, false, W);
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
