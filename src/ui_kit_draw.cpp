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
