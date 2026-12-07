// 왼쪽 패널: 위젯 목록과 부품표
#include "ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

// ───────────────────────── 왼쪽: 템플릿 자 ─────────────────────────
// 위젯 아이콘: 실제 위젯의 생김새를 줄여 그린다. 굵은 외곽선(line), 종이색 바탕(hole), 값·강조 부분은 흑연 음영(tone·soft).
// 좌표는 가운데를 0,0으로 한 가로 ±22, 세로 ±15 안
static void drawCutout(ImDrawList* dl, WType t, ImVec2 c, ImU32 line, ImU32 hole) {
    const float u = g.S, th = ImMax(1.f, 1.35f * u), PI = 3.14159265f;
    const ImU32 soft = alpha(line, 0.55f), tone = alpha(line, 0.22f), faint = alpha(line, 0.32f);
    c = ImFloor(c);
    auto P = [&](float x, float y) { return ImVec2(c.x + x * u, c.y + y * u); };
    auto fill = [&](float x0, float y0, float x1, float y1, ImU32 col, float r = 0, ImDrawFlags fl = 0) { dl->AddRectFilled(P(x0, y0), P(x1, y1), col, r * u, fl); };
    auto box = [&](float x0, float y0, float x1, float y1, float r = 0, ImU32 inner = 0) {   // 종이색 바탕 + (음영) + 외곽선
        dl->AddRectFilled(P(x0, y0), P(x1, y1), hole, r * u);
        if (inner) dl->AddRectFilled(P(x0, y0), P(x1, y1), inner, r * u);
        dl->AddRect(P(x0, y0), P(x1, y1), line, r * u, th);
    };
    auto ln = [&](float x0, float y0, float x1, float y1, ImU32 col, float k = 1.f) { dl->AddLine(P(x0, y0), P(x1, y1), col, th * k); };
    auto dot = [&](float x, float y, float r, ImU32 col) { dl->AddCircleFilled(P(x, y), r * u, col, 20); };
    auto ring = [&](float x, float y, float r, ImU32 inner) { dl->AddCircleFilled(P(x, y), r * u, inner, 24); dl->AddCircle(P(x, y), r * u, line, 24, th); };
    auto tri = [&](float x0, float y0, float x1, float y1, float x2, float y2, ImU32 col) { dl->AddTriangleFilled(P(x0, y0), P(x1, y1), P(x2, y2), col); };
    switch (t) {
    case WType::Container:   // 틀 안에 자식 둘과 아래 띠
        box(-21, -14, 21, 14, 3);
        dl->AddRect(P(-16, -9), P(-2, 3), soft, 1.5f * u, th);
        dl->AddRect(P(2, -9), P(16, 3), soft, 1.5f * u, th);
        fill(-16, 6.5f, 16, 10, tone, 1.5f);
        break;
    case WType::Label: {     // 큰 글자와 글줄 둘
        const float w = textW(F.med, 21, "Aa");
        textAt(dl, F.med, 21, ImVec2(c.x - w * 0.5f, c.y - px(19)), line, "Aa");
        ln(-13, 8.5f, 13, 8.5f, soft);
        ln(-13, 13, 3, 13, soft);
        break;
    }
    case WType::Button:      // 그림자가 있는 알약 단추
        fill(-21, -6, 21, 12, tone, 9);
        box(-21, -9, 21, 9, 9);
        ln(-8, 0, 8, 0, line, 1.3f);
        break;
    case WType::Switch:      // 켜진 스위치
        box(-17, -9, 17, 9, 9, tone);
        ring(8, 0, 6, hole);
        break;
    case WType::Checkbox:    // 체크된 상자와 글줄
        box(-21, -7, -7, 7, 2.5f, tone);
        ln(-18, 0, -15, 3.5f, line, 1.4f);
        ln(-15, 3.5f, -10, -3.5f, line, 1.4f);
        ln(-2, -3, 20, -3, soft);
        ln(-2, 3, 11, 3, soft);
        break;
    case WType::Slider:      // 채워진 트랙과 손잡이
        dl->AddLine(P(-21, 0), P(21, 0), faint, 3.2f * u);
        dl->AddLine(P(-21, 0), P(5, 0), line, 3.2f * u);
        ring(5, 0, 6.5f, hole);
        break;
    case WType::Bar:         // 반쯤 찬 막대
        dl->AddRectFilled(P(-22, -5.5f), P(22, 5.5f), hole, 5.5f * u);
        dl->AddRectFilled(P(-22, -5.5f), P(6, 5.5f), soft, 5.5f * u);
        dl->AddRect(P(-22, -5.5f), P(22, 5.5f), line, 5.5f * u, th);
        break;
    case WType::Arc: {       // 바탕 호, 값 호, 손잡이
        const ImVec2 o = P(0, 3);
        const float r = 12 * u, a0 = PI * 0.75f, a1 = PI * 2.25f, av = PI * 1.65f;
        dl->PathArcTo(o, r, a0, a1, 28);
        dl->PathStroke(faint, 3.2f * u);
        dl->PathArcTo(o, r, a0, av, 20);
        dl->PathStroke(line, 3.2f * u);
        const ImVec2 k = o + ImVec2(cosf(av), sinf(av)) * r;
        dl->AddCircleFilled(k, 4 * u, hole, 20);
        dl->AddCircle(k, 4 * u, line, 20, th);
        break;
    }
    case WType::Dropdown:    // 칸과 펼쳐진 목록
        box(-21, -14, 21, -2, 2);
        ln(-16, -8, 2, -8, soft);
        ln(11, -9.5f, 14, -6.5f, line);
        ln(14, -6.5f, 17, -9.5f, line);
        box(-21, 0, 21, 14, 2);
        fill(-20, 1, 20, 7, tone);
        ln(-16, 4, 4, 4, line);
        ln(-16, 10.5f, 0, 10.5f, soft);
        break;
    case WType::Roller:      // 가운데 줄이 골라진 굴림 목록
        box(-16, -15, 16, 15, 3);
        fill(-16, -5, 16, 5, tone);
        ln(-8, -10, 8, -10, faint);
        ln(-10, 0, 10, 0, line, 1.3f);
        ln(-8, 10, 8, 10, faint);
        break;
    case WType::Textarea:    // 글줄과 커서
        box(-21, -11, 21, 11, 2.5f);
        ln(-16, -4, 4, -4, soft);
        ln(-16, 3, -7, 3, soft);
        ln(-4, -0.5f, -4, 6.5f, line, 1.3f);
        break;
    case WType::Led:         // 빛나는 표시등
        for (int k = 0; k < 8; k++) {
            const float a = k * PI / 4;
            dl->AddLine(c + ImVec2(cosf(a), sinf(a)) * 10.5f * u, c + ImVec2(cosf(a), sinf(a)) * 14 * u, soft, th);
        }
        ring(0, 0, 7, soft);
        dot(-2.5f, -2.5f, 1.7f, hole);
        break;
    case WType::Spinner:     // 도는 호
        dl->AddCircle(c, 11 * u, faint, 28, 3 * u);
        dl->PathArcTo(c, 11 * u, -1.3f, 1.2f, 16);
        dl->PathStroke(line, 3 * u);
        break;
    case WType::Image:       // 해와 산이 있는 사진
        box(-20, -14, 20, 14, 2);
        dot(-11, -6, 2.8f, soft);
        tri(-19, 13, -6, -1, 5, 13, tone);
        tri(-1, 13, 9, 2, 19, 13, tone);
        ln(-18, 12, -6, -1, line);
        ln(-6, -1, 2, 8, line);
        ln(2, 8, 9, 2, line);
        ln(9, 2, 18, 12, line);
        break;
    case WType::Modal:       // 어두운 막 위의 판
        box(-22, -15, 22, 15, 0, faint);
        box(-13, -9, 13, 9, 2);
        ln(-8, -4, 3, -4, line);
        fill(-5, 1.5f, 5, 6, soft, 2);
        break;
    case WType::Tabview:     // 탭 셋과 몸통
        box(-22, -14, -7, -5);
        dl->AddRectFilled(P(-6, -13), P(7, -6), tone);
        dl->AddRect(P(-6, -13), P(7, -6), soft, 0, th);
        dl->AddRectFilled(P(8, -13), P(21, -6), tone);
        dl->AddRect(P(8, -13), P(21, -6), soft, 0, th);
        box(-22, -6, 22, 14);
        ln(-16, 1, 6, 1, soft);
        ln(-16, 7, -2, 7, soft);
        break;
    case WType::Keyboard:    // 자판 세 줄과 긴 스페이스
        box(-22, -14, 22, 14, 3);
        for (int k = 0; k < 6; k++) fill(-19 + k * 6.5f, -10, -14 + k * 6.5f, -5, soft, 1);
        for (int k = 0; k < 5; k++) fill(-15.8f + k * 6.5f, -2.5f, -10.8f + k * 6.5f, 2.5f, soft, 1);
        fill(-19, 5, -14, 10, soft, 1);
        fill(-12.5f, 5, 12.5f, 10, soft, 1);
        fill(14, 5, 19, 10, soft, 1);
        break;
    case WType::Qrcode: {    // 세 귀퉁이 눈과 점
        const float s2 = 13;
        box(-s2, -s2, s2, s2, 1.5f);
        auto eye = [&](float ex, float ey) {
            dl->AddRect(P(ex, ey), P(ex + 8, ey + 8), line, 0, th);
            fill(ex + 2.5f, ey + 2.5f, ex + 5.5f, ey + 5.5f, line);
        };
        eye(-s2 + 2, -s2 + 2);
        eye(s2 - 10, -s2 + 2);
        eye(-s2 + 2, s2 - 10);
        for (int k = 0; k < 6; k++) fill((k % 3) * 4.f, (k / 3) * 4.f + 1, (k % 3) * 4.f + 2.5f, (k / 3) * 4.f + 3.5f, soft);
        break;
    }
    case WType::Scale: {     // 눈금과 바늘
        const ImVec2 o = P(0, 4);
        dl->PathArcTo(o, 15 * u, PI * 0.75f, PI * 2.25f, 28);
        dl->PathStroke(faint, th);
        for (int k = 0; k <= 8; k++) {
            const float a = PI * (0.75f + 1.5f * k / 8);
            const float r0 = (k % 4 == 0 ? 9.f : 11.5f) * u;
            dl->AddLine(o + ImVec2(cosf(a), sinf(a)) * r0, o + ImVec2(cosf(a), sinf(a)) * 14.5f * u, k % 4 == 0 ? line : soft, th);
        }
        dl->AddLine(o, o + ImVec2(cosf(-0.6f), sinf(-0.6f)) * 10.5f * u, line, 2 * u);
        dl->AddCircleFilled(o, 2.6f * u, line, 16);
        break;
    }
    case WType::Chart: {     // 막대 위의 꺾은선
        ln(-20, -13, -20, 13, soft);
        ln(-20, 13, 21, 13, soft);
        fill(-15, 3, -10, 12.3f, tone);
        fill(-6, -2, -1, 12.3f, tone);
        fill(3, 5, 8, 12.3f, tone);
        fill(12, -6, 17, 12.3f, tone);
        const float xs[] = {-12.5f, -3.5f, 5.5f, 14.5f}, ys[] = {-1, -7, 0, -11};
        for (int k = 0; k + 1 < 4; k++) ln(xs[k], ys[k], xs[k + 1], ys[k + 1], line, 1.2f);
        for (int k = 0; k < 4; k++) dot(xs[k], ys[k], 2, line);
        break;
    }
    case WType::AnimImg:     // 겹친 프레임과 재생
        for (int k = 2; k >= 0; k--) {
            const float ox = (k - 1) * 5.f, oy = (1 - k) * 4.f;
            dl->AddRectFilled(P(ox - 15, oy - 10), P(ox + 15, oy + 10), hole, 1.5f * u);
            dl->AddRect(P(ox - 15, oy - 10), P(ox + 15, oy + 10), k ? soft : line, 1.5f * u, th);
        }
        tri(-9, -1, -9, 9, 0, 4, line);
        break;
    case WType::ButtonMatrix:   // 3×3 단추, 가운데가 체크됨
        for (int k = 0; k < 9; k++) {
            const float ox = (k % 3 - 1) * 14.5f, oy = (k / 3 - 1) * 9.5f;
            box(ox - 6.3f, oy - 3.8f, ox + 6.3f, oy + 3.8f, 2, k == 4 ? soft : 0);
        }
        break;
    case WType::Calendar:    // 머리 띠, 고리, 날짜 점
        box(-20, -12, 20, 14, 2.5f);
        fill(-20, -12, 20, -5, tone, 2.5f, ImDrawFlags_RoundTop);
        ln(-20, -5, 20, -5, line);
        ln(-10, -15, -10, -10, line, 1.3f);
        ln(10, -15, 10, -10, line, 1.3f);
        for (int k = 0; k < 15; k++) {
            const float x = -14 + (k % 5) * 7.f, y = -0.5f + (k / 5) * 5.f;
            if (k == 7) dot(x, y, 2.6f, line);
            else dot(x, y, 1.3f, soft);
        }
        break;
    case WType::Canvas:      // 판 위의 붓질
        box(-20, -14, 20, 14);
        dl->AddBezierCubic(P(-14, 10), P(-4, 0), P(6, 12), P(14, 4), faint, th);
        dl->AddBezierCubic(P(-14, 6), P(-6, -12), P(4, 14), P(14, -6), line, th * 1.3f);
        dot(-14, 6, 2, line);
        dot(14, -6, 2, line);
        break;
    case WType::ImageButton: // 그림이 든 단추
        fill(-21, -7, 21, 13, tone, 6);
        box(-21, -10, 21, 10, 6);
        tri(-15, 6, -9, -3, -3, 6, soft);
        dot(-3.5f, -4, 1.9f, soft);
        ln(3, 0, 14, 0, line, 1.2f);
        break;
    case WType::Line: {      // 꺾은선과 꼭짓점
        const float xs[] = {-20, -7, 5, 20}, ys[] = {8, -8, 5, -10};
        for (int k = 0; k + 1 < 4; k++) ln(xs[k], ys[k], xs[k + 1], ys[k + 1], line, 1.2f);
        for (int k = 0; k < 4; k++) ring(xs[k], ys[k], 2.6f, hole);
        break;
    }
    case WType::List:        // 아이콘과 글줄 세 줄
        box(-19, -15, 19, 15, 2.5f);
        for (int k = 0; k < 3; k++) {
            const float y = -9.5f + k * 9.5f;
            fill(-15, y - 2.5f, -10, y + 2.5f, soft, 1);
            ln(-6, y, 13, y, k == 0 ? line : soft);
            if (k) ln(-19, y - 4.75f, 19, y - 4.75f, tone);
        }
        break;
    case WType::Menu:        // 머리(뒤로)와 들어가는 줄
        box(-21, -15, 21, 15, 2.5f);
        fill(-21, -15, 21, -8, tone, 2.5f, ImDrawFlags_RoundTop);
        ln(-21, -8, 21, -8, line);
        ln(-15, -13.5f, -17.5f, -11.5f, line);
        ln(-17.5f, -11.5f, -15, -9.5f, line);
        ln(-11, -11.5f, 2, -11.5f, line);
        for (int k = 0; k < 3; k++) {
            const float y = -2.5f + k * 6.5f;
            ln(-16, y, 5, y, soft);
            ln(13, y - 2, 15.5f, y, line);
            ln(15.5f, y, 13, y + 2, line);
        }
        break;
    case WType::Msgbox:      // 제목, 글, 단추 둘
        box(-21, -14, 21, 14, 3);
        ln(-15, -8, 0, -8, line, 1.3f);
        ln(13, -10, 17, -6, soft);
        ln(17, -10, 13, -6, soft);
        ln(-15, -2, 14, -2, soft);
        box(-4, 4, 6, 10, 2);
        box(8, 4, 18, 10, 2, soft);
        break;
    case WType::Span: {      // 크기가 다른 글자
        const float w1 = textW(F.med, 15, "A"), w2 = textW(F.med, 24, "a");
        textAt(dl, F.med, 15, c + ImVec2(-(w1 + w2) * 0.5f, -px(4)), soft, "A");
        textAt(dl, F.med, 24, c + ImVec2(-(w1 + w2) * 0.5f + w1, -px(16)), line, "a");
        dl->AddLine(c + ImVec2(-(w1 + w2) * 0.5f, px(12)), c + ImVec2((w1 + w2) * 0.5f, px(12)), soft, th);
        break;
    }
    case WType::Spinbox:     // 숫자 칸과 올림·내림
        box(-22, -9, 8, 9, 2.5f);
        textAt(dl, F.mono, 12, P(-18, 0) - ImVec2(0, px(8)), line, "042");
        box(10, -9, 22, -0.7f, 2);
        box(10, 0.7f, 22, 9, 2);
        tri(13, -3.3f, 19, -3.3f, 16, -6.6f, line);
        tri(13, 3.3f, 19, 3.3f, 16, 6.6f, line);
        break;
    case WType::Table:       // 머리 줄이 있는 격자
        box(-21, -13, 21, 13, 2);
        fill(-21, -13, 21, -6, tone, 2, ImDrawFlags_RoundTop);
        ln(-21, -6, 21, -6, line);
        ln(-21, 0.5f, 21, 0.5f, soft);
        ln(-21, 7, 21, 7, soft);
        ln(-7, -13, -7, 13, soft);
        ln(7, -13, 7, 13, soft);
        break;
    case WType::Tileview:    // 지금 장과 옆 장, 넘기는 화살표
        dl->AddRect(P(6, -11), P(23, 9), soft, 2 * u, th);
        box(-21, -13, 3, 11, 2);
        ln(-14, -1, -4, -1, line);
        ln(-7.5f, -4, -4, -1, line);
        ln(-7.5f, 2, -4, -1, line);
        break;
    case WType::Win:         // 머리 띠, 닫기, 내용
        box(-21, -14, 21, 14, 2.5f);
        fill(-21, -14, 21, -6, tone, 2.5f, ImDrawFlags_RoundTop);
        ln(-21, -6, 21, -6, line);
        ln(-16, -10, -4, -10, line);
        ln(13.5f, -12, 17.5f, -8, line);
        ln(17.5f, -12, 13.5f, -8, line);
        ln(-15, 0, 8, 0, soft);
        ln(-15, 6, -1, 6, soft);
        break;
    default: break;
    }
}

