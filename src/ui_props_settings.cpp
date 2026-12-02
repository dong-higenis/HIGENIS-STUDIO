// 오른쪽 패널: 위젯 속성 02 설정(형식마다 다른 칸, 기호, 글자 꾸밈, 그림, 탭·키보드·배치)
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

// 글자 맨 앞의 기호를 고른다. 이미 있으면 바꾼다
static bool symbolPick(const char* id, std::string* text) {
    ImGui::PushID(id);
    bool changed = false;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(p + ImVec2(0, px(4)));
    if (textLink("기호")) ImGui::OpenPopup("##sym");
    tooltip("LVGL 내장 기호 넣기");
    ImVec2 bmax = ImGui::GetItemRectMax();
    ImGui::SetNextWindowPos(ImVec2(bmax.x, bmax.y + px(6)), ImGuiCond_Always, ImVec2(1, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(14), px(12)));
    if (ImGui::BeginPopup("##sym")) {
        std::vector<uint32_t> cps = fontgen::decode(*text);
        const bool has = !cps.empty() && symbolOf(cps[0]);
        auto setSymbol = [&](uint32_t cp) {
            if (has) { cps.erase(cps.begin()); if (!cps.empty() && cps[0] == ' ') cps.erase(cps.begin()); }
            std::string rest;
            for (uint32_t c : cps) rest += fontgen::encode(c);
            *text = cp ? fontgen::encode(cp) + (rest.empty() ? "" : " " + rest) : rest;
            changed = true;
            ImGui::CloseCurrentPopup();
        };
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float cell = px(32);
        ImVec2 o = ImGui::GetCursorScreenPos();
        for (int i = 0; i < kSymbolCount; i++) {
            ImVec2 a = o + ImVec2((i % 10) * cell, (i / 10) * cell);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##s", ImVec2(cell, cell))) setSymbol(kSymbols[i].cp);
            bool hv = ImGui::IsItemHovered();
            ImGui::PopID();
            bool on = has && cps.size() && cps[0] == kSymbols[i].cp;
            if (hv) { dl->AddRectFilled(a, a + ImVec2(cell, cell), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
            if (on) dl->AddRect(a, a + ImVec2(cell, cell), col::red);
            std::string g1 = fontgen::encode(kSymbols[i].cp);
            float w = textW(F.ui, 17, g1.c_str());
            textAt(dl, F.ui, 17, a + ImVec2((cell - w) * 0.5f, (cell - textH(F.ui, 17)) * 0.5f), on ? col::red : col::ink, g1.c_str());
            if (hv) tooltip(kSymbols[i].ko, kSymbols[i].macro);
        }
        ImGui::SetCursorScreenPos(o);
        ImGui::Dummy(ImVec2(cell * 10, cell * ((kSymbolCount + 9) / 10) + px(4)));
        if (has && textLink("기호 없애기", col::ink2)) setSymbol(0);
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
    return changed;
}

static double luma(int c) { return 0.2126 * (c >> 16 & 255) + 0.7152 * (c >> 8 & 255) + 0.0722 * (c & 255); }

// 라벨의 긴 글 처리와 글자 꾸밈
static void drawTextFx(Widget& w, float W) {
    char b[120];
    if (!w.autoSize) {
        fieldLabel("긴 글");
        const char* modes[4] = {"줄바꿈", "점줄임", "흐르기", "자르기"};
        int m = w.x2.longMode;
        if (segTabs("##long", modes, 4, &m) && m != w.x2.longMode) { w.x2.longMode = m; commit(w.name + " 긴 글 " + modes[m]); }
    }
    fieldLabel("글자 꾸밈");
    const char* fxs[4] = {"없음", "그림자", "외곽선", "번짐"};
    int f = w.x2.fx;
    if (segTabs("##fx", fxs, 4, &f) && f != w.x2.fx) {
        // 글자색의 반대 밝기로 시작한다
        const int tc = lvhost::styleValue(w.id, SP_TEXT_COLOR);
        if (w.x2.fx == 0) w.x2.fxColor = luma(tc) > 128 ? 0x000000 : 0xFFFFFF;
        w.x2.fx = f;
        if (f == 1) { w.x2.fxDx = 1; w.x2.fxDy = 2; w.x2.fxOpa = 200; }
        if (f == 2) { w.x2.fxSize = 2; w.x2.fxOpa = 255; }
        if (f == 3) { w.x2.fxSize = 5; w.x2.fxDx = 0; w.x2.fxDy = 1; w.x2.fxOpa = 255; }
        commit(w.name + " 글자 꾸밈 " + fxs[f]);
    }
    if (w.x2.fx) {
        fieldLabel("꾸밈 색");
        int cr = colorField("##fxc", &w.x2.fxColor, true, w.x2.fxColor, ImGui::GetContentRegionAvail().x);
        if (cr == 3) w.x2.fxColor = 0;
        handleField(cr == 3 ? 2 : cr, w.name + " 꾸밈 색");
        const float hw = (W - px(16)) * 0.5f;
        auto two = [&](const char* id1, const char* l1, int* v1, int a1, int b1, const char* id2, const char* l2, int* v2, int a2, int b2) {
            int r1 = scrubInt(id1, l1, v1, a1, b1, hw);
            ImGui::SameLine(0, px(16));
            int r2 = scrubInt(id2, l2, v2, a2, b2, hw);
            handleField(std::max(r1, r2), w.name + " 글자 꾸밈");
        };
        int pct = (int)lround(w.x2.fxOpa / 2.55);
        const int before = pct;
        if (w.x2.fx == 2) two("##fs", "두께", &w.x2.fxSize, 1, 6, "##fo", "세기 %", &pct, 0, 100);
        else {
            if (w.x2.fx == 3) two("##fs", "반경", &w.x2.fxSize, 1, 12, "##fo", "세기 %", &pct, 0, 100);
            else { int r = scrubInt("##fo", "세기 %", &pct, 0, 100, hw); handleField(r, w.name + " 글자 꾸밈"); }
            two("##fx", "가로", &w.x2.fxDx, -20, 20, "##fy", "세로", &w.x2.fxDy, -20, 20);
        }
        if (pct != before) w.x2.fxOpa = ImClamp((int)lround(pct * 2.55), 0, 255);
        if (w.x2.fx == 3) noteText("번짐은 글자를 49번 그립니다. 느린 장치에서는 외곽선이 가볍습니다.");
        if (w.x2.longMode == 2) noteText("흐르는 글자에는 꾸밈이 적용되지 않습니다.");
    }
    // 글자 밑판: 스타일의 배경을 한 번에
    fieldLabel("밑판");
    StyleVal* st = w.style[ST_DEFAULT];
    int cur = !st[SP_BG_OPA].set || st[SP_BG_OPA].v == 0 ? 0 : !st[SP_BG_COLOR].set ? -1 : luma(st[SP_BG_COLOR].v) < 60 ? 1 : st[SP_BG_COLOR].v == 0xFFDF5A ? 3 : luma(st[SP_BG_COLOR].v) > 230 ? 2 : -1;
    const char* plates[4] = {"없음", "어둡게", "밝게", "형광펜"};
    const int was = cur;
    if (segTabs("##plate", plates, 4, &cur) && cur != was) {
        for (int p : {SP_BG_COLOR, SP_BG_OPA, SP_RADIUS, SP_PAD}) st[p].set = false;
        if (cur > 0) {
            static const int color[4] = {0, 0x000000, 0xFFFFFF, 0xFFDF5A}, opa[4] = {0, 150, 190, 255}, rad[4] = {0, 6, 6, 2}, pad[4] = {0, 6, 6, 3};
            st[SP_BG_COLOR] = {true, color[cur]};
            st[SP_BG_OPA] = {true, opa[cur]};
            st[SP_RADIUS] = {true, rad[cur]};
            st[SP_PAD] = {true, pad[cur]};
            const int tc = lvhost::styleValue(w.id, SP_TEXT_COLOR);
            if ((cur == 1) != (luma(tc) > 128)) st[SP_TEXT_COLOR] = {true, cur == 1 ? 0xFFFFFF : 0x1B1B1B};   // 판 위에서 읽히는 글자색
        }
        commit(w.name + " 밑판 " + plates[cur]);
    }
    (void)b;
}

// 그림 부품의 사양
static void drawImageProps(Widget& w, float W) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[200];
    if (g.focusName == w.id) { g.focusName = 0; importImage(w); }
    const auto* pa = image::find(g.doc, w.text);
    const std::shared_ptr<const ImageAsset> a = pa ? *pa : nullptr;
    // 견본
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float H = px(112);
    if (ImGui::InvisibleButton("##thumb", ImVec2(W, H))) importImage(w);
    const bool hv = ImGui::IsItemHovered();
    if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    tooltip(a ? "눌러서 다른 그림으로 바꾸기" : "눌러서 그림 불러오기");
    dl->AddRectFilled(p, p + ImVec2(W, H), col::sheet);
    dl->AddRect(p, p + ImVec2(W, H), hv ? col::ink2 : col::hair2);
    if (a) {
        const float k = std::min({(W - px(16)) / a->w, (H - px(16)) / a->h, 4.f * g.S});
        const int tw = std::max(1, (int)(a->w * k)), th = std::max(1, (int)(a->h * k));
        static std::weak_ptr<const ImageAsset> shown;
        static int sw = 0, sh = 0;
        if (shown.lock() != a || sw != tw || sh != th) {
            const std::vector<uint32_t> px2 = image::fitted(a, tw, th, image::FIT_STRETCH);
            platformUploadCanvas(px2.data(), tw, th, 1, 3);
            shown = a;
            sw = tw;
            sh = th;
        }
        const ImVec2 o = ImFloor(p + (ImVec2(W, H) - ImVec2((float)tw, (float)th)) * 0.5f);
        if (void* tex = platformCanvasTexture(3)) dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), o, o + ImVec2((float)tw, (float)th));
        dl->AddRect(o - ImVec2(1, 1), o + ImVec2(tw + 1.f, th + 1.f), col::hair2);
    } else {
        const char* t1 = "그림을 끌어다 놓거나 눌러서 불러오세요";
        const char* t2 = "PNG · JPG · BMP · GIF";
        textAt(dl, F.ui, 15, ImFloor(p + ImVec2((W - textW(F.ui, 15, t1)) * 0.5f, H * 0.5f - px(22))), hv ? col::ink : col::ink2, t1);
        textAt(dl, F.mono, 12, ImFloor(p + ImVec2((W - textW(F.mono, 12, t2)) * 0.5f, H * 0.5f + px(6))), col::ink3, t2);
    }
    gap(4);
    if (a) {
        snprintf(b, sizeof b, "%s  ·  %d × %d", a->file.c_str(), a->w, a->h);
        const ImVec2 ip = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, ip + ImVec2(0, px(3)), col::ink2, ellipsize(F.ui, 14, b, W - px(100)).c_str());
        ImGui::SetCursorScreenPos(ip + ImVec2(W - textW(F.med, 14, "그림 크기대로"), px(3)));
        if (textLink("그림 크기대로")) { sizeToImage(w, *a, 1.0); commit(w.name + " 그림 크기대로"); }
        tooltip("위젯을 그림의 실제 크기로(화면보다 크면 화면에 맞춰)");
        ImGui::SetCursorScreenPos(ip + ImVec2(0, px(28)));
        if (g.doc.images.size() > 1) {
            fieldLabel("그림 고르기");
            if (comboField("##pickimg", w.text.c_str(), ImGui::GetContentRegionAvail().x)) {
                for (auto& x : g.doc.images)
                    if (ImGui::Selectable((x->name + "   " + x->file).c_str(), x->name == w.text)) { w.text = x->name; commit(w.name + " 그림 " + x->file); }
                endComboField();
            }
        }
        fieldLabel("맞추기");
        const char* fits[image::FIT_COUNT];
        for (int i = 0; i < image::FIT_COUNT; i++) fits[i] = image::fitKo(i);
        int f = image::fit(w);
        if (segTabs("##fit", fits, image::FIT_COUNT, &f) && f != w.minv) { w.minv = f; commit(w.name + " 맞추기 " + fits[f]); }
        ImageFx& x = w.x2.img;
        const float hw = (W - px(16)) * 0.5f;
        auto two = [&](const char* l1, int* v1, int a1, int b1, const char* l2, int* v2, int a2, int b2) {
            ImGui::PushID(l1);
            const int r1 = scrubInt("##a", l1, v1, a1, b1, hw);
            ImGui::SameLine(0, px(16));
            const int r2 = scrubInt("##b", l2, v2, a2, b2, hw);
            ImGui::PopID();
            handleField(std::max(r1, r2), w.name + " 그림 손보기");
        };
        if (f == image::FIT_COVER || f == image::FIT_CENTER) two("자리 가로%", &x.focusX, 0, 100, "자리 세로%", &x.focusY, 0, 100);
        two("흐리게", &x.blur, 0, 40, "밝기", &x.bright, -100, 100);
        two("채도", &x.sat, -100, 100, "그늘 %", &x.shade, 0, 100);
        if (x.shade > 0) {
            fieldLabel("그늘 자리");
            const char* dirs[3] = {"아래", "위", "전체"};
            int sd = x.shadeDir;
            if (segTabs("##shade", dirs, 3, &sd) && sd != x.shadeDir) { x.shadeDir = sd; commit(w.name + " 그늘 " + dirs[sd]); }
        }
        {
            fieldLabel("도트 그림");
            bool on = x.crisp != 0;
            if (toggleField("##crisp", &on)) { x.crisp = on; commit(w.name + (on ? " 도트 또렷하게" : " 도트 부드럽게")); }
            tooltip("확대해도 픽셀 모서리를 또렷하게");
            fieldLabel("배경 지우기");
            on = x.cut > 0;
            const float tx = ImGui::GetCursorScreenPos().x;
            if (toggleField("##cut", &on)) { x.cut = on ? 25 : 0; commit(w.name + (on ? " 배경 지움" : " 배경 되살림")); }
            tooltip("가장자리와 이어진 단색·체크무늬 배경을 투명하게");
            if (x.cut > 0) {
                ImGui::SameLine(0, px(10));
                (void)tx;
                handleField(scrubInt("##cutv", "범위", &x.cut, 1, 100, ImGui::GetContentRegionAvail().x), w.name + " 배경 지우기");
            }
        }
    } else {
        fieldLabel("C 이름");
        handleField(fieldText("##src", &w.text, ImGui::GetContentRegionAvail().x, "이미 가진 lv_image_dsc_t"), w.name + " 소스");
    }
    fieldLabel("보관");
    const char* places[2] = {"플래시", "SD 카드"};
    int pl = image::onSd(w) ? 1 : 0;
    if (segTabs("##place", places, 2, &pl) && pl != w.value) { w.value = pl; commit(w.name + " 보관 " + places[pl]); }
    if (image::onSd(w)) {
        fieldLabel("SD 경로");
        pushFont(F.mono, 13);
        const std::string hint = a ? image::sdPath(g.doc, w) : "/사진.bin";
        handleField(fieldText("##sdpath", &w.text2, ImGui::GetContentRegionAvail().x, hint.c_str()), w.name + " SD 경로");
        ImGui::PopFont();
    }
    if (a) {
        int iw, ih;
        image::size(g.doc, w, iw, ih);
        const auto v = image::variant(a, iw, ih, image::fit(w), g.doc.depth, w.x2.img);
        snprintf(b, sizeof b, "%s  ·  %d × %d  ·  %.1f KB%s", v->cfName() + 16, iw, ih, v->data.size() / 1024.0, image::onSd(w) ? " (카드에 .bin으로)" : "");
        noteText(b);
    } else if (image::onSd(w)) noteText("SD에 이미 있는 LVGL .bin 파일의 경로를 적으세요.");
}

