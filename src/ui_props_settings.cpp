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
    tooltip("LVGL 내장 기호 삽입");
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
            if (hv) tooltip(kSymbols[i].ko);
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
    if (!w.autoSize) {   // LVGL long mode: WRAP, DOTS, SCROLL, SCROLL_CIRCULAR, CLIP 순서로 보인다(저장 값은 예전 그대로)
        fieldLabel("롱 모드", w.x2.longMode != 0);
        const char* modes[5] = {"줄바꿈", "말줄임", "스크롤", "순환 스크롤", "자르기"};
        static const int val[5] = {0, 1, 4, 2, 3};
        int m = 0;
        for (int i = 0; i < 5; i++) if (val[i] == w.x2.longMode) m = i;
        if (segTabs("##long", modes, 5, &m) && val[m] != w.x2.longMode) { w.x2.longMode = val[m]; commit(w.name + " 롱 모드 " + modes[m]); }
        tooltip("긴 글을 처리하는 방식. 스크롤은 왕복, 순환 스크롤은 한 방향으로 돌아 나옵니다");
    }
    fieldLabel("텍스트 효과");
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
        commit(w.name + " 텍스트 효과 " + fxs[f]);
    }
    if (w.x2.fx) {
        fieldLabel("효과 색");
        int cr = colorField("##fxc", &w.x2.fxColor, true, w.x2.fxColor, ImGui::GetContentRegionAvail().x);
        if (cr == 3) w.x2.fxColor = 0;
        handleField(cr == 3 ? 2 : cr, w.name + " 효과 색");
        const float hw = (W - px(16)) * 0.5f;
        auto two = [&](const char* id1, const char* l1, int* v1, int a1, int b1, const char* id2, const char* l2, int* v2, int a2, int b2) {
            int r1 = scrubInt(id1, l1, v1, a1, b1, hw);
            ImGui::SameLine(0, px(16));
            int r2 = scrubInt(id2, l2, v2, a2, b2, hw);
            handleField(std::max(r1, r2), w.name + " 텍스트 효과");
        };
        int pct = (int)lround(w.x2.fxOpa / 2.55);
        const int before = pct;
        if (w.x2.fx == 2) two("##fs", "두께", &w.x2.fxSize, 1, 6, "##fo", "세기 %", &pct, 0, 100);
        else {
            if (w.x2.fx == 3) two("##fs", "반경", &w.x2.fxSize, 1, 12, "##fo", "세기 %", &pct, 0, 100);
            else { int r = scrubInt("##fo", "세기 %", &pct, 0, 100, hw); handleField(r, w.name + " 텍스트 효과"); }
            two("##fx", "가로", &w.x2.fxDx, -20, 20, "##fy", "세로", &w.x2.fxDy, -20, 20);
        }
        if (pct != before) w.x2.fxOpa = ImClamp((int)lround(pct * 2.55), 0, 255);
        if (w.x2.fx == 3) noteText("번짐은 글자를 49번 그립니다. 느린 장치에서는 외곽선이 가볍습니다.");
        if (labelScrolls(w)) noteText("스크롤하는 텍스트에는 텍스트 효과가 적용되지 않습니다.");
    }
    // 글자 밑판: 스타일의 배경을 한 번에
    fieldLabel("텍스트 배경");
    StyleSet& st = w.style;
    const StyleVal bo = st.get(ST_DEFAULT, SP_BG_OPA), bc = st.get(ST_DEFAULT, SP_BG_COLOR);
    int cur = !bo.set || bo.v == 0 ? 0 : !bc.set ? -1 : luma(bc.v) < 60 ? 1 : bc.v == 0xFFDF5A ? 3 : luma(bc.v) > 230 ? 2 : -1;
    const char* plates[4] = {"없음", "어둡게", "밝게", "형광펜"};
    const int was = cur;
    if (segTabs("##plate", plates, 4, &cur) && cur != was) {
        for (int p : {SP_BG_COLOR, SP_BG_OPA, SP_RADIUS, SP_PAD}) st.unset(ST_DEFAULT, p);
        if (cur > 0) {
            static const int color[4] = {0, 0x000000, 0xFFFFFF, 0xFFDF5A}, opa[4] = {0, 150, 190, 255}, rad[4] = {0, 6, 6, 2}, pad[4] = {0, 6, 6, 3};
            st.set(ST_DEFAULT, SP_BG_COLOR, color[cur]);
            st.set(ST_DEFAULT, SP_BG_OPA, opa[cur]);
            st.set(ST_DEFAULT, SP_RADIUS, rad[cur]);
            st.set(ST_DEFAULT, SP_PAD, pad[cur]);
            const int tc = lvhost::styleValue(w.id, SP_TEXT_COLOR);
            if ((cur == 1) != (luma(tc) > 128)) st.set(ST_DEFAULT, SP_TEXT_COLOR, cur == 1 ? 0xFFFFFF : 0x1B1B1B);   // 판 위에서 읽히는 글자색
        }
        commit(w.name + " 텍스트 배경 " + plates[cur]);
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
    tooltip(a ? "클릭해서 다른 이미지로 교체" : "클릭해서 이미지 불러오기");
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
        const char* t1 = "이미지를 드래그하거나 클릭해서 불러오세요";
        const char* t2 = "PNG · JPG · BMP · GIF";
        textAt(dl, F.ui, 15, ImFloor(p + ImVec2((W - textW(F.ui, 15, t1)) * 0.5f, H * 0.5f - px(22))), hv ? col::ink : col::ink2, t1);
        textAt(dl, F.mono, 12, ImFloor(p + ImVec2((W - textW(F.mono, 12, t2)) * 0.5f, H * 0.5f + px(6))), col::ink3, t2);
    }
    gap(4);
    if (a) {
        snprintf(b, sizeof b, "%s  ·  %d × %d", a->file.c_str(), a->w, a->h);
        const ImVec2 ip = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, ip + ImVec2(0, px(3)), col::ink2, ellipsize(F.ui, 14, b, W - px(100)).c_str());
        ImGui::SetCursorScreenPos(ip + ImVec2(W - textW(F.med, 14, "원본 크기로"), px(3)));
        if (textLink("원본 크기로")) { sizeToImage(w, *a, 1.0); commit(w.name + " 원본 크기로"); }
        tooltip("위젯을 이미지의 실제 크기로(화면보다 크면 화면에 맞춰)");
        ImGui::SetCursorScreenPos(ip + ImVec2(0, px(28)));
        if (g.doc.images.size() > 1) {
            fieldLabel("이미지 선택");
            if (comboField("##pickimg", w.text.c_str(), ImGui::GetContentRegionAvail().x)) {
                for (auto& x : g.doc.images)
                    if (ImGui::Selectable((x->name + "   " + x->file).c_str(), x->name == w.text)) { w.text = x->name; commit(w.name + " 이미지 " + x->file); }
                endComboField();
            }
        }
        fieldLabel("맞춤 방식");
        const char* fits[image::FIT_COUNT];
        for (int i = 0; i < image::FIT_COUNT; i++) fits[i] = image::fitKo(i);
        int f = image::fit(w);
        if (segTabs("##fit", fits, image::FIT_COUNT, &f) && f != w.minv) { w.minv = f; commit(w.name + " 맞춤 방식 " + fits[f]); }
        ImageFx& x = w.x2.img;
        const float hw = (W - px(16)) * 0.5f;
        auto two = [&](const char* l1, int* v1, int a1, int b1, const char* l2, int* v2, int a2, int b2) {
            ImGui::PushID(l1);
            const int r1 = scrubInt("##a", l1, v1, a1, b1, hw);
            ImGui::SameLine(0, px(16));
            const int r2 = scrubInt("##b", l2, v2, a2, b2, hw);
            ImGui::PopID();
            handleField(std::max(r1, r2), w.name + " 이미지 보정");
        };
        if (f == image::FIT_COVER || f == image::FIT_CENTER) two("위치 X %", &x.focusX, 0, 100, "위치 Y %", &x.focusY, 0, 100);
        two("블러", &x.blur, 0, 40, "밝기", &x.bright, -100, 100);
        two("채도", &x.sat, -100, 100, "음영 %", &x.shade, 0, 100);
        if (x.shade > 0) {
            fieldLabel("음영 위치");
            const char* dirs[3] = {"아래", "위", "전체"};
            int sd = x.shadeDir;
            if (segTabs("##shade", dirs, 3, &sd) && sd != x.shadeDir) { x.shadeDir = sd; commit(w.name + " 음영 " + dirs[sd]); }
        }
        {
            fieldLabel("픽셀 아트");
            bool on = x.crisp != 0;
            if (toggleField("##crisp", &on)) { x.crisp = on; commit(w.name + (on ? " 픽셀 아트 선명하게" : " 픽셀 아트 부드럽게")); }
            tooltip("확대해도 픽셀 경계를 선명하게 유지");
            fieldLabel("배경 제거");
            on = x.cut > 0;
            const float tx = ImGui::GetCursorScreenPos().x;
            if (toggleField("##cut", &on)) { x.cut = on ? 25 : 0; commit(w.name + (on ? " 배경 제거" : " 배경 복원")); }
            tooltip("가장자리와 이어진 단색·체크무늬 배경을 투명하게");
            if (x.cut > 0) {
                ImGui::SameLine(0, px(10));
                (void)tx;
                handleField(scrubInt("##cutv", "범위", &x.cut, 1, 100, ImGui::GetContentRegionAvail().x), w.name + " 배경 제거");
            }
        }
    } else {
        fieldLabel("C 이름");
        handleField(fieldText("##src", &w.text, ImGui::GetContentRegionAvail().x, "코드에 있는 이미지 이름"), w.name + " 소스");
    }
    fieldLabel("저장 위치");
    const char* places[2] = {"플래시", "SD 카드"};
    int pl = image::onSd(w) ? 1 : 0;
    if (segTabs("##place", places, 2, &pl) && pl != w.value) { w.value = pl; commit(w.name + " 저장 위치 " + places[pl]); }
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
    if (a) {   // 실행 중 변환: 장치가 그릴 때마다 돌리고 키운다(미리 줄인 그림과 달리 부담이 있다)
        const float hw = (W - px(16)) * 0.5f;
        const int r1 = scrubInt("##rot", "회전 °", &w.x2.imgRot, -360, 360, hw);
        ImGui::SameLine(0, px(16));
        const int r2 = scrubInt("##scl", "스케일 %", &w.x2.imgScale, 10, 800, hw);
        handleField(std::max(r1, r2), w.name + " 회전·스케일");
        if (w.x2.imgRot || w.x2.imgScale != 100) {
            const int r3 = scrubInt("##pvx", "피벗 X %", &w.x2.pivotX, 0, 100, hw);
            ImGui::SameLine(0, px(16));
            const int r4 = scrubInt("##pvy", "피벗 Y %", &w.x2.pivotY, 0, 100, hw);
            handleField(std::max(r3, r4), w.name + " 피벗");
            noteText("회전·스케일은 장치가 그릴 때마다 계산합니다. 크기만 바꿀 거라면 위젯 크기를 바꾸는 쪽이 가볍습니다.");
        }
    }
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
    void flag(const char* label, int* v) {   // 0·1로 담는 켬·끔(덧붙임 칸)
        bool b = *v != 0;
        fieldLabel(label, b);
        if (toggleField((std::string("##") + label).c_str(), &b)) { *v = b ? 1 : 0; commit(w.name + " " + label + (b ? " 켬" : " 끔")); }
    }
    void seg(const char* label, const char* const* items, int n, int* v, int def = 0) {   // 몇 개 중 하나(나란히)
        fieldLabel(label, *v != def);
        int k = std::clamp(*v, 0, n - 1);
        if (segTabs((std::string("##") + label).c_str(), items, n, &k) && k != *v) { *v = k; commit(w.name + " " + label + " " + items[k]); }
    }
    // 몇 개 중 하나(펼침). fix: 바꾼 뒤 기록하기 전에 위젯을 맞춘다
    void pick(const char* label, const char* const* items, int n, int* v, int def = 0, void (*fix)(Widget&) = nullptr) {
        fieldLabel(label, *v != def);
        pushFont(F.ui, 15);
        if (comboField((std::string("##") + label).c_str(), items[std::clamp(*v, 0, n - 1)], ImGui::GetContentRegionAvail().x)) {
            for (int i = 0; i < n; i++)
                if (ImGui::Selectable(items[i], i == *v) && i != *v) {
                    *v = i;
                    if (fix) fix(w);
                    commit(w.name + " " + label + " " + items[i]);
                }
            endComboField();
        }
        ImGui::PopFont();
    }
    void lines(const char* label, const char* hint, std::string* v, float W, float h) {   // 여러 줄 글
        fieldLabel(label, !v->empty());
        if (hint) {
            textAt(ImGui::GetWindowDrawList(), F.ui, 14, ImGui::GetCursorScreenPos() + ImVec2(0, px(5)), col::ink3, hint);
            ImGui::NewLine();
        }
        handleField(fieldMultiline((std::string("##") + label).c_str(), v, W, px(h)), w.name + " " + label);
    }
};

