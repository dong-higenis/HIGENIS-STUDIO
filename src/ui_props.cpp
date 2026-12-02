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
                snprintf(b, sizeof b, "%s  · %s", ci.ko, ci.enter ? "들어오기" : ci.exit ? "나가기" : "되풀이");
                if (ImGui::Selectable(b, c == m.kind) && c != m.kind) {
                    Motion nm = defaultMotion(c);
                    nm.delay = m.delay;
                    m = nm;
                    commit(w.name + " 움직임 " + ci.ko);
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
        if (dh) tooltip("움직임 삭제");

        const float hw = (iw - px(12)) * 0.5f;
        indent();
        int r1 = scrubInt("##delay", "시작 ms", &m.delay, 0, 600000, hw);
        ImGui::SameLine(0, px(12));
        int r2 = scrubInt("##dur", "길이 ms", &m.dur, 1, 60000, hw);
        handleField(std::max(r1, r2), w.name + " 움직임 시간");

        indent();
        {
            ImVec2 gp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 14, gp + ImVec2(0, px(4)), col::ink3, "느낌");
            ImGui::SetCursorScreenPos(gp + ImVec2(px(38), 0));
            pushFont(F.ui, 15);
            if (comboField("##ease", motionEaseKo(m.ease), iw - px(38))) {
                for (int e = 0; e < ME_COUNT; e++)
                    if (ImGui::Selectable(motionEaseKo(e), e == m.ease) && e != m.ease) { m.ease = e; commit(w.name + " 움직임 " + motionEaseKo(e)); }
                endComboField();
            }
            ImGui::PopFont();
        }
        if (mi.usesDir) {
            indent();
            ImVec2 gp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 14, gp + ImVec2(0, px(4)), col::ink3, m.kind == MO_SLIDE_OUT ? "어디로" : m.kind == MO_WIPE ? "어디부터" : "어디서");
            ImGui::SetCursorScreenPos(gp + ImVec2(px(58), 0));
            const char* dirs[4] = {"왼쪽", "오른쪽", "위", "아래"};
            int dsel = m.dir;
            if (segTabs("##dir", dirs, 4, &dsel) && dsel != m.dir) { m.dir = dsel; commit(w.name + " 움직임 " + motionDirKo(m.kind, dsel)); }
        }
        if (mi.amountKo) {
            indent();
            handleField(scrubInt("##amt", mi.amountKo, &m.amount, mi.amountMin, mi.amountMax, hw), w.name + " 움직임 " + mi.amountKo);
            ImGui::SameLine(0, px(12));
        } else indent();
        {
            ImVec2 gp = ImGui::GetCursorScreenPos();
            if (toggleField("##rep", &m.repeat)) commit(w.name + (m.repeat ? " 움직임 되풀이" : " 움직임 한 번"));
            textAt(dl, F.ui, 14, gp + ImVec2(px(40), px(4)), m.repeat ? col::ink : col::ink3, "되풀이");
        }
        gap(8);
        ImGui::PopID();
    }
    if (remove >= 0) { w.motions.erase(w.motions.begin() + remove); commit(w.name + " 움직임 삭제"); }
    if (textLink("+ 움직임 추가")) {
        int end = 0;
        for (auto& m : w.motions) end = std::max(end, motionEnd(m));
        Motion nm = defaultMotion(w.motions.empty() ? MO_FADE_IN : MO_FADE_OUT);
        nm.delay = w.motions.empty() ? 0 : end + 1500;   // 두 번째부터는 잠시 머물렀다가 나간다
        w.motions.push_back(nm);
        commit(w.name + " 움직임 추가");
    }
}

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

