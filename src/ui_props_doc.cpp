// 오른쪽 패널: 시트·도면 속성, 공유 스타일, 팔레트, 언어, 변수, 컴포넌트
#include "ui.h"
#include "backdrop.h"
#include "fontface.h"
#include "fontgen.h"
#include "lvhost.h"
#include "ui_props.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

// 움직임 공정표: 시트의 움직임을 시간 축에 늘어놓는다. 줄을 누르면 그 부품을 고른다
static void drawMotionChart(Screen& s, float W) {
    std::vector<const Widget*> rows;
    for (auto& w : s.widgets) if (!w.motions.empty()) rows.push_back(&w);
    const bool next = !s.next.empty() && s.nextMs > 0;
    if (rows.empty() && !next) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[128];
    int T = std::max(sheetMotionEnd(s), next ? s.nextMs : 0);
    T = std::max(1000, (T + 999) / 1000 * 1000);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float nameW = px(86), x0 = p.x + nameW, tw = W - nameW - px(6), headH = px(18), rowH = px(20);
    int step = 500;   // 눈금 글자가 겹치지 않을 만큼 띄운다
    for (int c : {500, 1000, 2000, 5000, 10000, 30000, 60000}) { step = c; if (tw * (float)c / (float)T >= px(30)) break; }
    const float y0 = p.y + headH, y1 = y0 + rowH * (float)std::max<size_t>(rows.size(), 1);
    auto X = [&](int ms) { return x0 + tw * (float)std::min(ms, T) / (float)T; };
    for (int t = 0; t <= T; t += step) {
        const float x = floorf(X(t)) + 0.5f;
        vline(dl, x, y0 - px(3), y1, t == 0 ? col::hair2 : col::hair);
        if (t % 1000) snprintf(b, sizeof b, "%.1f", t / 1000.0);
        else snprintf(b, sizeof b, "%ds", t / 1000);
        const float lw = textW(F.mono, 11, b);
        textAt(dl, F.mono, 11, ImVec2(std::min(x - lw * 0.5f, p.x + W - lw), p.y), col::ink3, b);
    }
    hline(dl, p.x, p.x + W, y1, col::hair2);
    {   // 눈금 줄을 누르거나 끌면 그 순간의 모습을 도면에 그린다
        ImGui::SetCursorScreenPos(ImVec2(x0 - px(4), p.y));
        ImGui::InvisibleButton("##scrub", ImVec2(tw + px(8), headH));
        if (ImGui::IsItemHovered()) { ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW); tooltip("끌어서 그 순간의 모습 보기"); }
        if (ImGui::IsItemActive()) {
            int t = (int)lroundf((ImGui::GetIO().MousePos.x - x0) / tw * (float)T / 50.f) * 50;
            t = ImClamp(t, 0, T);
            if (t != g.motionT) { g.motionT = t; g.needsBuild = true; }
        }
    }
    if (g.motionT >= 0) {
        const float x = floorf(X(g.motionT)) + 0.5f;
        vline(dl, x, p.y + px(12), y1, col::red, 1.4f);
        dl->AddTriangleFilled(ImVec2(x - px(4), p.y + px(10)), ImVec2(x + px(4), p.y + px(10)), ImVec2(x, p.y + px(15)), col::red);
    }
    std::string tip;
    for (size_t i = 0; i < rows.size(); i++) {
        const Widget& w = *rows[i];
        const float y = y0 + rowH * (float)i;
        ImGui::SetCursorScreenPos(ImVec2(p.x, y));
        ImGui::PushID(w.id);
        if (ImGui::InvisibleButton("##row", ImVec2(W, rowH))) selectWidget(w.id);
        const bool hov = ImGui::IsItemHovered();
        ImGui::PopID();
        if (hov) { dl->AddRectFilled(ImVec2(p.x - px(4), y), ImVec2(p.x + W, y + rowH), alpha(col::hover, 0.9f)); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        const bool sel = g.sel == w.id;
        textAt(dl, F.ui, 13, ImVec2(p.x, y + px(3)), sel ? col::red : col::ink2, ellipsize(F.ui, 13, w.name, nameW - px(8)).c_str());
        for (const Motion& m : w.motions) {
            const MotionInfo& mi = motionInfo(m.kind);
            const float a = X(m.delay), e = std::max(X(motionEnd(m)), a + px(3));
            const ImVec2 ta(a, y + px(5)), tb(e, y + rowH - px(5));
            const ImU32 c = sel ? col::red : col::ink;
            if (mi.exit) dl->AddRect(ta, tb, c, 0.f, 1.2f);
            else dl->AddRectFilled(ta, tb, mi.enter ? c : alpha(c, 0.45f));
            if (m.repeat) dashLine(dl, ImVec2(e, (ta.y + tb.y) * 0.5f), ImVec2(x0 + tw, (ta.y + tb.y) * 0.5f), alpha(c, 0.6f), px(3), px(3));
            const ImVec2 mp = ImGui::GetIO().MousePos;
            if (hov && mp.x >= a - px(2) && mp.x <= e + px(2)) {
                snprintf(b, sizeof b, "%s · %.2f–%.2f초%s", mi.ko, m.delay / 1000.0, motionEnd(m) / 1000.0, m.repeat ? " · 되풀이" : "");
                tip = w.name + "  " + b;
            }
        }
    }
    if (rows.empty()) textAt(dl, F.ui, 13, ImVec2(p.x, y0 + px(3)), col::ink3, "움직이는 위젯 없음");
    if (next) {   // 다음 시트로 넘어가는 때
        const float x = floorf(X(s.nextMs)) + 0.5f;
        vline(dl, x, y0 - px(3), y1 + px(4), col::ink);
        snprintf(b, sizeof b, "→ %s", s.next.c_str());
        const float bw = textW(F.med, 13, b);
        textAt(dl, F.med, 13, ImVec2(std::min(x - bw * 0.5f, p.x + W - bw), y1 + px(6)), col::ink, b);
    }
    if (!tip.empty()) tooltip(tip.c_str());
    ImGui::SetCursorScreenPos(ImVec2(p.x, y1 + (next ? px(26) : px(6))));
    ImGui::Dummy(ImVec2(W, 1));
    if (g.motionT >= 0) {
        snprintf(b, sizeof b, "도면이 %.2f초의 모습입니다.", g.motionT / 1000.0);
        textAt(dl, F.ui, 14, ImGui::GetCursorScreenPos() + ImVec2(0, px(2)), col::red, b);
        ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(textW(F.ui, 14, b) + px(10), 0));
        if (textLink("놓인 모습으로", col::ink2)) { g.motionT = -1; g.needsBuild = true; }
    }
}