// 컨테이너: 자식 레이아웃(Flex·Grid)
static void containerFields(Widget& w, float W) {
    static const char* layouts[] = {"없음 · 자유 배치", "Flex", "Grid"};
    static const char* flows[] = {"ROW", "COLUMN", "ROW_WRAP", "COLUMN_WRAP"};
    static const char* mains[] = {"START", "CENTER", "END", "SPACE_BETWEEN", "SPACE_EVENLY", "SPACE_AROUND"};
    static const char* crosses[] = {"START", "CENTER", "END"};
    static const char* tracks[] = {"교차 축 정렬과 같게", "START", "CENTER", "END", "SPACE_BETWEEN", "SPACE_EVENLY", "SPACE_AROUND"};
    static const char* galign[] = {"START", "CENTER", "END", "SPACE_EVENLY", "SPACE_AROUND", "SPACE_BETWEEN"};
    auto pick = [&](const char* label, const char* id, const char* const* items, int n, int* v, int def = 0) {
        fieldLabel(label, *v != def);
        pushFont(F.ui, 15);
        if (comboField(id, items[std::clamp(*v, 0, n - 1)], ImGui::GetContentRegionAvail().x)) {
            for (int i = 0; i < n; i++)
                if (ImGui::Selectable(items[i], i == *v) && i != *v) { *v = i; commit(w.name + " " + label + " " + items[i]); }
            endComboField();
        }
        ImGui::PopFont();
    };
    int lay = isGridBox(w) ? 2 : w.x2.flex ? 1 : 0;
    const int was = lay;
    pick("레이아웃", "##layout", layouts, 3, &lay);
    if (lay != was) {   // pick은 지역 값만 바꿨으므로(기록 없음) 여기서 실제 값을 바꾸고 남긴다
        w.x2.flex = lay == 0 ? 0 : lay == 1 ? 1 : LAYOUT_GRID;
        if (lay == 2) {
            if (w.text2.empty()) w.text2 = "1fr 1fr";
            if (w.text3.empty()) w.text3 = "1fr 1fr";
        }
        commit(w.name + " 레이아웃 " + layouts[lay]);
    }
    if (isFlexBox(w)) {
        int fl = std::clamp(w.x2.flex - 1, 0, 3);
        const int fw = fl;
        pick("플로우", "##flow", flows, 4, &fl);
        if (fl != fw) { w.x2.flex = fl + 1; commit(w.name + " 플로우 " + flows[fl]); }
        bool rev = w.x2.flexRev != 0;
        fieldLabel("반대 방향", rev);
        if (toggleField("##frev", &rev)) { w.x2.flexRev = rev; commit(w.name + (rev ? " REVERSE 켬" : " REVERSE 끔")); }
        tooltip("_REVERSE: 끝에서부터 놓습니다");
        pick("메인 축 정렬", "##fmain", mains, 6, &w.x2.flexMain);
        pick("교차 축 정렬", "##fcross", crosses, 3, &w.x2.flexCross);
        if (w.x2.flex >= 3) pick("트랙 정렬", "##ftrack", tracks, 7, &w.x2.flexTrack);
        handleField(scrubInt("##fgap", "간격", &w.x2.flexGap, 0, 400, W), w.name + " 레이아웃 간격");
    } else if (isGridBox(w)) {
        auto tracksRow = [&](const char* label, std::string* t) {
            fieldLabel(label, true);
            pushFont(F.mono, 14);
            const int r = fieldText((std::string("##") + label).c_str(), t, ImGui::GetContentRegionAvail().x, "1fr 100 content");
            ImGui::PopFont();
            handleField(r, w.name + " " + label + " " + *t);
            tooltip("띄어 써서 트랙마다: 숫자(px), 1fr·2fr(남는 자리 비율), content(내용 크기)");
        };
        tracksRow("열", &w.text2);
        tracksRow("행", &w.text3);
        pick("열 정렬", "##gcol", galign, 6, &w.x2.gridColAlign);
        pick("행 정렬", "##grow2", galign, 6, &w.x2.gridRowAlign);
        handleField(scrubInt("##fgap", "간격", &w.x2.flexGap, 0, 400, W), w.name + " 레이아웃 간격");
    }
}

