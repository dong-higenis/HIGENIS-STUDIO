// 오른쪽 패널: 위젯 속성 03 스타일(상태별 스타일 줄, 공유 스타일 연결)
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

// 스타일 한 줄
static void styleRow(Widget& w, int st, int p) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[200];
    const StylePropInfo& pi = stylePropInfo(p);
    StyleVal& sv = w.style[st][p];
    ImGui::PushID(p);
    fieldLabel(pi.ko, sv.set);
    const float fw = ImGui::GetContentRegionAvail().x;
    const int themeVal = lvhost::styleValue(w.id, p);
    snprintf(b, sizeof b, "%s %s %s", w.name.c_str(), stateKo(st), pi.ko);
    auto combo = [&](const char* preview) {
        pushFont(F.ui, 15);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(sv.set ? col::ink : col::ink3));
        const bool open = comboField("##combo", preview, fw);
        ImGui::PopStyleColor();
        return open;
    };
    auto resetButton = [&](float rw2) {
        ImGui::SameLine(0, 0);
        ImVec2 rp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##rs", ImVec2(rw2, px(26)))) { sv.set = false; commit(b + std::string(" 기본값")); }
        const bool rh = ImGui::IsItemHovered();
        const ImVec2 c = rp + ImVec2(rw2 * 0.5f, px(13));
        const float k = px(3.5f);
        dl->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), rh ? col::red : col::ink3, 1.2f);
        dl->AddLine(c + ImVec2(-k, k), c + ImVec2(k, -k), rh ? col::red : col::ink3, 1.2f);
        if (rh) tooltip("테마 기본값으로");
    };
    if (pi.kind == SK_COLOR) {
        int v = sv.set ? sv.v : themeVal;
        const int r = colorField("##c", &v, sv.set, themeVal, fw);
        if (r == 1 || r == 2) {
            if (!sv.set && p == SP_BG_COLOR && !w.style[st][SP_BG_OPA].set && lvhost::styleValue(w.id, SP_BG_OPA) == 0)
                w.style[st][SP_BG_OPA] = {true, 255};  // 투명한 배경에 색만 주면 안 보이므로
            if (!sv.set && p == SP_IMG_TINT && !w.style[st][SP_IMG_TINT_OPA].set) w.style[st][SP_IMG_TINT_OPA] = {true, 110};
            sv.set = true;
            sv.v = v;
        }
        if (r == 3) sv.set = false;
        handleField(r == 3 ? 2 : r, b);
    } else if (pi.kind == SK_FONT) {
        int fs, ff;
        resolveFont(curScreen(), w, st, fs, ff);
        char pv[32];
        snprintf(pv, sizeof pv, "%d px", sv.set ? sv.v : fs);
        if (combo(pv)) {
            if (ImGui::Selectable("기본값", !sv.set)) { sv.set = false; commit(b); }
            for (int k = 0; k < kFontSizeCount; k++) {
                char it[32];
                snprintf(it, sizeof it, "%d px", kFontSizes[k]);
                if (ImGui::Selectable(it, sv.set && sv.v == kFontSizes[k])) { sv = {true, kFontSizes[k]}; commit(b); }
            }
            endComboField();
        }
        ImGui::PopFont();
    } else if (pi.kind == SK_FACE) {
        int fs, ff;
        resolveFont(curScreen(), w, st, fs, ff);
        const auto* cur = fontface::find(g.doc, ff);
        if (combo(cur ? (*cur)->name.c_str() : "기본 (Montserrat · Plex)")) {
            auto set = [&](int id, const std::string& nm) { sv = {true, id}; commit(b + std::string(" ") + nm); };
            if (ImGui::Selectable("기본 (Montserrat · Plex)", !sv.set || sv.v == 0)) { sv.set = w.parent != 0; sv.v = 0; commit(b + std::string(" 기본")); }
            for (int i = 0; i < fontface::kBundledCount; i++) {
                const std::string key = std::string("@") + fontface::kBundled[i].file;
                if (ImGui::Selectable(fontface::kBundled[i].name, cur && (*cur)->key == key)) { const int id = fontface::add(g.doc, key, 0, fontface::kBundled[i].name); if (id) set(id, fontface::kBundled[i].name); }
            }
            bool head = false;
            for (size_t i = 0; i < g.doc.fonts.size(); i++) {
                const auto f = g.doc.fonts[i];
                if (!f->key.empty() && f->key[0] == '@') continue;
                if (!head) { ImGui::Separator(); head = true; }
                if (ImGui::Selectable((f->name + (f->file ? "" : "  (이 PC에 없음)") + "##d" + std::to_string(f->id)).c_str(), f->id == ff)) set(f->id, f->name);
            }
            ImGui::Separator();
            if (ImGui::Selectable("PC 글꼴에서 고르기…")) { g.openFonts = true; g.fontFor = w.id; g.fontState = st; }
            if (ImGui::Selectable("글꼴 파일 불러오기…")) {
                std::wstring path;
                if (platformOpenFont(path)) {
                    const std::string file = wideToUtf8(path.substr(path.find_last_of(L"\\/") + 1));
                    const int id = fontface::add(g.doc, wideToUtf8(path), 0, file.substr(0, file.find_last_of('.')));
                    if (id) set(id, file);
                    else showToast("글꼴 파일을 열 수 없습니다 · " + file);
                }
            }
            endComboField();
        }
        ImGui::PopFont();
        if (cur && (*cur)->restricted) noteText("이 글꼴은 내장을 제한하고 있습니다. 배포 전에 사용 조건을 확인하세요.");
    } else if (pi.kind == SK_GRAD) {
        static const char* gd[3] = {"없음", "위 → 아래", "왼쪽 → 오른쪽"};
        const int cur = std::clamp(sv.set ? sv.v : themeVal, 0, 2);
        if (combo(gd[cur])) {
            for (int i = 0; i < 3; i++)
                if (ImGui::Selectable(gd[i], i == cur) && i != cur) {
                    sv = {true, i};
                    // 끝 색이 없으면 배경색보다 조금 밝은 색에서 시작한다(LVGL 기본은 검정)
                    StyleVal& gc = w.style[st][SP_GRAD_COLOR];
                    if (i && !gc.set) {
                        const int bg = w.style[st][SP_BG_COLOR].set ? w.style[st][SP_BG_COLOR].v : lvhost::styleValue(w.id, SP_BG_COLOR);
                        int r = (bg >> 16) & 255, gg = (bg >> 8) & 255, bb = bg & 255;
                        r += (255 - r) * 45 / 100; gg += (255 - gg) * 45 / 100; bb += (255 - bb) * 45 / 100;
                        gc = {true, r << 16 | gg << 8 | bb};
                        StyleVal& bo = w.style[st][SP_BG_OPA];
                        if (!bo.set && lvhost::styleValue(w.id, SP_BG_OPA) == 0) bo = {true, 255};
                    }
                    commit(b + std::string(" ") + gd[i]);
                }
            endComboField();
        }
        ImGui::PopFont();
    } else if (pi.kind == SK_ALIGN || pi.kind == SK_DECOR) {
        static const char* al[4] = {"자동", "왼쪽", "가운데", "오른쪽"};
        static const char* dc[4] = {"없음", "밑줄", "취소선", "밑줄 · 취소선"};
        const char** names = pi.kind == SK_ALIGN ? al : dc;
        if (combo(names[sv.set ? sv.v & 3 : 0])) {
            for (int i = 0; i < 4; i++)
                if (ImGui::Selectable(names[i], sv.set ? sv.v == i : i == 0)) { sv = {i != 0, i}; commit(b + std::string(" ") + names[i]); }
            endComboField();
        }
        ImGui::PopFont();
    } else if (pi.kind == SK_PCT) {
        int v = (int)lround((sv.set ? sv.v : themeVal) / 2.55);
        const float rw2 = sv.set ? px(22) : 0.f;
        // 막대: 투명할수록 비어 보인다
        const ImVec2 bp = ImGui::GetCursorScreenPos();
        dl->AddRectFilled(bp + ImVec2(0, px(22)), bp + ImVec2((fw - rw2) * v / 100.f, px(25)), alpha(col::ink, sv.set ? 0.35f : 0.12f));
        const int r = scrubInt("##n", "", &v, 0, 100, fw - rw2 - px(16), !sv.set);
        textAt(dl, F.mono, 12, ImVec2(bp.x + fw - rw2 - px(13), bp.y + px(5)), sv.set ? col::ink2 : col::ink3, "%");
        if (r) { sv.set = true; sv.v = ImClamp((int)lround(v * 2.55), 0, 255); }
        handleField(r, b);
        if (sv.set) {
            if (r == 0) { ImGui::SameLine(0, px(16)); ImGui::SetCursorScreenPos(ImVec2(bp.x + fw - rw2, bp.y)); }
            ImGui::SetCursorScreenPos(ImVec2(bp.x + fw - rw2, bp.y));
            ImGui::Dummy(ImVec2(0, 0));
            ImGui::SameLine(0, 0);
            ImGui::SetCursorScreenPos(ImVec2(bp.x + fw - rw2, bp.y));
            const ImVec2 rp = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##rs", ImVec2(rw2, px(26)))) { sv.set = false; commit(b + std::string(" 기본값")); }
            const bool rh = ImGui::IsItemHovered();
            const ImVec2 c = rp + ImVec2(rw2 * 0.5f, px(13));
            const float k = px(3.5f);
            dl->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), rh ? col::red : col::ink3, 1.2f);
            dl->AddLine(c + ImVec2(-k, k), c + ImVec2(k, -k), rh ? col::red : col::ink3, 1.2f);
            if (rh) tooltip("테마 기본값으로");
        }
    } else {
        int v = sv.set ? sv.v : themeVal;
        const float rw2 = sv.set ? px(22) : 0.f;
        const int r = scrubInt("##n", "", &v, pi.minv, pi.maxv, fw - rw2, !sv.set);
        if (r) { sv.set = true; sv.v = v; }
        handleField(r, b);
        if (sv.set) resetButton(rw2);
    }
    ImGui::PopID();
}

