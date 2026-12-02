// UI 키트: 색 고르기 판과 색 필드
#include "fontgen.h"
#include "ui.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// 색 고르기 판: 명도·채도 판, 색상 띠, 이 도면에 쓴 색, LVGL 팔레트
static int colorBoard(int* rgb) {
    static float H = 0.58f, S = 1, V = 1;
    static int last = -1;
    static bool dragging = false;
    int result = 0;
    if (last != *rgb) {
        float h2, s2, v2;
        ImGui::ColorConvertRGBtoHSV(((*rgb >> 16) & 255) / 255.f, ((*rgb >> 8) & 255) / 255.f, (*rgb & 255) / 255.f, h2, s2, v2);
        if (s2 > 0.001f && v2 > 0.001f) H = h2;   // 무채색이어도 색상 위치는 기억
        S = s2; V = v2; last = *rgb;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float W = px(248);
    bool changed = false;
    // 명도·채도
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 sz(W, px(132));
    ImGui::InvisibleButton("##sv", sz);
    ImVec2 m = ImGui::GetIO().MousePos;
    if (ImGui::IsItemActive()) {
        S = ImClamp((m.x - p.x) / sz.x, 0.f, 1.f);
        V = 1.f - ImClamp((m.y - p.y) / sz.y, 0.f, 1.f);
        changed = true;
    }
    bool svEnd = ImGui::IsItemDeactivated();
    float hr, hg, hb;
    ImGui::ColorConvertHSVtoRGB(H, 1, 1, hr, hg, hb);
    ImU32 hue = IM_COL32((int)(hr * 255), (int)(hg * 255), (int)(hb * 255), 255);
    dl->AddRectFilledMultiColor(p, p + sz, IM_COL32_WHITE, hue, hue, IM_COL32_WHITE);
    dl->AddRectFilledMultiColor(p, p + sz, IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), IM_COL32_BLACK, IM_COL32_BLACK);
    dl->AddRect(p, p + sz, col::ink);
    ImVec2 c = ImFloor(p + ImVec2(S * sz.x, (1 - V) * sz.y));
    ImU32 cross = V > 0.55f && S < 0.5f ? alpha(col::ink, 0.55f) : IM_COL32(255, 255, 255, 150);
    hline(dl, p.x + 1, p.x + sz.x - 1, ImClamp(c.y, p.y + 1, p.y + sz.y - 2), cross);
    vline(dl, ImClamp(c.x, p.x + 1, p.x + sz.x - 2), p.y + 1, p.y + sz.y - 1, cross);
    float k = px(4);
    dl->AddRectFilled(c - ImVec2(k, k), c + ImVec2(k + 1, k + 1), IM_COL32((*rgb >> 16) & 255, (*rgb >> 8) & 255, *rgb & 255, 255));
    dl->AddRect(c - ImVec2(k, k), c + ImVec2(k + 1, k + 1), col::sheet);
    dl->AddRect(c - ImVec2(k + 1, k + 1), c + ImVec2(k + 2, k + 2), col::ink);
    // 색상 띠
    ImGui::Dummy(ImVec2(0, px(4)));
    ImVec2 q = ImGui::GetCursorScreenPos();
    ImVec2 hs(W, px(14));
    ImGui::InvisibleButton("##hue", hs);
    if (ImGui::IsItemActive()) { H = ImClamp((m.x - q.x) / hs.x, 0.f, 0.9999f); changed = true; }
    bool hueEnd = ImGui::IsItemDeactivated();
    for (int i = 0; i < 6; i++) {
        float r0, g0, b0, r1, g1, b1;
        ImGui::ColorConvertHSVtoRGB(i / 6.f, 0.85f, 0.95f, r0, g0, b0);
        ImGui::ColorConvertHSVtoRGB((i + 1) / 6.f, 0.85f, 0.95f, r1, g1, b1);
        ImU32 ca = IM_COL32((int)(r0 * 255), (int)(g0 * 255), (int)(b0 * 255), 255), cb = IM_COL32((int)(r1 * 255), (int)(g1 * 255), (int)(b1 * 255), 255);
        dl->AddRectFilledMultiColor(q + ImVec2(W * i / 6, 0), q + ImVec2(W * (i + 1) / 6, hs.y), ca, cb, cb, ca);
    }
    dl->AddRect(q, q + hs, col::ink);
    float hx = floorf(q.x + H * W);
    dl->AddTriangleFilled(ImVec2(hx, q.y + hs.y + px(1)), ImVec2(hx - px(4), q.y + hs.y + px(7)), ImVec2(hx + px(4), q.y + hs.y + px(7)), col::ink);
    vline(dl, hx, q.y, q.y + hs.y, col::sheet);
    if (changed) {
        float r, gg, bb;
        ImGui::ColorConvertHSVtoRGB(H, S, V, r, gg, bb);
        int nv = ((int)(r * 255 + 0.5f) << 16) | ((int)(gg * 255 + 0.5f) << 8) | (int)(bb * 255 + 0.5f);
        if (nv != *rgb) { *rgb = nv; dragging = true; result = 1; }
        last = *rgb;
    }
    if ((svEnd || hueEnd) && dragging) { dragging = false; result = 2; }
    ImGui::Dummy(ImVec2(0, px(8)));
    // 16진 값
    {
        ImVec2 hp = ImGui::GetCursorScreenPos();
        textAt(dl, F.mono, 13, hp + ImVec2(0, px(5)), col::ink3, "0x");
        ImGui::SetCursorScreenPos(hp + ImVec2(px(20), 0));
        char hexs[8];
        snprintf(hexs, sizeof hexs, "%06X", *rgb & 0xFFFFFF);
        pushFont(F.mono, 13);
        ImGui::SetNextItemWidth(px(92));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(2), px(5)));
        if (ImGui::InputText("##hex", hexs, sizeof hexs, ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase | ImGuiInputTextFlags_AutoSelectAll) && strlen(hexs) == 6) {
            *rgb = (int)strtol(hexs, nullptr, 16) & 0xFFFFFF;
            result = 1;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) result = 2;
        ImGui::PopStyleVar();
        ImVec2 ia = ImGui::GetItemRectMin(), ib = ImGui::GetItemRectMax();
        hline(dl, ia.x, ib.x, ib.y - 1, ImGui::IsItemActive() ? col::red : col::hair2);
        ImGui::PopFont();
    }
    // 견본 줄
    auto row = [&](const char* title, const int* cols, int n) {
        if (!n) return;
        ImVec2 t = ImGui::GetCursorScreenPos();
        textAt(dl, F.ui, 14, t + ImVec2(0, px(2)), col::ink2, title);
        ImGui::Dummy(ImVec2(W, px(20)));
        ImVec2 o = ImGui::GetCursorScreenPos();
        const int per = 10;
        const float cell = floorf(W / per), sw = cell - px(4);
        for (int i = 0; i < n; i++) {
            ImVec2 a = o + ImVec2((i % per) * cell, (i / per) * cell);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(title);
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##sw", ImVec2(sw, sw))) { *rgb = cols[i]; result = 2; }
            bool hv = ImGui::IsItemHovered();
            char tip[16];
            snprintf(tip, sizeof tip, "%06X", cols[i]);
            tooltip(tip);
            ImGui::PopID();
            ImGui::PopID();
            dl->AddRectFilled(a, a + ImVec2(sw, sw), IM_COL32((cols[i] >> 16) & 255, (cols[i] >> 8) & 255, cols[i] & 255, 255));
            dl->AddRect(a, a + ImVec2(sw, sw), cols[i] == *rgb ? col::red : hv ? col::ink : col::hair2);
            if (cols[i] == *rgb) dl->AddRect(a - ImVec2(1, 1), a + ImVec2(sw + 1, sw + 1), col::red);
            if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        ImGui::SetCursorScreenPos(o);
        ImGui::Dummy(ImVec2(W, ((n + per - 1) / per) * cell + px(4)));
    };
    ImGui::Dummy(ImVec2(0, px(2)));
    int used[20], nu = 0;
    auto addUsed = [&](int v) {
        for (int i = 0; i < nu; i++) if (used[i] == v) return;
        if (nu < 20) used[nu++] = v;
    };
    addUsed(g.doc.primary);
    for (auto& sc : g.doc.screens) {
        if (sc.bgSet) addUsed(sc.bg);
        for (auto& w : sc.widgets) {
            if (w.type == WType::Led) addUsed(w.color);
            for (int st = 0; st < ST_COUNT; st++)
                for (int pr = 0; pr < SP_COUNT; pr++)
                    if (stylePropInfo(pr).color && w.style[st][pr].set) addUsed(w.style[st][pr].v);
        }
    }
    {
        int pal[40], np = 0;
        for (auto& c : g.doc.colors) if (np < 40) pal[np++] = c.rgb & 0xFFFFFF;
        row("팔레트", pal, np);
    }
    row("이 도면에 쓴 색", used, nu);
    static const int lv[] = {0xF44336, 0xE91E63, 0x9C27B0, 0x673AB7, 0x3F51B5, 0x2196F3, 0x03A9F4, 0x00BCD4, 0x009688, 0x4CAF50,
                             0x8BC34A, 0xCDDC39, 0xFFEB3B, 0xFFC107, 0xFF9800, 0xFF5722, 0x795548, 0x607D8B, 0x9E9E9E, 0xFFFFFF};
    row("LVGL 팔레트", lv, 20);
    return result;
}

