// UI 키트: 제도 도구(선, 점선, 치수선, 개정 구름, 도장)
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

static const float IM_PI_F = 3.14159265f;

// ───────────────────────── 선 ─────────────────────────
void hline(ImDrawList* dl, float x0, float x1, float y, ImU32 c, float th) {
    y = floorf(y) + 0.5f;
    dl->AddLine(ImVec2(x0, y), ImVec2(x1, y), c, th);
}
void vline(ImDrawList* dl, float x, float y0, float y1, ImU32 c, float th) {
    x = floorf(x) + 0.5f;
    dl->AddLine(ImVec2(x, y0), ImVec2(x, y1), c, th);
}
void dashLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float dash, float gap, float th) {
    ImVec2 d = b - a;
    float len = sqrtf(d.x * d.x + d.y * d.y);
    if (len < 0.5f) return;
    ImVec2 u = d / len;
    if (fabsf(d.x) < 0.01f) a.x = b.x = floorf(a.x) + 0.5f;
    if (fabsf(d.y) < 0.01f) a.y = b.y = floorf(a.y) + 0.5f;
    for (float t = 0; t < len; t += dash + gap) dl->AddLine(a + u * t, a + u * ImMin(t + dash, len), c, th);
}
void dashRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float dash, float gap) {
    b -= ImVec2(1, 1);
    dashLine(dl, a, ImVec2(b.x, a.y), c, dash, gap);
    dashLine(dl, ImVec2(b.x, a.y), b, c, dash, gap);
    dashLine(dl, b, ImVec2(a.x, b.y), c, dash, gap);
    dashLine(dl, ImVec2(a.x, b.y), a, c, dash, gap);
}

void arrowHead(ImDrawList* dl, ImVec2 tip, ImVec2 dir, ImU32 c) {
    // 제도용 가는 화살촉 (길이 : 폭 = 3 : 1)
    const float L = px(7.f), W = px(1.25f);
    ImVec2 n(-dir.y, dir.x);
    ImVec2 base = tip - dir * L;
    dl->AddTriangleFilled(tip, base + n * W, base - n * W, c);
}