static void drawStylesSection(float W) {
    Document& d = g.doc;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[64];
    snprintf(b, sizeof b, "%d개", (int)d.styles.size());
    if (!sectionHeader("04", "공유 스타일", d.styles.empty() ? "없음" : b, true, "여러 위젯이 함께 쓰는 모양. 위젯의 스타일 머리에서 만듭니다.")) return;
    int remove = -1;
    for (int i = 0; i < (int)d.styles.size(); i++) {
        SharedStyle& s = d.styles[i];
        ImGui::PushID(2000 + i);
        static std::string before;
        snprintf(b, sizeof b, "%d곳", styleUsers(d, s.name));
        const float uw = textW(F.ui, 14, b) + px(10);
        pushFont(F.mono, 14);
        const int r = fieldText("##sname", &s.name, W - uw - px(26));
        if (ImGui::IsItemActivated()) before = s.name;
        ImGui::PopFont();
        if (r == 2) {
            std::string nn = identOrWarn(s.name);
            s.name = before;
            if (!nn.empty() && nn != before) {
                nn = uniqueStyleName(d, nn);
                renameStyleRefs(d, before, nn);
                s.name = nn;
                commit("스타일 " + before + " → " + nn);
            }
        }
        ImGui::SameLine(0, px(4));
        const ImVec2 up = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, up + ImVec2(px(4), px(4)), col::ink3, b);
        ImGui::Dummy(ImVec2(uw, px(26)));
        ImGui::SameLine(0, 0);
        const ImVec2 xp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##sdel", ImVec2(px(22), px(26)))) remove = i;
        const bool dh = ImGui::IsItemHovered();
        const ImVec2 c = xp + ImVec2(px(11), px(13));
        const float kk = px(3.5f);
        dl->AddLine(c - ImVec2(kk, kk), c + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
        dl->AddLine(c + ImVec2(-kk, kk), c + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
        if (dh) tooltip("스타일 삭제 · 위젯 모양은 그대로");
        {   // 물려받기: 부모 스타일의 값을 먼저 쓰고 이 스타일이 덮는다
            const ImVec2 lp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 14, lp + ImVec2(px(4), px(4)), col::ink3, "물려받기");
            ImGui::Dummy(ImVec2(px(70), px(24)));
            ImGui::SameLine(0, 0);
            pushFont(F.mono, 13);
            if (comboField("##sparent", s.parent.empty() ? "없음" : s.parent.c_str(), W - px(70) - px(26))) {
                const std::string me = s.name;
                if (ImGui::Selectable("없음", s.parent.empty()) && !s.parent.empty()) { setStyleParent(d, me, ""); commit("스타일 " + me + " 물려받기 없음"); }
                for (const SharedStyle& o : d.styles) {
                    if (o.name == me || styleDescends(d, o.name, me)) continue;   // 돌고 도는 부모는 고를 수 없다
                    if (ImGui::Selectable(o.name.c_str(), o.name == s.parent) && o.name != s.parent) {
                        const std::string pn = o.name;
                        setStyleParent(d, me, pn);
                        commit("스타일 " + me + " 물려받기 " + pn);
                        break;
                    }
                }
                endComboField();
            }
            ImGui::PopFont();
            tooltip("부모 스타일의 값을 먼저 붙이고 이 스타일이 덮습니다 (내보낸 코드는 lv_obj_add_style을 차례로)");
        }
        gap(4);
        ImGui::PopID();
    }
    if (remove >= 0) {
        const std::string n = d.styles[remove].name;
        renameStyleRefs(d, n, "");
        d.styles.erase(d.styles.begin() + remove);
        commit("스타일 " + n + " 삭제");
    }
}

