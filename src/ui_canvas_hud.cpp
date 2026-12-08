// 도면 캔버스: 자, 개정 이력표(오른쪽 위), 표제란(오른쪽 아래)
#include "ui_canvas_in.h"
#include "image.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace canvas {

void drawRulers(ImDrawList* dl) {
    const float RB = FR0.x - C0.x;
    ImVec2 m = ImGui::GetIO().MousePos;
    int minor = 1;
    for (int k : {1, 2, 4, 8, 16, 32, 64, 128})
        if (k * Z >= px(6)) { minor = k; break; }
    // 선택 범위 띠
    if (const Rect* r = g.sel ? rectOf(g.sel) : nullptr) {
        ImVec2 a = toScr((float)r->x1, (float)r->y1), b = toScr((float)r->x2 + 1, (float)r->y2 + 1);
        float x0 = std::max(a.x, FR0.x), x1 = std::min(b.x, FR1.x);
        if (x1 > x0) dl->AddRectFilled(ImVec2(x0, FR0.y - px(5)), ImVec2(x1, FR0.y), col::redWash);
        float y0 = std::max(a.y, FR0.y), y1 = std::min(b.y, FR1.y);
        if (y1 > y0) dl->AddRectFilled(ImVec2(FR0.x - px(5), y0), ImVec2(FR0.x, y1), col::redWash);
    }
    // 위 자
    float d0 = floorf(toDev(FR0).x / minor) * minor, d1 = toDev(FR1).x;
    for (float v = d0; v <= d1; v += minor) {
        float sx = floorf(O.x + v * Z) + 0.5f;
        if (sx < FR0.x || sx > FR1.x) continue;
        int k = (int)lroundf(v / minor);
        float len = (k % 8 == 0) ? px(9) : (k % 4 == 0) ? px(6) : px(3);
        vline(dl, sx, FR0.y - len, FR0.y - 1, k % 8 == 0 ? col::ink2 : col::hair2);
        if (k % 8 == 0) {
            char b[16];
            snprintf(b, sizeof b, "%d", (int)v);
            if (sx + px(3) + textW(F.mono, 11, b) < FR1.x) textAt(dl, F.mono, 11, ImVec2(sx + px(3), C0.y + px(1)), col::ink3, b);
        }
    }
    // 왼쪽 자 (숫자는 세워서)
    d0 = floorf(toDev(FR0).y / minor) * minor;
    d1 = toDev(FR1).y;
    for (float v = d0; v <= d1; v += minor) {
        float sy = floorf(O.y + v * Z) + 0.5f;
        if (sy < FR0.y || sy > FR1.y) continue;
        int k = (int)lroundf(v / minor);
        float len = (k % 8 == 0) ? px(9) : (k % 4 == 0) ? px(6) : px(3);
        hline(dl, FR0.x - len, FR0.x - 1, sy, k % 8 == 0 ? col::ink2 : col::hair2);
        if (k % 8 == 0) {
            char b[16];
            snprintf(b, sizeof b, "%d", (int)v);
            float tw = textW(F.mono, 11, b);
            if (sy - px(3) - tw > FR0.y + px(2)) textRot(dl, F.mono, 11, ImVec2(C0.x + px(7), sy - px(3) - tw * 0.5f), col::ink3, b, -1.5707963f);
        }
    }
    // 커서 위치 표시
    if (m.x > FR0.x && m.x < FR1.x && m.y > FR0.y && m.y < FR1.y) {
        float s = px(4);
        dl->AddTriangleFilled(ImVec2(m.x, FR0.y), ImVec2(m.x - s, FR0.y - s * 1.4f), ImVec2(m.x + s, FR0.y - s * 1.4f), col::red);
        dl->AddTriangleFilled(ImVec2(FR0.x, m.y), ImVec2(FR0.x - s * 1.4f, m.y - s), ImVec2(FR0.x - s * 1.4f, m.y + s), col::red);
    }
    // 구역 표시: 커서가 있는 구역을 빨갛게
    const bool inFrame = m.x > FR0.x && m.x < FR1.x && m.y > FR0.y && m.y < FR1.y;
    const int NC = g.hud ? 6 : 0, NR = g.hud ? 4 : 0;   // 구역 표시는 도면 장식을 켰을 때만
    for (int i = 0; i < NC; i++) {
        float x0 = FR0.x + (FR1.x - FR0.x) * i / NC, x1 = FR0.x + (FR1.x - FR0.x) * (i + 1) / NC;
        char b[4] = {(char)('1' + i), 0};
        bool on = inFrame && m.x >= x0 && m.x < x1;
        textAt(dl, F.mono, 11, ImVec2((x0 + x1) * 0.5f - textW(F.mono, 11, b) * 0.5f, FR1.y + px(3)), on ? col::red : col::ink3, b);
        if (i) vline(dl, x0, FR1.y + 1, FR1.y + px(8), col::hair2);
    }
    for (int i = 0; i < NR; i++) {
        float y0 = FR0.y + (FR1.y - FR0.y) * i / NR, y1 = FR0.y + (FR1.y - FR0.y) * (i + 1) / NR;
        char b[4] = {(char)('A' + i), 0};
        bool on = inFrame && m.y >= y0 && m.y < y1;
        textAt(dl, F.mono, 11, ImVec2(FR1.x + px(6), (y0 + y1) * 0.5f - px(7)), on ? col::red : col::ink3, b);
        if (i) hline(dl, FR1.x + 1, FR1.x + px(8), y0, col::hair2);
    }
    // 모서리 칸: 단위
    float tw = textW(F.mono, 11, "px");
    textAt(dl, F.mono, 11, ImVec2(C0.x + (RB - tw) * 0.5f, C0.y + px(4)), col::ink3, "px");
}