// 키보드: 모드와 연결할 텍스트 영역
static void keyboardFields(Widget& w, PropRows& row) {
    Screen& s = curScreen();
    static const char* modes[] = {"소문자", "숫자", "대문자", "특수 문자"};
    fieldLabel("모드", w.value != 0);
    pushFont(F.ui, 15);
    if (comboField("##kbmode", modes[std::clamp(w.value, 0, 3)], ImGui::GetContentRegionAvail().x)) {
        for (int i = 0; i < 4; i++)
            if (ImGui::Selectable(modes[i], i == w.value) && i != w.value) { w.value = i; commit(w.name + " 모드 " + modes[i]); }
        endComboField();
    }
    fieldLabel("텍스트 영역", !w.text.empty());
    if (comboField("##kbta", w.text.empty() ? "포커스된 텍스트 영역" : w.text.c_str(), ImGui::GetContentRegionAvail().x)) {
        if (ImGui::Selectable("포커스된 텍스트 영역", w.text.empty()) && !w.text.empty()) { w.text.clear(); commit(w.name + " 텍스트 영역 포커스된 것"); }
        for (const Widget& t : s.widgets)
            if (t.type == WType::Textarea && ImGui::Selectable(t.name.c_str(), t.name == w.text)) { w.text = t.name; commit(w.name + " 텍스트 영역 " + t.name); }
        endComboField();
    }
    ImGui::PopFont();
    row.flag("포커스 시에만 표시", &w.checked);
    tooltip("텍스트 영역을 누르면 나타나고, 확인·취소하면 숨습니다 (편집 화면에서는 늘 보임)");
    bool any = false;
    for (const Widget& t : s.widgets) any = any || t.type == WType::Textarea;
    if (!any) noteText("이 시트에 텍스트 영역이 없습니다. 텍스트 영역을 놓으면 키보드가 거기에 글자를 넣습니다.");
}