// 02 설정의 한 줄: 이름표와 입력 칸
struct PropRows {
    Widget& w;
    void text(const char* label, std::string* v, const char* note, bool focus, bool sym = false) {
        fieldLabel(label);
        if (focus && g.focusName == w.id) { ImGui::SetKeyboardFocusHere(); g.focusName = 0; }
        int r = fieldText((std::string("##") + label).c_str(), v, ImGui::GetContentRegionAvail().x - (sym ? textW(F.med, 14, "기호") + px(14) : 0.f));
        handleField(r, w.name + " " + note);
        if (sym) {
            ImGui::SameLine(0, px(14));
            if (symbolPick("##pick", v)) commit(w.name + " 기호");
        }
    }
    void num(const char* label, int* v, int mn, int mx) {
        fieldLabel(label);
        int r = scrubInt((std::string("##") + label).c_str(), "", v, mn, mx, ImGui::GetContentRegionAvail().x);
        char nb[96];
        snprintf(nb, sizeof nb, "%s %s %d", w.name.c_str(), label, *v);
        handleField(r, nb);
    }
    void flag(const char* label, bool* v) {
        fieldLabel(label);
        if (toggleField((std::string("##") + label).c_str(), v)) commit(w.name + " " + label + (*v ? " 켬" : " 끔"));
    }
};

