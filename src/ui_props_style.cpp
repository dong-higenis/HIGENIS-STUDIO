// 오른쪽 패널: 위젯 속성 03 스타일(파트·상태별 스타일 줄, 공유 스타일 연결)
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

// 스타일 한 줄. 값은 w.style에서 읽어 고친 뒤 되돌려 넣는다
static void styleRow(Widget& w, int st, int p, int part) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[200];
    const StylePropInfo& pi = stylePropInfo(p);
    StyleVal sv = w.style.get(st, p, part);
    auto store = [&] { w.style.put(st, p, sv, part); };
    ImGui::PushID(p);
    fieldLabel(pi.ko, sv.set);
    const float fw = ImGui::GetContentRegionAvail().x;
    const int themeVal = lvhost::styleValuePart(w.id, p, part);
    if (part == PT_MAIN) snprintf(b, sizeof b, "%s %s %s", w.name.c_str(), stateKo(st), pi.ko);
    else snprintf(b, sizeof b, "%s %s %s %s", w.name.c_str(), partName(part), stateKo(st), pi.ko);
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
        if (ImGui::InvisibleButton("##rs", ImVec2(rw2, px(26)))) { sv.set = false; store(); commit(b + std::string(" 기본값")); }
        const bool rh = ImGui::IsItemHovered();
        const ImVec2 c = rp + ImVec2(rw2 * 0.5f, px(13));
        const float k = px(3.5f);
        dl->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), rh ? col::red : col::ink3, 1.2f);
        dl->AddLine(c + ImVec2(-k, k), c + ImVec2(k, -k), rh ? col::red : col::ink3, 1.2f);
        if (rh) tooltip("테마 기본값으로");
    };
    // 숫자 칸: 보이는 값(show)과 저장 값을 바꾸는 함수로(% · ° 등)
    auto scaled = [&](int lo, int hi, const char* unit, int (*toShow)(int), int (*toStore)(int)) {
        int v = toShow(sv.set ? sv.v : themeVal);
        const float rw2 = sv.set ? px(22) : 0.f;
        const ImVec2 bp = ImGui::GetCursorScreenPos();
        const float uw = unit ? textW(F.mono, 12, unit) + px(6) : 0.f;
        const int r = scrubInt("##n", "", &v, lo, hi, fw - rw2 - uw, !sv.set);
        if (unit) textAt(dl, F.mono, 12, ImVec2(bp.x + fw - rw2 - uw + px(3), bp.y + px(5)), sv.set ? col::ink2 : col::ink3, unit);
        if (r) { sv.set = true; sv.v = std::clamp(toStore(v), pi.minv, pi.maxv); store(); }
        handleField(r, b);
        if (sv.set) {
            ImGui::SetCursorScreenPos(ImVec2(bp.x + fw - rw2, bp.y));
            resetButton(rw2);
        }
    };
    if (pi.kind == SK_COLOR) {
        int v = sv.set ? sv.v : themeVal;
        const int r = colorField("##c", &v, sv.set, themeVal, fw);
        if (r == 1 || r == 2) {
            if (!sv.set && p == SP_BG_COLOR && !w.style.has(st, SP_BG_OPA, part) && lvhost::styleValuePart(w.id, SP_BG_OPA, part) == 0)
                w.style.set(st, SP_BG_OPA, 255, part);  // 투명한 배경에 색만 주면 안 보이므로
            if (!sv.set && p == SP_IMG_TINT && !w.style.has(st, SP_IMG_TINT_OPA, part)) w.style.set(st, SP_IMG_TINT_OPA, 110, part);
            if (!sv.set && p == SP_BG_IMAGE_RECOLOR && !w.style.has(st, SP_BG_IMAGE_RECOLOR_OPA, part)) w.style.set(st, SP_BG_IMAGE_RECOLOR_OPA, 110, part);
            if (!sv.set && p == SP_OUTLINE_COLOR && !w.style.has(st, SP_OUTLINE_WIDTH, part) && lvhost::styleValuePart(w.id, SP_OUTLINE_WIDTH, part) == 0)
                w.style.set(st, SP_OUTLINE_WIDTH, 2, part);
            sv.set = true;
            sv.v = v;
        }
        if (r == 3) sv.set = false;
        store();
        handleField(r == 3 ? 2 : r, b);
    } else if (pi.kind == SK_FONT) {
        int fs, ff;
        resolveFont(curScreen(), w, st, fs, ff, part);
        char pv[32];
        snprintf(pv, sizeof pv, "%d px", sv.set ? sv.v : fs);
        if (combo(pv)) {
            if (ImGui::Selectable("기본값", !sv.set)) { sv.set = false; store(); commit(b); }
            for (int k = 0; k < kFontSizeCount; k++) {
                char it[32];
                snprintf(it, sizeof it, "%d px", kFontSizes[k]);
                if (ImGui::Selectable(it, sv.set && sv.v == kFontSizes[k])) { sv = {true, kFontSizes[k]}; store(); commit(b); }
            }
            endComboField();
        }
        ImGui::PopFont();
    } else if (pi.kind == SK_FACE) {
        int fs, ff;
        resolveFont(curScreen(), w, st, fs, ff, part);
        const auto* cur = fontface::find(g.doc, ff);
        if (combo(cur ? (*cur)->name.c_str() : "기본 (Montserrat · Plex)")) {
            auto set = [&](int id, const std::string& nm) { sv = {true, id}; store(); commit(b + std::string(" ") + nm); };
            if (ImGui::Selectable("기본 (Montserrat · Plex)", !sv.set || sv.v == 0)) { sv.set = w.parent != 0 || part != PT_MAIN; sv.v = 0; store(); commit(b + std::string(" 기본")); }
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
            if (ImGui::Selectable("PC 글꼴에서 선택…")) { g.openFonts = true; g.fontFor = w.id; g.fontState = st; }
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
                    store();
                    // 끝 색이 없으면 배경색보다 조금 밝은 색에서 시작한다(LVGL 기본은 검정)
                    if (i && !w.style.has(st, SP_GRAD_COLOR, part)) {
                        const int bg = w.style.value(st, SP_BG_COLOR, lvhost::styleValuePart(w.id, SP_BG_COLOR, part), part);
                        int r = (bg >> 16) & 255, gg = (bg >> 8) & 255, bb = bg & 255;
                        r += (255 - r) * 45 / 100; gg += (255 - gg) * 45 / 100; bb += (255 - bb) * 45 / 100;
                        w.style.set(st, SP_GRAD_COLOR, r << 16 | gg << 8 | bb, part);
                        if (!w.style.has(st, SP_BG_OPA, part) && lvhost::styleValuePart(w.id, SP_BG_OPA, part) == 0) w.style.set(st, SP_BG_OPA, 255, part);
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
                if (ImGui::Selectable(names[i], sv.set ? sv.v == i : i == 0)) { sv = {i != 0, i}; store(); commit(b + std::string(" ") + names[i]); }
            endComboField();
        }
        ImGui::PopFont();
    } else if (pi.kind == SK_ENUM) {
        if (combo(sv.set ? enumKo(p, sv.v) : (std::string("기본값 · ") + enumKo(p, themeVal)).c_str())) {
            if (ImGui::Selectable("기본값", !sv.set) && sv.set) { sv.set = false; store(); commit(b + std::string(" 기본값")); }
            for (int i = 0; i < pi.optCount; i++)
                if (ImGui::Selectable(pi.opts[i].ko, sv.set && sv.v == pi.opts[i].v)) { sv = {true, pi.opts[i].v}; store(); commit(b + std::string(" ") + pi.opts[i].ko); }
            endComboField();
        }
        ImGui::PopFont();
    } else if (pi.kind == SK_IMAGE) {
        const std::string cur = w.style.str(st, p, part);
        if (combo(cur.empty() ? "없음" : cur.c_str())) {
            if (ImGui::Selectable("없음", cur.empty()) && !cur.empty()) { w.style.unset(st, p, part); commit(b + std::string(" 없음")); }
            for (const auto& a : g.doc.images)
                if (ImGui::Selectable(a->name.c_str(), a->name == cur) && a->name != cur) { w.style.setStr(st, p, a->name, part); commit(std::string(b) + " " + a->name); }
            if (g.doc.images.empty()) ImGui::TextDisabled("도면에 이미지가 없습니다");
            endComboField();
        }
        ImGui::PopFont();
    } else if (pi.kind == SK_BOOL) {
        bool v = (sv.set ? sv.v : themeVal) != 0;
        if (toggleField("##b", &v)) { sv = {true, v ? 1 : 0}; store(); commit(std::string(b) + (v ? " 켬" : " 끔")); }
        if (sv.set) {
            ImGui::SameLine(0, px(8));
            resetButton(px(22));
        }
    } else if (pi.kind == SK_PCT) {
        scaled(0, 100, "%", [](int v) { return (int)lround(v / 2.55); }, [](int v) { return (int)lround(v * 2.55); });
    } else if (pi.kind == SK_SCALE) {
        scaled(0, 1000, "%", [](int v) { return (int)lround(v * 100 / 256.0); }, [](int v) { return (int)lround(v * 256 / 100.0); });
    } else if (pi.kind == SK_DEG10) {
        scaled(pi.minv / 10, pi.maxv / 10, "°", [](int v) { return (int)lround(v / 10.0); }, [](int v) { return v * 10; });
    } else if (pi.kind == SK_MS) {
        scaled(pi.minv, pi.maxv, "ms", [](int v) { return v; }, [](int v) { return v; });
    } else {
        int v = sv.set ? sv.v : themeVal;
        const float rw2 = sv.set ? px(22) : 0.f;
        const int r = scrubInt("##n", "", &v, pi.minv, pi.maxv, fw - rw2, !sv.set);
        if (r) { sv.set = true; sv.v = v; store(); }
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
    else snprintf(b, sizeof b, "스타일 %s · 변경 %d", w.styleName.c_str(), diffs);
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
    tooltip("공유 스타일: 여러 위젯이 같은 스타일을 사용합니다");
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
        if (ImGui::MenuItem("현재 스타일로 새 공유 스타일")) {
            SharedStyle s;
            s.name = uniqueStyleName(g.doc, std::string(typeInfo(w.type).abbr) + "_style");
            s.v = w.style;
            g.doc.styles.push_back(s);
            w.styleName = s.name;
            commit("스타일 " + s.name + " 만들기");
        }
        if (diffs > 0) {
            snprintf(b, sizeof b, "%d곳", styleUsers(g.doc, w.styleName));
            if (ImGui::MenuItem("변경 사항을 스타일에 반영", b)) {
                const int n = pushStyle(g.doc, w);
                commit(w.name + " → 스타일 " + w.styleName);
                showToast("스타일 " + w.styleName + " · 다른 위젯 " + std::to_string(n) + "개에 반영");
            }
            if (ImGui::MenuItem("스타일 값으로 되돌리기")) { revertToStyle(g.doc, w); commit(w.name + " 스타일 값으로"); }
        }
        if (diffs >= 0 && ImGui::MenuItem("연결 해제")) { w.styleName.clear(); commit(w.name + " 스타일 연결 해제"); }
        ImGui::PopFont();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    ImGui::SetCursorScreenPos(back);
}

// 속성 묶음
struct StyleGroup { const char* title; std::vector<int> props; };
static const StyleGroup kText = {"텍스트", {SP_FACE, SP_TEXT_FONT, SP_TEXT_COLOR, SP_TEXT_OPA, SP_TALIGN, SP_LETTER, SP_LINE, SP_DECOR}};
static const StyleGroup kBack = {"배경", {SP_BG_COLOR, SP_BG_OPA, SP_GRAD_DIR, SP_GRAD_COLOR, SP_RADIUS, SP_PAD, SP_SHADOW}};
static const StyleGroup kLine = {"테두리", {SP_BORDER_COLOR, SP_BORDER_WIDTH}};
static const StyleGroup kPic = {"이미지", {SP_IMG_OPA, SP_IMG_TINT, SP_IMG_TINT_OPA}};
static const StyleGroup kArc = {"아크", {SP_ARC_COLOR, SP_ARC_WIDTH}};
static const StyleGroup kAll = {"전체", {SP_OPA}};
// 속성 더 보기
static const StyleGroup kMore[] = {
    {"패딩·마진", {SP_PAD_TOP, SP_PAD_BOTTOM, SP_PAD_LEFT, SP_PAD_RIGHT, SP_PAD_ROW, SP_PAD_COLUMN, SP_MARGIN_TOP, SP_MARGIN_BOTTOM, SP_MARGIN_LEFT, SP_MARGIN_RIGHT}},
    {"그라데이션·배경 이미지", {SP_BG_MAIN_STOP, SP_BG_GRAD_STOP, SP_BG_MAIN_OPA, SP_BG_GRAD_OPA, SP_BG_IMAGE_SRC, SP_BG_IMAGE_OPA, SP_BG_IMAGE_RECOLOR,
                               SP_BG_IMAGE_RECOLOR_OPA, SP_BG_IMAGE_TILED}},
    {"테두리·아웃라인", {SP_BORDER_OPA, SP_BORDER_SIDE, SP_BORDER_POST, SP_OUTLINE_WIDTH, SP_OUTLINE_COLOR, SP_OUTLINE_OPA, SP_OUTLINE_PAD}},
    {"그림자", {SP_SHADOW_OFS_X, SP_SHADOW_OFS_Y, SP_SHADOW_SPREAD, SP_SHADOW_COLOR, SP_SHADOW_OPA}},
    {"라인", {SP_LINE_WIDTH, SP_LINE_DASH_WIDTH, SP_LINE_DASH_GAP, SP_LINE_ROUNDED, SP_LINE_COLOR, SP_LINE_OPA}},
    {"아크 끝", {SP_ARC_ROUNDED, SP_ARC_OPA}},
    {"변형", {SP_TR_WIDTH, SP_TR_HEIGHT, SP_TRANSLATE_X, SP_TRANSLATE_Y, SP_TR_SCALE_X, SP_TR_SCALE_Y, SP_TR_ROTATION, SP_TR_PIVOT_X, SP_TR_PIVOT_Y,
             SP_TR_SKEW_X, SP_TR_SKEW_Y}},
    {"기타", {SP_CLIP_CORNER, SP_OPA_LAYERED, SP_COLOR_FILTER_OPA, SP_BLEND_MODE, SP_BASE_DIR, SP_ANIM_DURATION, SP_TRANSITION}},
};

static void groupTitle(ImDrawList* dl, const char* title, float W) {
    const ImVec2 gp = ImGui::GetCursorScreenPos();
    textAt(dl, F.med, 14, gp + ImVec2(0, px(4)), col::ink3, title, 1.f);
    hline(dl, gp.x + textW(F.med, 14, title, 1.f) + px(10), gp.x + W, gp.y + px(14), col::hair);
    ImGui::Dummy(ImVec2(W, px(26)));
}

// 03 스타일: 파트·상태 고르기, 속성 묶음
void propsStyle(Widget& w, float W) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[160];
    bool styleOpen;
    {
        const ImVec2 hp = ImGui::GetCursorScreenPos();
        const float hw = ImGui::GetContentRegionAvail().x;
        styleOpen = sectionHeader("03", "스타일", nullptr, true, "빨간 표시: 테마 기본값을 재정의한 속성");
        drawSharedStyleLink(w, hp, hw);
    }
    if (!styleOpen) return;
    if (!partShown(g.editPart, w.type)) g.editPart = PT_MAIN;
    const int part = g.editPart;
    // 어디를(파트), 언제(상태) 꾸미는지 고른다. 다른 칸처럼 왼쪽에 이름, 오른쪽에 값. 목록의 줄마다 한 줄 설명이 붙는다
    static const char* const kPartWhat[PT_COUNT] = {"위젯 전체", "값을 나타내는 부분", "손잡이", "선택된 항목", "항목(버튼·셀·눈금)", "스크롤바", "커서"};
    static const char* const kStateWhat[ST_COUNT] = {"평소 모양", "누르고 있는 동안", "켜졌거나 선택된 상태", "입력 대상으로 선택된 상태", "사용할 수 없는 상태",
                                                     "마우스 포인터가 올라간 상태", "키보드·엔코더로 포커스된 상태", "엔코더로 값을 바꾸는 중", "스크롤하는 중",
                                                     "코드에서 직접 켜는 상태", "코드에서 직접 켜는 상태", "코드에서 직접 켜는 상태", "코드에서 직접 켜는 상태"};
    pushFont(F.ui, 15);
    int nparts = 0;
    for (int k = 0; k < PT_COUNT; k++) nparts += partShown(k, w.type);
    if (nparts > 1) {   // 파트가 MAIN뿐인 위젯은 고를 것이 없으니 줄을 두지 않는다
        fieldLabel("파트", part != PT_MAIN);
        tooltip("위젯의 어느 부분을 꾸밀지 고릅니다 (LVGL 파트)");
        snprintf(b, sizeof b, "%s · %s", partName(part), kPartWhat[part]);
        if (comboField("##part", b, ImGui::GetContentRegionAvail().x)) {
            const char* pn[PT_COUNT];
            for (int k = 0; k < PT_COUNT; k++) pn[k] = partName(k);
            describedItemsWidth(pn, kPartWhat, PT_COUNT);
            for (int k = 0; k < PT_COUNT; k++) {
                if (!partShown(k, w.type)) continue;
                bool any = false;
                for (int s2 = 0; s2 < ST_COUNT; s2++) any = any || w.style.any(k, s2);
                if (describedItem(partName(k), kPartWhat[k], any, k == part)) g.editPart = k;
            }
            endComboField();
        }
    }
    {
        bool others = false;   // 기본 말고 다른 상태에 정한 값이 있는가
        for (int k = 1; k < ST_COUNT; k++) others = others || w.style.any(part, k);
        fieldLabel("상태", g.editState != ST_DEFAULT || others);
        tooltip("위젯이 어떤 상태일 때의 스타일인지 고릅니다 (LVGL 상태). 빨간 점: 값을 정해 둔 상태");
        if (comboField("##state", stateKo(g.editState), ImGui::GetContentRegionAvail().x)) {
            const char* sn[ST_COUNT];
            for (int k = 0; k < ST_COUNT; k++) sn[k] = stateKo(k);
            describedItemsWidth(sn, kStateWhat, ST_COUNT);
            for (int k = 0; k < ST_COUNT; k++) {
                if (k == ST_TABS) ImGui::Separator();   // 자주 쓰는 다섯 뒤에 나머지
                if (describedItem(stateKo(k), kStateWhat[k], w.style.any(part, k), k == g.editState)) { g.editState = k; g.needsBuild = true; }
            }
            endComboField();
        }
    }
    ImGui::PopFont();
    gap(4);
    const int st = g.editState;
    auto shown = [&](int p) { return stylePartShown(p, w.type, part) || w.style.has(st, p, part); };
    auto drawGroup = [&](const StyleGroup& gr, bool onlySet) {
        bool any = false;
        for (int p : gr.props) any = any || (onlySet ? w.style.has(st, p, part) : shown(p));
        if (!any) return;
        groupTitle(dl, gr.title, W);
        for (int p : gr.props) {
            if (onlySet ? !w.style.has(st, p, part) : !shown(p)) continue;
            // 끝 색은 그라데이션을 켰을 때만
            if (p == SP_GRAD_COLOR && !w.style.has(st, p, part) && lvhost::styleValuePart(w.id, SP_GRAD_DIR, part) == 0) continue;
            styleRow(w, st, p, part);
        }
        gap(6);
    };
    const bool textFirst = w.type == WType::Label || w.type == WType::Button || w.type == WType::Checkbox;
    std::vector<const StyleGroup*> order;
    if (part == PT_MAIN && textFirst) order = {&kText, &kBack, &kLine, &kAll};
    else if (part == PT_MAIN) order = {&kPic, &kArc, &kBack, &kLine, &kText, &kAll};
    else order = {&kBack, &kLine, &kArc, &kText, &kAll};
    for (const StyleGroup* gr : order) drawGroup(*gr, false);
    // 속성 더 보기: 접혀 있어도 정한 값은 보인다
    int setMore = 0;
    for (const StyleGroup& gr : kMore) for (int p : gr.props) setMore += w.style.has(st, p, part);
    {
        snprintf(b, sizeof b, g.styleMore ? "속성 접기" : setMore ? "속성 더 보기 · %d개 설정됨" : "속성 더 보기", setMore);
        const ImVec2 lp = ImGui::GetCursorScreenPos();
        const float lw = textW(F.ui, 14, b) + px(16);
        if (ImGui::InvisibleButton("##more", ImVec2(lw, px(24)))) g.styleMore = !g.styleMore;
        const bool hv = ImGui::IsItemHovered();
        if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        textAt(dl, F.ui, 14, lp + ImVec2(0, px(4)), hv ? col::ink : col::ink2, b);
        const ImVec2 c(lp.x + lw - px(6), lp.y + px(12));
        const float a = px(3.5f), t = px(2.f);
        if (g.styleMore) dl->AddTriangleFilled(c + ImVec2(-a, -t), c + ImVec2(a, -t), c + ImVec2(0, a - t + px(1)), hv ? col::ink : col::ink3);
        else dl->AddTriangleFilled(c + ImVec2(-t, -a), c + ImVec2(-t, a), c + ImVec2(a - t + px(1), 0), hv ? col::ink : col::ink3);
        tooltip("패딩·마진, 배경 이미지, 아웃라인, 그림자, 라인, 변형, 트랜지션 등");
    }
    for (const StyleGroup& gr : kMore) drawGroup(gr, !g.styleMore);
    if (st != ST_DEFAULT || part != PT_MAIN) {
        gap(2);
        if (part == PT_MAIN) snprintf(b, sizeof b, "%s 상태로 미리 보는 중", stateKo(st));
        else snprintf(b, sizeof b, "%s 파트 · %s 상태", partName(part), stateKo(st));
        noteText(b);
    }
}