// 탭 뷰·메뉴·타일 뷰: 페이지 목록이 바뀌었거나 다른 위젯을 골랐으면 true(w를 더 쓰지 않는다)
static bool tabviewFields(Widget& w, float W, PropRows& row) {
    Screen& s = curScreen();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char b[160];
    const std::string pk = pageKo(w.type);   // 탭, 페이지, 타일
    if (w.type == WType::Tabview) {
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
    } else if (w.type == WType::Menu) {
        row.text("제목", langText(w, &w.text), "제목", true);
        row.flag("사이드바", &w.checked);
        tooltip("켜면 목록이 왼쪽 사이드바에 늘 있고 오른쪽에 페이지가 뜹니다. 끄면 목록 → 페이지 → 뒤로 버튼");
        row.num("헤더 높이", &w.x2.tabSize, 16, 200);
    } else {
        row.num("열 수", &w.x2.tileCols, 0, 20);
        tooltip("0이면 한 줄로 길게. 2 이상이면 그 열 수의 격자로 놓여 상하좌우로 넘깁니다");
        if (w.x2.tileCols == 0) {
            row.flag("세로 방향", &w.checked);
            tooltip("켜면 타일이 위아래로, 끄면 좌우로 이어집니다");
        }
    }
    const std::vector<int> pages = pagesOf(s, w.id);
    if (!pages.empty() && w.type != WType::Menu) {
        const std::string lab = "시작 " + pk;
        fieldLabel(lab.c_str(), w.value != 0);
        pushFont(F.ui, 15);
        const Widget* cur = findWidget(s, pages[std::clamp(w.value, 0, (int)pages.size() - 1)]);
        if (comboField("##tfirst", cur ? cur->text.c_str() : "", ImGui::GetContentRegionAvail().x)) {
            for (int k = 0; k < (int)pages.size(); k++) {
                const Widget* pg = findWidget(s, pages[k]);
                snprintf(b, sizeof b, "%02d  %s", k + 1, pg ? pg->text.c_str() : "");
                if (ImGui::Selectable(b, k == w.value) && k != w.value) { w.value = k; commit(w.name + " " + lab + " " + std::to_string(k + 1)); }
            }
            endComboField();
        }
        ImGui::PopFont();
    }
    gap(6);
    // 페이지 목록: 누르면 그 페이지를 골라 도면에 펼치고, 끌어서 순서를 바꾼다
    const int shown = shownPage(s, w, g.sel);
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
            if (ImGui::GetIO().MousePos.x > gc.x - px(10) && ImGui::GetIO().MousePos.x < gc.x + px(14)) tooltip("드래그해서 순서 변경");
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
            tooltip((pk + " 삭제").c_str());
        }
        ImGui::SetCursorScreenPos(rp + ImVec2(0, rh));
        ImGui::PopID();
    }
    if (textLink(("+ " + pk + " 추가").c_str())) {   // 목록이 바뀌어 w를 더 쓰지 않는다
        const std::string nm = w.name;
        const int id = addWidget(g.doc, s, pageType(w.type), w.id, 0, 0, 0, 0);
        findWidget(s, id)->text = std::string(w.type == WType::Tabview ? "Tab " : w.type == WType::Tileview ? "Tile " : "Page ") + std::to_string(pages.size() + 1);
        commit(nm + " " + pk + " 추가");
        selectWidget(id);
        return true;
    }
    if (remove) {
        const std::string nm = findWidget(s, remove)->text;
        const int wid = w.id;
        deleteWidget(s, remove);
        Widget* tv = findWidget(s, wid);
        if (tv) tv->value = std::clamp(tv->value, 0, std::max(0, (int)pages.size() - 2));
        commit(pk + " " + nm + " 삭제");
        return true;   // w가 가리키던 자리가 바뀌었다
    }
    if (dragId && dropAt >= 0) {
        // 놓은 자리(빼기 전 기준)를 뺀 뒤의 자리로 바꾼다
        const int from = (int)(std::find(pages.begin(), pages.end(), dragId) - pages.begin());
        const int to = dropAt > from ? dropAt - 1 : dropAt;
        const Widget* dw = findWidget(s, dragId);
        const std::string nm = dw ? dw->text : "";
        if (from < (int)pages.size() && moveSiblingTo(s, dragId, to)) { commit(pk + " " + nm + " 순서 변경"); return true; }
    }
    if (pick) { selectWidget(pick); return true; }
    return false;
}

// 탭 페이지·메뉴 페이지·타일: 다른 페이지로 옮겨 가면 true
static bool tabPageFields(Widget& w, PropRows& row) {
    Screen& s = curScreen();
    char b[160];
    const Widget* holder = findWidget(s, w.parent);
    const WType ht = holder ? holder->type : WType::Tabview;
    const std::string pk = pageKo(ht);
    if (w.type == WType::Tile) row.text("이름", &w.text, "타일 이름", true);   // 화면에는 나오지 않는다(부품표용)
    else row.text(w.type == WType::MenuPage ? "제목" : "이름", langText(w, &w.text), w.type == WType::MenuPage ? "페이지 제목" : "탭 이름", true);
    // 같은 담는 위젯의 다른 페이지로 넘겨 보기. 순서는 담는 위젯의 목록에서 끌어서 바꾼다
    const std::vector<int> pages = pagesOf(s, w.parent);
    const int at = (int)(std::find(pages.begin(), pages.end(), w.id) - pages.begin());
    const int tv = w.parent;
    fieldLabel(pk.c_str());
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
    if (textLink(typeInfo(ht).ko)) go = tv;
    tooltip((pk + " 목록 보기 · 드래그해서 순서 변경").c_str());
    if (go) { selectWidget(go); return true; }
    return false;
}

// 그림 하나 고르기: 도면의 그림이나 파일. none이 있으면 맨 위에 '없음' 항목. 바뀌면 true(되돌리기 기록은 부른 쪽이)
static bool imagePick(const char* id, std::string* name, const char* none, const char* empty = "선택") {
    bool changed = false;
    pushFont(F.ui, 15);
    const auto* cur = name->empty() ? nullptr : image::find(g.doc, *name);
    const std::string shown = name->empty() ? std::string(none ? none : empty) : cur ? (*cur)->file : *name + " (도면에 없음)";
    if (comboField(id, shown.c_str(), ImGui::GetContentRegionAvail().x)) {
        if (none && ImGui::Selectable(none, name->empty()) && !name->empty()) { name->clear(); changed = true; }
        for (auto& x : g.doc.images)
            if (ImGui::Selectable((x->file + "##" + x->name).c_str(), x->name == *name) && x->name != *name) { *name = x->name; changed = true; }
        if (!g.doc.images.empty()) ImGui::Separator();
        if (ImGui::Selectable("파일에서 불러오기…")) {
            std::wstring p;
            std::string err;
            if (platformOpenImage(p)) {
                if (auto a = image::load(p, g.doc, err)) { g.doc.images.push_back(a); *name = a->name; changed = true; }
                else showToast("불러올 수 없음 · " + err);
            }
        }
        endComboField();
    }
    ImGui::PopFont();
    return changed;
}

static void fitField(Widget& w) {
    fieldLabel("맞춤 방식", w.minv != 0);
    const char* fits[image::FIT_COUNT];
    for (int i = 0; i < image::FIT_COUNT; i++) fits[i] = image::fitKo(i);
    int f = image::fit(w);
    if (segTabs("##fit", fits, image::FIT_COUNT, &f) && f != w.minv) { w.minv = f; commit(w.name + " 맞춤 방식 " + fits[f]); }
}

static void colorRow(Widget& w, const char* label, const char* id, int* v, int def) {
    fieldLabel(label);
    int cr = colorField(id, v, true, *v, ImGui::GetContentRegionAvail().x);
    if (cr == 3) *v = def;
    handleField(cr == 3 ? 2 : cr, w.name + " " + label);
}