// 가로 치수선: x1..x2 사이, y 높이에. 보조선은 extFrom(물체 가장자리)에서 시작
static void dimHalo(ImDrawList* dl, ImVec2 center, float w, float h, float a) {
    dl->AddRectFilled(center - ImVec2(w * 0.5f + px(2), h * 0.5f - px(2)), center + ImVec2(w * 0.5f + px(2), h * 0.5f - px(2)),
                      alpha(col::sheet, 0.97f * a));
}
void dimH(ImDrawList* dl, float x1, float x2, float y, float extFrom, const char* txt, ImU32 c, float t) {
    t = easeOut(t);
    x1 = floorf(x1); x2 = floorf(x2); y = floorf(y) + 0.5f; extFrom = floorf(extFrom);
    const float gapObj = px(3), over = px(4);
    const float dirY = (y < extFrom) ? -1.f : 1.f;
    ImU32 cl = alpha(c, 0.85f);
    // 보조선
    dl->AddLine(ImVec2(x1 + 0.5f, extFrom + dirY * gapObj), ImVec2(x1 + 0.5f, y + dirY * over * t), cl);
    dl->AddLine(ImVec2(x2 - 0.5f, extFrom + dirY * gapObj), ImVec2(x2 - 0.5f, y + dirY * over * t), cl);
    const float mid = (x1 + x2) * 0.5f;
    const float half = (x2 - x1) * 0.5f * t;
    const float tw = textW(F.mono, 12, txt);
    const float th = textH(F.mono, 12);
    const bool roomy = (x2 - x1) > tw + px(26);
    if (roomy) {
        float gl = mid - tw * 0.5f - px(4), gr = mid + tw * 0.5f + px(4);
        float l = mid - half, r = mid + half;
        if (l < gl) dl->AddLine(ImVec2(l, y), ImVec2(ImMin(gl, mid), y), c);
        if (r > gr) dl->AddLine(ImVec2(ImMax(gr, mid), y), ImVec2(r, y), c);
        if (t > 0.92f) {
            arrowHead(dl, ImVec2(x1 + 0.5f, y), ImVec2(-1, 0), c);
            arrowHead(dl, ImVec2(x2 - 0.5f, y), ImVec2(1, 0), c);
        }
        dimHalo(dl, ImVec2(mid, y), tw, th, ImClamp((t - 0.35f) / 0.65f, 0.f, 1.f));
        textAt(dl, F.mono, 12, ImVec2(mid - tw * 0.5f, y - th * 0.5f), alpha(c, ImClamp((t - 0.35f) / 0.65f, 0.f, 1.f)), txt);
    } else {
        // 좁으면 화살촉은 바깥, 글자는 선 위
        dl->AddLine(ImVec2(mid - half, y), ImVec2(mid + half, y), c);
        if (t > 0.92f) {
            dl->AddLine(ImVec2(x1 - px(10), y), ImVec2(x1, y), c);
            dl->AddLine(ImVec2(x2, y), ImVec2(x2 + px(10), y), c);
            arrowHead(dl, ImVec2(x1 + 0.5f, y), ImVec2(1, 0), c);
            arrowHead(dl, ImVec2(x2 - 0.5f, y), ImVec2(-1, 0), c);
        }
        float ty = dirY < 0 ? y - th - px(2) : y + px(2);
        dimHalo(dl, ImVec2(mid, ty + th * 0.5f), tw, th, t);
        textAt(dl, F.mono, 12, ImVec2(mid - tw * 0.5f, ty), alpha(c, ImClamp((t - 0.35f) / 0.65f, 0.f, 1.f)), txt);
    }
}

// 세로 치수선: 글자는 아래에서 위로 읽게 회전
void dimV(ImDrawList* dl, float y1, float y2, float x, float extFrom, const char* txt, ImU32 c, float t) {
    t = easeOut(t);
    y1 = floorf(y1); y2 = floorf(y2); x = floorf(x) + 0.5f; extFrom = floorf(extFrom);
    const float gapObj = px(3), over = px(4);
    const float dirX = (x < extFrom) ? -1.f : 1.f;
    ImU32 cl = alpha(c, 0.85f);
    dl->AddLine(ImVec2(extFrom + dirX * gapObj, y1 + 0.5f), ImVec2(x + dirX * over * t, y1 + 0.5f), cl);
    dl->AddLine(ImVec2(extFrom + dirX * gapObj, y2 - 0.5f), ImVec2(x + dirX * over * t, y2 - 0.5f), cl);
    const float mid = (y1 + y2) * 0.5f;
    const float half = (y2 - y1) * 0.5f * t;
    const float tw = textW(F.mono, 12, txt);
    const float th = textH(F.mono, 12);
    const bool roomy = (y2 - y1) > tw + px(26);
    ImU32 tc = alpha(c, ImClamp((t - 0.35f) / 0.65f, 0.f, 1.f));
    if (roomy) {
        float gt = mid - tw * 0.5f - px(4), gb = mid + tw * 0.5f + px(4);
        float tp = mid - half, bt = mid + half;
        if (tp < gt) dl->AddLine(ImVec2(x, tp), ImVec2(x, ImMin(gt, mid)), c);
        if (bt > gb) dl->AddLine(ImVec2(x, ImMax(gb, mid)), ImVec2(x, bt), c);
        if (t > 0.92f) {
            arrowHead(dl, ImVec2(x, y1 + 0.5f), ImVec2(0, -1), c);
            arrowHead(dl, ImVec2(x, y2 - 0.5f), ImVec2(0, 1), c);
        }
        dimHalo(dl, ImVec2(x, mid), th, tw + px(4), ImClamp((t - 0.35f) / 0.65f, 0.f, 1.f));
        textRot(dl, F.mono, 12, ImVec2(x, mid), tc, txt, -IM_PI_F * 0.5f);
    } else {
        dl->AddLine(ImVec2(x, mid - half), ImVec2(x, mid + half), c);
        if (t > 0.92f) {
            dl->AddLine(ImVec2(x, y1 - px(10)), ImVec2(x, y1), c);
            dl->AddLine(ImVec2(x, y2), ImVec2(x, y2 + px(10)), c);
            arrowHead(dl, ImVec2(x, y1 + 0.5f), ImVec2(0, 1), c);
            arrowHead(dl, ImVec2(x, y2 - 0.5f), ImVec2(0, -1), c);
        }
        float tx = dirX < 0 ? x - th * 0.5f - px(3) : x + th * 0.5f + px(3);
        textRot(dl, F.mono, 12, ImVec2(tx, mid), tc, txt, -IM_PI_F * 0.5f);
    }
}