// 컨테이너: 자식 배치(flex)
static void containerFields(Widget& w, float W) {
    static const char* flows[] = {"없음 · 자유 배치", "가로로", "세로로", "가로로 · 줄바꿈", "세로로 · 줄바꿈"};
    static const char* mains[] = {"처음", "가운데", "끝", "사이 같게", "고르게", "둘레 같게"};
    static const char* crosses[] = {"처음", "가운데", "끝"};
    auto pick = [&](const char* label, const char* id, const char* const* items, int n, int* v) {
        fieldLabel(label, *v != 0);
        pushFont(F.ui, 15);
        if (comboField(id, items[std::clamp(*v, 0, n - 1)], ImGui::GetContentRegionAvail().x)) {
            for (int i = 0; i < n; i++)
                if (ImGui::Selectable(items[i], i == *v) && i != *v) { *v = i; commit(w.name + " " + label + " " + items[i]); }
            endComboField();
        }
        ImGui::PopFont();
    };
    pick("배치", "##flex", flows, 5, &w.x2.flex);
    if (w.x2.flex) {
        pick(flexRow(w.x2.flex) ? "가로 정렬" : "세로 정렬", "##fmain", mains, 6, &w.x2.flexMain);
        pick(flexRow(w.x2.flex) ? "세로 정렬" : "가로 정렬", "##fcross", crosses, 3, &w.x2.flexCross);
        handleField(scrubInt("##fgap", "간격", &w.x2.flexGap, 0, 400, W), w.name + " 배치 간격");
    }
}