// 위젯이 무엇에 쓰이는지 한 줄로(LVGL이 처음인 사람용). 풍선 도움말의 첫 줄
static const char* paletteHint(WType t) {
    switch (t) {
    case WType::Container: return "다른 위젯을 담는 상자. 카드나 영역을 나누고, Flex·Grid로 안을 자동 배치합니다";
    case WType::Label: return "글자 한 줄 또는 여러 줄. 제목, 값, 설명에 씁니다";
    case WType::Button: return "누르는 버튼. 이벤트에서 누를 때 할 일을 정합니다";
    case WType::Switch: return "켜고 끄는 스위치";
    case WType::Checkbox: return "글자가 붙은 체크 상자";
    case WType::Slider: return "손잡이를 끌어 값을 정하는 막대";
    case WType::Bar: return "진행률이나 수위처럼 값을 보여 주기만 하는 막대";
    case WType::Arc: return "둥근 호. 돌려서 값을 정하거나 게이지로 씁니다";
    case WType::Dropdown: return "누르면 목록이 펼쳐지고 하나를 고르는 칸";
    case WType::Roller: return "위아래로 굴려서 하나를 고르는 목록";
    case WType::Textarea: return "글자를 입력받는 칸. 키보드 위젯과 함께 씁니다";
    case WType::Led: return "켜짐·꺼짐을 보여 주는 표시등";
    case WType::Spinner: return "기다리는 동안 도는 원";
    case WType::Image: return "이미지(PNG·JPG·BMP·GIF). 파일을 창에 드래그해도 됩니다";
    case WType::Modal: return "화면을 어둡게 덮고 가운데에 띄우는 창";
    case WType::Tabview: return "탭을 눌러 페이지를 바꾸는 화면";
    case WType::Keyboard: return "화면 키보드. 텍스트 영역에 글자를 넣습니다";
    case WType::Qrcode: return "글자나 주소를 담은 QR 코드";
    case WType::Scale: return "눈금과 바늘이 있는 계기판";
    case WType::Chart: return "값을 선이나 막대로 그리는 그래프";
    case WType::AnimImg: return "이미지 여러 장을 차례로 보여 주는 애니메이션";
    case WType::ButtonMatrix: return "버튼 여러 개를 격자로 한 번에(숫자판, 메뉴)";
    case WType::Calendar: return "날짜를 고르는 달력";
    case WType::Canvas: return "코드로 직접 그리는 빈 그림판";
    case WType::ImageButton: return "이미지로 된 버튼. 눌렸을 때 이미지를 따로 정합니다";
    case WType::Line: return "점을 이은 선";
    case WType::List: return "아이콘과 글자가 있는 세로 목록";
    case WType::Menu: return "항목을 누르면 다음 페이지로 들어가는 설정 메뉴";
    case WType::Msgbox: return "제목·글·버튼이 있는 알림 창";
    case WType::Span: return "한 줄 안에서 색과 크기가 다른 글자(큰 숫자 + 작은 단위)";
    case WType::Spinbox: return "버튼으로 올리고 내리는 숫자 칸";
    case WType::Table: return "행과 열로 된 표";
    case WType::Tileview: return "손가락으로 밀어 넘기는 여러 장의 화면";
    case WType::Win: return "제목 줄과 닫기 버튼이 있는 창";
    default: return "";
    }
}