// ── 개정 이력표 (오른쪽 위) ──
void drawRevTable(ImDrawList* dl, ImVec2 p, float W, int rows) {
    const float rowH = px(22), headH = px(25);
    int n = (int)g.hist.revs.size();
    if (rows == 0) {   // 접힘: 지금 개정 한 줄만
        float a = hudAlphaRev;
        ImVec2 q = p + ImVec2(W, px(26));
        dl->AddRectFilled(p, q, alpha(col::sheet, a));
        dl->AddRect(p, q, alpha(col::ink, a));
        ImGui::SetCursorScreenPos(p);
        if (ImGui::InvisibleButton("##revmini", q - p)) g.openRevs = true;
        bool hv = ImGui::IsItemHovered();
        if (hv) { dl->AddRectFilled(p + ImVec2(1, 1), q - ImVec2(1, 1), alpha(col::hover, a)); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        tooltip("히스토리 전체 보기");
        ImVec2 t0(p.x + px(14), p.y + px(14));
        float s = px(5);
        dl->AddTriangle(ImVec2(t0.x, t0.y - s), ImVec2(t0.x - s, t0.y + s * 0.75f), ImVec2(t0.x + s, t0.y + s * 0.75f), alpha(col::red, a), 1.2f);
        std::string lab = g.hist.label(g.hist.cur);
        textAt(dl, F.mono, 12, p + ImVec2(px(26), px(6)), alpha(col::red, a), lab.c_str());
        float x = px(26) + textW(F.mono, 12, lab.c_str()) + px(12);
        char cnt[32];
        snprintf(cnt, sizeof cnt, "전체 %d", n);
        float cw = textW(F.ui, 13, cnt);
        if (g.hist.cur >= 0) textAt(dl, F.ui, 14, p + ImVec2(x, px(4)), alpha(col::ink, a), ellipsize(F.ui, 14, g.hist.revs[g.hist.cur].note, W - x - cw - px(20)).c_str());
        textAt(dl, F.ui, 13, ImVec2(q.x - cw - px(8), p.y + px(5)), alpha(col::ink2, a), cnt);
        return;
    }
    int show = std::min(rows, n);
    int first = std::max(0, std::min(n - show, g.hist.cur - show + 2));
    float H = headH + rowH * (show + 1);
    ImVec2 q = p + ImVec2(W, H);
    float a = hudAlphaRev;
    dl->AddRectFilled(p, q, alpha(col::sheet, a));
    dl->AddRect(p, q, alpha(col::ink, a));
    textAt(dl, F.head, 13, p + ImVec2(px(8), px(2)), alpha(col::ink, a), "히스토리", 2.f);
    char cnt[32];
    snprintf(cnt, sizeof cnt, "전체 %d", n);
    float cw = textW(F.ui, 13, cnt);
    ImGui::SetCursorScreenPos(ImVec2(q.x - cw - px(8), p.y + px(4)));
    {
        ImVec2 lp = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##allrevs", ImVec2(cw, px(18)))) g.openRevs = true;
        bool hv = ImGui::IsItemHovered();
        textAt(dl, F.ui, 13, lp, alpha(hv ? col::red : col::ink2, a), cnt);
        if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    float y = p.y + headH;
    hline(dl, p.x, q.x, y, alpha(col::ink, a));
    const float c1 = px(44), c3 = px(96);
    // 열 머리
    textAt(dl, F.ui, 12, ImVec2(p.x + px(8), y + px(3)), alpha(col::ink3, a), "기호");
    textAt(dl, F.ui, 12, ImVec2(p.x + c1 + px(6), y + px(3)), alpha(col::ink3, a), "내용");
    textAt(dl, F.ui, 12, ImVec2(q.x - c3 + px(6), y + px(3)), alpha(col::ink3, a), "시각");
    y += rowH;
    hline(dl, p.x, q.x, y, alpha(col::hair2, a));
    for (int i = first; i < first + show; i++) {
        const Revision& r = g.hist.revs[i];
        ImGui::SetCursorScreenPos(ImVec2(p.x, y));
        ImGui::PushID(i);
        bool click = ImGui::InvisibleButton("##rev", ImVec2(W, rowH));
        bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        if (click) gotoRevision(i);
        bool cur = i == g.hist.cur, future = i > g.hist.cur;
        if (hv) { dl->AddRectFilled(ImVec2(p.x + 1, y), ImVec2(q.x - 1, y + rowH), alpha(col::hover, a)); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
        ImU32 tc = alpha(future ? col::ink3 : cur ? col::ink : col::ink2, a);
        std::string lab = g.hist.label(i);
        if (cur) {
            // 개정 삼각형
            ImVec2 tc0(p.x + px(12), y + rowH * 0.5f + px(1));
            float s = px(5);
            dl->AddTriangle(ImVec2(tc0.x, tc0.y - s), ImVec2(tc0.x - s, tc0.y + s * 0.75f), ImVec2(tc0.x + s, tc0.y + s * 0.75f), alpha(col::red, a), 1.2f);
            textAt(dl, F.mono, 12, ImVec2(p.x + px(22), y + px(3)), alpha(col::red, a), lab.c_str());
        } else {
            textAt(dl, F.mono, 12, ImVec2(p.x + px(22), y + px(3)), tc, lab.c_str());
        }
        // 내용(잘라서)
        std::string note = ellipsize(F.ui, 14, r.note, W - c1 - c3 - px(10));
        // 새 개정은 왼쪽에서 오른쪽으로 써지고, 빨간 글씨가 흑연으로 마른다
        float wt = (cur && i == n - 1) ? (float)ImClamp((g.now - g.revAnimT) / 0.45, 0.0, 1.0) : 1.f;
        ImU32 nc = wt < 1.f ? alpha(col::red, a) : tc;
        dl->PushClipRect(ImVec2(p.x + c1, y), ImVec2(p.x + c1 + (W - c1 - c3) * easeOut(wt), y + rowH), true);
        textAt(dl, F.ui, 14, ImVec2(p.x + c1 + px(6), y + px(2)), nc, note.c_str());
        dl->PopClipRect();
        textAt(dl, F.mono, 11, ImVec2(q.x - c3 + px(6), y + px(4)), alpha(col::ink3, a), r.time.c_str());
        if (hv && !cur) tooltip(future ? "이 시점으로 다시 실행" : "이 시점으로 되돌아가기");
        y += rowH;
        if (i < first + show - 1) hline(dl, p.x + 1, q.x - 1, y, alpha(col::hair, a));
    }
    vline(dl, p.x + c1, p.y + headH + 1, q.y - 1, alpha(col::hair2, a));
    vline(dl, q.x - c3, p.y + headH + 1, q.y - 1, alpha(col::hair2, a));
}

// ── 표제란 (오른쪽 아래) ──
void drawTitleBlock(ImDrawList* dl, ImVec2 p, float W, bool mini) {
    const float rh1 = px(38), rh2 = px(36), rh3 = px(40);
    float H = mini ? px(kMiniTitle) : rh1 + rh2 + rh3;
    ImVec2 q = p + ImVec2(W, H);
    float a = hudAlphaTitle;
    bool flash = g.now - g.flashSheetT < 0.6;
    dl->AddRectFilled(p, q, alpha(col::sheet, a));
    dl->AddRect(p, q, alpha(col::ink, a));
    char res[32], sht[32];
    snprintf(res, sizeof res, "%d × %d", g.doc.resW, g.doc.resH);
    snprintf(sht, sizeof sht, "%02d / %02d", g.screen + 1, (int)g.doc.screens.size());
    std::string rev = g.hist.label(g.hist.cur) + "  " + (g.hist.cur >= 0 ? g.hist.revs[g.hist.cur].time : "");
    int errors = 0, advice = 0;
    for (auto& is : g.issues) (is.error ? errors : advice)++;

    auto cell = [&](ImVec2 a0, ImVec2 a1, const char* label, const char* value, ImFont* f, float fs, int action, const char* tip) {
        ImGui::SetCursorScreenPos(a0);
        ImGui::PushID(label);
        bool click = ImGui::InvisibleButton("##cell", a1 - a0);
        bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        if (hv) {
            dl->AddRectFilled(a0 + ImVec2(1, 1), a1 - ImVec2(1, 1), alpha(col::hover, a));
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            tooltip(tip);
        }
        if (mini) {   // 한 줄: 이름표와 값을 나란히
            const float mid = (a0.y + a1.y) * 0.5f;
            textAt(dl, F.ui, 12, ImVec2(a0.x + px(8), mid - px(8)), alpha(col::ink2, a), label);
            if (value) {
                const float vx = a0.x + px(8) + textW(F.ui, 12, label) + px(8);
                const std::string v = ellipsize(f, fs, value, a1.x - px(6) - vx);
                textAt(dl, f, fs, ImVec2(vx, mid - px(fs) * 0.66f), alpha(col::ink, a), v.c_str());
            }
        } else {
            textAt(dl, F.ui, 12, a0 + ImVec2(px(7), px(1)), alpha(col::ink2, a), label);
            if (value) textAt(dl, f, fs, a0 + ImVec2(px(7), px(16)), alpha(col::ink, a), value);
        }
        if (click) {
            if (action == 0) { g.sel = 0; g.flashSheetT = g.now; g.needsBuild = true; }
            if (action == 1) fitView();
            if (action == 2) { g.openLint = true; g.lintAnchor = ImVec2(a1.x, a0.y); }
            if (action == 3) g.openRevs = true;
        }
    };
    if (mini) {   // 접힘: 도면·척도·검도만
        float a1 = floorf(p.x + W * 0.50f), a2 = floorf(p.x + W * 0.76f);
        cell(p, ImVec2(a1, q.y), "도면", g.doc.project.c_str(), F.med, 16, 0, "도면 설정 열기");
        cell(ImVec2(a1, p.y), ImVec2(a2, q.y), "배율", kScaleTxt[g.scaleIdx], F.mono, 13, 1, "화면에 맞추기 · 0");
        cell(ImVec2(a2, p.y), q, "검사", nullptr, F.mono, 13, 2, "검사 결과 보기");
        if (errors == 0) stamp(dl, ImVec2(q.x - px(20), p.y + H * 0.5f), px(11), "검", nullptr, -0.2f, a);
        else {
            char b[24];
            snprintf(b, sizeof b, "오류 %d", errors);
            textAt(dl, F.med, 15, ImVec2(q.x - px(8) - textW(F.med, 15, b), p.y + px(5)), alpha(col::red, a), b);
        }
        vline(dl, a1, p.y + 1, q.y - 1, alpha(col::hair2, a));
        vline(dl, a2, p.y + 1, q.y - 1, alpha(col::hair2, a));
        if (flash) dl->AddRect(p - ImVec2(px(3), px(3)), q + ImVec2(px(3), px(3)), alpha(col::red, (float)(1 - (g.now - g.flashSheetT) / 0.6) * a), 0, 1.5f);
        return;
    }
    float y1 = p.y + rh1, y2 = y1 + rh2;
    float cA = p.x + W * 0.62f;
    cell(p, ImVec2(cA, y1), "도면", g.doc.project.c_str(), F.med, 17, 0, "도면 설정 열기");
    cell(ImVec2(cA, p.y), ImVec2(q.x, y1), "시트", sht, F.mono, 14, 0, "도면 설정 열기");
    float c2a = p.x + W * 0.36f, c2b = p.x + W * 0.68f;
    cell(ImVec2(p.x, y1), ImVec2(c2a, y2), "해상도", res, F.mono, 13, 0, "도면 설정 열기");
    cell(ImVec2(c2a, y1), ImVec2(c2b, y2), "색", g.doc.depth == 16 ? "RGB565" : "XRGB8888", F.mono, 13, 0, "도면 설정 열기");
    cell(ImVec2(c2b, y1), ImVec2(q.x, y2), "배율", kScaleTxt[g.scaleIdx], F.mono, 13, 1, "화면에 맞추기 · 0");
    float c3a = p.x + W * 0.68f;
    cell(ImVec2(p.x, y2), ImVec2(c3a, q.y), "REV", rev.c_str(), F.mono, 13, 3, "히스토리 전체 보기");
    cell(ImVec2(c3a, y2), q, "검사", nullptr, F.mono, 13, 2, "검사 결과 보기");
    // 검도 칸: 오류가 없으면 도장
    ImVec2 sc(q.x - px(24), y2 + rh3 * 0.5f);
    if (errors == 0) {
        stamp(dl, sc, px(15), "검", nullptr, -0.2f, a);
        if (advice) {
            char b[16];
            snprintf(b, sizeof b, "경고 %d", advice);
            textAt(dl, F.ui, 12, ImVec2(c3a + px(7), y2 + px(20)), alpha(col::ink2, a), b);
        }
    } else {
        char b[16];
        snprintf(b, sizeof b, "%d", errors);
        textAt(dl, F.mono, 17, ImVec2(c3a + px(7), y2 + px(15)), alpha(col::red, a), b);
        textAt(dl, F.ui, 13, ImVec2(c3a + px(7) + textW(F.mono, 17, b) + px(5), y2 + px(19)), alpha(col::red, a), "오류");
    }
    // 칸 나눔 선
    hline(dl, p.x, q.x, y1, alpha(col::ink, a));
    hline(dl, p.x, q.x, y2, alpha(col::ink, a));
    vline(dl, cA, p.y + 1, y1, alpha(col::hair2, a));
    vline(dl, c2a, y1 + 1, y2, alpha(col::hair2, a));
    vline(dl, c2b, y1 + 1, y2, alpha(col::hair2, a));
    vline(dl, c3a, y2 + 1, q.y - 1, alpha(col::hair2, a));
    if (flash) {
        float t = (float)((g.now - g.flashSheetT) / 0.6);
        dl->AddRect(p - ImVec2(px(3), px(3)), q + ImVec2(px(3), px(3)), alpha(col::red, (1 - t) * a), 0, 1.5f);
    }
}

}  // namespace canvas