// 키보드: 모드와 연결할 입력창
static void keyboardFields(Widget& w, PropRows& row) {
    Screen& s = curScreen();
    static const char* modes[] = {"글자", "숫자"};
    fieldLabel("모드", w.value != 0);
    pushFont(F.ui, 15);
    if (comboField("##kbmode", modes[std::clamp(w.value, 0, 1)], ImGui::GetContentRegionAvail().x)) {
        for (int i = 0; i < 2; i++)
            if (ImGui::Selectable(modes[i], i == w.value) && i != w.value) { w.value = i; commit(w.name + " 모드 " + modes[i]); }
        endComboField();
    }
    fieldLabel("입력창", !w.text.empty());
    if (comboField("##kbta", w.text.empty() ? "누른 입력창" : w.text.c_str(), ImGui::GetContentRegionAvail().x)) {
        if (ImGui::Selectable("누른 입력창", w.text.empty()) && !w.text.empty()) { w.text.clear(); commit(w.name + " 입력창 누른 것"); }
        for (const Widget& t : s.widgets)
            if (t.type == WType::Textarea && ImGui::Selectable(t.name.c_str(), t.name == w.text)) { w.text = t.name; commit(w.name + " 입력창 " + t.name); }
        endComboField();
    }
    ImGui::PopFont();
    row.flag("누를 때만 보이기", &w.checked);
    tooltip("입력창을 누르면 나타나고, 확인·취소하면 숨습니다 (편집 화면에서는 늘 보임)");
    bool any = false;
    for (const Widget& t : s.widgets) any = any || t.type == WType::Textarea;
    if (!any) noteText("이 시트에 입력창이 없습니다. 입력창을 놓으면 키보드가 거기에 글자를 넣습니다.");
}

