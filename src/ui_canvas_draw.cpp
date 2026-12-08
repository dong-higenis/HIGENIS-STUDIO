// 도면 캔버스: 그리기(장치 화면, 재단선, 안내선, 격자, 숨김·검사 표시, 선택과 치수선, 거리 재기, 그리기 도구)
#include "ui_canvas_in.h"
#include "image.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace canvas {

namespace {
// ── 그리기 도우미 ──
void balloon(ImDrawList* dl, ImVec2 corner, int num, const char* name, ImU32 c, bool withName) {
    float r = px(9.5f);
    ImVec2 cen = corner + ImVec2(-px(16), -px(16));
    cen.x = std::max(cen.x, FR0.x + r + px(2));
    cen.y = std::max(cen.y, FR0.y + r + px(2));
    ImVec2 d = corner - cen;
    float len = sqrtf(d.x * d.x + d.y * d.y);
    if (len > r + 1) dl->AddLine(cen + d * (r / len), corner, c);
    dl->AddCircleFilled(corner, px(1.6f), c);
    dl->AddCircleFilled(cen, r, col::sheet);
    dl->AddCircle(cen, r, c, 24, 1.f);
    char nb[8];
    snprintf(nb, sizeof nb, "%02d", num);
    float tw = textW(F.mono, 11, nb);
    textAt(dl, F.mono, 11, ImVec2(cen.x - tw * 0.5f, cen.y - px(7)), c, nb);
    if (withName && name) {
        float nw = textW(F.med, 13, name);
        ImVec2 tp(cen.x + r + px(5), cen.y - px(9));
        dl->AddRectFilled(tp - ImVec2(px(3), 0), tp + ImVec2(nw + px(3), px(18)), alpha(col::sheet, 0.92f));
        textAt(dl, F.med, 13, tp, c, name);
    }
}

void hatch(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c) {
    dl->PushClipRect(a, b, true);
    float step = px(7);
    for (float x = a.x - (b.y - a.y); x < b.x; x += step) dl->AddLine(ImVec2(x, b.y), ImVec2(x + (b.y - a.y), a.y), c);
    dl->PopClipRect();
    dl->AddRect(a, b, c);
}

bool rectsOverlap(ImVec2 a0, ImVec2 a1, ImVec2 b0, ImVec2 b1) {
    return a0.x < b1.x && b0.x < a1.x && a0.y < b1.y && b0.y < a1.y;
}
}  // namespace

