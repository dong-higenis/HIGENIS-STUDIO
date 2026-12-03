// 왼쪽 패널: 위젯 목록과 부품표
#include "ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

// ───────────────────────── 왼쪽: 템플릿 자 ─────────────────────────
static void drawCutout(ImDrawList* dl, WType t, ImVec2 c, ImU32 line, ImU32 hole) {
    auto R = [&](float w, float h, float r = 0) {
        dl->AddRectFilled(c - ImVec2(w, h) * 0.5f, c + ImVec2(w, h) * 0.5f, hole, r);
        dl->AddRect(c - ImVec2(w, h) * 0.5f, c + ImVec2(w, h) * 0.5f, line, r);
    };
    const float u = g.S;
    switch (t) {
    case WType::Container:
        R(40 * u, 26 * u, 2 * u);
        dl->AddRect(c - ImVec2(14 * u, 7 * u), c + ImVec2(2 * u, 5 * u), line);
        break;
    case WType::Label: {
        float w = textW(F.med, 21, "Aa");
        textAt(dl, F.med, 21, c - ImVec2(w * 0.5f, px(16)), line, "Aa");
        dl->AddLine(c + ImVec2(-w * 0.5f, px(10)), c + ImVec2(w * 0.5f, px(10)), alpha(line, 0.5f));
        break;
    }
    case WType::Button:
        R(42 * u, 18 * u, 6 * u);
        dl->AddLine(c - ImVec2(9 * u, 0), c + ImVec2(9 * u, 0), alpha(line, 0.6f));
        break;
    case WType::Switch:
        R(32 * u, 16 * u, 8 * u);
        dl->AddCircle(c + ImVec2(8 * u, 0), 5 * u, line, 16);
        break;
    case WType::Checkbox:
        dl->AddRectFilled(c - ImVec2(20 * u, 6 * u), c - ImVec2(8 * u, -6 * u), hole, 2 * u);
        dl->AddRect(c - ImVec2(20 * u, 6 * u), c - ImVec2(8 * u, -6 * u), line, 2 * u);
        dl->AddLine(c + ImVec2(-17 * u, 0), c + ImVec2(-14.5f * u, 3 * u), line, 1.4f);
        dl->AddLine(c + ImVec2(-14.5f * u, 3 * u), c + ImVec2(-10.5f * u, -3 * u), line, 1.4f);
        dl->AddLine(c + ImVec2(-3 * u, 0), c + ImVec2(20 * u, 0), alpha(line, 0.6f));
        break;
    case WType::Slider:
        dl->AddLine(c - ImVec2(22 * u, 0), c + ImVec2(22 * u, 0), line);
        dl->AddCircleFilled(c + ImVec2(4 * u, 0), 6 * u, hole);
        dl->AddCircle(c + ImVec2(4 * u, 0), 6 * u, line, 16);
        break;
    case WType::Bar:
        R(44 * u, 10 * u, 5 * u);
        dl->AddRectFilled(c - ImVec2(22 * u, 5 * u) + ImVec2(1, 1), c + ImVec2(2 * u, 5 * u) - ImVec2(0, 1), alpha(line, 0.35f), 5 * u);
        break;
    case WType::Arc:
        dl->PathArcTo(c + ImVec2(0, 2 * u), 13 * u, 3.14159f * 0.75f, 3.14159f * 2.25f, 24);
        dl->PathStroke(line, 1.f);
        dl->PathArcTo(c + ImVec2(0, 2 * u), 9 * u, 3.14159f * 0.75f, 3.14159f * 2.25f, 24);
        dl->PathStroke(line, 1.f);
        break;
    case WType::Dropdown:
        R(44 * u, 18 * u, 2 * u);
        dl->AddTriangle(c + ImVec2(12 * u, -2 * u), c + ImVec2(18 * u, -2 * u), c + ImVec2(15 * u, 2 * u), line);
        break;
    case WType::Roller:
        R(30 * u, 30 * u, 2 * u);
        dl->AddRect(c - ImVec2(15 * u, 5 * u), c + ImVec2(15 * u, 5 * u), line);
        dl->AddLine(c + ImVec2(-8 * u, -10 * u), c + ImVec2(8 * u, -10 * u), alpha(line, 0.5f));
        dl->AddLine(c + ImVec2(-8 * u, 10 * u), c + ImVec2(8 * u, 10 * u), alpha(line, 0.5f));
        break;
    case WType::Textarea:
        R(44 * u, 20 * u, 2 * u);
        dl->AddLine(c + ImVec2(-15 * u, -5 * u), c + ImVec2(-15 * u, 5 * u), line, 1.3f);
        break;
    case WType::Led:
        dl->AddCircleFilled(c, 7 * u, hole, 20);
        dl->AddCircle(c, 7 * u, line, 20);
        for (int k = 0; k < 8; k++) {
            float a = k * 3.14159f / 4;
            dl->AddLine(c + ImVec2(cosf(a), sinf(a)) * 10 * u, c + ImVec2(cosf(a), sinf(a)) * 13 * u, alpha(line, 0.6f));
        }
        break;
    case WType::Modal: {   // 어두운 막 위의 판
        const ImVec2 a = c - ImVec2(22 * u, 14 * u), b = c + ImVec2(22 * u, 14 * u);
        dl->AddRectFilled(a, b, alpha(line, 0.18f));
        dl->AddRect(a, b, alpha(line, 0.6f));
        dl->AddRectFilled(c - ImVec2(12 * u, 8 * u), c + ImVec2(12 * u, 8 * u), hole, 2 * u);
        dl->AddRect(c - ImVec2(12 * u, 8 * u), c + ImVec2(12 * u, 8 * u), line, 2 * u);
        dl->AddLine(c + ImVec2(-6 * u, 3 * u), c + ImVec2(6 * u, 3 * u), alpha(line, 0.6f));
        break;
    }
    case WType::Tabview: {   // 탭 셋과 몸통
        const float x0 = c.x - 22 * u, y0 = c.y - 13 * u, tw = 14 * u, th = 7 * u;
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + tw, y0 + th + 1), hole);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + tw, y0 + th + 1), line);
        for (int k = 1; k < 3; k++) dl->AddRect(ImVec2(x0 + k * (tw + u), y0 + u), ImVec2(x0 + k * (tw + u) + tw, y0 + th), alpha(line, 0.55f));
        dl->AddRectFilled(ImVec2(x0, y0 + th), ImVec2(x0 + 44 * u, c.y + 13 * u), hole);
        dl->AddRect(ImVec2(x0, y0 + th), ImVec2(x0 + 44 * u, c.y + 13 * u), line);
        break;
    }
    case WType::Keyboard:   // 자판 세 줄
        R(44 * u, 26 * u, 2 * u);
        for (int row = 0; row < 3; row++)
            for (int k = 0; k < 5 - (row == 2 ? 2 : 0); k++) {
                const float kx = c.x - 19 * u + k * 8 * u + (row == 2 ? 8 * u : 0.f), ky = c.y - 9 * u + row * 7 * u;
                dl->AddRect(ImVec2(kx, ky), ImVec2(kx + 6 * u, ky + 5 * u), alpha(line, 0.6f), 1 * u);
            }
        break;
    case WType::Qrcode: {   // 세 귀퉁이 눈과 점
        const float s2 = 13 * u;
        R(2 * s2, 2 * s2);
        auto eye = [&](float ex, float ey) {
            dl->AddRect(ImVec2(ex, ey), ImVec2(ex + 8 * u, ey + 8 * u), line);
            dl->AddRectFilled(ImVec2(ex + 2.5f * u, ey + 2.5f * u), ImVec2(ex + 5.5f * u, ey + 5.5f * u), line);
        };
        eye(c.x - s2 + 2 * u, c.y - s2 + 2 * u);
        eye(c.x + s2 - 10 * u, c.y - s2 + 2 * u);
        eye(c.x - s2 + 2 * u, c.y + s2 - 10 * u);
        for (int k = 0; k < 6; k++) dl->AddRectFilled(c + ImVec2((k % 3) * 4 * u, (k / 3) * 4 * u + 1 * u), c + ImVec2((k % 3) * 4 * u + 2.5f * u, (k / 3) * 4 * u + 3.5f * u), alpha(line, 0.7f));
        break;
    }
    case WType::Scale: {    // 눈금과 바늘
        const ImVec2 o = c + ImVec2(0, 3 * u);
        for (int k = 0; k <= 8; k++) {
            const float a = 3.14159f * (0.75f + 1.5f * k / 8);
            const float r0 = (k % 4 == 0 ? 9.f : 11.f) * u;
            dl->AddLine(o + ImVec2(cosf(a), sinf(a)) * r0, o + ImVec2(cosf(a), sinf(a)) * 14 * u, line);
        }
        dl->AddLine(o, o + ImVec2(cosf(-0.6f), sinf(-0.6f)) * 10 * u, line, 1.8f);
        dl->AddCircleFilled(o, 2 * u, line);
        break;
    }
    case WType::Chart: {    // 축과 꺾은선
        const ImVec2 a = c - ImVec2(20 * u, 13 * u), b = c + ImVec2(20 * u, 13 * u);
        dl->AddLine(ImVec2(a.x, a.y), ImVec2(a.x, b.y), alpha(line, 0.6f));
        dl->AddLine(ImVec2(a.x, b.y), ImVec2(b.x, b.y), alpha(line, 0.6f));
        const float ys[] = {6, 11, 4, 14, 9, 18};
        for (int k = 0; k + 1 < 6; k++)
            dl->AddLine(ImVec2(a.x + 3 * u + k * 7 * u, b.y - ys[k] * u), ImVec2(a.x + 3 * u + (k + 1) * 7 * u, b.y - ys[k + 1] * u), line, 1.4f);
        break;
    }
    case WType::Spinner:
        dl->AddCircle(c, 11 * u, alpha(line, 0.35f), 24);
        dl->PathArcTo(c, 11 * u, -1.2f, 1.4f, 16);
        dl->PathStroke(line, 2.2f);
        break;
    case WType::Image:
        R(40 * u, 28 * u);
        dl->AddLine(c - ImVec2(20 * u, 14 * u), c + ImVec2(20 * u, 14 * u), alpha(line, 0.45f));
        dl->AddLine(c + ImVec2(-20 * u, 14 * u), c + ImVec2(20 * u, -14 * u), alpha(line, 0.45f));
        break;
    case WType::AnimImg:   // 겹친 그림 석 장
        for (int k = 2; k >= 0; k--) {
            const ImVec2 o = c + ImVec2((k - 1) * 5.f * u, (1 - k) * 4.f * u);
            dl->AddRectFilled(o - ImVec2(15 * u, 10 * u), o + ImVec2(15 * u, 10 * u), hole);
            dl->AddRect(o - ImVec2(15 * u, 10 * u), o + ImVec2(15 * u, 10 * u), k ? alpha(line, 0.55f) : line);
        }
        dl->AddTriangle(c + ImVec2(-8 * u, -1 * u), c + ImVec2(-8 * u, 9 * u), c + ImVec2(1 * u, 4 * u), line);
        break;
    case WType::ButtonMatrix:   // 3×3 버튼
        for (int k = 0; k < 9; k++) {
            const ImVec2 o = c + ImVec2((k % 3 - 1) * 14.f * u, (k / 3 - 1) * 9.f * u);
            dl->AddRectFilled(o - ImVec2(6 * u, 3.5f * u), o + ImVec2(6 * u, 3.5f * u), hole, 1.5f * u);
            dl->AddRect(o - ImVec2(6 * u, 3.5f * u), o + ImVec2(6 * u, 3.5f * u), line, 1.5f * u);
        }
        break;
    case WType::Calendar: {   // 머리와 날짜 칸
        R(40 * u, 30 * u, 2 * u);
        dl->AddLine(c + ImVec2(-20 * u, -8 * u), c + ImVec2(20 * u, -8 * u), line);
        for (int k = 0; k < 15; k++)
            dl->AddRectFilled(c + ImVec2(-16 * u + (k % 5) * 7.5f * u, -4 * u + (k / 5) * 6 * u), c + ImVec2(-13 * u + (k % 5) * 7.5f * u, -2 * u + (k / 5) * 6 * u), k == 7 ? line : alpha(line, 0.5f));
        break;
    }
    case WType::Canvas:   // 판 위의 붓질
        R(40 * u, 28 * u);
        dl->AddBezierCubic(c + ImVec2(-14 * u, 6 * u), c + ImVec2(-6 * u, -12 * u), c + ImVec2(4 * u, 14 * u), c + ImVec2(14 * u, -6 * u), line, 1.6f);
        break;
    case WType::ImageButton:   // 둥근 버튼 안의 그림
        R(42 * u, 20 * u, 6 * u);
        dl->AddTriangle(c + ImVec2(-10 * u, 6 * u), c + ImVec2(-3 * u, -4 * u), c + ImVec2(4 * u, 6 * u), alpha(line, 0.7f));
        dl->AddCircle(c + ImVec2(9 * u, -3 * u), 2.5f * u, alpha(line, 0.7f), 12);
        break;
    case WType::Line:   // 꺾은선과 끝점
        dl->AddLine(c + ImVec2(-20 * u, 8 * u), c + ImVec2(-6 * u, -8 * u), line, 1.6f);
        dl->AddLine(c + ImVec2(-6 * u, -8 * u), c + ImVec2(6 * u, 6 * u), line, 1.6f);
        dl->AddLine(c + ImVec2(6 * u, 6 * u), c + ImVec2(20 * u, -10 * u), line, 1.6f);
        dl->AddCircleFilled(c + ImVec2(-20 * u, 8 * u), 2 * u, line);
        dl->AddCircleFilled(c + ImVec2(20 * u, -10 * u), 2 * u, line);
        break;
    case WType::List:   // 줄 넷, 맨 앞 점
        R(36 * u, 30 * u, 2 * u);
        for (int k = 0; k < 4; k++) {
            const float y = c.y - 10.5f * u + k * 7 * u;
            dl->AddCircleFilled(ImVec2(c.x - 12 * u, y), 1.5f * u, line);
            dl->AddLine(ImVec2(c.x - 8 * u, y), ImVec2(c.x + 13 * u, y), alpha(line, 0.6f));
        }
        break;
    case WType::Menu: {   // 머리와 목록, 오른쪽 화살표
        R(40 * u, 30 * u, 2 * u);
        dl->AddLine(c + ImVec2(-20 * u, -8 * u), c + ImVec2(20 * u, -8 * u), line);
        for (int k = 0; k < 3; k++) {
            const float y = c.y - 2 * u + k * 6.5f * u;
            dl->AddLine(ImVec2(c.x - 15 * u, y), ImVec2(c.x + 6 * u, y), alpha(line, 0.6f));
            dl->AddLine(ImVec2(c.x + 11 * u, y - 2 * u), ImVec2(c.x + 13 * u, y), line);
            dl->AddLine(ImVec2(c.x + 13 * u, y), ImVec2(c.x + 11 * u, y + 2 * u), line);
        }
        break;
    }
    case WType::Msgbox: {   // 제목, 글, 버튼 둘
        R(42 * u, 28 * u, 3 * u);
        dl->AddLine(c + ImVec2(-15 * u, -8 * u), c + ImVec2(2 * u, -8 * u), line, 1.4f);
        dl->AddLine(c + ImVec2(-15 * u, -2 * u), c + ImVec2(15 * u, -2 * u), alpha(line, 0.5f));
        dl->AddRect(c + ImVec2(-2 * u, 4 * u), c + ImVec2(7 * u, 10 * u), line, 1.5f * u);
        dl->AddRect(c + ImVec2(9 * u, 4 * u), c + ImVec2(18 * u, 10 * u), line, 1.5f * u);
        break;
    }
    case WType::Span: {   // 크기가 다른 글자
        const float w1 = textW(F.med, 15, "A"), w2 = textW(F.med, 24, "a");
        textAt(dl, F.med, 15, c + ImVec2(-(w1 + w2) * 0.5f, -px(4)), alpha(line, 0.7f), "A");
        textAt(dl, F.med, 24, c + ImVec2(-(w1 + w2) * 0.5f + w1, -px(16)), line, "a");
        dl->AddLine(c + ImVec2(-(w1 + w2) * 0.5f, px(12)), c + ImVec2((w1 + w2) * 0.5f, px(12)), alpha(line, 0.5f));
        break;
    }
    case WType::Spinbox:   // 숫자 칸과 위아래
        R(34 * u, 18 * u, 2 * u);
        textAt(dl, F.mono, 12, c + ImVec2(-14 * u, -px(8)), line, "042");
        dl->AddTriangle(c + ImVec2(21 * u, -2 * u), c + ImVec2(27 * u, -2 * u), c + ImVec2(24 * u, -7 * u), line);
        dl->AddTriangle(c + ImVec2(21 * u, 2 * u), c + ImVec2(27 * u, 2 * u), c + ImVec2(24 * u, 7 * u), line);
        break;
    case WType::Table:   // 격자
        R(42 * u, 26 * u);
        dl->AddRectFilled(c + ImVec2(-21 * u, -13 * u) + ImVec2(1, 1), c + ImVec2(21 * u, -6 * u), alpha(line, 0.2f));
        for (int k = 1; k < 4; k++) dl->AddLine(c + ImVec2(-21 * u, -13 * u + k * 6.5f * u), c + ImVec2(21 * u, -13 * u + k * 6.5f * u), alpha(line, 0.55f));
        for (int k = 1; k < 3; k++) dl->AddLine(c + ImVec2(-21 * u + k * 14 * u, -13 * u), c + ImVec2(-21 * u + k * 14 * u, 13 * u), alpha(line, 0.55f));
        break;
    case WType::Tileview:   // 화면 한 장과 옆 타일, 넘기는 화살표
        dl->AddRect(c + ImVec2(4 * u, -10 * u), c + ImVec2(24 * u, 10 * u), alpha(line, 0.45f), 2 * u);
        dl->AddRectFilled(c + ImVec2(-20 * u, -12 * u), c + ImVec2(2 * u, 12 * u), hole, 2 * u);
        dl->AddRect(c + ImVec2(-20 * u, -12 * u), c + ImVec2(2 * u, 12 * u), line, 2 * u);
        dl->AddLine(c + ImVec2(-12 * u, 0), c + ImVec2(-4 * u, 0), line);
        dl->AddLine(c + ImVec2(-7 * u, -3 * u), c + ImVec2(-4 * u, 0), line);
        dl->AddLine(c + ImVec2(-7 * u, 3 * u), c + ImVec2(-4 * u, 0), line);
        break;
    case WType::Win:   // 머리 띠와 닫기
        R(42 * u, 28 * u, 2 * u);
        dl->AddRectFilled(c + ImVec2(-21 * u, -14 * u) + ImVec2(1, 1), c + ImVec2(21 * u, -6 * u), alpha(line, 0.25f));
        dl->AddLine(c + ImVec2(-21 * u, -6 * u), c + ImVec2(21 * u, -6 * u), line);
        dl->AddLine(c + ImVec2(14 * u, -12 * u), c + ImVec2(18 * u, -8 * u), line);
        dl->AddLine(c + ImVec2(18 * u, -12 * u), c + ImVec2(14 * u, -8 * u), line);
        break;
    default: break;
    }
}