static void multiRow(Widget& w, const char* label, const char* hint, std::string* v, float W, float h, const char* note) {
    fieldLabel(label);
    if (hint) {
        textAt(ImGui::GetWindowDrawList(), F.ui, 14, ImGui::GetCursorScreenPos() + ImVec2(0, px(5)), col::ink3, hint);
        ImGui::NewLine();
    }
    handleField(fieldMultiline((std::string("##") + label).c_str(), v, W, px(h)), w.name + " " + note);
}

// 스팬: 조각마다 글자, 색, 크기, 밑줄
static void spanFields(Widget& w, float W) {
    std::vector<SpanPart> parts = spanParts(w);
    int live = 0;   // handleField: 1 편집 중, 2 확정
    std::string note;
    int remove = -1;
    auto mark = [&](int r, const char* n) { if (r) { live = std::max(live, r); note = n; } };
    for (int i = 0; i < (int)parts.size(); i++) {
        SpanPart& p = parts[i];
        ImGui::PushID(i);
        char b[48];
        snprintf(b, sizeof b, "스팬 %d", i + 1);
        fieldLabel(b, p.color >= 0 || p.size > 0 || p.decor > 0);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - textW(F.med, 14, "삭제"));
        if (parts.size() > 1 && textLink("삭제", col::ink2)) remove = i;
        mark(fieldText("##st", &p.text, W, "텍스트"), "스팬 텍스트");
        // 색: 켜면 고른 색, 끄면 위젯의 글자색을 물려받는다
        bool own = p.color >= 0;
        auto tag = [](const char* t) {   // 토글 앞의 작은 이름표
            const ImVec2 q = ImGui::GetCursorScreenPos();
            textAt(ImGui::GetWindowDrawList(), F.ui, 13, q + ImVec2(0, px(5)), col::ink3, t);
            ImGui::Dummy(ImVec2(textW(F.ui, 13, t) + px(4), px(1)));
            ImGui::SameLine(0, 0);
        };
        tag("색");
        if (toggleField("##own", &own)) { p.color = own ? 0xE53935 : -1; mark(2, "스팬 색"); }
        tooltip("스팬 색 (끄면 위젯 글자색을 상속)");
        ImGui::SameLine(0, px(10));
        if (own) {
            const int cr = colorField("##sc", &p.color, true, p.color, W * 0.36f);
            if (cr == 3) p.color = 0xE53935;
            mark(cr == 3 ? 2 : cr, "스팬 색");
            ImGui::SameLine(0, px(8));
        }
        std::string sz = p.size ? std::to_string(p.size) + " px" : "크기 상속";
        if (comboField("##ssz", sz.c_str(), ImGui::GetContentRegionAvail().x - px(44) - textW(F.ui, 13, "밑줄"))) {
            if (ImGui::Selectable("크기 상속", p.size == 0) && p.size) { p.size = 0; mark(2, "스팬 크기"); }
            for (int k = 0; k < kFontSizeCount; k++)
                if (ImGui::Selectable((std::to_string(kFontSizes[k]) + " px").c_str(), p.size == kFontSizes[k]) && p.size != kFontSizes[k]) { p.size = kFontSizes[k]; mark(2, "스팬 크기"); }
            endComboField();
        }
        ImGui::SameLine(0, px(8));
        tag("밑줄");
        bool ul = (p.decor & 1) != 0;
        if (toggleField("##ul", &ul)) { p.decor = (p.decor & ~1) | (ul ? 1 : 0); mark(2, "스팬 밑줄"); }
        tooltip("밑줄");
        ImGui::PopID();
        gap(4);
    }
    if (textLink("+ 스팬 추가")) { parts.push_back({"Text", -1, 0, 0}); mark(2, "스팬 추가"); }
    if (remove >= 0) { parts.erase(parts.begin() + remove); mark(2, "스팬 삭제"); }
    if (live) {
        setSpanParts(w, parts);
        handleField(live, w.name + " " + note);
    }
    noteText("스팬마다 색·크기·밑줄을 따로 정합니다. 글꼴은 위젯 스타일을 따릅니다.");
}