// 개정 구름: 도면에서 문제/변경 부위를 표시하는 물결 테두리
void revisionCloud(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float r, float th) {
    a -= ImVec2(r, r);
    b += ImVec2(r, r);
    auto side = [&](ImVec2 from, ImVec2 to, float a0) {
        ImVec2 d = to - from;
        float len = sqrtf(d.x * d.x + d.y * d.y);
        int n = ImMax(1, (int)(len / (r * 2.f)));
        float step = len / n;
        ImVec2 u = d / len;
        for (int i = 0; i < n; i++) {
            ImVec2 cen = from + u * (step * (i + 0.5f));
            dl->PathArcTo(cen, step * 0.5f, a0, a0 + IM_PI_F, 10);
        }
    };
    side(a, ImVec2(b.x, a.y), IM_PI_F);                   // 위: 위로 볼록
    side(ImVec2(b.x, a.y), b, -IM_PI_F * 0.5f);           // 오른쪽
    side(b, ImVec2(a.x, b.y), 0.f);                       // 아래
    side(ImVec2(a.x, b.y), a, IM_PI_F * 0.5f);            // 왼쪽
    dl->PathStroke(c, th, ImDrawFlags_Closed);
}

// 도장: 이중 원 + 글자, 살짝 기울어짐
void stamp(ImDrawList* dl, ImVec2 cen, float r, const char* top, const char* bottom, float angle, float a) {
    ImU32 c = alpha(col::red, 0.9f * a);
    int start = dl->VtxBuffer.Size;
    dl->AddCircle(cen, r, c, 48, ImMax(1.f, r * 0.055f));
    dl->AddCircle(cen, r - ImMax(px(2.5f), r * 0.1f), c, 48, px(0.8f));
    const float u = r / g.S;
    if (bottom) {
        float fs = u * 0.46f;
        float tw = textW(F.med, fs, top, u * 0.06f);
        textAt(dl, F.med, fs, ImVec2(cen.x - tw * 0.5f, cen.y - r * 0.08f - textH(F.med, fs)), c, top, u * 0.06f);
        dl->AddLine(ImVec2(cen.x - r * 0.72f, cen.y), ImVec2(cen.x + r * 0.72f, cen.y), c, px(0.8f));
        float bs = u * 0.215f, bw = textW(F.mono, bs, bottom);
        textAt(dl, F.mono, bs, ImVec2(cen.x - bw * 0.5f, cen.y + r * 0.1f), c, bottom);
    } else {
        float fs = u * 0.92f;
        float tw = textW(F.med, fs, top);
        textAt(dl, F.med, fs, ImVec2(cen.x - tw * 0.5f + px(0.5f), cen.y - textH(F.med, fs) * 0.52f), c, top);
    }
    rotateVerts(dl, start, cen, angle);
}