// 위젯 묶음: 쓰임새로 나눈다(SquareLine Studio의 Basic · Controller · Visualiser · Screen과 같은 갈래).
// 묶음마다 세 줄(아홉 칸)을 넘지 않게 해서, 탭을 바꿔도 판 크기와 그 아래 부품표가 움직이지 않는다
struct PalGroup { const char* name; const char* tip; std::vector<WType> types; };
static const std::vector<PalGroup>& palGroups() {
    static std::vector<PalGroup> gs;
    if (!gs.empty()) return gs;
    gs = {
        {"기본", "글자·버튼·이미지처럼 어느 화면에나 쓰는 위젯",
         {WType::Container, WType::Label, WType::Button, WType::Image, WType::ImageButton, WType::AnimImg, WType::Span, WType::Line, WType::Canvas}},
        {"입력", "눌러서 고르거나 값을 정하는 위젯",
         {WType::Switch, WType::Checkbox, WType::Slider, WType::Dropdown, WType::Roller, WType::Textarea, WType::Keyboard, WType::Spinbox, WType::ButtonMatrix}},
        {"표시", "값과 상태를 보여 주는 위젯",
         {WType::Bar, WType::Arc, WType::Led, WType::Spinner, WType::Scale, WType::Chart, WType::Table, WType::Qrcode, WType::Calendar}},
        {"화면", "페이지를 나누거나 화면 위에 띄우는 위젯", {WType::Tabview, WType::Tileview, WType::Menu, WType::List, WType::Win, WType::Modal, WType::Msgbox}},
    };
    for (int k = 0; k < (int)WType::Count; k++) {   // 새 형식을 더하고 묶음을 잊어도 목록에서 빠지지 않게
        if (!inPalette((WType)k)) continue;
        bool have = false;
        for (auto& pg : gs) for (WType t : pg.types) have = have || t == (WType)k;
        if (!have) gs.back().types.push_back((WType)k);
    }
    return gs;
}