// 탭 뷰: 탭 목록이 바뀌었거나 다른 위젯을 골랐으면 true(w를 더 쓰지 않는다)
static bool tabviewFields(Widget& w, float W, PropRows& row) {
    Screen& s = curScreen();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[160];
    static const char* poss[] = {"위", "아래", "왼쪽", "오른쪽", "없음 · 밀어서 넘기기"};
    fieldLabel("탭 바 위치", w.x2.tabPos != 0);
    tooltip("탭 이름 버튼이 늘어선 줄(Tab bar)의 자리");
    pushFont(F.ui, 15);
    if (comboField("##tpos", poss[std::clamp(w.x2.tabPos, 0, 4)], ImGui::GetContentRegionAvail().x)) {
        for (int i = 0; i < 5; i++)
            if (ImGui::Selectable(poss[i], i == w.x2.tabPos) && i != w.x2.tabPos) { w.x2.tabPos = i; commit(w.name + " 탭 바 " + poss[i]); }
        endComboField();
    }
    ImGui::PopFont();
    if (w.x2.tabPos < 4) row.num(w.x2.tabPos < 2 ? "탭 바 높이" : "탭 바 너비", &w.x2.tabSize, 16, 200);
    std::vector<int> pages;
    for (const Widget& c : s.widgets) if (c.parent == w.id && c.type == WType::TabPage) pages.push_back(c.id);
    if (!pages.empty()) {
        fieldLabel("처음 열릴 탭", w.value != 0);
        pushFont(F.ui, 15);
        const Widget* cur = findWidget(s, pages[std::clamp(w.value, 0, (int)pages.size() - 1)]);
        if (comboField("##tfirst", cur ? cur->text.c_str() : "", ImGui::GetContentRegionAvail().x)) {
            for (int k = 0; k < (int)pages.size(); k++) {
                const Widget* pg = findWidget(s, pages[k]);
                snprintf(b, sizeof b, "%02d  %s", k + 1, pg ? pg->text.c_str() : "");
                if (ImGui::Selectable(b, k == w.value) && k != w.value) { w.value = k; commit(w.name + " 처음 열릴 탭 " + std::to_string(k + 1)); }
            }
            endComboField();
        }
        ImGui::PopFont();
    }
    gap(6);
    // 탭 목록: 누르면 그 탭을 골라 도면에 펼치고, 끌어서 순서를 바꾼다
    const int shown = shownTab(s, w, g.sel);
    int remove = 0, pick = 0, dragId = 0, dropAt = -1;
    for (int k = 0; k < (int)pages.size(); k++) {
        const Widget* pg = findWidget(s, pages[k]);
        if (!pg) continue;
        ImGui::PushID(pg->id);
        const ImVec2 rp = ImGui::GetCursorScreenPos();
        const float rh = px(26);
        ImGui::SetNextItemAllowOverlap();
        if (ImGui::InvisibleButton("##page", ImVec2(W, rh))) pick = pg->id;
        const bool hv = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenOverlappedByItem);
        if (pages.size() > 1 && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
            ImGui::SetDragDropPayload("TABPG", &pg->id, sizeof(int));
            ImGui::EndDragDropSource();
        }
        const bool dragging = ImGui::IsDragDropActive() && ImGui::GetDragDropPayload() &&
                              ImGui::GetDragDropPayload()->IsDataType("TABPG");
        if (dragging && *(const int*)ImGui::GetDragDropPayload()->Data == pg->id)
            dl->AddRectFilled(rp, rp + ImVec2(W, rh), alpha(col::blue, 0.18f));
        if (ImGui::BeginDragDropTarget()) {
            const bool below = ImGui::GetIO().MousePos.y > rp.y + rh * 0.5f;
            const float ly = below ? rp.y + rh - 1 : rp.y;
            dl->AddLine(ImVec2(rp.x + px(24), ly), ImVec2(rp.x + W, ly), col::red, 2.f);
            if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("TABPG", ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
                dragId = *(const int*)pl->Data;
                dropAt = k + (below ? 1 : 0);
            }
            ImGui::EndDragDropTarget();
        }
        if (hv && !dragging) dl->AddRectFilled(rp, rp + ImVec2(W, rh), col::hover);
        snprintf(b, sizeof b, "%02d", k + 1);
        textAt(dl, F.mono, 11, rp + ImVec2(px(2), px(7)), k == shown ? col::red : col::ink3, b);
        textAt(dl, k == shown ? F.med : F.ui, 15, rp + ImVec2(px(28), px(4)), col::ink, ellipsize(F.ui, 15, pg->text, W - px(80)).c_str());
        if (hv && pages.size() > 1) {   // 손잡이: 끌어서 순서 바꾸기
            const ImVec2 gc = rp + ImVec2(W - px(40), rh * 0.5f);
            for (int gy = -1; gy <= 1; gy++)
                for (int gx = 0; gx < 2; gx++) dl->AddCircleFilled(gc + ImVec2(gx * px(4), gy * px(4)), px(1.2f), col::ink3);
            if (ImGui::GetIO().MousePos.x > gc.x - px(10) && ImGui::GetIO().MousePos.x < gc.x + px(14)) tooltip("끌어서 순서 바꾸기");
        }
        hline(dl, rp.x, rp.x + W, rp.y + rh - 1, col::hair);
        if (pages.size() > 1) {
            ImGui::SetCursorScreenPos(rp + ImVec2(W - px(22), px(2)));
            if (ImGui::InvisibleButton("##del", ImVec2(px(22), rh - px(4)))) remove = pg->id;
            const bool dh = ImGui::IsItemHovered();
            const ImVec2 c = rp + ImVec2(W - px(11), rh * 0.5f);
            const float kk = px(3.5f);
            dl->AddLine(c - ImVec2(kk, kk), c + ImVec2(kk, kk), dh ? col::red : col::ink3, 1.2f);
            dl->AddLine(c + ImVec2(-kk, kk), c + ImVec2(kk, -kk), dh ? col::red : col::ink3, 1.2f);
            tooltip("탭 삭제");
        }
        ImGui::SetCursorScreenPos(rp + ImVec2(0, rh));
        ImGui::PopID();
    }
    if (textLink("+ 탭 추가")) {   // 목록이 바뀌어 w를 더 쓰지 않는다
        const std::string nm = w.name;
        const int id = addWidget(g.doc, s, WType::TabPage, w.id, 0, 0, 0, 0);
        findWidget(s, id)->text = "Tab " + std::to_string(pages.size() + 1);
        commit(nm + " 탭 추가");
        selectWidget(id);
        return true;
    }
    if (remove) {
        const std::string nm = findWidget(s, remove)->text;
        const int wid = w.id;
        deleteWidget(s, remove);
        Widget* tv = findWidget(s, wid);
        if (tv) tv->value = std::clamp(tv->value, 0, std::max(0, (int)pages.size() - 2));
        commit("탭 " + nm + " 삭제");
        return true;   // w가 가리키던 자리가 바뀌었다
    }
    if (dragId && dropAt >= 0) {
        // 놓은 자리(빼기 전 기준)를 뺀 뒤의 자리로 바꾼다
        const int from = (int)(std::find(pages.begin(), pages.end(), dragId) - pages.begin());
        const int to = dropAt > from ? dropAt - 1 : dropAt;
        const Widget* dw = findWidget(s, dragId);
        const std::string nm = dw ? dw->text : "";
        if (from < (int)pages.size() && moveSiblingTo(s, dragId, to)) { commit("탭 " + nm + " 순서 변경"); return true; }
    }
    if (pick) { selectWidget(pick); return true; }
    return false;
}