// ───────────────────────── 작은 아이콘 ─────────────────────────
// 가는 선으로 그린 16px 안팎의 아이콘. 좌표는 가운데를 0,0으로 한 ±8
void uiIcon(ImDrawList* dl, int kind, ImVec2 c, ImU32 cc, float scale) {
    const float u = g.S * scale, th = ImMax(1.f, px(1.2f) * scale), PI = 3.14159265f;
    c = ImFloor(c) + ImVec2(0.5f, 0.5f);
    auto P = [&](float x, float y) { return c + ImVec2(x * u, y * u); };
    auto ln = [&](float x0, float y0, float x1, float y1) { dl->AddLine(P(x0, y0), P(x1, y1), cc, th); };
    auto box = [&](float x0, float y0, float x1, float y1, float r = 0) { dl->AddRect(P(x0, y0), P(x1, y1), cc, r * u, th); };
    switch (kind) {
    case UI_SIZE:      // 위치·크기: 치수선
        ln(-7, -5, -7, 5);
        ln(7, -5, 7, 5);
        ln(-4, 0, 4, 0);
        dl->AddTriangleFilled(P(-6.5f, 0), P(-3, -2.5f), P(-3, 2.5f), cc);
        dl->AddTriangleFilled(P(6.5f, 0), P(3, -2.5f), P(3, 2.5f), cc);
        break;
    case UI_SETTINGS: {   // 설정: 조절 막대 셋
        const float ys[3] = {-5, 0, 5}, ks[3] = {3, -3, 1};
        for (int k = 0; k < 3; k++) {
            ln(-7, ys[k], 7, ys[k]);
            dl->AddCircleFilled(P(ks[k], ys[k]), 2.2f * u, cc, 12);
        }
        break;
    }
    case UI_STYLE:     // 스타일: 반을 칠한 원
        dl->PathArcTo(c, 6.5f * u, -PI * 0.5f, PI * 0.5f, 16);
        dl->PathFillConvex(cc);
        dl->AddCircle(c, 6.5f * u, cc, 28, th);
        break;
    case UI_EVENT: {   // 이벤트: 번개
        const ImVec2 pts[6] = {P(1.5f, -8), P(-4.5f, 1), P(-0.5f, 1), P(-1.5f, 8), P(4.5f, -1.5f), P(0.5f, -1.5f)};
        dl->AddPolyline(pts, 6, cc, th, ImDrawFlags_Closed);
        break;
    }
    case UI_MOTION:    // 애니메이션: 지나간 자국과 원
        dl->AddCircle(P(3.5f, 0), 4 * u, cc, 20, th);
        ln(-8, -4, -3, -4);
        ln(-9, 0, -3.5f, 0);
        ln(-8, 4, -3, 4);
        break;
    case UI_ADVANCED: {   // 고급: 깃발
        ln(-5, -8, -5, 8);
        const ImVec2 pts[5] = {P(-5, -7), P(6, -7), P(3, -3.5f), P(6, 0), P(-5, 0)};
        dl->AddPolyline(pts, 5, cc, th);
        break;
    }
    case UI_WIDGETS:   // 위젯: 네모, 동그라미, 알약
        box(-7, -7, -1, -1, 1);
        dl->AddCircle(P(4, -4), 3 * u, cc, 16, th);
        box(-7, 2, 7, 7, 2.5f);
        break;
    case UI_TREE:      // 부품표: 가지가 달린 트리
        ln(-7, -6, 2, -6);
        ln(-5, -6, -5, 5);
        ln(-5, -0.5f, -2, -0.5f);
        ln(-5, 5, -2, 5);
        ln(0, -0.5f, 7, -0.5f);
        ln(0, 5, 7, 5);
        break;
    case UI_SHEET:     // 시트: 화면 한 장
        box(-7, -5.5f, 7, 5.5f, 1);
        ln(-4, -1.5f, 2, -1.5f);
        ln(-4, 1.5f, 0, 1.5f);
        break;
    case UI_DOC:       // 도면: 표제란이 있는 종이
        box(-7, -7, 7, 7);
        ln(0, 2, 7, 2);
        ln(0, 2, 0, 7);
        break;
    case UI_VAR: {     // 변수: {x}
        const float w = textW(F.mono, 11 * scale, "{x}");
        textAt(dl, F.mono, 11 * scale, ImVec2(c.x - w * 0.5f, c.y - 7.5f * u), cc, "{x}");
        break;
    }
    case UI_COLOR: {   // 색: 물방울
        const float a0 = -PI * 0.5f + 0.95f, a1 = PI * 1.5f - 0.95f;
        dl->PathLineTo(P(0, -7.5f));
        dl->PathArcTo(P(0, 2), 5 * u, a0, a1, 18);
        dl->PathStroke(cc, th, ImDrawFlags_Closed);
        break;
    }
    case UI_LANG:      // 언어: 지구
        dl->AddCircle(c, 7 * u, cc, 28, th);
        ln(-7, 0, 7, 0);
        dl->PathArcTo(P(-5.5f, 0), 9 * u, -0.89f, 0.89f, 12);
        dl->PathStroke(cc, th);
        dl->PathArcTo(P(5.5f, 0), 9 * u, PI - 0.89f, PI + 0.89f, 12);
        dl->PathStroke(cc, th);
        break;
    case UI_COMP:      // 컴포넌트: 마름모 넷
        compIcon(dl, c, px(15), cc);
        break;
    case UI_FONT: {    // 글꼴: Aa
        const float w = textW(F.med, 13, "Aa");
        textAt(dl, F.med, 13, ImVec2(c.x - w * 0.5f, c.y - px(9.5f)), cc, "Aa");
        break;
    }
    case UI_VIEW:      // 보기: 눈
        dl->PathArcTo(P(0, 6.5f), 10 * u, PI * 1.5f - 0.78f, PI * 1.5f + 0.78f, 14);
        dl->PathStroke(cc, th);
        dl->PathArcTo(P(0, -6.5f), 10 * u, PI * 0.5f - 0.78f, PI * 0.5f + 0.78f, 14);
        dl->PathStroke(cc, th);
        dl->AddCircleFilled(c, 2.3f * u, cc, 14);
        break;
    case UI_HAND: {    // 조작: 포인터
        const ImVec2 pts[7] = {P(-4, -7), P(-4, 5), P(-1, 2), P(1.5f, 7), P(3.5f, 6), P(1, 1), P(5, 1)};
        dl->AddPolyline(pts, 7, cc, th, ImDrawFlags_Closed);
        break;
    }
    case UI_LOG:       // 목록: 점과 줄 셋
        for (int k = -1; k <= 1; k++) {
            dl->AddCircleFilled(P(-6, k * 5.f), 1.3f * u, cc, 10);
            ln(-3, k * 5.f, 7, k * 5.f);
        }
        break;
    case UI_ALIGN:     // 정렬: 기준선과 막대 둘
        ln(-6.5f, -7, -6.5f, 7);
        box(-4, -5, 6, -1);
        box(-4, 2, 2, 6);
        break;
    case UI_FLOW:      // 로직: 이어진 두 노드
        box(-8, -7, -2, -2, 1);
        box(2, 2, 8, 7, 1);
        ln(-2, -4.5f, 0, -4.5f);
        ln(0, -4.5f, 0, 4.5f);
        ln(0, 4.5f, 2, 4.5f);
        break;
    case UI_TIMER:     // 타이머: 시계
        dl->AddCircle(c, 7 * u, cc, 28, th);
        ln(0, -4, 0, 0);
        ln(0, 0, 3, 2);
        break;
    case UI_BRANCH: {  // 조건: 마름모
        const ImVec2 pts[4] = {P(0, -7.5f), P(7.5f, 0), P(0, 7.5f), P(-7.5f, 0)};
        dl->AddPolyline(pts, 4, cc, th, ImDrawFlags_Closed);
        break;
    }
    case UI_SWITCH:    // 스위치: 세 갈래
        ln(-8, 0, -3, 0);
        ln(-3, 0, 1, -6);
        ln(1, -6, 8, -6);
        ln(-3, 0, 8, 0);
        ln(-3, 0, 1, 6);
        ln(1, 6, 8, 6);
        break;
    case UI_DELAY: {   // 지연: 모래시계
        const ImVec2 pts[6] = {P(-5, -7), P(5, -7), P(0, 0), P(5, 7), P(-5, 7), P(0, 0)};
        dl->AddPolyline(pts, 6, cc, th, ImDrawFlags_Closed);
        break;
    }
    case UI_LOOP:      // 반복: 도는 화살표
        dl->PathArcTo(c, 6 * u, 0.9f, 5.7f, 20);
        dl->PathStroke(cc, th);
        dl->AddTriangleFilled(P(6.5f, -6.5f), P(6.8f, -0.8f), P(1.8f, -3.2f), cc);
        break;
    case UI_COUNTER:   // 카운터: #
        ln(-2.5f, -7, -4.5f, 7);
        ln(4.5f, -7, 2.5f, 7);
        ln(-7, -3, 7, -3);
        ln(-7, 3, 7, 3);
        break;
    case UI_ACTION:    // 동작: 원 안의 재생
        dl->AddCircle(c, 7 * u, cc, 28, th);
        dl->AddTriangleFilled(P(-2.2f, -3.6f), P(-2.2f, 3.6f), P(3.8f, 0), cc);
        break;
    case UI_GOTO:      // 시트 이동: 시트로 들어가는 화살표
        box(1, -6.5f, 8, 6.5f, 1);
        ln(-8, 0, 4, 0);
        ln(1, -3, 4, 0);
        ln(1, 3, 4, 0);
        break;
    case UI_CALL: {    // 함수 호출: f()
        const float w = textW(F.mono, 11 * scale, "f()");
        textAt(dl, F.mono, 11 * scale, ImVec2(c.x - w * 0.5f, c.y - 7.5f * u), cc, "f()");
        break;
    }
    case UI_NOTE: {    // 주석: 귀가 접힌 쪽지
        const ImVec2 pts[5] = {P(-5.5f, -7), P(2, -7), P(6, -3), P(6, 7), P(-5.5f, 7)};
        dl->AddPolyline(pts, 5, cc, th, ImDrawFlags_Closed);
        ln(2, -7, 2, -3);
        ln(2, -3, 6, -3);
        break;
    }
    case UI_PLAY:
        dl->AddTriangleFilled(P(-4, -6), P(-4, 6), P(6, 0), cc);
        break;
    case UI_STOP:
        dl->AddRectFilled(P(-5, -5), P(5, 5), cc);
        break;
    default: break;
    }
}

int sectionIconFor(const char* title) {
    static const struct { const char* t; int icon; } k[] = {
        {"위젯", UI_WIDGETS}, {"부품표", UI_TREE}, {"위치·크기", UI_SIZE}, {"설정", UI_SETTINGS}, {"스타일", UI_STYLE}, {"이벤트", UI_EVENT},
        {"애니메이션", UI_MOTION}, {"고급", UI_ADVANCED}, {"시트", UI_SHEET}, {"도면", UI_DOC}, {"변수", UI_VAR}, {"공유 스타일", UI_STYLE},
        {"색", UI_COLOR}, {"언어", UI_LANG}, {"컴포넌트", UI_COMP}, {"글꼴", UI_FONT}, {"보기", UI_VIEW}, {"조작", UI_HAND},
        {"이벤트 로그", UI_LOG}, {"정렬", UI_ALIGN}, {"선택한 위젯", UI_LOG}, {"노드", UI_FLOW}};
    for (auto& e : k) if (!strcmp(e.t, title)) return e.icon;
    return -1;
}