// 01~05 밖의 새 위젯들. 위젯 목록이 바뀌었으면 true
static bool moreFields(Widget& w, float W, PropRows& row) {
    switch (w.type) {
    case WType::AnimImg: {
        Screen& s = curScreen();
        (void)s;
        std::vector<std::string> names = imageNames(w);
        fieldLabel("이미지", !names.empty());
        int remove = -1;
        for (int k = 0; k < (int)names.size(); k++) {
            const auto* a = image::find(g.doc, names[k]);
            char b[160];
            snprintf(b, sizeof b, "%02d  %s", k + 1, a ? (*a)->file.c_str() : (names[k] + " (도면에 없음)").c_str());
            ImGui::PushID(k);
            const ImVec2 rp = ImGui::GetCursorScreenPos();
            textAt(ImGui::GetWindowDrawList(), F.ui, 14, rp + ImVec2(0, px(4)), a ? col::ink : col::red, ellipsize(F.ui, 14, b, W - px(40)).c_str());
            ImGui::SetCursorScreenPos(rp + ImVec2(W - textW(F.med, 14, "삭제"), px(2)));
            if (textLink("삭제", col::ink2)) remove = k;
            ImGui::SetCursorScreenPos(rp + ImVec2(0, px(24)));
            ImGui::PopID();
        }
        std::string add;
        if (imagePick("##aimgadd", &add, nullptr, "+ 이미지 추가") && !add.empty()) {
            names.push_back(add);
            std::string t;
            for (auto& n : names) t += (t.empty() ? "" : "\n") + n;
            w.text2 = t;
            commit(w.name + " 이미지 추가");
        }
        if (remove >= 0) {
            names.erase(names.begin() + remove);
            std::string t;
            for (auto& n : names) t += (t.empty() ? "" : "\n") + n;
            w.text2 = t;
            commit(w.name + " 이미지 삭제");
        }
        fitField(w);
        row.num("재생 시간 ms", &w.x2.animMs, 50, 60000);
        row.flag("무한 반복", &w.checked);
        noteText("편집 화면에서는 첫 프레임에 멈춰 있고, 시뮬레이터와 장치에서 재생됩니다. 이미지는 모두 위젯 크기로 줄여 플래시에 넣습니다.");
        break;
    }
    case WType::ImageButton:
        fieldLabel("기본 이미지", !w.text.empty());
        if (imagePick("##ibrel", &w.text, nullptr)) commit(w.name + " 기본 이미지");
        fieldLabel("눌림 이미지", !w.text2.empty());
        if (imagePick("##ibpr", &w.text2, "기본 이미지와 같게")) commit(w.name + " 눌림 이미지");
        row.flag("체크 가능", &w.checked);
        tooltip("누를 때마다 체크 상태가 바뀝니다");
        {
            static const char* more[] = {"체크 이미지", "체크 눌림 이미지", "비활성 이미지"};
            for (int k = 0; k < 3; k++) {
                if (k < 2 && !w.checked) continue;
                std::string nm = lineAt(w.text3, k);
                fieldLabel(more[k], !nm.empty());
                if (imagePick(k == 0 ? "##ibcr" : k == 1 ? "##ibcp" : "##ibds", &nm, "없음")) { setLineAt(w.text3, k, nm); commit(w.name + " " + more[k]); }
            }
        }
        fitField(w);
        noteText("이미지는 위젯 크기로 줄여 플래시에 넣습니다.");
        break;
    case WType::ButtonMatrix:
        multiRow(w, "버튼", "한 줄이 한 행, 버튼 사이는 |", &w.text2, W, 96, "버튼");
        noteText("OK*2 너비 2배 · ~OK 비활성 · ^OK 체크 가능 · !OK 체크됨 · 빈칸은 숨김");
        row.flag("단일 체크", &w.checked);
        tooltip("체크된 버튼을 하나만 둡니다(라디오 버튼처럼)");
        break;
    case WType::Calendar: {
        row.text("오늘 날짜", &w.text, "오늘 날짜", true);
        Ymd t;
        if (!parseDate(w.text, t)) noteText("날짜는 2026-12-02처럼 적습니다.");
        multiRow(w, "강조 날짜", "띄어쓰기나 줄로 나눈 날짜", &w.text2, W, 54, "강조 날짜");
        fieldLabel("헤더", w.x2.calHeader != 1);
        const char* heads[3] = {"없음", "화살표", "드롭다운"};
        int h = std::clamp(w.x2.calHeader, 0, 2);
        if (segTabs("##calh", heads, 3, &h) && h != w.x2.calHeader) { w.x2.calHeader = h; commit(w.name + " 헤더 " + heads[h]); }
        row.flag("한글 요일", &w.checked);
        break;
    }
    case WType::Canvas:
        colorRow(w, "배경색", "##cvbg", &w.color, 0xFFFFFF);
        noteText("그리기는 사용자 코드에서 합니다. 버퍼는 RAM에 둡니다.");
        break;
    case WType::Line: {
        row.text("포인트", &w.text2, "포인트", true);
        tooltip("x,y를 띄어쓰기로 나눠 적습니다: 0,50 40,10 80,40 (위젯 왼쪽 위가 0,0)");
        row.num("두께", &w.value, 1, 40);
        colorRow(w, "색", "##lncol", &w.color, 0x2196F3);
        row.flag("둥근 끝", &w.checked);
        const std::vector<LinePt> pts = linePoints(w.text2);
        if (!pts.empty() && textLink("포인트에 맞게 크기 조정")) {
            int mx = 1, my = 1;
            for (const LinePt& p : pts) { mx = std::max(mx, p.x); my = std::max(my, p.y); }
            w.w = mx + std::max(1, w.value);
            w.h = my + std::max(1, w.value);
            w.autoSize = false;
            commit(w.name + " 포인트에 맞게 크기 조정");
        }
        break;
    }
    case WType::List: {
        fieldLabel("항목");
        std::string sym;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - textW(F.med, 14, "기호"));
        if (symbolPick("##lsym", &sym)) {
            if (!w.text2.empty() && w.text2.back() != '\n') w.text2 += '\n';
            w.text2 += sym + " ";
            commit(w.name + " 아이콘 항목");
        }
        tooltip("LVGL 기호로 시작하는 새 항목(맨 앞 기호는 아이콘이 됩니다)");
        textAt(ImGui::GetWindowDrawList(), F.ui, 14, ImGui::GetCursorScreenPos() + ImVec2(0, px(5)), col::ink3, "한 줄에 하나씩 · '# '로 시작하면 구분 텍스트");
        ImGui::NewLine();
        handleField(fieldMultiline("##items", &w.text2, W, px(110)), w.name + " 항목");
        noteText("항목을 누르면 리스트의 클릭 이벤트가 발생합니다. 콜백에서 이벤트 대상이 누른 항목입니다.");
        break;
    }
    case WType::Msgbox: {
        row.text("제목", &w.text, "제목", true);
        multiRow(w, "텍스트", nullptr, &w.text2, W, 54, "텍스트");
        multiRow(w, "버튼", "한 줄에 하나씩", &w.text3, W, 54, "버튼");
        row.flag("닫기 버튼", &w.checked);
        bool bc = w.x2.btnClose != 0;
        fieldLabel("버튼 클릭 시 숨김");
        if (toggleField("##mbclose", &bc)) { w.x2.btnClose = bc ? 1 : 0; commit(w.name + " 버튼 클릭 시 숨김 " + (bc ? "켬" : "끔")); }
        noteText("푸터 버튼을 누르면 메시지 박스의 클릭 이벤트가 발생합니다. 닫으면 지우지 않고 숨기므로 '표시' 동작으로 다시 엽니다.");
        break;
    }
    case WType::Span: {
        spanFields(w, W);
        static const char* ov[] = {"자르기", "말줄임"};
        row.seg("오버플로", ov, 2, &w.x2.spanOverflow);
        row.num("최대 줄 수", &w.x2.spanLines, 0, 50);
        tooltip("0이면 제한 없음");
        row.num("들여쓰기", &w.x2.spanIndent, 0, 400);
        break;
    }
    case WType::Spinbox:
        row.num("값", &w.value, w.minv, w.maxv);
        row.num("최소", &w.minv, -999999999, w.maxv - 1);
        row.num("최대", &w.maxv, w.minv + 1, 999999999);
        row.num("자릿수", &w.x2.digits, 1, 10);
        row.num("소수점 자리", &w.x2.decimals, 0, std::max(0, std::clamp(w.x2.digits, 1, 10) - 1));
        row.flag("롤오버", &w.checked);
        {
            static const char* steps[] = {"1", "10", "100", "1000", "10000"};
            int k = 0;
            for (int v = w.x2.step; v >= 10 && k < 4; v /= 10) k++;
            fieldLabel("스텝", k != 0);
            if (segTabs("##step", steps, std::min(5, std::clamp(w.x2.digits, 1, 10)), &k)) {
                w.x2.step = 1;
                for (int i = 0; i < k; i++) w.x2.step *= 10;
                commit(w.name + " 스텝 " + steps[k]);
            }
            tooltip("키·엔코더로 바꿀 때의 단위(버튼 이벤트의 '값 증감'과는 별개)");
        }
        noteText("값은 정수로 다룹니다. 소수점 2자리면 1234가 12.34로 보입니다. 버튼 이벤트의 '값 증감'으로 올리고 내립니다.");
        break;
    case WType::Table:
        multiRow(w, "셀", "한 줄이 한 행, 셀 사이는 |", &w.text2, W, 110, "셀");
        row.text("열 너비", &w.text3, "열 너비", false);
        tooltip("px를 띄어쓰기로: 60 120 … (적지 않은 열은 남은 너비를 똑같이)");
        noteText("셀에 < 만 적으면 왼쪽 셀과 병합합니다.");
        break;
    case WType::Win:
        row.text("제목", langText(w, &w.text), "제목", true);
        row.flag("닫기 버튼", &w.checked);
        row.num("헤더 높이", &w.x2.tabSize, 16, 200);
        noteText("안에 놓은 위젯은 헤더 아래 콘텐츠 영역에 들어갑니다. 닫기 버튼은 윈도우를 숨깁니다.");
        break;
    default: noteText("이 형식은 고유 속성이 없습니다."); break;
    }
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
        fieldLabel("텍스트");
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - textW(F.med, 14, "기호"));
        if (symbolPick("##pick", &w.text)) commit(w.name + " 기호");
        if (g.focusName == w.id) { ImGui::SetKeyboardFocusHere(); g.focusName = 0; }
        handleField(fieldMultiline("##text", langText(w, &w.text), W, px(54)), w.name + " 텍스트");
        drawTextFx(w, W);
        row.flag("리컬러", &w.x2.recolor);
        tooltip("글자에 #E53935 빨간 글자# 처럼 색 코드를 넣으면 그 부분만 그 색으로");
        break;
    }
    case WType::Button: row.text("텍스트", langText(w, &w.text), "텍스트", true, true); break;
    case WType::Checkbox: row.text("텍스트", langText(w, &w.text), "텍스트", true); row.flag("체크", &w.checked); break;
    case WType::Switch: row.flag("켜짐", &w.checked); break;
    case WType::Slider: case WType::Bar: case WType::Arc:
        row.num(w.type != WType::Arc && w.x2.barMode == 2 ? "끝 값" : "값", &w.value, w.minv, w.maxv);
        row.num("최소", &w.minv, -100000, w.maxv - 1);
        row.num("최대", &w.maxv, w.minv + 1, 100000);
        if (w.type != WType::Arc) {
            static const char* bm[] = {"일반", "대칭", "범위"};
            row.seg("모드", bm, 3, &w.x2.barMode);
            if (w.x2.barMode == 1) noteText("대칭: 0에서 값 쪽으로 채웁니다. 범위가 -50~50처럼 0을 포함할 때 씁니다.");
            if (w.x2.barMode == 2) row.num("시작 값", &w.x2.startValue, w.minv, w.value);
        }
        if (w.type == WType::Arc) {
            row.flag("게이지", &w.checked);
            static const char* am[] = {"일반", "대칭", "반대"};
            row.seg("모드", am, 3, &w.x2.arcMode);
            if (w.x2.arcMode == 1) noteText("대칭: 범위의 가운데에서 값 쪽으로 채웁니다.");
            row.num("배경 시작 각도", &w.x2.arcBgStart, 0, 360);
            row.num("배경 끝 각도", &w.x2.arcBgEnd, 0, 360);
            row.num("회전 °", &w.x2.arcRot, 0, 359);
            tooltip("각도는 오른쪽(3시)이 0°, 시계 방향으로 늘어납니다. 기본은 135°~45°");
        }
        break;
    case WType::Dropdown: case WType::Roller: {
        fieldLabel("옵션");
        textAt(dl, F.ui, 14, ImGui::GetCursorScreenPos() + ImVec2(0, px(5)), col::ink3, "한 줄에 하나씩");
        ImGui::NewLine();
        handleField(fieldMultiline("##opts", langText(w, &w.text2), W, px(78)), w.name + " 옵션");
        row.num("선택된 항목", &w.value, 0, 99);
        if (w.type == WType::Roller) {
            static const char* rm[] = {"일반", "무한"};
            row.seg("모드", rm, 2, &w.x2.rollInf);
        }
        else {
            static const char* dirs[] = {"아래", "위", "왼쪽", "오른쪽"};
            row.seg("방향", dirs, 4, &w.x2.ddDir);
        }
        break;
    }
    case WType::Textarea:
        row.text("플레이스홀더", langText(w, &w.text2), "플레이스홀더", false);
        row.text("텍스트", &w.text, "텍스트", true);
        row.flag("한 줄 모드", &w.checked);
        row.flag("비밀번호 모드", &w.x2.pwd);
        tooltip("적은 글자를 점으로 가립니다");
        row.num("최대 길이", &w.x2.maxLen, 0, 10000);
        tooltip("0이면 제한 없음");
        row.text("허용 문자", &w.text3, "허용 문자", false);
        tooltip("적으면 이 글자들만 입력됩니다. 예: 0123456789.");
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
        row.flag("묶음", &w.x2.group);
        tooltip("켜면 도면에서 안의 위젯을 클릭해도 이 컨테이너가 선택되어 통째로 움직입니다. 안의 위젯은 더블클릭하거나 부품표에서 고릅니다");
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
    case WType::Scale: {
        static const char* modes[] = {"원형 · 라벨 안쪽", "원형 · 라벨 바깥쪽", "가로 · 라벨 아래", "가로 · 라벨 위", "세로 · 라벨 왼쪽", "세로 · 라벨 오른쪽"};
        row.pick("모드", modes, 6, &w.x2.sclMode, 0, [](Widget& sw) {   // 원형으로 바꾸면 정사각형으로(바늘이 보이게)
            if (keepsSquare(sw) && sw.w != sw.h) sw.w = sw.h = std::max(sw.w, sw.h);
        });
        row.num("최소", &w.minv, -100000, w.maxv - 1);
        row.num("최대", &w.maxv, w.minv + 1, 100000);
        row.num("전체 눈금 수", &w.x2.ticks, 2, 201);
        row.num("주 눈금 간격", &w.x2.major, 1, 100);
        tooltip("몇 눈금마다 주 눈금과 라벨을 둘지");
        row.flag("라벨 표시", &w.x2.sclLabels);
        if (w.x2.sclMode < 2) {
            row.num("각도 범위", &w.x2.sclAngle, 10, 360);
            row.num("회전", &w.x2.sclRot, 0, 359);
            tooltip("오른쪽(3시)이 0°, 시계 방향. 기본 270° 범위가 135°에서 시작");
            row.flag("바늘", &w.checked);
            if (w.checked) {
                row.num("바늘 값", &w.value, w.minv, w.maxv);
                fieldLabel("바늘 색");
                int cr = colorField("##ndl", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
                if (cr == 3) w.color = 0xE53935;
                handleField(cr == 3 ? 2 : cr, w.name + " 바늘 색");
                fieldLabel("바늘 이미지", !w.text.empty());
                tooltip("오른쪽을 향한 바늘 이미지를 고르면 선 대신 그 이미지가 돕니다");
                pushFont(F.ui, 15);
                if (comboField("##ndlimg", w.text.empty() ? "없음 · 선 바늘" : w.text.c_str(), ImGui::GetContentRegionAvail().x)) {
                    if (ImGui::Selectable("없음 · 선 바늘", w.text.empty()) && !w.text.empty()) { w.text.clear(); commit(w.name + " 바늘 이미지 없음"); }
                    for (const auto& im : g.doc.images)
                        if (ImGui::Selectable(im->name.c_str(), im->name == w.text) && im->name != w.text) { w.text = im->name; commit(w.name + " 바늘 이미지 " + im->name); }
                    endComboField();
                }
                ImGui::PopFont();
                if (!w.text.empty()) {
                    row.num("바늘 두께", &w.x2.tabSize, 2, 200);
                    row.num("회전축 %", &w.x2.pivotX, 0, 90);
                    tooltip("바늘 길이에서 회전축이 놓이는 자리. 0이면 꼬리 끝, 클수록 꼬리가 길어집니다");
                }
            }
        }
        row.lines("라벨 텍스트", "주 눈금마다 한 줄씩", &w.text2, W, 54);
        row.lines("섹션", "한 줄에 하나: 최소 최대 RRGGBB", &w.text3, W, 54);
        tooltip("예: 70 100 E53935 → 70~100의 눈금·라벨·메인 선을 빨갛게");
        break;
    }
    case WType::Chart: {
        static const char* kinds[] = {"라인", "바"};
        fieldLabel("타입", w.value != 0);
        pushFont(F.ui, 15);
        if (comboField("##chk", kinds[std::clamp(w.value, 0, 1)], ImGui::GetContentRegionAvail().x)) {
            for (int i = 0; i < 2; i++)
                if (ImGui::Selectable(kinds[i], i == w.value) && i != w.value) { w.value = i; commit(w.name + " 타입 " + kinds[i]); }
            endComboField();
        }
        ImGui::PopFont();
        row.lines("시리즈", "한 줄이 시리즈 하나, 값은 쉼표로", &w.text2, W, 66);
        tooltip("한 줄에 숫자 100개까지, 시리즈 8개까지");
        row.num("최소", &w.minv, -100000, w.maxv - 1);
        row.num("최대", &w.maxv, w.minv + 1, 100000);
        fieldLabel("색");
        int cr = colorField("##chc", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
        if (cr == 3) w.color = 0x2196F3;
        handleField(cr == 3 ? 2 : cr, w.name + " 색");
        if (chartSeries(w).size() > 1) {
            row.text("시리즈 색", &w.text3, "시리즈 색", false);
            tooltip("둘째 줄부터의 색: E53935 43A047 … (비면 정해 둔 색)");
        }
        row.num("가로 구분선 수", &w.x2.divH, 0, 20);
        row.num("세로 구분선 수", &w.x2.divV, 0, 20);
        break;
    }
    case WType::Modal:
        row.flag("바깥 클릭 시 닫기", &w.checked);
        tooltip("어두운 곳을 누르면 닫힙니다. 여는 것은 버튼 이벤트의 '표시'로.");
        break;
    case WType::Tabview: case WType::Menu: case WType::Tileview:
        if (tabviewFields(w, W, row)) return true;
        break;
    case WType::TabPage: case WType::MenuPage: case WType::Tile:
        if (tabPageFields(w, row)) return true;
        break;
    default:
        if (moreFields(w, W, row)) return true;
        break;
    }
    if (g.lang > 0 && trSource(w)) {
        snprintf(b, sizeof b, "%s 번역 편집 중", g.doc.langs[g.lang].c_str());
        noteText(b);
    }
    row.flag("숨김", &w.hidden);
    if (const Widget* fp = flexParentOf(s, w)) {
        if (isFlexBox(*fp)) {   // Flex 안: 남는 자리를 나눠 갖기, 새 줄
            handleField(scrubInt("##grow", "그로우", &w.x2.grow, 0, 20, W), w.name + " 그로우");
            tooltip("flex_grow: 남는 자리를 이 비율로 나눠 갖습니다 (0: 안 늘림)");
            if (fp->x2.flex >= 3) row.flag("새 줄에서 시작", &w.x2.newTrack);
        } else {   // Grid 안: 셀
            const int nc = (int)parseTracks(fp->text2).size(), nr = (int)parseTracks(fp->text3).size();
            const float half = (W - px(16)) * 0.5f;
            char nb[96];
            auto cell = [&](const char* id, const char* label, int* v, int lo, int hi, const char* note) {
                const int r = scrubInt(id, label, v, lo, hi, half);
                snprintf(nb, sizeof nb, "%s %s %d", w.name.c_str(), note, *v);
                handleField(r, nb);
            };
            cell("##ccol", "열", &w.x2.cellCol, 0, nc - 1, "열");
            ImGui::SameLine(0, px(16));
            cell("##ccs", "열 스팬", &w.x2.cellColSpan, 1, std::max(1, nc - w.x2.cellCol), "열 스팬");
            cell("##crow", "행", &w.x2.cellRow, 0, nr - 1, "행");
            ImGui::SameLine(0, px(16));
            cell("##crs", "행 스팬", &w.x2.cellRowSpan, 1, std::max(1, nr - w.x2.cellRow), "행 스팬");
            static const char* cal[] = {"START", "CENTER", "END", "STRETCH"};
            row.seg("가로 정렬", cal, 4, &w.x2.cellX);
            row.seg("세로 정렬", cal, 4, &w.x2.cellY);
        }
    }
    if (bindable(w.type)) {
        fieldLabel("변수", !w.bind.empty());
        pushFont(F.ui, 15);
        const bool ok = findVar(g.doc, w.bind) != nullptr;
        if (comboField("##bind", w.bind.empty() ? "없음" : w.bind.c_str(), ImGui::GetContentRegionAvail().x)) {
            if (ImGui::Selectable("없음", w.bind.empty())) { w.bind.clear(); commit(w.name + " 변수 바인딩 해제"); }
            for (auto& v : g.doc.vars) {   // 이 위젯에 바인딩할 수 있는 종류만
                if (!bindFits(w.type, v.kind) || (w.type == WType::Label && v.kind == VK_COLOR)) continue;
                char it[96];
                snprintf(it, sizeof it, "%s  · %s", v.name.c_str(), varKindKo(v.kind));
                if (ImGui::Selectable(it, v.name == w.bind)) { w.bind = v.name; commit(w.name + " 변수 " + v.name); }
            }
            ImGui::Separator();
            if (ImGui::Selectable("+ 새 변수에 바인딩")) {
                w.bind = addVarFor(g.doc, w);
                commit(w.name + " 변수 " + w.bind);
            }
            endComboField();
        }
        ImGui::PopFont();
        if (w.type == WType::Label) tooltip("텍스트의 %d 자리에 값이 들어갑니다 (실수는 %.1f처럼 자리 수를, 문자열은 %s)");
        if (!w.bind.empty() && !ok) noteText("이 이름의 변수가 없습니다. 시트 속성의 변수에서 만드세요.");
    }
    return false;
}