// 위젯 스타일 머리 오른쪽: 연결한 공유 스타일과 메뉴
static void drawSharedStyleLink(Widget& w, ImVec2 hp, float hw) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 back = ImGui::GetCursorScreenPos();
    const int diffs = styleDiffs(g.doc, w);
    char b[128];
    if (diffs < 0) snprintf(b, sizeof b, "공유 스타일 없음");
    else if (diffs == 0) snprintf(b, sizeof b, "스타일 %s", w.styleName.c_str());
    else snprintf(b, sizeof b, "스타일 %s · 고침 %d", w.styleName.c_str(), diffs);
    const float aw = textW(F.ui, 14, b) + px(14);
    const ImVec2 a(hp.x + hw - aw, hp.y + px(3));
    ImGui::SetCursorScreenPos(a);
    if (ImGui::InvisibleButton("##sstyle", ImVec2(aw, px(22)))) ImGui::OpenPopup("##sstylepop");
    const bool hv = ImGui::IsItemHovered();
    if (hv) { dl->AddRectFilled(a, a + ImVec2(aw, px(22)), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
    const ImU32 c = diffs > 0 ? col::red : diffs == 0 ? col::ink : col::ink3;
    textAt(dl, F.ui, 14, a + ImVec2(0, px(3)), hv ? col::ink : c, b);
    const ImVec2 t(a.x + aw - px(5), a.y + px(12));
    dl->AddTriangleFilled(t + ImVec2(-px(3), -px(1.5f)), t + ImVec2(px(3), -px(1.5f)), t + ImVec2(0, px(2.5f)), hv ? col::ink : col::ink3);
    tooltip("공유 스타일: 여러 위젯이 같은 모양을 씁니다");
    ImGui::SetNextWindowPos(ImVec2(a.x + aw, a.y + px(24)), ImGuiCond_Always, ImVec2(1.f, 0.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(12), px(7)));
    if (ImGui::BeginPopup("##sstylepop")) {
        ImGui::Dummy(ImVec2(px(230), 0));
        pushFont(F.ui, 15);
        for (auto& st : g.doc.styles) {
            snprintf(b, sizeof b, "%d곳", styleUsers(g.doc, st.name));
            if (ImGui::MenuItem(st.name.c_str(), b, st.name == w.styleName)) { linkStyle(g.doc, w, st.name); commit(w.name + " 스타일 " + st.name); }
        }
        if (!g.doc.styles.empty()) ImGui::Separator();
        if (ImGui::MenuItem("지금 모양으로 새 스타일")) {
            SharedStyle s;
            s.name = uniqueStyleName(g.doc, std::string(typeInfo(w.type).abbr) + "_style");
            for (int st = 0; st < ST_COUNT; st++) for (int p = 0; p < SP_COUNT; p++) s.v[st][p] = w.style[st][p];
            g.doc.styles.push_back(s);
            w.styleName = s.name;
            commit("스타일 " + s.name + " 만들기");
        }
        if (diffs > 0) {
            snprintf(b, sizeof b, "%d곳", styleUsers(g.doc, w.styleName));
            if (ImGui::MenuItem("고친 것을 스타일에 반영", b)) {
                const int n = pushStyle(g.doc, w);
                commit(w.name + " → 스타일 " + w.styleName);
                showToast("스타일 " + w.styleName + " · 다른 위젯 " + std::to_string(n) + "개에 반영");
            }
            if (ImGui::MenuItem("스타일대로 되돌리기")) { revertToStyle(g.doc, w); commit(w.name + " 스타일대로"); }
        }
        if (diffs >= 0 && ImGui::MenuItem("연결 끊기")) { w.styleName.clear(); commit(w.name + " 스타일 끊기"); }
        ImGui::PopFont();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos(back);
}

// 03 스타일: 상태 탭과 속성 묶음
void propsStyle(Widget& w, float W) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[160];
    bool styleOpen;
    {
        const ImVec2 hp = ImGui::GetCursorScreenPos();
        const float hw = ImGui::GetContentRegionAvail().x;
        styleOpen = sectionHeader("03", "스타일", nullptr, true, "빨간 표시: 테마 값을 덮어쓴 속성");
        drawSharedStyleLink(w, hp, hw);
    }
    if (styleOpen) {
        const char* states[ST_COUNT];
        bool marks[ST_COUNT];
        for (int i = 0; i < ST_COUNT; i++) {
            states[i] = stateKo(i);
            marks[i] = false;
            for (int p = 0; p < SP_COUNT; p++) if (w.style[i][p].set) marks[i] = true;
        }
        if (segTabs("##states", states, ST_COUNT, &g.editState, marks)) g.needsBuild = true;
        gap(4);
        int st = g.editState;
        struct Group { const char* title; std::vector<int> props; };
        static const Group text = {"글자", {SP_FACE, SP_TEXT_FONT, SP_TEXT_COLOR, SP_TEXT_OPA, SP_TALIGN, SP_LETTER, SP_LINE, SP_DECOR}};
        static const Group back = {"바탕", {SP_BG_COLOR, SP_BG_OPA, SP_GRAD_DIR, SP_GRAD_COLOR, SP_RADIUS, SP_PAD, SP_SHADOW}};
        static const Group line = {"테두리", {SP_BORDER_COLOR, SP_BORDER_WIDTH}};
        static const Group pic = {"그림", {SP_IMG_OPA, SP_IMG_TINT, SP_IMG_TINT_OPA}};
        static const Group arc = {"호", {SP_ARC_COLOR, SP_ARC_WIDTH}};
        static const Group all = {"전체", {SP_OPA}};
        const bool textFirst = w.type == WType::Label || w.type == WType::Button || w.type == WType::Checkbox;
        std::vector<const Group*> order;
        if (textFirst) order = {&text, &back, &line, &all};
        else order = {&pic, &arc, &back, &line, &text, &all};
        for (const Group* gr : order) {
            bool any = false;
            for (int p : gr->props) any = any || styleShown(p, w.type) || w.style[st][p].set;
            if (!any) continue;
            const ImVec2 gp = ImGui::GetCursorScreenPos();
            textAt(dl, F.med, 14, gp + ImVec2(0, px(4)), col::ink3, gr->title, 1.f);
            hline(dl, gp.x + textW(F.med, 14, gr->title, 1.f) + px(10), gp.x + W, gp.y + px(14), col::hair);
            ImGui::Dummy(ImVec2(W, px(26)));
            for (int p : gr->props) {
                if (!styleShown(p, w.type) && !w.style[st][p].set) continue;
                // 끝 색은 그라데이션을 켰을 때만
                if (p == SP_GRAD_COLOR && !w.style[st][p].set && lvhost::styleValue(w.id, SP_GRAD_DIR) == 0) continue;
                styleRow(w, st, p);
            }
            gap(6);
        }
        if (st != ST_DEFAULT) {
            gap(2);
            snprintf(b, sizeof b, "%s 상태로 미리 보는 중", stateKo(st));
            noteText(b);
        }
    }
}