static void drawWidgetProps(Widget& w) {
    Screen& s = curScreen();
    const TypeInfo& ti = typeInfo(w.type);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float W = ImGui::GetContentRegionAvail().x;
    char b[160];

    // 머리: 부품 번호, 형식, 이름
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
    gap(14);

    // 01 치수 (모달은 화면 전체, 탭 페이지는 탭이 정한다)
    snprintf(b, sizeof b, "%s 기준", alignKo(w.align));
    if (w.type == WType::Modal || w.type == WType::TabPage) {
        sectionHeader("01", "치수", w.type == WType::Modal ? "화면 전체" : "탭이 정함", false);
    } else if (sectionHeader("01", "치수", b)) {
        const Rect* r = nullptr;
        auto it = lvhost::coords().find(w.id);
        if (it != lvhost::coords().end()) r = &it->second;
        float half = (W - px(16)) * 0.5f;
        int res;
        res = scrubInt("##x", "X", &w.x, -4096, 4096, half);
        snprintf(b, sizeof b, "%s X %d", w.name.c_str(), w.x);
        handleField(res, b);
        ImGui::SameLine(0, px(16));
        res = scrubInt("##y", "Y", &w.y, -4096, 4096, half);
        snprintf(b, sizeof b, "%s Y %d", w.name.c_str(), w.y);
        handleField(res, b);
        int ww = (w.autoSize && r) ? rw(*r) : w.w, hh = (w.autoSize && r) ? rh(*r) : w.h;
        res = scrubInt("##w", "W", &ww, 1, 4096, half, w.autoSize);
        if (res) { w.h = hh; w.w = ww; w.autoSize = false; }
        snprintf(b, sizeof b, "%s 폭 %d", w.name.c_str(), ww);
        handleField(res, b);
        ImGui::SameLine(0, px(16));
        res = scrubInt("##h", "H", &hh, 1, 4096, half, w.autoSize);
        if (res) { w.w = ww; w.h = hh; w.autoSize = false; }
        snprintf(b, sizeof b, "%s 높이 %d", w.name.c_str(), hh);
        handleField(res, b);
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
    gap(14);

    // 02 사양
    if (sectionHeader("02", "설정", ti.key)) {
        auto textRow = [&](const char* label, std::string* v, const char* note, bool focus, bool sym = false) {
            fieldLabel(label);
            if (focus && g.focusName == w.id) { ImGui::SetKeyboardFocusHere(); g.focusName = 0; }
            int r = fieldText((std::string("##") + label).c_str(), v, ImGui::GetContentRegionAvail().x - (sym ? textW(F.med, 14, "기호") + px(14) : 0.f));
            handleField(r, w.name + " " + note);
            if (sym) {
                ImGui::SameLine(0, px(14));
                if (symbolPick("##pick", v)) commit(w.name + " 기호");
            }
        };
        auto numRow = [&](const char* label, int* v, int mn, int mx) {
            fieldLabel(label);
            int r = scrubInt((std::string("##") + label).c_str(), "", v, mn, mx, ImGui::GetContentRegionAvail().x);
            char nb[96];
            snprintf(nb, sizeof nb, "%s %s %d", w.name.c_str(), label, *v);
            handleField(r, nb);
        };
        auto boolRow = [&](const char* label, bool* v) {
            fieldLabel(label);
            if (toggleField((std::string("##") + label).c_str(), v)) commit(w.name + " " + label + (*v ? " 켬" : " 끔"));
        };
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
        case WType::Button: textRow("글자", langText(w, &w.text), "글자", true, true); break;
        case WType::Checkbox: textRow("글자", langText(w, &w.text), "글자", true); boolRow("체크", &w.checked); break;
        case WType::Switch: boolRow("켜짐", &w.checked); break;
        case WType::Slider: case WType::Bar: case WType::Arc:
            numRow("값", &w.value, w.minv, w.maxv);
            numRow("최소", &w.minv, -100000, w.maxv - 1);
            numRow("최대", &w.maxv, w.minv + 1, 100000);
            if (w.type == WType::Arc) boolRow("게이지", &w.checked);
            break;
        case WType::Dropdown: case WType::Roller: {
            fieldLabel("선택지");
            textAt(dl, F.ui, 14, ImGui::GetCursorScreenPos() + ImVec2(0, px(5)), col::ink3, "한 줄에 하나씩");
            ImGui::NewLine();
            handleField(fieldMultiline("##opts", langText(w, &w.text2), W, px(78)), w.name + " 선택지");
            if (w.type == WType::Roller) numRow("선택", &w.value, 0, 99);
            break;
        }
        case WType::Textarea:
            textRow("자리표시", langText(w, &w.text2), "자리표시", false);
            textRow("글자", &w.text, "글자", true);
            boolRow("한 줄", &w.checked);
            break;
        case WType::Led: {
            fieldLabel("색");
            int cr = colorField("##led", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
            if (cr == 3) w.color = 0x2196F3;
            handleField(cr == 3 ? 2 : cr, w.name + " 색");
            boolRow("켜짐", &w.checked);
            break;
        }
        case WType::Image:
            drawImageProps(w, W);
            break;
        case WType::Container: {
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
            break;
        }
        case WType::Keyboard: {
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
            boolRow("누를 때만 보이기", &w.checked);
            tooltip("입력창을 누르면 나타나고, 확인·취소하면 숨습니다 (편집 화면에서는 늘 보임)");
            bool any = false;
            for (const Widget& t : s.widgets) any = any || t.type == WType::Textarea;
            if (!any) noteText("이 시트에 입력창이 없습니다. 입력창을 놓으면 키보드가 거기에 글자를 넣습니다.");
            break;
        }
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
            numRow("최소", &w.minv, -100000, w.maxv - 1);
            numRow("최대", &w.maxv, w.minv + 1, 100000);
            boolRow("바늘", &w.checked);
            if (w.checked) {
                numRow("바늘 값", &w.value, w.minv, w.maxv);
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
            textRow("값", &w.text2, "값", true);
            tooltip("쉼표나 띄어쓰기로 나눈 숫자 (최대 100개)");
            numRow("최소", &w.minv, -100000, w.maxv - 1);
            numRow("최대", &w.maxv, w.minv + 1, 100000);
            fieldLabel("색");
            int cr = colorField("##chc", &w.color, true, w.color, ImGui::GetContentRegionAvail().x);
            if (cr == 3) w.color = 0x2196F3;
            handleField(cr == 3 ? 2 : cr, w.name + " 색");
            break;
        }
        case WType::Modal:
            boolRow("바깥 누르면 닫기", &w.checked);
            tooltip("어두운 곳을 누르면 닫힙니다. 여는 것은 버튼 이벤트의 '보이기'로.");
            break;
        case WType::Tabview: {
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
            if (w.x2.tabPos < 4) numRow(w.x2.tabPos < 2 ? "탭 바 높이" : "탭 바 너비", &w.x2.tabSize, 16, 200);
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
                return;
            }
            if (remove) {
                const std::string nm = findWidget(s, remove)->text;
                const int wid = w.id;
                deleteWidget(s, remove);
                Widget* tv = findWidget(s, wid);
                if (tv) tv->value = std::clamp(tv->value, 0, std::max(0, (int)pages.size() - 2));
                commit("탭 " + nm + " 삭제");
                return;   // w가 가리키던 자리가 바뀌었다
            }
            if (dragId && dropAt >= 0) {
                // 놓은 자리(빼기 전 기준)를 뺀 뒤의 자리로 바꾼다
                const int from = (int)(std::find(pages.begin(), pages.end(), dragId) - pages.begin());
                const int to = dropAt > from ? dropAt - 1 : dropAt;
                const Widget* dw = findWidget(s, dragId);
                const std::string nm = dw ? dw->text : "";
                if (from < (int)pages.size() && moveSiblingTo(s, dragId, to)) { commit("탭 " + nm + " 순서 변경"); return; }
            }
            if (pick) { selectWidget(pick); return; }
            break;
        }
        case WType::TabPage: {
            textRow("이름", langText(w, &w.text), "탭 이름", true);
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
            if (go) { selectWidget(go); return; }
            break;
        }
        default: noteText("이 형식은 고유 속성이 없습니다."); break;
        }
        if (g.lang > 0 && trSource(w)) {
            snprintf(b, sizeof b, "%s 번역 편집 중", g.doc.langs[g.lang].c_str());
            noteText(b);
        }
        boolRow("숨김", &w.hidden);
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
    }
    gap(14);

    // 03 스타일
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
    gap(14);

    // 04 주기 (이벤트)
    snprintf(b, sizeof b, "%d건", (int)w.events.size());
    if (sectionHeader("04", "이벤트", b)) {
        int remove = -1;
        for (int k = 0; k < (int)w.events.size(); k++) {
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
            if (ImGui::InvisibleButton("##del", ImVec2(px(22), px(26)))) remove = k;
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
                        if (a == ACT_SHOW || a == ACT_VAR_SET) ImGui::Separator();
                        if (ImGui::Selectable(actKo(a), a == e.act) && a != e.act) {
                            e.act = a;
                            if (actOnVar(a) && !findVar(g.doc, e.var) && !g.doc.vars.empty()) e.var = g.doc.vars[0].name;
                            if (!actOnVar(a) && a != ACT_NONE && !actFits(a, s, e.target)) {
                                e.target = 0;
                                for (auto& o : s.widgets) if (actFits(a, s, o.id)) { e.target = o.id; break; }
                            }
                            if (a == ACT_ADD_VALUE || a == ACT_VAR_ADD) e.val = e.val ? e.val : 1;
                            commit(w.name + " 동작 " + actKo(a));
                        }
                    }
                    endComboField();
                }
                ImGui::PopFont();
                if (e.act != ACT_NONE) {
                    ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(px(62), 0));
                    const bool uv = actUsesVal(e.act);
                    const float tw = uv ? floorf(lw * 0.58f) : lw;
                    const Widget* tg = actOnVar(e.act) ? nullptr : findWidget(s, e.target);
                    const std::string pv = actOnVar(e.act) ? (findVar(g.doc, e.var) ? e.var : std::string("변수 고르기")) : (tg ? tg->name : std::string("위젯 고르기"));
                    pushFont(F.ui, 15);
                    if (comboField("##tgt", pv.c_str(), tw)) {
                        if (actOnVar(e.act)) {
                            for (auto& v : g.doc.vars)
                                if (ImGui::Selectable(v.name.c_str(), v.name == e.var)) { e.var = v.name; commit(w.name + " 동작 대상 " + v.name); }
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
                    if (uv) {
                        ImGui::SameLine(0, px(8));
                        const bool add = e.act == ACT_ADD_VALUE || e.act == ACT_VAR_ADD;
                        handleField(scrubInt("##aval", add ? "+" : "=", &e.val, -100000, 100000, lw - tw - px(8)), w.name + " 동작 값");
                    }
                }
            }
            gap(6);
            ImGui::PopID();
        }
        if (remove >= 0) { w.events.erase(w.events.begin() + remove); commit(w.name + " 이벤트 삭제"); }
        if (textLink("+ 이벤트 추가")) {
            int code = (w.type == WType::Button) ? EV_CLICKED : EV_VALUE_CHANGED;
            w.events.push_back({code, "on_" + w.name + (code == EV_CLICKED ? "_clicked" : "_changed")});
            commit(w.name + " 이벤트 추가");
        }
    }
    gap(14);

    // 05 움직임
    if (w.motions.empty()) snprintf(b, sizeof b, "없음");
    else snprintf(b, sizeof b, "%d개 · %.1f초", (int)w.motions.size(), [&] { int e = 0; for (auto& m : w.motions) e = std::max(e, motionEnd(m)); return e / 1000.0; }());
    if (sectionHeader("05", "움직임", b, true, "도면에는 멈춘 모습이 그려집니다. 움직임은 시뮬레이터(F5)에서 봅니다.")) drawMotions(w, W);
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