// 색 필드: 견본 + 16진 값. 반환 0 없음, 1 변경 중, 2 확정, 3 기본값으로 되돌림
int colorField(const char* id, int* rgb, bool set, int themeVal, float width, bool resettable) {
    ImGui::PushID(id);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = px(26);
    int shown = set ? *rgb : themeVal;
    int result = 0;
    float resetW = set && resettable ? px(22) : 0.f;
    bool clicked = ImGui::InvisibleButton("##sw", ImVec2(width - resetW, h));
    bool hov = ImGui::IsItemHovered();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImVec2 sa(p.x, p.y + px(5)), sb(p.x + px(16), p.y + px(21));
    ImU32 sc = IM_COL32((shown >> 16) & 255, (shown >> 8) & 255, shown & 255, 255);
    dl->AddRectFilled(sa, sb, sc);
    dl->AddRect(sa, sb, set ? col::ink : col::ink3);
    if (!set) dl->AddLine(ImVec2(sa.x + 1, sb.y - 1), ImVec2(sb.x - 1, sa.y + 1), alpha(col::ink3, 0.9f));
    char hb[16];
    snprintf(hb, sizeof hb, "%06X", shown & 0xFFFFFF);
    textAt(dl, F.mono, 13, ImVec2(p.x + px(24), p.y + px(5)), set ? col::ink : col::ink3, hb);
    if (!set) textAt(dl, F.ui, 14, ImVec2(p.x + px(24) + textW(F.mono, 13, hb) + px(8), p.y + px(5)), col::ink3, "테마");
    dl->AddLine(ImVec2(p.x, p.y + h - 0.5f), ImVec2(p.x + width, p.y + h - 0.5f), hov ? col::ink2 : col::hair2);
    if (set && resettable) {
        ImGui::SameLine(0, 0);
        ImVec2 rp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##reset", ImVec2(resetW, h))) result = 3;
        bool rh = ImGui::IsItemHovered();
        ImVec2 c = rp + ImVec2(resetW * 0.5f, h * 0.5f);
        float k = px(3.5f);
        dl->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), rh ? col::red : col::ink3, 1.2f);
        dl->AddLine(c + ImVec2(-k, k), c + ImVec2(k, -k), rh ? col::red : col::ink3, 1.2f);
        if (rh) tooltip("테마 기본값으로");
    }
    if (clicked) ImGui::OpenPopup("##picker");   // 여는 것만으로는 값을 바꾸지 않는다
    {
        ImVec2 vs = ImGui::GetMainViewport()->Pos + ImGui::GetMainViewport()->Size;
        bool up = p.y + h + px(380) > vs.y;   // 아래가 모자라면 위로 연다
        ImGui::SetNextWindowPos(ImVec2(p.x + width, up ? p.y - px(4) : p.y + h + px(4)), ImGuiCond_Always, ImVec2(1.f, up ? 1.f : 0.f));
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(12), px(12)));
    if (ImGui::BeginPopup("##picker")) {
        int r = colorBoard(rgb);
        if (r) result = r;
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
    return result;
}