// 종이, 시트 테두리, 장치 화면(비침 포함), 원형 화면, 재단선과 시트 이름
void Frame::drawSheet() {
    dl->AddRectFilled(C0, C1, col::sheet);
    if (g.hud) dl->AddRect(FR0 - ImVec2(1, 1), FR1 + ImVec2(1, 1), col::hair2);   // 도면 테두리
    dl->PushClipRect(FR0 + ImVec2(1, 1), FR1 - ImVec2(1, 1), true);

    // 장치 화면
    ImVec2 devA = toScr(0, 0), devB = toScr((float)g.doc.resW, (float)g.doc.resH);
    const ImGuiPlatformIO& pio = ImGui::GetPlatformIO();
    if (void* tex = platformCanvasTexture()) {
        bool nearest = g.viewK == 0.f && g.texPre == 1 && fabsf(Z - roundf(Z)) < 1e-3f && Z >= 1.f;
        if (nearest && pio.DrawCallback_SetSamplerNearest) dl->AddCallback(pio.DrawCallback_SetSamplerNearest, nullptr);
        dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), ImFloor(devA + ImVec2(0.5f, 0.5f)), ImFloor(devB + ImVec2(0.5f, 0.5f)));
        if (nearest && pio.DrawCallback_SetSamplerLinear) dl->AddCallback(pio.DrawCallback_SetSamplerLinear, nullptr);
    }
    // 비침: 다른 시트를 무사진 청색 밑그림으로 겹쳐 본다
    if (g.trace && !g.sim && traceSheet() >= 0) {
        if (void* tex = platformCanvasTexture(1)) {
            bool nearest = g.zoomTarget != 1.5f && fabsf(Z - roundf(Z)) < 1e-3f && Z >= 1.f;
            if (nearest && pio.DrawCallback_SetSamplerNearest) dl->AddCallback(pio.DrawCallback_SetSamplerNearest, nullptr);
            dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), ImFloor(devA + ImVec2(0.5f, 0.5f)), ImFloor(devB + ImVec2(0.5f, 0.5f)));
            if (nearest && pio.DrawCallback_SetSamplerLinear) dl->AddCallback(pio.DrawCallback_SetSamplerLinear, nullptr);
        }
    }
    DA = ImFloor(devA + ImVec2(0.5f, 0.5f));
    DB = ImFloor(devB + ImVec2(0.5f, 0.5f));
    if (g.doc.round && g.doc.resW == g.doc.resH) {   // 원형 화면: 네 귀를 종이로 덮는다
        const ImVec2 c = (DA + DB) * 0.5f;
        const float r = (DB.x - DA.x) * 0.5f, pi = 3.14159265f;
        const ImVec2 corner[4] = {DA, ImVec2(DB.x, DA.y), DB, ImVec2(DA.x, DB.y)};
        const float a0[4] = {pi, pi * 1.5f, 0.f, pi * 0.5f};
        // 귀퉁이에서 호까지 부채꼴로 채운다. 조각 사이가 비치지 않게 가장자리 다듬기는 끈다
        dl->PushDrawFlag(ImDrawFlags_AAFill, false);
        for (int i = 0; i < 4; i++)
            for (int k = 0; k < 64; k++) {
                const float t0 = a0[i] + pi * 0.5f * k / 64, t1 = a0[i] + pi * 0.5f * (k + 1) / 64;
                dl->AddTriangleFilled(corner[i], c + ImVec2(cosf(t0), sinf(t0)) * (r - 0.5f), c + ImVec2(cosf(t1), sinf(t1)) * (r - 0.5f), col::sheet);
            }
        dl->PopDrawFlag();
        dashRect(dl, DA - ImVec2(1, 1), DB + ImVec2(1, 1), col::hair2, px(4), px(4));
        dl->AddCircle(c, r, col::ink, 180, 1.f);
    } else {
        dl->AddRect(DA - ImVec2(1, 1), DB + ImVec2(1, 1), col::ink);
    }
    // 재단선·중심 표시와 시트 이름
    {
        const float o = px(5), l = px(12);
        ImVec2 A = DA - ImVec2(1, 1), B = DB;
        for (int i = 0; i < 4; i++) {
            float x = (i == 1 || i == 2) ? B.x : A.x, y = i >= 2 ? B.y : A.y;
            float sx = (i == 1 || i == 2) ? 1.f : -1.f, sy = i >= 2 ? 1.f : -1.f;
            hline(dl, x + sx * o, x + sx * (o + l), y, col::ink3);
            vline(dl, x, y + sy * o, y + sy * (o + l), col::ink3);
        }
        float cx = (A.x + B.x) * 0.5f, cy = (A.y + B.y) * 0.5f;
        vline(dl, cx, A.y - o, A.y - o - px(7), col::ink3);
        vline(dl, cx, B.y + o, B.y + o + px(7), col::ink3);
        hline(dl, A.x - o, A.x - o - px(7), cy, col::ink3);
        hline(dl, B.x + o, B.x + o + px(7), cy, col::ink3);
        char lab[96];
        snprintf(lab, sizeof lab, "SHT %02d", g.screen + 1);
        float ty = A.y - px(27);
        textAt(dl, F.mono, 12, ImVec2(A.x + px(10), ty + px(2)), col::red, lab);
        float nx = A.x + px(10) + textW(F.mono, 12, lab) + px(10);
        textAt(dl, F.med, 15, ImVec2(nx, ty - px(1)), col::ink, s.name.c_str(), 0.4f);
        if (g.trace && !g.sim && traceSheet() >= 0) {
            nx += textW(F.med, 15, s.name.c_str(), 0.4f) + px(16);
            snprintf(lab, sizeof lab, "어니언 스킨 SHT %02d", traceSheet() + 1);
            textAt(dl, F.mono, 12, ImVec2(nx, ty + px(2)), col::blueInk, lab);
            textAt(dl, F.ui, 15, ImVec2(nx + textW(F.mono, 12, lab) + px(8), ty - px(1)), col::blueInk, g.doc.screens[traceSheet()].name.c_str());
        }
    }
}