void drawLeft(ImVec2 p, ImVec2 sz) {
    ImGui::SetCursorScreenPos(p);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    ImGui::BeginChild("##left", sz, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    Screen& s = curScreen();

    if (!sectionHeader("01", "위젯", g.armed >= 0 ? "그리기 도구 · Esc" : "드래그 앤 드롭")) gap(10);
    else {
        // 자 판 하나에 묶음 탭과 그 묶음의 위젯. 탭 줄은 판 위쪽의 조금 어두운 띠이고, 고른 탭은 판 몸통과 이어진다
        const std::vector<PalGroup>& groups = palGroups();
        const int ng = (int)groups.size();
        static int open = 0;
        const ImVec2 pp = ImGui::GetCursorScreenPos();
        const float W = ImGui::GetContentRegionAvail().x;
        // 칸 수는 패널 폭을 따른다(칸 하나에 아이콘과 이름이 들어갈 만큼). 좁으면 두 칸, 넓으면 네 칸
        const int cols = std::clamp((int)((W - px(20)) / px(66)), 2, 4);
        // 숨 쉴 자리: 탭 줄 아래와 판 아래를 넉넉히, 아이콘과 이름 사이를 띄우고 줄 사이도 넓힌다
        const float pad = px(10), padTop = px(14), padBot = px(18), cellH = px(70), tabH = px(30), rnd = px(3);
        int rows = 1;
        for (auto& pg : groups) rows = std::max(rows, ((int)pg.types.size() + cols - 1) / cols);
        const float cw = (W - pad * 2) / cols;
        const float H = tabH + padTop + rows * cellH + padBot;
        const float tw = W / ng;
        dl->AddRectFilled(pp, pp + ImVec2(W, H), col::plate, rnd);
        dl->AddRectFilled(pp, pp + ImVec2(W, tabH), col::press, rnd, ImDrawFlags_RoundTop);
        for (int gi = 0; gi < ng; gi++) {
            const PalGroup& pg = groups[gi];
            const ImVec2 a(floorf(pp.x + gi * tw), pp.y), b(gi == ng - 1 ? pp.x + W : floorf(pp.x + (gi + 1) * tw), pp.y + tabH);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(gi);
            if (ImGui::InvisibleButton("##grp", b - a)) open = gi;
            const bool ghv = ImGui::IsItemHovered();
            ImGui::PopID();
            tooltip(pg.tip);
            const bool on = open == gi;
            if (on) dl->AddRectFilled(a, b, col::plate, rnd, gi == 0 ? ImDrawFlags_RoundTopLeft : gi == ng - 1 ? ImDrawFlags_RoundTopRight : ImDrawFlags_RoundNone);
            else if (ghv) { dl->AddRectFilled(a, b, alpha(col::plate, 0.55f)); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
            const float nw = textW(F.med, 14, pg.name);
            textAt(dl, F.med, 14, ImVec2(a.x + (b.x - a.x - nw) * 0.5f, a.y + px(6)), on ? col::ink : ghv ? col::ink : col::ink3, pg.name);
            bool armedHere = false;
            for (WType t : pg.types) armedHere = armedHere || g.armed == (int)t;
            if (armedHere && !on) dl->AddCircleFilled(ImVec2(a.x + (b.x - a.x + nw) * 0.5f + px(6), a.y + px(9)), px(2.2f), col::red);   // 고른 그리기 도구가 이 묶음에 있다
            // 띠 아래 선: 고른 탭 밑은 비워서 몸통과 잇고, 고른 탭 양옆에 세로선
            if (!on) hline(dl, a.x, b.x, b.y - 1, col::hair2);
            else {
                if (gi > 0) vline(dl, a.x, a.y + 1, b.y, col::hair2);
                if (gi < ng - 1) vline(dl, b.x - 1, a.y + 1, b.y, col::hair2);
            }
        }
        dl->AddRect(pp, pp + ImVec2(W, H), col::hair2, rnd);
        const PalGroup& pg = groups[std::clamp(open, 0, ng - 1)];
        const int n = (int)pg.types.size();
        const ImVec2 gp = pp + ImVec2(0, tabH);   // 몸통
        auto cellAt = [&](int i) { return gp + ImVec2(pad + (i % cols) * cw, padTop + (i / cols) * cellH); };
        if (n < rows * cols) {   // 남는 칸에 각인
            ImVec2 e = cellAt(rows * cols - 1);
            float w1 = textW(F.mono, 11, "LVGL v9"), w2 = textW(F.ui, 14, "위젯 세트");
            dl->AddCircle(e + ImVec2(cw * 0.5f, px(16)), px(4), col::hair2, 16);
            textAt(dl, F.mono, 11, e + ImVec2((cw - w1) * 0.5f, px(27)), col::ink3, "LVGL v9");
            textAt(dl, F.ui, 14, e + ImVec2((cw - w2) * 0.5f, px(44)), col::ink3, "위젯 세트");
        }
        for (int k = 0; k * px(4) < W - px(12); k++) {   // 자 눈금: 판 아래 가장자리
            float x = pp.x + px(6) + k * px(4), tl = k % 10 == 0 ? px(7) : k % 5 == 0 ? px(5) : px(3);
            vline(dl, x, pp.y + H - 1 - tl, pp.y + H - 1, alpha(col::ink3, k % 5 == 0 ? 0.75f : 0.45f));
        }
        for (int i = 0; i < n; i++) {
            const WType t = pg.types[i];
            const int ty = (int)t;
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
            if (hv) {   // 올린 칸을 밝혀서 누를 수 있음을 알린다
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                dl->AddRectFilled(a + ImVec2(px(2), px(0)), a + ImVec2(cw - px(2), cellH - px(6)), alpha(col::sheet, 0.75f), px(3));
            }
            if (armed) dl->AddRect(a + ImVec2(px(2), px(0)), a + ImVec2(cw - px(2), cellH - px(6)), col::red, px(3));   // 고른 그리기 도구
            ImU32 line = armed ? col::red : hv ? col::ink : col::ink2;
            ImU32 hole = armed ? IM_COL32(0xF8, 0xEC, 0xE6, 255) : col::sheet;
            const bool twoLines = textW(F.ui, 12, ti.ko) > cw - px(4) && strchr(ti.ko, ' ');   // 긴 이름은 그림을 조금 올리고 두 줄로
            drawCutout(dl, t, a + ImVec2(cw * 0.5f, px(twoLines ? 20 : 23)), line, hole);
            const ImU32 lc = armed ? col::red : hv ? col::ink : col::ink2;
            const std::string ko = ti.ko;
            const size_t sp = ko.rfind(' ');
            if (textW(F.ui, 14, ti.ko) <= cw - px(6)) {
                textAt(dl, F.ui, 14, a + ImVec2((cw - textW(F.ui, 14, ti.ko)) * 0.5f, px(45)), lc, ti.ko);
            } else if (textW(F.ui, 12, ti.ko) <= cw - px(4) || sp == std::string::npos) {   // 긴 이름은 작게, 그래도 길면 줄여서
                const std::string lab = ellipsize(F.ui, 12, ko, cw - px(4));
                textAt(dl, F.ui, 12, a + ImVec2((cw - textW(F.ui, 12, lab.c_str())) * 0.5f, px(46)), lc, lab.c_str());
            } else {   // 그래도 길면 띄어쓰기에서 두 줄로
                const std::string l1 = ko.substr(0, sp), l2 = ko.substr(sp + 1);
                textAt(dl, F.ui, 12, a + ImVec2((cw - textW(F.ui, 12, l1.c_str())) * 0.5f, px(40)), lc, l1.c_str());
                textAt(dl, F.ui, 12, a + ImVec2((cw - textW(F.ui, 12, l2.c_str())) * 0.5f, px(52)), lc, l2.c_str());
            }
            if (hv && g.drag == Drag::None) {
                char tip[400];
                snprintf(tip, sizeof tip, "%s — %s\n%s · 드래그하거나 클릭한 뒤 시트에 그리기", ti.ko, paletteHint(t), ti.creator);
                tooltip(tip);
            }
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
        // 접고 펴기: 자식이 있는 위젯은 이름 앞 세모로 접는다(파일 트리처럼). 접힌 것은 g.bomFolded에
        std::vector<int> kids(s.widgets.size(), 0);   // 안에 든 위젯 수(자손 모두)
        for (int i = (int)s.widgets.size() - 1; i >= 0; i--)
            for (int j = 0; j < i; j++) if (s.widgets[j].id == s.widgets[i].parent) { kids[j] += kids[i] + 1; break; }
        auto folded = [](int id) { return std::find(g.bomFolded.begin(), g.bomFolded.end(), id) != g.bomFolded.end(); };
        static int seenSel = 0;
        if (g.sel != seenSel) {   // 도면에서 고른 위젯이 접힌 곳 안에 있으면 그 줄이 보이게 편다
            seenSel = g.sel;
            const Widget* sw = findWidget(s, g.sel);
            for (int pid = sw ? sw->parent : 0; pid;) {
                g.bomFolded.erase(std::remove(g.bomFolded.begin(), g.bomFolded.end(), pid), g.bomFolded.end());
                const Widget* pw = findWidget(s, pid);
                pid = pw ? pw->parent : 0;
            }
        }
        int hideBelow = -1;   // 이 깊이보다 깊은 줄은 접혀서 그리지 않는다
        if (s.widgets.empty()) {
            pushFont(F.ui, 14);
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col::ink3));
            ImGui::TextWrapped("아직 위젯이 없습니다. 위 위젯 목록에서 시트로 드래그하세요.");
            ImGui::PopStyleColor();
            ImGui::PopFont();
        }
        for (int i = 0; i < (int)s.widgets.size(); i++) {
            Widget& w = s.widgets[i];
            int depth = widgetDepth(s, w.id);
            if (hideBelow >= 0 && depth > hideBelow) continue;
            const bool isFolded = kids[i] > 0 && folded(w.id);
            hideBelow = isFolded ? depth : -1;
            bool last = isLastSibling(s, i);
            ImVec2 rp = ImGui::GetCursorScreenPos();
            const float chevX = rp.x + px(26) + depth * indent + (depth > 0 ? px(6) : 0.f);   // 세모 자리(자식이 있을 때만)
            const bool overChev = kids[i] > 0 && ImGui::GetIO().MousePos.x >= chevX - px(3) && ImGui::GetIO().MousePos.x < chevX + px(13);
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
                if (overChev) {   // 세모: 접고 펴기(고르지는 않는다)
                    if (isFolded) g.bomFolded.erase(std::remove(g.bomFolded.begin(), g.bomFolded.end(), w.id), g.bomFolded.end());
                    else g.bomFolded.push_back(w.id);
                }
                else if (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift) toggleSelected(w.id);
                else setSelection({w.id});
            }
            if (rowHv && overChev) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); tooltip(isFolded ? "펴기" : "접기 · 안에 든 위젯 줄을 감춥니다"); }
            if (rowHv && !overChev && ImGui::IsMouseDoubleClicked(0)) { g.renameId = w.id; g.renameBuf = w.name; }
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
            if (kids[i] > 0) {   // 펼침 ▾ / 접힘 ▸, 이름은 그 뒤에
                const ImVec2 c(nx + px(5), rp.y + rowH * 0.5f);
                const ImU32 cc = rowHv && overChev ? col::red : on ? col::red : col::ink2;
                const float ta = px(3.5f), tb = px(2.f);
                if (!isFolded) bl->AddTriangleFilled(c + ImVec2(-ta, -tb), c + ImVec2(ta, -tb), c + ImVec2(0, ta - tb + px(1)), cc);
                else bl->AddTriangleFilled(c + ImVec2(-tb, -ta), c + ImVec2(-tb, ta), c + ImVec2(ta - tb + px(1), 0), cc);
                nx += px(14);
            }
            bool err = false;
            for (auto& is : g.issues) if (is.widget == w.id && is.error) err = true;
            if (isFolded && !err)   // 접힌 안쪽의 오류도 놓치지 않게 접힌 줄에 알린다
                for (int j = i + 1; j < (int)s.widgets.size() && widgetDepth(s, s.widgets[j].id) > depth; j++)
                    for (auto& is : g.issues) if (is.widget == s.widgets[j].id && is.error) err = true;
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
                if (isFolded) {   // 접힌 줄: 안에 감춘 위젯 수
                    char kc[16];
                    snprintf(kc, sizeof kc, "+%d", kids[i]);
                    textAt(bl, F.mono, 11, ImVec2(nx + textW(on ? F.med : F.ui, 15, nm.c_str()) + px(7), rp.y + px(7)), col::ink3, kc);
                }
                if (w.hidden) {
                    float tw = textW(F.ui, 15, nm.c_str());
                    bl->AddLine(ImVec2(nx, rp.y + rowH * 0.5f + px(1)), ImVec2(nx + tw, rp.y + rowH * 0.5f + px(1)), col::ink3);
                }
                if (err) bl->AddCircleFilled(ImVec2(nx - px(kids[i] > 0 ? 19 : 5), rp.y + rowH * 0.5f), px(2.2f), col::red);
            }
            // 오른쪽: 형식 약어, 호버 시 숨김 토글
            if (hv && g.renameId != w.id) {
                const char* lab = w.hidden ? "표시" : "숨기기";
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
                    commit(w.name + (w.locked ? " 잠금" : " 잠금 해제"));
                }
                const bool lh = ImGui::IsItemHovered();
                lockIcon(bl, la + ImVec2(px(10), (rowH - px(6)) * 0.5f), px(12), lh ? col::red : w.locked ? col::ink : col::ink3, w.locked);
                tooltip(w.locked ? "잠금 해제" : "잠금 · 도면에서 드래그로 이동되지 않게", "L");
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
                commit(n + (pendingMode == 2 ? " 안으로 이동" : " 순서 변경"));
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