static void drawPaletteSection(float W) {
    Document& d = g.doc;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[64];
    snprintf(b, sizeof b, "%d색", (int)d.colors.size());
    if (!sectionHeader("05", "색", d.colors.empty() ? "없음" : b, true, "이름 붙인 색. 바꾸면 쓰는 곳이 모두 바뀝니다 (UI_COLOR_이름).")) return;
    static std::vector<int*> slots;
    static int slotsFor = -1;
    int remove = -1;
    if (g.theme < 0 || g.theme >= (int)d.themes.size()) g.theme = 0;
    if (!d.themes.empty()) {   // 색 테마: 고르면 미리보기와 아래 색이 그 테마로
        fieldLabel("색 테마", g.theme > 0);
        pushFont(F.ui, 15);
        if (comboField("##theme", d.themes[g.theme].c_str(), ImGui::GetContentRegionAvail().x)) {
            for (int t = 0; t < (int)d.themes.size(); t++)
                if (ImGui::Selectable((d.themes[t] + (t == 0 ? "  (기본)" : "") + "##t" + std::to_string(t)).c_str(), t == g.theme)) { g.theme = t; g.needsBuild = true; }
            ImGui::Separator();
            if (ImGui::Selectable("+ 테마 추가")) {
                d.themes.push_back("테마 " + std::to_string(d.themes.size() + 1));
                g.theme = (int)d.themes.size() - 1;
                commit("색 테마 " + d.themes.back() + " 추가");
            }
            if (g.theme > 0 && ImGui::Selectable("이 테마 지우기")) {
                const int t = g.theme;
                const std::string n = d.themes[t];
                d.themes.erase(d.themes.begin() + t);
                for (NamedColor& c : d.colors) if (t - 1 < (int)c.alt.size()) c.alt.erase(c.alt.begin() + (t - 1));
                if (d.themes.size() < 2) d.themes.clear();
                g.theme = 0;
                commit("색 테마 " + n + " 지우기");
            }
            endComboField();
        }
        ImGui::PopFont();
        if (g.theme > 0) {
            fieldLabel("테마 이름");
            static std::string before;
            pushFont(F.mono, 14);
            const int rn = fieldText("##tname", &d.themes[g.theme], ImGui::GetContentRegionAvail().x);
            if (ImGui::IsItemActivated()) before = d.themes[g.theme];
            ImGui::PopFont();
            if (rn == 2) {
                if (d.themes[g.theme].empty()) d.themes[g.theme] = before;
                else if (d.themes[g.theme] != before) commit("색 테마 " + before + " → " + d.themes[g.theme]);
            }
            noteText("이 테마의 색을 고칩니다. 장치에서는 ui_set_color_theme()로 바꿉니다.");
        }
        gap(4);
    }
    for (int i = 0; i < (int)d.colors.size(); i++) {
        NamedColor& c = d.colors[i];
        ImGui::PushID(3000 + i);
        const float cw = floorf((W - px(30)) * 0.42f);
        int r;
        if (g.theme > 0) {   // 테마의 값만(위젯에는 기본 테마의 값이 들어 있다)
            int v = themeColor(c, g.theme);
            const int was = v;
            r = colorField("##pc", &v, true, v, cw, false);
            if (v != was) {
                if ((int)c.alt.size() < (int)d.themes.size() - 1) c.alt.resize(d.themes.size() - 1, c.rgb);
                c.alt[g.theme - 1] = v;
                g.needsBuild = true;
            }
            if (r == 1 || r == 2) handleField(r, "테마 색 " + c.name);
        } else {
            const int old = c.rgb;
            r = colorField("##pc", &c.rgb, true, c.rgb, cw, false);
            if (c.rgb != old) {   // 이 색을 쓰던 곳을 처음 잡은 자리 그대로 따라 바꾼다
                if (slotsFor != i) { slots = colorSlots(d, old); slotsFor = i; }
                for (int* s : slots) *s = c.rgb;
            }
            if (r == 1 || r == 2) handleField(r, "색 " + c.name);
            if (r == 2) slotsFor = -1;
        }
        ImGui::SameLine(0, px(8));
        static std::string before;
        pushFont(F.mono, 14);
        const int rn = fieldText("##cname", &c.name, W - cw - px(8) - px(26));
        if (ImGui::IsItemActivated()) before = c.name;
        ImGui::PopFont();
        if (rn == 2) {
            std::string nn = identOrWarn(c.name);
            c.name = before;
            if (!nn.empty() && nn != before) { c.name = uniqueColorName(d, nn); commit("색 " + before + " → " + c.name); }
        }
        ImGui::SameLine(0, 0);
        const ImVec2 xp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##cdel", ImVec2(px(22), px(26)))) remove = i;
        const bool dh = ImGui::IsItemHovered();
        const ImVec2 cc = xp + ImVec2(px(11), px(13));
        const float kk = px(3.5f);
        dl->AddLine(cc - ImVec2(kk, kk), cc + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
        dl->AddLine(cc + ImVec2(-kk, kk), cc + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
        if (dh) tooltip("팔레트에서 빼기 · 쓰던 색은 그대로");
        gap(2);
        ImGui::PopID();
    }
    if (remove >= 0) {
        const std::string n = d.colors[remove].name;
        d.colors.erase(d.colors.begin() + remove);
        slotsFor = -1;
        commit("색 " + n + " 빼기");
    }
    if (d.themes.empty() && !d.colors.empty()) {
        if (textLink("+ 색 테마")) {
            d.themes = {"기본", "테마 2"};
            g.theme = 1;
            commit("색 테마 만들기");
        }
        tooltip("같은 팔레트 이름에 테마마다 다른 색. 장치에서 ui_set_color_theme()로 바꿉니다");
        ImGui::SameLine(0, px(16));
    }
    if (textLink("+ 색 추가")) {
        NamedColor c;
        c.rgb = paletteOf(d, d.primary) ? 0x000000 : d.primary;
        c.name = uniqueColorName(d, paletteOf(d, d.primary) ? "color" : "primary");
        d.colors.push_back(c);
        commit("색 " + c.name + " 추가");
    }
    ImGui::SameLine(0, px(16));
    if (textLink("쓴 색 모두 넣기")) {   // 도면에 쓴 색 가운데 이름 없는 것
        std::vector<int> used;
        auto addUsed = [&](int v) { v &= 0xFFFFFF; if (!paletteOf(d, v) && std::find(used.begin(), used.end(), v) == used.end()) used.push_back(v); };
        for (auto& sc : d.screens) {
            if (sc.bgSet) addUsed(sc.bg);
            for (auto& w : sc.widgets) {
                if (w.type == WType::Led) addUsed(w.color);
                for (const auto& i : w.style.items)
                    if (stylePropInfo(StyleSet::propOf(i.key)).color) addUsed(i.v);
            }
        }
        for (int v : used) d.colors.push_back({uniqueColorName(d, "color"), v});
        if (!used.empty()) commit("쓴 색 " + std::to_string(used.size()) + "개 팔레트에");
        else showToast("이름 없는 색이 없습니다");
    }
}

static void setLang(int i) {
    if (i == g.lang) return;
    flushLive();
    g.lang = i;
    g.needsBuild = true;
    g.traceKey.clear();
}

static void drawLangSection(float W) {
    Document& d = g.doc;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[96];
    if (!sectionHeader("06", "언어", d.langs.size() > 1 ? (std::to_string(d.langs.size()) + "개").c_str() : "한 가지", true, "위젯 글자의 번역. 장치에서 ui_set_language()로 바꿉니다.")) return;
    if (d.langs.size() < 2) {
        if (textLink("+ 언어 추가")) {
            d.langs = {"ko", "en"};
            commit("언어 ko, en");
        }
        return;
    }
    int remove = -1;
    for (int i = 0; i < (int)d.langs.size(); i++) {
        ImGui::PushID(4000 + i);
        const ImVec2 rp = ImGui::GetCursorScreenPos();
        // 보기: 이 언어로 미리 보기
        if (ImGui::InvisibleButton("##view", ImVec2(px(22), px(26)))) setLang(i);
        const bool vh = ImGui::IsItemHovered();
        const ImVec2 c = rp + ImVec2(px(9), px(13));
        dl->AddCircle(c, px(5.5f), vh ? col::ink : col::ink2, 16, 1.2f);
        if (i == g.lang) dl->AddCircleFilled(c, px(3), col::red);
        tooltip(i == g.lang ? "이 언어로 보는 중" : "이 언어로 미리 보기");
        ImGui::SameLine(0, px(4));
        static std::string before;
        pushFont(F.mono, 14);
        const int r = fieldText("##lname", &d.langs[i], W - px(26) - px(26) - px(70));
        if (ImGui::IsItemActivated()) before = d.langs[i];
        ImGui::PopFont();
        if (r == 2) {
            std::string nn = sanitizeIdent(d.langs[i]);
            for (char& ch : nn) ch = (char)tolower((unsigned char)ch);
            d.langs[i] = before;
            bool taken = false;
            for (auto& l : d.langs) taken = taken || l == nn;
            if (!nn.empty() && !taken) { d.langs[i] = nn; commit("언어 " + before + " → " + nn); }
        }
        ImGui::SameLine(0, px(4));
        const ImVec2 np = ImGui::GetCursorScreenPos();
        if (i == 0) textAt(dl, F.ui, 13, np + ImVec2(px(2), px(5)), col::ink3, "위젯 글자");
        else {
            int have = 0, need = 0;
            for (auto& s : d.screens)
                for (auto& w : s.widgets)
                    if (const std::string* src = trSource(w))
                        if (!src->empty()) { need++; have += i - 1 < (int)w.tr.size() && !w.tr[i - 1].empty(); }
            snprintf(b, sizeof b, "%d/%d", have, need);
            textAt(dl, F.mono, 12, np + ImVec2(px(2), px(6)), have < need ? col::red : col::ink3, b);
        }
        ImGui::Dummy(ImVec2(px(70), px(26)));
        if (i > 0) {
            ImGui::SameLine(0, 0);
            const ImVec2 xp = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##ldel", ImVec2(px(22), px(26)))) remove = i;
            const bool dh = ImGui::IsItemHovered();
            const ImVec2 cc = xp + ImVec2(px(11), px(13));
            const float kk = px(3.5f);
            dl->AddLine(cc - ImVec2(kk, kk), cc + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
            dl->AddLine(cc + ImVec2(-kk, kk), cc + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
            if (dh) tooltip("언어 삭제 · 그 번역도 지웁니다");
        }
        ImGui::PopID();
    }
    if (remove >= 0) {
        const std::string n = d.langs[remove];
        removeLang(d, remove);
        if (g.lang >= (int)d.langs.size() || g.lang == remove) setLang(0);
        commit("언어 " + n + " 삭제");
        return;
    }
    if (textLink("번역 표 열기")) g.openTr = true;
    ImGui::SameLine(0, px(16));
    if (textLink("+ 언어 추가")) {
        std::string n = "lang";
        for (int k = 2;; k++) {
            bool taken = false;
            for (auto& l : d.langs) taken = taken || l == n;
            if (!taken) break;
            n = "lang" + std::to_string(k);
        }
        d.langs.push_back(n);
        commit("언어 " + n + " 추가");
    }
}

// ── 컴포넌트 ──
void compIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 cl) {   // 마름모 넷: 부품 묶음
    const float r = s * 0.22f, o = s * 0.24f;
    for (int i = 0; i < 4; i++) {
        const ImVec2 q = c + ImVec2(i == 0 ? -o : i == 1 ? o : 0.f, i == 2 ? -o : i == 3 ? o : 0.f);
        dl->AddQuadFilled(q + ImVec2(0, -r), q + ImVec2(r, 0), q + ImVec2(0, r), q + ImVec2(-r, 0), cl);
    }
}

// 오른쪽 클릭 메뉴에 넣는 항목
void compMenuItems(ImVec2 dev) {
    Screen& s = curScreen();
    Widget* w = g.extra.empty() ? selWidget() : nullptr;
    if (w && !compRootOf(s, w->id) && ImGui::MenuItem("컴포넌트로 만들기")) {
        const std::string n = uniqueCompName(g.doc, w->name);
        if (makeComponent(g.doc, s, w->id, n)) { commit("컴포넌트 " + n + " 만들기"); showToast("컴포넌트 " + n + " · 오른쪽 클릭 → 컴포넌트 넣기로 더 넣을 수 있습니다"); }
    }
    if (!g.doc.comps.empty() && ImGui::BeginMenu("컴포넌트 넣기")) {
        for (auto& c : g.doc.comps)
            if (ImGui::MenuItem(c.name.c_str())) {
                // 마우스 아래 컨테이너가 있으면 그 안에(인스턴스 속은 피한다)
                int parent = 0;
                for (int i = (int)s.widgets.size() - 1; i >= 0; i--) {
                    const Widget& o = s.widgets[i];
                    if (!typeInfo(o.type).canParent || compRootOf(s, o.id)) continue;
                    auto it = lvhost::coords().find(o.id);
                    if (it != lvhost::coords().end() && dev.x >= it->second.x1 && dev.x <= it->second.x2 && dev.y >= it->second.y1 && dev.y <= it->second.y2) { parent = o.id; break; }
                }
                const Rect cr = lvhost::contentRect(parent);
                const int id = insertComponent(g.doc, s, c.name, parent, (int)dev.x - cr.x1, (int)dev.y - cr.y1);
                if (id) { setSelection({id}); commit("컴포넌트 " + c.name + " 넣기"); }
            }
        ImGui::EndMenu();
    }
}

static void drawCompSection(float W) {
    Document& d = g.doc;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[64];
    snprintf(b, sizeof b, "%d개", (int)d.comps.size());
    if (!sectionHeader("07", "컴포넌트", d.comps.empty() ? "없음" : b, true, "다시 쓰는 위젯 묶음. 위젯을 오른쪽 클릭해 만듭니다.")) return;
    if (d.comps.empty()) return;
    int remove = -1, insert = -1;
    for (int i = 0; i < (int)d.comps.size(); i++) {
        Screen& c = d.comps[i];
        ImGui::PushID(5000 + i);
        const ImVec2 rp = ImGui::GetCursorScreenPos();
        compIcon(dl, rp + ImVec2(px(8), px(13)), px(13), col::ink2);
        ImGui::SetCursorScreenPos(rp + ImVec2(px(20), 0));
        static std::string before;
        snprintf(b, sizeof b, "%d곳", compUsers(d, c.name));
        const float uw = textW(F.ui, 14, b) + px(8), iw = textW(F.ui, 14, "넣기") + px(10);
        pushFont(F.mono, 14);
        const int r = fieldText("##cname", &c.name, W - px(20) - uw - iw - px(26));
        if (ImGui::IsItemActivated()) before = c.name;
        ImGui::PopFont();
        if (r == 2) {
            std::string nn = identOrWarn(c.name);
            c.name = before;
            if (!nn.empty() && nn != before) {
                nn = uniqueCompName(d, nn);
                renameCompRefs(d, before, nn);
                c.name = nn;
                commit("컴포넌트 " + before + " → " + nn);
            }
        }
        ImGui::SameLine(0, px(4));
        const ImVec2 up = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, up + ImVec2(0, px(4)), col::ink3, b);
        ImGui::Dummy(ImVec2(uw, px(26)));
        ImGui::SameLine(0, 0);
        const ImVec2 ip = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##cins", ImVec2(iw, px(26)))) insert = i;
        const bool ih = ImGui::IsItemHovered();
        textAt(dl, F.ui, 14, ip + ImVec2(px(4), px(4)), ih ? col::red : col::ink2, "넣기");
        if (ih) tooltip("이 시트 왼쪽 위에 하나 넣기");
        ImGui::SameLine(0, 0);
        const ImVec2 xp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##cdel", ImVec2(px(22), px(26)))) remove = i;
        const bool dh = ImGui::IsItemHovered();
        const ImVec2 cc = xp + ImVec2(px(11), px(13));
        const float kk = px(3.5f);
        dl->AddLine(cc - ImVec2(kk, kk), cc + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
        dl->AddLine(cc + ImVec2(-kk, kk), cc + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
        if (dh) tooltip("컴포넌트 삭제 · 넣어 둔 위젯은 보통 위젯으로 남습니다");
        gap(2);
        ImGui::PopID();
    }
    if (insert >= 0) {
        const std::string n = d.comps[insert].name;
        const int id = insertComponent(d, curScreen(), n, 0, 16, 16);
        if (id) { setSelection({id}); commit("컴포넌트 " + n + " 넣기"); }
    }
    if (remove >= 0) {
        const std::string n = d.comps[remove].name;
        renameCompRefs(d, n, "");
        d.comps.erase(d.comps.begin() + remove);
        commit("컴포넌트 " + n + " 삭제");
    }
}

static void drawVarsSection(float W) {
    Document& d = g.doc;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[64];
    snprintf(b, sizeof b, "%d개", (int)d.vars.size());
    if (!sectionHeader("03", "변수", d.vars.empty() ? "없음" : b, true, "여러 위젯이 함께 쓰는 값 (lv_subject_t).")) return;
    int remove = -1;
    for (int i = 0; i < (int)d.vars.size(); i++) {
        Var& v = d.vars[i];
        ImGui::PushID(1000 + i);
        int used = 0;
        for (auto& s : d.screens)
            for (auto& w : s.widgets) {
                used += w.bind == v.name;
                for (auto& sb : w.sb) used += sb.var == v.name;
                for (auto& e : w.events) used += actOnVar(e.act) && e.var == v.name;
            }
        static std::string before;
        const float nw = W - px(26);
        pushFont(F.mono, 14);
        const int r = fieldText("##vname", &v.name, nw);
        if (ImGui::IsItemActivated()) before = v.name;
        ImGui::PopFont();
        if (r == 2) {
            std::string nn = identOrWarn(v.name);
            v.name = before;
            if (!nn.empty() && nn != before) {
                nn = uniqueVarName(d, nn);
                renameVarRefs(d, before, nn);
                v.name = nn;
                commit("변수 " + before + " → " + nn);
            }
        }
        snprintf(b, sizeof b, used ? "%d곳에서 씀" : "아직 안 씀", used);
        tooltip(b);
        ImGui::SameLine(0, px(4));
        ImVec2 xp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##vdel", ImVec2(px(22), px(26)))) remove = i;
        const bool dh = ImGui::IsItemHovered();
        const ImVec2 c = xp + ImVec2(px(11), px(13));
        const float kk = px(3.5f);
        dl->AddLine(c - ImVec2(kk, kk), c + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
        dl->AddLine(c + ImVec2(-kk, kk), c + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
        if (dh) tooltip("변수 삭제");
        const float third = (W - px(16)) / 3.f;
        handleField(scrubInt("##vinit", "처음", &v.init, -1000000, 1000000, third), "변수 " + v.name + " 처음 값");
        ImGui::SameLine(0, px(8));
        handleField(scrubInt("##vmin", "최소", &v.minv, -1000000, 1000000, third), "변수 " + v.name + " 최소");
        ImGui::SameLine(0, px(8));
        handleField(scrubInt("##vmax", "최대", &v.maxv, -1000000, 1000000, third), "변수 " + v.name + " 최대");
        gap(6);
        ImGui::PopID();
    }
    if (remove >= 0) {
        const std::string n = d.vars[remove].name;
        d.vars.erase(d.vars.begin() + remove);
        commit("변수 " + n + " 삭제");
    }
    if (textLink("+ 변수 추가")) {
        const std::string n = addVar(d, "value");
        commit("변수 " + n + " 추가");
    }
}

// 글꼴에 담는 글자를 사람이 읽는 말로: "한글 25자 · 기호 4자"
static std::string glyphKinds(const std::vector<uint32_t>& cps) {
    static const char* names[] = {"한글", "한자", "가나", "라틴", "그리스", "키릴", "기호"};
    int n[7] = {};
    for (uint32_t c : cps) {
        int k = 6;
        if ((c >= 0xAC00 && c <= 0xD7A3) || (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F)) k = 0;
        else if ((c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF)) k = 1;
        else if (c >= 0x3040 && c <= 0x30FF) k = 2;
        else if (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) k = 3;
        else if (c >= 0x370 && c <= 0x3FF) k = 4;
        else if (c >= 0x400 && c <= 0x4FF) k = 5;
        n[k]++;
    }
    std::string out;
    for (int k = 0; k < 7; k++) {
        if (!n[k]) continue;
        if (!out.empty()) out += " · ";
        out += std::string(names[k]) + " " + std::to_string(n[k]) + "자";
    }
    return out;
}

void drawSheetProps() {
    Screen& s = curScreen();
    Document& d = g.doc;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float W = ImGui::GetContentRegionAvail().x;
    char b[160];
    {
        ImVec2 hp = ImGui::GetCursorScreenPos();
        snprintf(b, sizeof b, "SHT %02d", g.screen + 1);
        textAt(dl, F.mono, 12, hp + ImVec2(0, px(4)), col::red, b);
        textAt(dl, F.mono, 11, hp + ImVec2(textW(F.mono, 12, b) + px(10), px(5)), col::ink2, "시트 · lv_obj_create(NULL)");
        gap(26);
        static std::string before;
        pushFont(F.med, 24);
        int r = fieldText("##sname", &s.name, W);
        if (ImGui::IsItemActivated()) before = s.name;
        if (r == 1) { g.sheetEdit = g.screen; g.nameBefore = before; }
        ImGui::PopFont();
        if (r == 2) {
            std::string nn = identOrWarn(s.name);
            s.name = nn.empty() ? before : nn;
            if (s.name != before) { renameSheetRefs(g.doc, before, s.name); commit("시트 이름 " + s.name); }
        }
    }
    gap(10);
    // 빈 선택 안내
    {
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = px(64);
        if (g.now - g.flashSheetT < 0.6) dl->AddRect(p - ImVec2(px(4), px(4)), p + ImVec2(W + px(4), h + px(4)), alpha(col::red, 1.f - (float)((g.now - g.flashSheetT) / 0.6)), 0, 1.4f);
        dashRect(dl, p, p + ImVec2(W, h), col::hair2, px(4), px(3));
        textAt(dl, F.med, 15, p + ImVec2(px(12), px(10)), col::ink, "선택된 위젯 없음");
        textAt(dl, F.ui, 14, p + ImVec2(px(12), px(32)), col::ink2, "시트나 부품표에서 위젯을 누르세요.");
        ImGui::Dummy(ImVec2(W, h));
    }
    gap(16);

    if (sectionHeader("01", "시트")) {
        fieldLabel("배경색", s.bgSet);
        {
            int v = s.bgSet ? s.bg : lvhost::styleValue(0, SP_BG_COLOR);
            int r = colorField("##sbg", &v, s.bgSet, lvhost::styleValue(0, SP_BG_COLOR), ImGui::GetContentRegionAvail().x);
            if (r == 1 || r == 2) { s.bgSet = true; s.bg = v; }
            if (r == 3) s.bgSet = false;
            handleField(r == 3 ? 2 : r, "시트 배경색");
        }
        {   // 배경 그림: 부드러운 그라데이션 견본에서 고른다
            const int bid = backdropWidget(s);
            const Widget* bw = bid ? findWidget(s, bid) : nullptr;
            fieldLabel("배경 그림", bw != nullptr);
            tooltip("시트 크기 그림으로 맨 뒤에 깔립니다 (잠긴 그림 위젯 img_bg)");
            int curK = -1;
            if (bw) for (int k = 0; k < backdrop::count(); k++) if (bw->text.compare(0, 3 + strlen(backdrop::key(k)), std::string("bg_") + backdrop::key(k)) == 0) curK = k;
            pushFont(F.ui, 15);
            const float fw = ImGui::GetContentRegionAvail().x;
            ImGui::SetNextWindowSizeConstraints(ImVec2(px(272), 0), ImVec2(FLT_MAX, FLT_MAX));
            if (comboField("##backdrop", bw ? (curK >= 0 ? backdrop::name(curK) : bw->text.c_str()) : "없음", fw)) {
                ImDrawList* pl = ImGui::GetWindowDrawList();
                const float cw = px(118), chh = px(66);
                int pickK = -2;
                for (int k = 0; k < backdrop::count(); k++) {
                    if (k % 2) ImGui::SameLine(0, px(10));
                    ImGui::PushID(k);
                    const ImVec2 a = ImGui::GetCursorScreenPos();
                    if (ImGui::InvisibleButton("##bd", ImVec2(cw, chh + px(22)))) pickK = k;
                    const bool hv = ImGui::IsItemHovered();
                    backdropSwatch(pl, k, a, a + ImVec2(cw, chh));
                    pl->AddRect(a, a + ImVec2(cw, chh), k == curK ? col::red : hv ? col::ink : col::hair2, 0, k == curK ? 1.6f : 1.f);
                    textAt(pl, k == curK ? F.med : F.ui, 14, a + ImVec2(px(2), chh + px(3)), k == curK ? col::red : hv ? col::ink : col::ink2, backdrop::name(k));
                    ImGui::PopID();
                }
                ImGui::Separator();
                if (ImGui::Selectable("없음 · 지우기", bw == nullptr)) pickK = -1;
                if (pickK != -2) ImGui::CloseCurrentPopup();
                endComboField();
                if (pickK >= 0) applyBackdrop(pickK);
                else if (pickK == -1 && bw) removeBackdrop();
            }
            ImGui::PopFont();
        }
        if (d.screens.size() > 1 || !s.next.empty()) {   // 시간이 되면 다음 시트로(소개 화면 등)
            gap(6);
            fieldLabel("자동 전환", !s.next.empty());
            tooltip("정한 시간이 지나면 다른 시트로 넘어갑니다 (시작 로고 화면 등)");
            const int ni = screenByName(d, s.next);
            if (s.next.empty()) snprintf(b, sizeof b, "끔");
            else if (ni < 0) snprintf(b, sizeof b, "%s (없는 시트)", s.next.c_str());
            else snprintf(b, sizeof b, "%02d  %s", ni + 1, s.next.c_str());
            pushFont(F.ui, 15);
            if (comboField("##snext", b, ImGui::GetContentRegionAvail().x)) {
                if (ImGui::Selectable("끔", s.next.empty()) && !s.next.empty()) { s.next.clear(); commit("자동 전환 끔"); }
                for (int si = 0; si < (int)d.screens.size(); si++) {
                    if (si == g.screen) continue;
                    snprintf(b, sizeof b, "%02d  %s", si + 1, d.screens[si].name.c_str());
                    if (ImGui::Selectable(b, d.screens[si].name == s.next)) {
                        if (s.nextMs <= 0) s.nextMs = std::max(3000, (sheetMotionEnd(s) + 999) / 1000 * 1000 + 500);
                        s.next = d.screens[si].name;
                        commit("자동 전환 → " + s.next);
                    }
                }
                endComboField();
            }
            ImGui::PopFont();
            if (!s.next.empty()) {
                fieldLabel("기다림");
                handleField(scrubInt("##snms", "ms", &s.nextMs, 100, 600000, ImGui::GetContentRegionAvail().x), "자동 전환 시간");
                fieldLabel("전환 효과");
                const float fw = ImGui::GetContentRegionAvail().x;
                const float cw = s.nextAnim == TR_NONE ? fw : floorf(fw * 0.55f);
                pushFont(F.ui, 15);
                if (comboField("##snanim", transKo(s.nextAnim), cw)) {
                    for (int a = 0; a < TR_COUNT; a++)
                        if (ImGui::Selectable(transKo(a), a == s.nextAnim)) { s.nextAnim = a; commit(std::string("자동 전환 효과 ") + transKo(a)); }
                    endComboField();
                }
                ImGui::PopFont();
                if (s.nextAnim != TR_NONE) {
                    ImGui::SameLine(0, px(8));
                    handleField(scrubInt("##snams", "ms", &s.nextAnimMs, 0, 5000, fw - cw - px(8)), "자동 전환 효과 시간");
                }
                gap(2);
                if (ni < 0) noteText("이 이름의 시트가 없어 넘어가지 않습니다.");
            }
        }
        {
            bool any = !s.next.empty();
            for (auto& w : s.widgets) any = any || !w.motions.empty();
            if (any) {
                gap(6);
                fieldLabel("움직임 표");
                gap(2);
                drawMotionChart(s, W);
            }
        }
    }
    gap(14);

    if (sectionHeader("02", "도면")) {
        fieldLabel("이름");
        handleField(fieldText("##proj", &d.project, ImGui::GetContentRegionAvail().x), "도면 이름 " + d.project);
        fieldLabel("해상도");
        {
            float half = (ImGui::GetContentRegionAvail().x - px(12)) * 0.5f;
            int r = scrubInt("##rw", "W", &d.resW, 16, 2048, half);
            handleField(r, "해상도 폭 " + std::to_string(d.resW));
            ImGui::SameLine(0, px(12));
            r = scrubInt("##rh", "H", &d.resH, 16, 2048, half);
            handleField(r, "해상도 높이 " + std::to_string(d.resH));
        }
        {
            static const int presets[][2] = {{240, 240}, {320, 240}, {480, 272}, {480, 320}, {800, 480}, {1024, 600}};
            ImVec2 gp = ImGui::GetCursorScreenPos() + ImVec2(px(96), px(6));
            float avail = W - px(96), bw = floorf((avail - px(6)) * 0.5f), bh = px(24);
            for (int i = 0; i < 6; i++) {
                snprintf(b, sizeof b, "%d × %d", presets[i][0], presets[i][1]);
                ImVec2 a = ImFloor(gp + ImVec2((i % 2) * (bw + px(6)), (i / 2) * (bh + px(5))));
                ImGui::SetCursorScreenPos(a);
                ImGui::PushID(i);
                bool on = d.resW == presets[i][0] && d.resH == presets[i][1];
                if (ImGui::InvisibleButton("##pre", ImVec2(bw, bh)) && !on) {
                    d.resW = presets[i][0]; d.resH = presets[i][1];
                    g.needFit = true;
                    commit(std::string("해상도 ") + b);
                }
                bool hv = ImGui::IsItemHovered();
                ImGui::PopID();
                if (hv) { dl->AddRectFilled(a, a + ImVec2(bw, bh), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
                dl->AddRect(a, a + ImVec2(bw, bh), on ? col::red : col::hair2);
                float tw = textW(F.mono, 12, b);
                textAt(dl, F.mono, 12, a + ImVec2((bw - tw) * 0.5f, px(5)), on ? col::red : col::ink2, b);
            }
            ImGui::SetCursorScreenPos(gp - ImVec2(px(96), px(6)));
            ImGui::Dummy(ImVec2(W, px(6) + 3 * (bh + px(5)) + px(4)));
        }
        if (d.resW == d.resH) {
            fieldLabel("원형 화면");
            if (toggleField("##round", &d.round)) commit(std::string("원형 화면 ") + (d.round ? "켬" : "끔"));
        }
        fieldLabel("색 깊이");
        {
            static const char* items[] = {"RGB565", "XRGB8888"};
            int v = d.depth == 16 ? 0 : 1;
            if (segTabs("##depth", items, 2, &v)) { d.depth = v ? 32 : 16; commit(std::string("색 깊이 ") + items[v]); }
        }
        fieldLabel("테마");
        {
            static const char* items[] = {"밝음", "어둠"};
            int v = d.dark ? 1 : 0;
            if (segTabs("##theme", items, 2, &v)) { d.dark = v == 1; commit(std::string("테마 ") + items[v]); }
        }
        fieldLabel("주 색");
        {
            int r = colorField("##primary", &d.primary, true, d.primary, ImGui::GetContentRegionAvail().x);
            if (r == 3) d.primary = 0x2196F3;
            handleField(r == 3 ? 2 : r, "테마 주 색");
        }
    }
    gap(14);

    // 03~07 변수 · 스타일 · 색 · 언어 · 컴포넌트, 08 글꼴: 내보낼 때 함께 담기는 글자
    drawVarsSection(W);
    gap(14);
    drawStylesSection(W);
    gap(14);
    drawPaletteSection(W);
    gap(14);
    drawLangSection(W);
    gap(14);
    drawCompSection(W);
    gap(14);
    {
        const fontgen::Plan pl = fontgen::plan(d);
        int total = 0;
        for (auto& [size, cps] : pl.sizes) { total += pl.bytes(size); (void)cps; }
        for (auto& [k, cps] : pl.faces) total += fontgen::faceBytes(d, k.first, k.second, cps);
        if (total) snprintf(b, sizeof b, "%.1f KB", total / 1024.0);
        if (sectionHeader("08", "글꼴", total ? b : "기본 글꼴만", true, "기본 글꼴에 없는 글자(한글 등)는 내보낼 때 자동으로 담깁니다. 줄에 올리면 글자를 봅니다.")) {
            // 한 줄: 크기 · 이름 또는 글자 종류 · 크기(KB). 올리면 담는 글자를 모두 보여 준다
            auto fontRow = [&](int size, const char* mid, ImU32 midCol, int bytes, const std::vector<uint32_t>& cps) {
                ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::PushID(mid);
                ImGui::PushID(size);
                ImGui::InvisibleButton("##frow", ImVec2(W, px(26)));
                const bool hv = ImGui::IsItemHovered();
                ImGui::PopID();
                ImGui::PopID();
                if (hv) dl->AddRectFilled(p, p + ImVec2(W, px(25)), col::hover);
                snprintf(b, sizeof b, "%d", size);
                textAt(dl, F.mono, 13, p + ImVec2(0, px(6)), col::ink, b);
                textAt(dl, F.ui, 12, p + ImVec2(textW(F.mono, 13, b) + px(2), px(8)), col::ink3, "px");
                snprintf(b, sizeof b, "%.1f KB", bytes / 1024.0);
                const float cw = textW(F.ui, 14, b);
                textAt(dl, F.ui, 14, p + ImVec2(W - cw, px(4)), col::ink2, b);
                textAt(dl, F.ui, 15, p + ImVec2(px(44), px(3)), midCol, ellipsize(F.ui, 15, mid, W - px(44) - cw - px(14)).c_str());
                hline(dl, p.x, p.x + W, p.y + px(25), col::hair);
                if (hv && ImGui::BeginTooltip()) {
                    pushFont(F.ui, 14);
                    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(col::ink3), "%d px · %d자", size, (int)cps.size());
                    std::string sample;
                    for (uint32_t cp : cps) sample += fontgen::encode(cp);
                    pushFont(F.ui, 18);
                    ImGui::PushTextWrapPos(px(360));
                    ImGui::TextUnformatted(sample.c_str());
                    ImGui::PopTextWrapPos();
                    ImGui::PopFont();
                    ImGui::PopFont();
                    ImGui::EndTooltip();
                }
            };
            for (auto& [k, cps] : pl.faces) {
                const auto* f = fontface::find(d, k.first);
                if (!f) continue;
                fontRow(k.second, (*f)->name.c_str(), col::ink, fontgen::faceBytes(d, k.first, k.second, cps), cps);
            }
            for (auto& [size, cps] : pl.sizes) {
                const std::string kinds = glyphKinds(cps);
                fontRow(size, kinds.c_str(), col::ink2, pl.bytes(size), cps);
            }
        }
    }
    gap(14);

    if (sectionHeader("09", "단축키")) {
        static const char* keys[][2] = {
            {"Alt", "선택한 위젯에서 거리 재기"}, {"Space + 끌기", "시트 옮기기"}, {"휠", "확대·축소"},
            {"Shift + 끌기", "한 축으로만"}, {"Ctrl + 끌기", "스냅 끄기"}, {"G", "격자 스냅"},
            {"N", "위젯 번호 모두 보기"}, {"T", "어니언 스킨"}, {"P", "장치 픽셀 그대로 보기"}, {"F5", "시뮬레이터"}, {"Ctrl+Shift+N", "템플릿에서 시작"}, {"Tab", "다음 위젯"}, {"0", "화면에 맞추기"}, {"Ctrl + E", "내보내기"},
            {"Shift + 클릭", "여러 개 고르기"}, {"빈 곳 끌기", "영역으로 고르기"}, {"Ctrl + C · V", "복사 · 붙여넣기"}, {"Ctrl + A", "모두 선택"},
            {"L", "잠그기"}, {"자 끌기", "안내선"}};
        for (auto& k : keys) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            textAt(dl, F.mono, 12, p + ImVec2(0, px(3)), col::ink, k[0]);
            textAt(dl, F.ui, 14, p + ImVec2(px(104), px(1)), col::ink2, k[1]);
            dl->AddLine(ImVec2(p.x, p.y + px(22)), ImVec2(p.x + W, p.y + px(22)), col::hair);
            ImGui::Dummy(ImVec2(W, px(23)));
        }
    }
    gap(24);
}