void drawLeft(ImVec2 p, ImVec2 sz) {
    ImGui::SetCursorScreenPos(p);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    ImGui::BeginChild("##left", sz, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    Screen& s = curScreen();

    if (!sectionHeader("01", "위젯", g.armed >= 0 ? "그리기 도구 · Esc" : "끌어 놓기")) gap(10);
    else {
        ImVec2 pp = ImGui::GetCursorScreenPos();
        float W = ImGui::GetContentRegionAvail().x;
        const int cols = 3;
        const float pad = px(8), cellH = px(60);
        std::vector<int> pal;   // 목록에 나오는 형식(탭 페이지는 탭에서 만든다)
        for (int k = 0; k < (int)WType::Count; k++) if (inPalette((WType)k)) pal.push_back(k);
        int n = (int)pal.size();
        // 판은 일곱 줄까지 보이고 나머지는 휠(또는 위아래 표시)로 한 줄씩 넘긴다. 맨 끝 칸에는 각인
        const int rows = (n + 1 + cols - 1) / cols, shownRows = std::min(rows, 7);
        static int top = 0;
        top = std::clamp(top, 0, rows - shownRows);
        float cw = (W - pad * 2) / cols;
        float H = shownRows * cellH + pad * 2;
        dl->AddRectFilled(pp, pp + ImVec2(W, H), col::plate, px(3));
        dl->AddRect(pp, pp + ImVec2(W, H), col::hair2, px(3));
        if (rows > shownRows && ImGui::IsMouseHoveringRect(pp, pp + ImVec2(W, H)) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) {
            const float wh = ImGui::GetIO().MouseWheel;
            if (wh < 0) top = std::min(top + 1, rows - shownRows);
            if (wh > 0) top = std::max(top - 1, 0);
        }
        auto cellAt = [&](int i) { return pp + ImVec2(pad + (i % cols) * cw, pad + (i / cols - top) * cellH); };
        auto cellShown = [&](int i) { return i / cols >= top && i / cols < top + shownRows; };
        // 템플릿 자의 인쇄 문구
        if (cellShown(n)) {   // 남는 칸에 각인
            ImVec2 e = cellAt(n);
            float w1 = textW(F.mono, 11, "LVGL v9"), w2 = textW(F.ui, 14, "위젯 세트");
            dl->AddCircle(e + ImVec2(cw * 0.5f, px(13)), px(4), col::hair2, 16);
            textAt(dl, F.mono, 11, e + ImVec2((cw - w1) * 0.5f, px(23)), col::ink3, "LVGL v9");
            textAt(dl, F.ui, 14, e + ImVec2((cw - w2) * 0.5f, px(38)), col::ink3, "위젯 세트");
        }
        for (int k = 0; k * px(4) < W - px(12); k++) {   // 자 눈금
            float x = pp.x + px(6) + k * px(4), tl = k % 10 == 0 ? px(7) : k % 5 == 0 ? px(5) : px(3);
            vline(dl, x, pp.y + 1, pp.y + tl, alpha(col::ink3, k % 5 == 0 ? 0.75f : 0.45f));
        }
        for (int i = 0; i < n; i++) {
            if (!cellShown(i)) continue;
            const int ty = pal[i];
            WType t = (WType)ty;
            const TypeInfo& ti = typeInfo(t);
            ImVec2 a = cellAt(i);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(ty);
            ImGui::InvisibleButton("##tpl", ImVec2(cw, cellH));
            bool hv = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
            if (act && g.drag == Drag::None && ImGui::IsMouseDragging(0, px(5))) { g.drag = Drag::Template; g.tplType = ty; g.armed = -1; }
            if (ImGui::IsItemDeactivated() && g.drag != Drag::Template &&
                ImGui::GetIO().MouseDragMaxDistanceSqr[0] < px(5) * px(5))
                g.armed = g.armed == ty ? -1 : ty;
            ImGui::PopID();
            bool armed = g.armed == ty || (g.drag == Drag::Template && g.tplType == ty);
            if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImU32 line = armed ? col::red : hv ? col::ink : col::ink2;
            ImU32 hole = armed ? IM_COL32(0xF8, 0xEC, 0xE6, 255) : col::sheet;
            const bool twoLines = textW(F.ui, 12, ti.ko) > cw - px(4) && strchr(ti.ko, ' ');   // 긴 이름은 그림을 조금 올리고 두 줄로
            drawCutout(dl, t, a + ImVec2(cw * 0.5f, px(twoLines ? 19 : 23)), line, hole);
            const ImU32 lc = armed ? col::red : hv ? col::ink : col::ink2;
            const std::string ko = ti.ko;
            const size_t sp = ko.rfind(' ');
            if (textW(F.ui, 14, ti.ko) <= cw - px(6)) {
                textAt(dl, F.ui, 14, a + ImVec2((cw - textW(F.ui, 14, ti.ko)) * 0.5f, px(40)), lc, ti.ko);
            } else if (textW(F.ui, 12, ti.ko) <= cw - px(4) || sp == std::string::npos) {   // 긴 이름은 작게, 그래도 길면 줄여서
                const std::string lab = ellipsize(F.ui, 12, ko, cw - px(4));
                textAt(dl, F.ui, 12, a + ImVec2((cw - textW(F.ui, 12, lab.c_str())) * 0.5f, px(41)), lc, lab.c_str());
            } else {   // 그래도 길면 띄어쓰기에서 두 줄로
                const std::string l1 = ko.substr(0, sp), l2 = ko.substr(sp + 1);
                textAt(dl, F.ui, 12, a + ImVec2((cw - textW(F.ui, 12, l1.c_str())) * 0.5f, px(34)), lc, l1.c_str());
                textAt(dl, F.ui, 12, a + ImVec2((cw - textW(F.ui, 12, l2.c_str())) * 0.5f, px(46)), lc, l2.c_str());
            }
            if (hv && g.drag == Drag::None) {
                char tip[128];
                snprintf(tip, sizeof tip, "%s · 끌어서 놓거나, 누른 뒤 시트에 그리기", ti.creator);
                tooltip(tip);
            }
        }
        if (rows > shownRows) {   // 오른쪽 가장자리의 위치 표시와 한 줄씩 넘기는 화살표
            const float tx = pp.x + W - px(4), ty0 = pp.y + px(22), ty1 = pp.y + H - px(22);
            vline(dl, tx, ty0, ty1, col::hair2);
            const float k0 = (float)top / rows, k1 = (float)(top + shownRows) / rows;
            dl->AddLine(ImVec2(tx, ty0 + (ty1 - ty0) * k0), ImVec2(tx, ty0 + (ty1 - ty0) * k1), col::ink2, px(2));
            auto arrow = [&](const char* id, float y, bool up, bool on) {
                const ImVec2 a(pp.x + W - px(16), y);
                ImGui::SetCursorScreenPos(a);
                const bool hit = ImGui::InvisibleButton(id, ImVec2(px(16), px(18))) && on;
                const bool hv = ImGui::IsItemHovered() && on;
                const ImVec2 c = a + ImVec2(px(8), px(9));
                const float s = px(4);
                const ImU32 cl = !on ? col::hair2 : hv ? col::red : col::ink2;
                if (up) dl->AddTriangleFilled(c + ImVec2(-s, s * 0.5f), c + ImVec2(s, s * 0.5f), c + ImVec2(0, -s * 0.7f), cl);
                else dl->AddTriangleFilled(c + ImVec2(-s, -s * 0.5f), c + ImVec2(s, -s * 0.5f), c + ImVec2(0, s * 0.7f), cl);
                if (hv) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); tooltip(up ? "위 줄 · 휠로도" : "아래 줄 · 휠로도"); }
                return hit;
            };
            if (arrow("##palup", pp.y + px(2), true, top > 0)) top--;
            if (arrow("##paldn", pp.y + H - px(20), false, top < rows - shownRows)) top++;
        }
        ImGui::SetCursorScreenPos(pp);
        ImGui::Dummy(ImVec2(W, H + px(14)));
    }

    char cnt[32];
    snprintf(cnt, sizeof cnt, "%d개", (int)s.widgets.size());
    if (sectionHeader("02", "부품표", cnt)) {
        ImGui::BeginChild("##bom", ImVec2(0, 0), 0, 0);
        ImDrawList* bl = ImGui::GetWindowDrawList();
        const float rowH = px(26), indent = px(14);
        float RW = ImGui::GetContentRegionAvail().x;
        std::vector<bool> more;
        int pendingId = 0, pendingTarget = 0, pendingMode = 0;
        if (s.widgets.empty()) {
            pushFont(F.ui, 14);
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col::ink3));
            ImGui::TextWrapped("아직 위젯이 없습니다. 위 위젯 목록에서 시트로 끌어 놓으세요.");
            ImGui::PopStyleColor();
            ImGui::PopFont();
        }
        for (int i = 0; i < (int)s.widgets.size(); i++) {
            Widget& w = s.widgets[i];
            int depth = widgetDepth(s, w.id);
            bool last = isLastSibling(s, i);
            ImVec2 rp = ImGui::GetCursorScreenPos();
            ImGui::PushID(w.id);
            bool on = isSelected(w.id);
            ImGui::SetNextItemAllowOverlap();
            ImGui::InvisibleButton("##row", ImVec2(RW, rowH));
            // 행 위 숨기기·잠금 버튼에 마우스가 있어도 행은 계속 '올라와 있음'이어야 버튼이 사라졌다 나타나지 않는다
            const bool rowHv = ImGui::IsItemHovered();
            bool hv = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenOverlappedByItem);
            {   // 숨기기·잠금을 누르고 있는 동안에도(그 버튼이 활성) 버튼을 계속 그린다
                const ImGuiID act = ImGui::GetActiveID();
                if (!hv && act && (act == ImGui::GetID("##hide") || act == ImGui::GetID("##lock")))
                    hv = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenOverlappedByItem | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            }
            if (ImGui::IsItemClicked()) {
                if (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift) toggleSelected(w.id);
                else setSelection({w.id});
            }
            if (rowHv && ImGui::IsMouseDoubleClicked(0)) { g.renameId = w.id; g.renameBuf = w.name; }
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
                ImGui::SetDragDropPayload("BOM", &w.id, sizeof(int));
                ImGui::EndDragDropSource();
            }
            if (ImGui::BeginDragDropTarget()) {
                float fy = (ImGui::GetIO().MousePos.y - rp.y) / rowH;
                bool canIn = typeInfo(w.type).canParent && !isPager(w.type);
                int mode = fy < 0.3f ? 0 : (fy > 0.7f || !canIn) ? 1 : 2;
                if (mode == 2) bl->AddRect(rp, rp + ImVec2(RW, rowH), col::red);
                else {
                    float y = mode == 0 ? rp.y : rp.y + rowH;
                    bl->AddLine(ImVec2(rp.x + px(24), y), ImVec2(rp.x + RW, y), col::red, 2.f);
                }
                if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("BOM", ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
                    pendingId = *(const int*)pl->Data;
                    pendingTarget = w.id;
                    pendingMode = mode;
                }
                ImGui::EndDragDropTarget();
            }
            if (ImGui::IsDragDropActive() && ImGui::GetDragDropPayload() &&
                *(const int*)ImGui::GetDragDropPayload()->Data == w.id)
                bl->AddRectFilled(rp, rp + ImVec2(RW, rowH), alpha(col::blue, 0.18f));
            if (hv && !on) bl->AddRectFilled(rp, rp + ImVec2(RW, rowH), col::hover);
            // 번호
            char num[8];
            snprintf(num, sizeof num, "%02d", i + 1);
            textAt(bl, F.mono, 11, rp + ImVec2(px(2), px(7)), on ? col::red : col::ink3, num);
            float bx = rp.x + px(26);
            // 트리 연결선
            if ((int)more.size() < depth + 1) more.resize(depth + 1, false);
            for (int k = 1; k < depth; k++)
                if (more[k]) bl->AddLine(ImVec2(bx + (k - 1) * indent + px(4), rp.y), ImVec2(bx + (k - 1) * indent + px(4), rp.y + rowH), col::hair2);
            if (depth > 0) {
                float lx = bx + (depth - 1) * indent + px(4);
                bl->AddLine(ImVec2(lx, rp.y), ImVec2(lx, last ? rp.y + rowH * 0.5f : rp.y + rowH), col::hair2);
                bl->AddLine(ImVec2(lx, rp.y + rowH * 0.5f), ImVec2(lx + px(7), rp.y + rowH * 0.5f), col::hair2);
            }
            more[depth] = !last;
            float nx = bx + depth * indent + (depth > 0 ? px(6) : 0.f);
            bool err = false;
            for (auto& is : g.issues) if (is.widget == w.id && is.error) err = true;
            if (g.renameId == w.id) {
                ImGui::SetCursorScreenPos(ImVec2(nx - px(2), rp.y + px(1)));
                pushFont(F.ui, 15);
                ImGui::SetKeyboardFocusHere();
                ImGui::SetNextItemWidth(RW - (nx - rp.x) - px(30));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(2), px(3)));
                bool enter = ImGui::InputText("##rename", &g.renameBuf, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                ImGui::PopStyleVar();
                ImGui::PopFont();
                ImVec2 ia = ImGui::GetItemRectMin(), ib = ImGui::GetItemRectMax();
                bl->AddLine(ImVec2(ia.x, ib.y), ib, col::red);
                if (enter || ImGui::IsItemDeactivated()) {
                    if (!ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                        std::string nn = identOrWarn(g.renameBuf);
                        if (!nn.empty()) nn = uniqueName(s, nn, w.id);
                        if (!nn.empty() && nn != w.name) { std::string old = w.name; w.name = nn; commit(old + " → " + nn); }
                    }
                    g.renameId = 0;
                }
            } else {
                ImU32 nc = on ? col::red : w.hidden ? col::ink3 : col::ink;
                std::string nm = ellipsize(F.ui, 15, w.name, RW - (nx - rp.x) - (hv ? px(86) : px(58)));
                textAt(bl, on ? F.med : F.ui, 15, ImVec2(nx, rp.y + px(4)), nc, nm.c_str());
                if (w.hidden) {
                    float tw = textW(F.ui, 15, nm.c_str());
                    bl->AddLine(ImVec2(nx, rp.y + rowH * 0.5f + px(1)), ImVec2(nx + tw, rp.y + rowH * 0.5f + px(1)), col::ink3);
                }
                if (err) bl->AddCircleFilled(ImVec2(nx - px(5), rp.y + rowH * 0.5f), px(2.2f), col::red);
            }
            // 오른쪽: 형식 약어, 호버 시 숨김 토글
            if (hv && g.renameId != w.id) {
                const char* lab = w.hidden ? "보이기" : "숨기기";
                float lw = textW(F.ui, 14, lab);
                ImVec2 ha(rp.x + RW - lw - px(8), rp.y + px(3));
                ImGui::SetCursorScreenPos(ha);
                if (ImGui::InvisibleButton("##hide", ImVec2(lw + px(6), rowH - px(6)))) {
                    w.hidden = !w.hidden;
                    commit(w.name + (w.hidden ? " 숨김" : " 보임"));
                }
                bool hh = ImGui::IsItemHovered();
                textAt(bl, F.ui, 14, ha + ImVec2(px(3), px(2)), hh ? col::red : col::ink2, lab);
                // 자물쇠: 도면에서 끌어 옮기지 않게
                ImVec2 la(ha.x - px(24), rp.y + px(3));
                ImGui::SetCursorScreenPos(la);
                if (ImGui::InvisibleButton("##lock", ImVec2(px(20), rowH - px(6)))) {
                    w.locked = !w.locked;
                    commit(w.name + (w.locked ? " 잠금" : " 잠금 풀기"));
                }
                const bool lh = ImGui::IsItemHovered();
                lockIcon(bl, la + ImVec2(px(10), (rowH - px(6)) * 0.5f), px(12), lh ? col::red : w.locked ? col::ink : col::ink3, w.locked);
                tooltip(w.locked ? "잠금 풀기" : "잠그기 · 도면에서 끌어 옮기지 않게", "L");
            } else {
                const char* ab = typeInfo(w.type).abbr;
                float aw = textW(F.mono, 11, ab);
                textAt(bl, F.mono, 11, ImVec2(rp.x + RW - aw - px(4), rp.y + px(7)), on ? col::red : col::ink3, ab);
                if (w.locked) lockIcon(bl, ImVec2(rp.x + RW - aw - px(30), rp.y + rowH * 0.5f), px(11), on ? col::red : col::ink3, true);
                if (!w.compName.empty() && w.compId == 1) compIcon(bl, ImVec2(rp.x + RW - aw - (w.locked ? px(46) : px(30)), rp.y + rowH * 0.5f), px(12), on ? col::red : col::ink2);
            }
            hline(bl, rp.x, rp.x + RW, rp.y + rowH - 1, on ? col::red : col::hair);
            if (on && !hv) {   // 빨간 연필로 짚은 자리
                ImVec2 t(rp.x + RW - textW(F.mono, 11, typeInfo(w.type).abbr) - px(14), rp.y + rowH * 0.5f);
                bl->AddTriangleFilled(t + ImVec2(-px(5), 0), t + ImVec2(px(1), -px(4)), t + ImVec2(px(1), px(4)), col::red);
            }
            ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rowH));
            ImGui::PopID();
        }
        ImGui::Dummy(ImVec2(RW, px(8)));
        if (pendingId) {
            const Widget* pw = findWidget(s, pendingId);
            std::string n = pw ? pw->name : "";
            if (moveSubtree(s, pendingId, pendingTarget, pendingMode))
                commit(n + (pendingMode == 2 ? " 넣기" : " 순서 변경"));
        }
        ImGui::EndChild();
    }
    ImGui::EndChild();

    // 템플릿을 끄는 중: 커서 옆 꼬리표
    if (g.drag == Drag::Template && g.tplType >= 0) {
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        ImVec2 m = ImGui::GetIO().MousePos + ImVec2(px(14), px(14));
        const char* n = typeInfo((WType)g.tplType).ko;
        float w = textW(F.med, 14, n);
        fg->AddRectFilled(m, m + ImVec2(w + px(12), px(22)), col::sheet);
        fg->AddRect(m, m + ImVec2(w + px(12), px(22)), col::blueInk);
        textAt(fg, F.med, 14, m + ImVec2(px(6), px(3)), col::blueInk, n);
    }
}