// 탭 페이지: 다른 탭으로 옮겨 가면 true
static bool tabPageFields(Widget& w, PropRows& row) {
    Screen& s = curScreen();
    char b[160];
    row.text("이름", langText(w, &w.text), "탭 이름", true);
    // 같은 탭 뷰의 다른 탭으로 넘겨 보기. 순서는 탭 뷰의 목록에서 끌어서 바꾼다
    std::vector<int> pages;
    for (const Widget& c : s.widgets) if (c.parent == w.parent && c.type == WType::TabPage) pages.push_back(c.id);
    const int at = (int)(std::find(pages.begin(), pages.end(), w.id) - pages.begin());
    const int tv = w.parent;
    fieldLabel("탭");
    int go = 0;
    if (textLink("‹ 이전", at > 0 ? col::ink : col::hair2) && at > 0) go = pages[at - 1];
    ImGui::SameLine(0, px(14));
    snprintf(b, sizeof b, "%d / %d", at + 1, (int)pages.size());
    pushFont(F.mono, 13);
    ImGui::TextUnformatted(b);
    ImGui::PopFont();
    ImGui::SameLine(0, px(14));
    if (textLink("다음 ›", at + 1 < (int)pages.size() ? col::ink : col::hair2) && at + 1 < (int)pages.size()) go = pages[at + 1];
    ImGui::SameLine(0, px(18));
    if (textLink("탭 뷰")) go = tv;
    tooltip("탭 목록 보기 · 끌어서 순서 바꾸기");
    if (go) { selectWidget(go); return true; }
    return false;
}