// 빈 시트: 무엇을 하면 되는지 시트 위에 적어 둔다
void Frame::drawEmptyHint() {
    if (s.widgets.empty() && (g.drag == Drag::None || (g.drag == Drag::Marquee && !g.moved)) && g.armed < 0) {
        ImVec2 c = (DA + DB) * 0.5f;
        // 어두운 시트에서는 밝은 글씨로 적는다
        const uint32_t bg = s.bgSet ? s.bg : g.doc.dark ? 0x15171A : 0xF5F5F5;
        const bool darkBg = ((bg >> 16 & 255) * 3 + (bg >> 8 & 255) * 6 + (bg & 255)) < 1280;
        const ImU32 tc = darkBg ? IM_COL32(236, 230, 218, 255) : col::ink2, rc = darkBg ? IM_COL32(255, 138, 122, 255) : col::red;
        const char* t1 = "빈 시트";
        const char* t2 = "왼쪽 위젯 목록에서 위젯을 드래그하세요";
        textAt(dl, F.head, 24, ImVec2(c.x - textW(F.head, 24, t1, 6.f) * 0.5f, c.y - px(34)), tc, t1, 6.f);
        textAt(dl, F.ui, 15, ImVec2(c.x - textW(F.ui, 15, t2) * 0.5f, c.y + px(10)), tc, t2);
        if (standardCount() > 0) {
            const char* t3 = "또는 템플릿에서 시작하기";
            const float tw = textW(F.med, 15, t3);
            ImVec2 tp(c.x - tw * 0.5f, c.y + px(36));
            ImGui::SetCursorScreenPos(tp);
            if (ImGui::InvisibleButton("##emptystd", ImVec2(tw, px(24)))) g.openStd = true;
            const bool th = ImGui::IsItemHovered();
            textAt(dl, F.med, 15, tp, rc, t3);
            hline(dl, tp.x, tp.x + tw, tp.y + px(20), th ? rc : alpha(rc, 0.4f));
            if (th) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
    }
}

// 자에서 끌어낸 안내선 (무사진 청색). 잡은 것은 진하게, 자에 위치를 적는다
void Frame::drawGuides() {
    auto guideLine = [&](bool vert, float v, bool hot) {
        const ImU32 c = hot ? col::blueInk : alpha(col::blue, 0.85f);
        char b[16];
        snprintf(b, sizeof b, "%d", (int)v);
        if (vert) {
            const float x = floorf(toScr(v, 0).x) + 0.5f;
            dl->AddLine(ImVec2(x, FR0.y), ImVec2(x, FR1.y), c);
            if (hot) textAt(dl, F.mono, 11, ImVec2(x + px(4), FR0.y + px(3)), col::blueInk, b);
        } else {
            const float y = floorf(toScr(0, v).y) + 0.5f;
            dl->AddLine(ImVec2(FR0.x, y), ImVec2(FR1.x, y), c);
            if (hot) textAt(dl, F.mono, 11, ImVec2(FR0.x + px(4), y + px(2)), col::blueInk, b);
        }
    };
    const bool draggingGuide = g.drag == Drag::Guide;
    for (int i = 0; i < (int)g.doc.guidesV.size(); i++)
        guideLine(true, (float)g.doc.guidesV[i], (guideHover == i && guideHoverV) || (draggingGuide && g.guideV && g.guideIdx == i));
    for (int i = 0; i < (int)g.doc.guidesH.size(); i++)
        guideLine(false, (float)g.doc.guidesH[i], (guideHover == i && !guideHoverV) || (draggingGuide && !g.guideV && g.guideIdx == i));
    if (draggingGuide && g.guideIdx < 0) {
        const bool back = g.guideV ? m.x < FR0.x : m.y < FR0.y;
        if (!back) guideLine(g.guideV, g.guideV ? g.create0.x : g.create0.y, true);
    }

    // 끄는 동안 격자
    dragging = g.drag == Drag::Move || g.drag == Drag::Resize || g.drag == Drag::Create || g.drag == Drag::Template;
    if (dragging && g.snapGrid && g.grid * Z >= px(7)) {
        Rect pc = (g.drag == Drag::Move || g.drag == Drag::Resize) ? g.cont0 : Rect{0, 0, g.doc.resW - 1, g.doc.resH - 1};
        for (int y = pc.y1; y <= pc.y2 + 1; y += g.grid)
            for (int x = pc.x1; x <= pc.x2 + 1; x += g.grid) {
                ImVec2 p = toScr((float)x, (float)y);
                dl->AddRectFilled(p - ImVec2(0.5f, 0.5f), p + ImVec2(0.5f, 0.5f), alpha(col::blue, 0.55f));
            }
    }
}

// 위젯 위의 표시: 숨김·그림 자리, 지운 자리, 검사, 부품 번호, 호버
void Frame::drawMarks() {
    // 숨김 위젯과 이미지 자리표시
    for (auto& w : s.widgets) {
        const Rect* r = rectOf(w.id);
        if (!r || folded(s, w.id)) continue;
        ImVec2 a, b;
        scrRect(*r, a, b);
        if (hiddenChain(s, w.id)) dashRect(dl, a, b, col::ink3, px(3), px(3));
        else if (w.type == WType::Image && !image::find(g.doc, w.text)) {
            hatch(dl, a, b, alpha(col::ink2, 0.35f));
            const char* t = w.text.empty() && w.text2.empty() ? "이미지 없음 · 더블클릭해서 불러오기" : w.text2.empty() ? w.text.c_str() : w.text2.c_str();
            const float tw = textW(F.ui, 14, t), th = textH(F.ui, 14);
            if (tw + px(12) < b.x - a.x && th + px(2) < b.y - a.y) {
                const ImVec2 tp = ImFloor((a + b) * 0.5f - ImVec2(tw, th) * 0.5f);
                dl->AddRectFilled(tp - ImVec2(px(5), 0), tp + ImVec2(tw + px(5), th), alpha(col::sheet, 0.95f));
                textAt(dl, F.ui, 14, tp, col::ink2, t);
            }
        }
    }

    // 지운 자리: 연필 자국이 잠깐 남았다가 사라진다
    for (size_t i = 0; i < g.ghosts.size();) {
        float t = (float)((g.now - g.ghosts[i].t) / 0.55);
        if (t >= 1.f) { g.ghosts.erase(g.ghosts.begin() + i); continue; }
        ImVec2 a, b;
        scrRect(g.ghosts[i].r, a, b);
        dashRect(dl, a, b, alpha(col::ink2, (1 - t) * 0.9f), px(4), px(2) + px(10) * t);
        i++;
    }

    // 검도 표시
    for (auto& is : g.issues) {
        if (!is.error && !g.lintOpen) continue;
        const Rect* r = rectOf(is.widget);
        if (!r) continue;
        ImVec2 a, b;
        scrRect(*r, a, b);
        if (g.lintOpen || g.lintHover == is.widget) {
            revisionCloud(dl, a - ImVec2(px(3), px(3)), b + ImVec2(px(3), px(3)), is.error ? col::red : col::ink2, px(5),
                          g.lintHover == is.widget ? 2.f : 1.1f);
        } else if (is.error) {
            ImVec2 c(b.x + px(2), a.y - px(2));
            dl->AddCircleFilled(c, px(6), col::sheet);
            dl->AddCircle(c, px(6), col::red, 16, 1.2f);
            dl->AddLine(c - ImVec2(0, px(3)), c + ImVec2(0, px(0.8f)), col::red, 1.4f);
            dl->AddCircleFilled(c + ImVec2(0, px(2.8f)), px(0.9f), col::red);
        }
    }

    // 부품 번호(전체)
    if (g.balloons)
        for (auto& w : s.widgets) {
            const Rect* r = rectOf(w.id);
            if (!r || w.id == g.sel) continue;
            ImVec2 a, b;
            scrRect(*r, a, b);
            balloon(dl, a, widgetNumber(w.id), nullptr, col::ink2, false);
        }

    // 호버
    if (g.hover && !isSelected(g.hover) && g.drag == Drag::None && g.armed < 0) {
        if (const Widget* hw = findWidget(s, g.hover)) {
            Rect r = visibleRect(s, g.hover);
            ImVec2 a, b;
            scrRect(r, a, b);
            dl->AddRect(a, b, alt && g.sel ? col::red : col::ink);
            if (!alt) balloon(dl, a, widgetNumber(hw->id), hw->name.c_str(), col::ink, true);
        }
    }
}

void Frame::drawSelection() {
    // 여러 개 선택: 하나하나 빨간 테두리, 모두를 감싸는 점선 상자와 그 치수
    if (multi && g.drag != Drag::Marquee) {
        Rect box{1 << 30, 1 << 30, -(1 << 30), -(1 << 30)};
        for (int id : selection()) {
            const Rect* r = rectOf(id);
            if (!r) continue;
            ImVec2 a, b;
            scrRect(*r, a, b);
            dl->AddRect(a, b, col::red, 0.f, id == g.sel ? 2.f : 1.f);
            const Widget* w = findWidget(s, id);
            if (w && w->locked) lockIcon(dl, ImVec2(b.x - px(8), a.y + px(8)), px(12), col::red, true);
            box.x1 = std::min(box.x1, r->x1); box.y1 = std::min(box.y1, r->y1);
            box.x2 = std::max(box.x2, r->x2); box.y2 = std::max(box.y2, r->y2);
        }
        if (box.x2 >= box.x1) {
            ImVec2 a, b;
            scrRect(box, a, b);
            a -= ImVec2(px(3), px(3));
            b += ImVec2(px(3), px(3));
            dashRect(dl, a, b, col::red, px(4), px(3));
            if (g.drag == Drag::None && !alt) {
                char wb[16], hb[16];
                snprintf(wb, sizeof wb, "%d", rw(box));
                snprintf(hb, sizeof hb, "%d", rh(box));
                const float yAbove = a.y - px(16);
                const bool above = yAbove > FR0.y + px(12);
                dimH(dl, a.x + px(3), b.x - px(3), above ? yAbove : b.y + px(16), above ? a.y : b.y, wb, col::red, 1.f);
                const float xLeft = a.x - px(16);
                const bool left = xLeft > FR0.x + px(12);
                dimV(dl, a.y + px(3), b.y - px(3), left ? xLeft : b.x + px(16), left ? a.x : b.x, hb, col::red, 1.f);
            }
        }
    }
    // 영역 선택 상자
    if (g.drag == Drag::Marquee && g.moved) {
        ImVec2 a = toScr(std::min(g.create0.x, md.x), std::min(g.create0.y, md.y));
        ImVec2 b = toScr(std::max(g.create0.x, md.x), std::max(g.create0.y, md.y));
        dl->AddRectFilled(a, b, col::redWash);
        dashRect(dl, a, b, col::red, px(4), px(3));
    }

    // 선택
    if (selR && selW && pinned(*selW) && !multi) {   // 잠긴 위젯: 테두리와 자물쇠만(모달·탭 페이지는 테두리만)
        dl->AddRect(sa, sb, col::red);
        if (selW->locked) lockIcon(dl, ImVec2(sb.x - px(8), sa.y + px(8)), px(12), col::red, true);
    }
    if (selR && selW && !multi && !pinned(*selW)) {
        if (g.animSel != g.sel) { g.animSel = g.sel; g.selAnimT = g.now; }
        float t = (float)ImClamp((g.now - g.selAnimT) / 0.22, 0.0, 1.0);
        dl->AddRect(sa, sb, col::red);
        char wb[16], hb[16];
        snprintf(wb, sizeof wb, "%d", rw(*selR));
        snprintf(hb, sizeof hb, "%d", rh(*selR));
        bool showDims = !(alt && g.drag == Drag::None) && g.drag != Drag::Move && !g.lintOpen;
        if (showDims) {
            float yAbove = sa.y - px(18);
            bool above = yAbove > FR0.y + px(12);
            dimH(dl, sa.x, sb.x, above ? yAbove : sb.y + px(18), above ? sa.y : sb.y, wb, col::red, t);
            float xLeft = sa.x - px(18);
            bool left = xLeft > FR0.x + px(12);
            dimV(dl, sa.y, sb.y, left ? xLeft : sb.x + px(18), left ? sa.x : sb.x, hb, col::red, t);
        }
        if (g.drag == Drag::Move && g.moved) {
            // 이동 중: 부모 안쪽 기준 거리
            Rect pc = g.cont0;
            ImVec2 pa = toScr((float)pc.x1, (float)pc.y1);
            char xb[32], yb[32];
            snprintf(xb, sizeof xb, "%d", selR->x1 - pc.x1);
            snprintf(yb, sizeof yb, "%d", selR->y1 - pc.y1);
            float cy = (sa.y + sb.y) * 0.5f, cx = (sa.x + sb.x) * 0.5f;
            if (sa.x - pa.x > px(4)) dimH(dl, pa.x, sa.x, cy, cy, xb, alpha(col::red, 0.8f), 1.f);
            if (sa.y - pa.y > px(4)) dimV(dl, pa.y, sa.y, cx, cx, yb, alpha(col::red, 0.8f), 1.f);
        }
        if (g.drag != Drag::Move && !(alt && g.drag == Drag::None)) {
            for (int i = 0; i < 8; i++) {
                bool edge = i % 2 == 1;
                if (edge && ((i == 1 || i == 5) ? (sb.x - sa.x) < px(26) : (sb.y - sa.y) < px(26))) continue;
                float k = px(3.5f);
                ImVec2 c = ImFloor(handles[i]) + ImVec2(0.5f, 0.5f);
                bool hv = i == handleHover || (g.drag == Drag::Resize && g.handle == i);
                dl->AddRectFilled(c - ImVec2(k, k), c + ImVec2(k, k), hv ? col::red : col::sheet);
                dl->AddRect(c - ImVec2(k, k), c + ImVec2(k, k), col::red);
            }
        }
        if (g.drag != Drag::Move && !alt && !g.lintOpen) balloon(dl, sa, widgetNumber(g.sel), nullptr, col::red, false);
    }
}

// Alt: 거리 측정
void Frame::drawMeasure() {
    if (alt && selR && g.drag == Drag::None) {
        int tgt = (g.hover && g.hover != g.sel) ? g.hover : (selW ? selW->parent : 0);
        Rect b = tgt ? *rectOf(tgt) : Rect{0, 0, g.doc.resW - 1, g.doc.resH - 1};
        Rect a = *selR;
        ImU32 c = col::red;
        ImVec2 ta, tb;
        scrRect(b, ta, tb);
        if (tgt == (selW ? selW->parent : 0) || (a.x1 >= b.x1 && a.x2 <= b.x2 && a.y1 >= b.y1 && a.y2 <= b.y2)) {
            if (!tgt) dashRect(dl, ta, tb, col::red, px(4), px(3));
            float cy = (sa.y + sb.y) * 0.5f, cx = (sa.x + sb.x) * 0.5f;
            char t1[16], t2[16], t3[16], t4[16];
            snprintf(t1, sizeof t1, "%d", a.x1 - b.x1); snprintf(t2, sizeof t2, "%d", b.x2 - a.x2);
            snprintf(t3, sizeof t3, "%d", a.y1 - b.y1); snprintf(t4, sizeof t4, "%d", b.y2 - a.y2);
            if (a.x1 > b.x1) dimH(dl, ta.x, sa.x, cy, cy, t1, c, 1.f);
            if (b.x2 > a.x2) dimH(dl, sb.x, tb.x, cy, cy, t2, c, 1.f);
            if (a.y1 > b.y1) dimV(dl, ta.y, sa.y, cx, cx, t3, c, 1.f);
            if (b.y2 > a.y2) dimV(dl, sb.y, tb.y, cx, cx, t4, c, 1.f);
        } else {
            dashRect(dl, ta, tb, col::red, px(4), px(3));
            char t[16];
            if (a.x2 < b.x1 || b.x2 < a.x1) {
                bool right = a.x2 < b.x1;
                snprintf(t, sizeof t, "%d", right ? b.x1 - a.x2 - 1 : a.x1 - b.x2 - 1);
                float y = (std::max(sa.y, ta.y) + std::min(sb.y, tb.y)) * 0.5f;
                if (std::max(sa.y, ta.y) > std::min(sb.y, tb.y)) y = (sa.y + sb.y) * 0.5f;
                // 기준선: 치수선이 대상에 닿지 않으면 가장자리를 이어 준다
                float ex = right ? ta.x : tb.x - 1;
                if (y < ta.y) dashLine(dl, ImVec2(ex, y - px(6)), ImVec2(ex, ta.y), col::red, px(3), px(3));
                if (y > tb.y) dashLine(dl, ImVec2(ex, tb.y), ImVec2(ex, y + px(6)), col::red, px(3), px(3));
                if (right) dimH(dl, sb.x, ta.x, y, y, t, c, 1.f); else dimH(dl, tb.x, sa.x, y, y, t, c, 1.f);
            } else if (a.x1 != b.x1) {
                snprintf(t, sizeof t, "%d", abs(a.x1 - b.x1));
                float y = std::max(sb.y, tb.y) + px(14);
                dimH(dl, std::min(sa.x, ta.x), std::max(sa.x, ta.x), y, std::max(sb.y, tb.y), t, c, 1.f);
            }
            if (a.y2 < b.y1 || b.y2 < a.y1) {
                bool down = a.y2 < b.y1;
                snprintf(t, sizeof t, "%d", down ? b.y1 - a.y2 - 1 : a.y1 - b.y2 - 1);
                float x = (std::max(sa.x, ta.x) + std::min(sb.x, tb.x)) * 0.5f;
                if (std::max(sa.x, ta.x) > std::min(sb.x, tb.x)) x = (sa.x + sb.x) * 0.5f;
                float ey = down ? ta.y : tb.y - 1;
                if (x < ta.x) dashLine(dl, ImVec2(x - px(6), ey), ImVec2(ta.x, ey), col::red, px(3), px(3));
                if (x > tb.x) dashLine(dl, ImVec2(tb.x, ey), ImVec2(x + px(6), ey), col::red, px(3), px(3));
                if (down) dimV(dl, sb.y, ta.y, x, x, t, c, 1.f); else dimV(dl, tb.y, sa.y, x, x, t, c, 1.f);
            }
        }
    }
}

void Frame::drawGridTracks() {
    const Widget* gp = nullptr;
    if (selW) gp = isGridBox(*selW) ? selW : gridParentOf(s, *selW);
    if (!gp) return;
    const Rect c = lvhost::contentRect(gp->id);
    const GridLines gl = gridLines(s, *gp, c, lvhost::coords());
    const ImU32 lc = alpha(col::blue, 0.55f);
    auto box = [&](int x1, int y1, int x2, int y2, ImU32 cc) {
        const ImVec2 a(O.x + x1 * Z, O.y + y1 * Z), b(O.x + x2 * Z, O.y + y2 * Z);
        dashRect(dl, a, b, cc, px(4), px(3));
    };
    for (size_t r = 0; r < gl.y.size(); r++)
        for (size_t k = 0; k < gl.x.size(); k++) box(gl.x[k], gl.y[r], gl.x[k] + gl.w[k], gl.y[r] + gl.h[r], lc);
    // 끌어 놓을 셀(스팬만큼)
    if (g.drag == Drag::Move && g.gridCol >= 0 && selW && gridParentOf(s, *selW)) {
        const int c2 = std::min((int)gl.x.size() - 1, g.gridCol + std::max(1, selW->x2.cellColSpan) - 1);
        const int r2 = std::min((int)gl.y.size() - 1, g.gridRow + std::max(1, selW->x2.cellRowSpan) - 1);
        const ImVec2 a(O.x + gl.x[g.gridCol] * Z, O.y + gl.y[g.gridRow] * Z), b(O.x + (gl.x[c2] + gl.w[c2]) * Z, O.y + (gl.y[r2] + gl.h[r2]) * Z);
        dl->AddRectFilled(a, b, alpha(col::red, 0.12f));
        dl->AddRect(a, b, col::red, 0.f, 2.f);
    }
}

void Frame::drawDropHints() {
    drawGridTracks();
    // 배치 안에서 끌 때: 끼울 자리를 빨간 선으로
    if (g.drag == Drag::Move && g.flexTarget && selW) {
        const Widget* fp = flexParentOf(s, *selW);
        const Rect* r = rectOf(g.flexTarget);
        if (fp && r) {
            ImVec2 a, b;
            scrRect(*r, a, b);
            const float k = px(3);
            if (flexRow(fp->x2.flex)) {
                const float x = g.flexMode ? b.x + k : a.x - k;
                dl->AddLine(ImVec2(x, a.y - k), ImVec2(x, b.y + k), col::red, 2.f);
            } else {
                const float y = g.flexMode ? b.y + k : a.y - k;
                dl->AddLine(ImVec2(a.x - k, y), ImVec2(b.x + k, y), col::red, 2.f);
            }
        }
    }

    // 스냅 가이드 (무사진 청색)
    for (auto& gd : g.guides) {
        if (gd.vertical) {
            float x = floorf(O.x + gd.pos * Z + 0.5f) + 0.5f;
            float y0 = O.y + gd.a * Z - px(10), y1 = O.y + gd.b * Z + px(10);
            dl->AddLine(ImVec2(x, y0), ImVec2(x, y1), col::blue);
            for (float y : {y0 + px(10), y1 - px(10)}) {
                float k = px(3);
                dl->AddLine(ImVec2(x - k, y - k), ImVec2(x + k, y + k), col::blue);
                dl->AddLine(ImVec2(x - k, y + k), ImVec2(x + k, y - k), col::blue);
            }
        } else {
            float y = floorf(O.y + gd.pos * Z + 0.5f) + 0.5f;
            float x0 = O.x + gd.a * Z - px(10), x1 = O.x + gd.b * Z + px(10);
            dl->AddLine(ImVec2(x0, y), ImVec2(x1, y), col::blue);
            for (float x : {x0 + px(10), x1 - px(10)}) {
                float k = px(3);
                dl->AddLine(ImVec2(x - k, y - k), ImVec2(x + k, y + k), col::blue);
                dl->AddLine(ImVec2(x - k, y + k), ImVec2(x + k, y - k), col::blue);
            }
        }
    }
}

// 그리기 도구: 제도기 팔(십자선) + 새 부품 윤곽
void Frame::drawTools() {
    auto ghost = [&](ImVec2 a, ImVec2 b, const char* name) {
        a = ImFloor(a + ImVec2(0.5f, 0.5f));
        b = ImFloor(b + ImVec2(0.5f, 0.5f));
        dl->AddRectFilled(a, b, col::blueWash);
        dl->AddRect(a, b, col::blueInk);
        char wb[16], hb[16];
        snprintf(wb, sizeof wb, "%d", (int)roundf((b.x - a.x) / Z));
        snprintf(hb, sizeof hb, "%d", (int)roundf((b.y - a.y) / Z));
        dimH(dl, a.x, b.x, a.y - px(16), a.y, wb, col::blueInk, 1.f);
        dimV(dl, a.y, b.y, a.x - px(16), a.x, hb, col::blueInk, 1.f);
        if (name) textAt(dl, F.med, 13, ImVec2(a.x, b.y + px(5)), col::blueInk, name);
    };
    if ((g.armed >= 0 || g.drag == Drag::Create) && (canvasHover || g.drag == Drag::Create)) {
        ImVec2 p = ImFloor(md + ImVec2(0.5f, 0.5f));
        if (g.snapGrid && !io.KeyCtrl) p = ImVec2(gridSnap(p.x, 0), gridSnap(p.y, 0));
        ImVec2 sp = ImFloor(toScr(p.x, p.y) + ImVec2(0.5f, 0.5f)) + ImVec2(0.5f, 0.5f);
        dl->AddLine(ImVec2(FR0.x, sp.y), ImVec2(FR1.x, sp.y), alpha(col::blue, 0.8f));
        dl->AddLine(ImVec2(sp.x, FR0.y), ImVec2(sp.x, FR1.y), alpha(col::blue, 0.8f));
        dl->AddCircle(sp, px(4), col::blueInk, 16, 1.f);
        char cb[32];
        snprintf(cb, sizeof cb, "%d, %d", (int)p.x, (int)p.y);
        textAt(dl, F.mono, 11, sp + ImVec2(px(8), px(6)), col::blueInk, cb);
        if (g.drag == Drag::Create) {
            ImVec2 a = toScr(std::min(g.create0.x, p.x), std::min(g.create0.y, p.y));
            ImVec2 b = toScr(std::max(g.create0.x, p.x), std::max(g.create0.y, p.y));
            if (b.x - a.x > 2 || b.y - a.y > 2) ghost(a, b, typeInfo((WType)g.armed).ko);
        } else {
            textAt(dl, F.med, 13, sp + ImVec2(px(8), -px(20)), col::blueInk, typeInfo((WType)g.armed).ko);
        }
    }
    if (g.drag == Drag::Template && g.tplType >= 0 && canvasHover) {
        const TypeInfo& ti = typeInfo((WType)g.tplType);
        ImVec2 p = ImFloor(md - ImVec2(ti.defW * 0.5f, ti.defH * 0.5f) + ImVec2(0.5f, 0.5f));
        if (g.snapGrid && !io.KeyCtrl) p = ImVec2(gridSnap(p.x, 0), gridSnap(p.y, 0));
        ghost(toScr(p.x, p.y), toScr(p.x + ti.defW, p.y + ti.defH), ti.ko);
    }
}

// HUD: 끄는 물체가 밑에 오면 비켜 준다(흐려짐). 개정표, 표제란, 글자 고치기 칸
void Frame::drawHud() {
    ImVec2 da = sa, db = sb;
    bool any = dragging && selR;
    if (g.drag == Drag::Create || g.drag == Drag::Template) { da = m - ImVec2(px(40), px(40)); db = m + ImVec2(px(40), px(40)); any = true; }
    float tr = (any && rectsOverlap(da, db, revP, revP + ImVec2(revW, revH))) ? 0.12f : 1.f;
    float tt = (any && rectsOverlap(da, db, tbP, tbP + ImVec2(tbW, tbH))) ? 0.12f : 1.f;
    hudAlphaRev += (tr - hudAlphaRev) * std::min(1.f, g.dt * 14.f);
    hudAlphaTitle += (tt - hudAlphaTitle) * std::min(1.f, g.dt * 14.f);
    if (g.hud) {
        drawRevTable(dl, revP, revW, revRows);
        drawTitleBlock(dl, tbP, tbW, tbMini);
    }
    drawInlineEdit(dl);
}

}  // namespace canvas