// 02 설정: 형식마다 다른 칸. 위젯 목록이 바뀌어 w를 더 쓸 수 없으면 true
bool propsSettings(Widget& w, float W) {
    Screen& s = curScreen();
    const TypeInfo& ti = typeInfo(w.type);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[160];
    if (!sectionHeader("02", "설정", ti.key)) return false;
    PropRows row{w};
    switch (w.type) {
    case WType::Label: {
        fieldLabel("글자");
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - textW(F.med, 14, "기호"));
        if (symbolPick("##pick", &w.text)) commit(w.name + " 기호");
        if (g.focusName == w.id) { ImGui::SetKeyboardFocusHere(); g.focusName = 0; }
        handleField(fieldMultiline("##text", langText(w, &w.text), W, px(54)), w.name + " 글자");
        drawTextFx(w, W);
        break;
    }
    case WType::Button: row.text("글자", langText(w, &w.text), "글자", true, true); break;
    case WType::Checkbox: row.text("글자", langText(w, &w.text), "글자", true); row.flag("체크", &w.checked); break;
    case WType::Switch: row.flag("켜짐", &w.checked); break;
    case WType::Slider: case WType::Bar: case WType::Arc:
        row.num("값", &w.value, w.minv, w.maxv);
        row.num("최소", &w.minv, -100000, w.maxv - 1);
        row.num("최대", &w.maxv, w.minv + 1, 100000);
        if (w.type == WType::Arc) row.flag("게이지", &w.checked);
        break;
    case WType::Dropdown: case WType::Roller: {
        fieldLabel("선택지");
        textAt(dl, F.ui, 14, ImGui::GetCursorScreenPos() + ImVec2(0, px(5)), col::ink3, "한 줄에 하나씩");
        ImGui::NewLine();
        handleField(fieldMultiline("##opts", langText(w, &w.text2), W, px(78)), w.name + " 선택지");
        if (w.type == WType::Roller) row.num("선택", &w.value, 0, 99);
        break;
    }
    case WType::Textarea:
        row.text("자리표시", langText(w, &w.text2), "자리표시", false);
        row.text("글자", &w.text, "글자", true);
        row.flag("한 줄", &w.checked);
        break;
    case WType::Led: {
        fieldLabel("색");
        int cr = colorField("##led", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
        if (cr == 3) w.color = 0x2196F3;
        handleField(cr == 3 ? 2 : cr, w.name + " 색");
        row.flag("켜짐", &w.checked);
        break;
    }
    case WType::Image:
        drawImageProps(w, W);
        break;
    case WType::Container: {
        containerFields(w, W);
        break;
    }
    case WType::Keyboard:
        keyboardFields(w, row);
        break;
    case WType::Qrcode: {
        fieldLabel("내용");
        handleField(fieldMultiline("##qr", &w.text, W, px(54)), w.name + " 내용");
        fieldLabel("점 색");
        int cr = colorField("##qrc", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
        if (cr == 3) w.color = 0x000000;
        handleField(cr == 3 ? 2 : cr, w.name + " 점 색");
        noteText("가로·세로 중 짧은 쪽이 QR 크기입니다. 밝은 바탕에 어두운 점이어야 잘 읽힙니다.");
        break;
    }
    case WType::Scale:
        row.num("최소", &w.minv, -100000, w.maxv - 1);
        row.num("최대", &w.maxv, w.minv + 1, 100000);
        row.flag("바늘", &w.checked);
        if (w.checked) {
            row.num("바늘 값", &w.value, w.minv, w.maxv);
            fieldLabel("바늘 색");
            int cr = colorField("##ndl", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
            if (cr == 3) w.color = 0xE53935;
            handleField(cr == 3 ? 2 : cr, w.name + " 바늘 색");
        }
        break;
    case WType::Chart: {
        static const char* kinds[] = {"선", "막대"};
        fieldLabel("종류", w.value != 0);
        pushFont(F.ui, 15);
        if (comboField("##chk", kinds[std::clamp(w.value, 0, 1)], ImGui::GetContentRegionAvail().x)) {
            for (int i = 0; i < 2; i++)
                if (ImGui::Selectable(kinds[i], i == w.value) && i != w.value) { w.value = i; commit(w.name + " 종류 " + kinds[i]); }
            endComboField();
        }
        ImGui::PopFont();
        row.text("값", &w.text2, "값", true);
        tooltip("쉼표나 띄어쓰기로 나눈 숫자 (최대 100개)");
        row.num("최소", &w.minv, -100000, w.maxv - 1);
        row.num("최대", &w.maxv, w.minv + 1, 100000);
        fieldLabel("색");
        int cr = colorField("##chc", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
        if (cr == 3) w.color = 0x2196F3;
        handleField(cr == 3 ? 2 : cr, w.name + " 색");
        break;
    }
    case WType::Modal:
        row.flag("바깥 누르면 닫기", &w.checked);
        tooltip("어두운 곳을 누르면 닫힙니다. 여는 것은 버튼 이벤트의 '보이기'로.");
        break;
    case WType::Tabview:
        if (tabviewFields(w, W, row)) return true;
        break;
    case WType::TabPage:
        if (tabPageFields(w, row)) return true;
        break;
    default: noteText("이 형식은 고유 속성이 없습니다."); break;
    }
    if (g.lang > 0 && trSource(w)) {
        snprintf(b, sizeof b, "%s 번역 편집 중", g.doc.langs[g.lang].c_str());
        noteText(b);
    }
    row.flag("숨김", &w.hidden);
    if (flexParentOf(s, w)) {   // 배치 안: 남는 자리를 나눠 갖기
        handleField(scrubInt("##grow", "늘리기", &w.x2.grow, 0, 20, W), w.name + " 늘리기");
        tooltip("남는 자리를 이 비율로 나눠 갖습니다 (0: 안 늘림)");
    }
    if (bindable(w.type)) {
        fieldLabel("변수", !w.bind.empty());
        pushFont(F.ui, 15);
        const bool ok = findVar(g.doc, w.bind) != nullptr;
        if (comboField("##bind", w.bind.empty() ? "없음" : w.bind.c_str(), ImGui::GetContentRegionAvail().x)) {
            if (ImGui::Selectable("없음", w.bind.empty())) { w.bind.clear(); commit(w.name + " 변수 풀기"); }
            for (auto& v : g.doc.vars)
                if (ImGui::Selectable(v.name.c_str(), v.name == w.bind)) { w.bind = v.name; commit(w.name + " 변수 " + v.name); }
            ImGui::Separator();
            if (ImGui::Selectable("+ 새 변수로 묶기")) {
                w.bind = addVarFor(g.doc, w);
                commit(w.name + " 변수 " + w.bind);
            }
            endComboField();
        }
        ImGui::PopFont();
        if (!w.bind.empty()) {
            if (!ok) noteText("이 이름의 변수가 없습니다. 시트 속성의 변수에서 만드세요.");
            else if (w.type == WType::Label) noteText("글자의 %d 자리에 값이 들어갑니다.");
        }
    }
    return false;
}
