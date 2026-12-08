// 도면 캔버스: 마우스로 누르고 끌기(고르기, 옮기기, 크기, 새로 그리기, 안내선, 영역 선택)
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
// 손잡이마다 커서 모양
ImGuiMouseCursor handleCursor(int h) {
    switch (h) {
    case 0: case 4: return ImGuiMouseCursor_ResizeNWSE;
    case 2: case 6: return ImGuiMouseCursor_ResizeNESW;
    case 1: case 5: return ImGuiMouseCursor_ResizeNS;
    default: return ImGuiMouseCursor_ResizeEW;
    }
}
}  // namespace

// 마우스 누름: 무엇을 끌기 시작하는지 정한다
void Frame::press() {
    if (canvasHover && (ImGui::IsMouseClicked(ImGuiMouseButton_Middle) || (space && ImGui::IsMouseClicked(0)))) {
        g.drag = Drag::Pan;
    } else if ((onTopRuler || onLeftRuler) && !g.sim && ImGui::IsMouseClicked(0) && g.drag == Drag::None) {
        g.drag = Drag::Guide;
        g.guideV = onLeftRuler;
        g.guideIdx = -1;
        g.create0 = md;
    } else if (canvasHover && !g.sim && ImGui::IsMouseClicked(0) && g.drag == Drag::None) {
        const int rawHit = g.armed >= 0 ? 0 : hitTest(md, false);
        const int hit = groupHit(rawHit, false);   // 묶음 안의 위젯은 묶음으로(통째로 옮긴다)
        g.groupEnter = ImGui::IsMouseDoubleClicked(0) && rawHit != hit ? rawHit : 0;   // 더블클릭: 끌지 않고 떼면 안의 위젯을 고른다
        const Widget* hw = hit ? findWidget(s, hit) : nullptr;
        if (g.armed >= 0) {
            g.drag = Drag::Create;
            ImVec2 p = ImFloor(md + ImVec2(0.5f, 0.5f));
            if (g.snapGrid && !io.KeyCtrl) p = ImVec2(gridSnap(p.x, 0), gridSnap(p.y, 0));
            g.create0 = p;
        } else if (handleHover >= 0 && selW) {
            g.drag = Drag::Resize;
            g.handle = handleHover;
            g.mouse0 = m; g.w0 = *selW; g.r0 = *selR; g.cont0 = lvhost::contentRect(selW->parent);
            g.kids0 = isGroupBox(*selW) ? groupKids(s, selW->id) : std::vector<Widget>();
            g.moved = false;
        } else if (guideHover >= 0) {
            g.drag = Drag::Guide;
            g.guideV = guideHoverV;
            g.guideIdx = guideHover;
            g.guideFrom = (guideHoverV ? g.doc.guidesV : g.doc.guidesH)[guideHover];
        } else if (io.KeyShift && hw) {
            toggleSelected(hit);   // Shift: 더하거나 빼기
        } else if (hw && !pinned(*hw)) {
            if (isSelected(hit) && multi) {
                // 고른 것 가운데 하나를 잡으면 모두 함께 옮긴다. 잡은 것이 기준이 된다
                bool underSel = false;
                for (int p = hw->parent; p && !underSel; ) {
                    if (isSelected(p)) underSel = true;
                    const Widget* pw = findWidget(s, p);
                    p = pw ? pw->parent : 0;
                }
                if (underSel) setSelection({hit});
                else {
                    std::vector<int> v = selection();
                    v.erase(std::find(v.begin(), v.end(), hit));
                    v.insert(v.begin(), hit);
                    setSelection(v);
                }
            } else if (hit != g.sel || multi) {
                setSelection({hit});
            }
            Widget* w = selWidget();
            const Rect* r = rectOf(hit);
            if (w && r) {
                g.drag = Drag::Move;
                g.mouse0 = m; g.w0 = *w; g.r0 = *r; g.cont0 = lvhost::contentRect(w->parent);
                g.moved = false;
                g.multi0.clear();
                for (int id : selectionRoots())
                    if (const Widget* o = findWidget(s, id))
                        if (id != hit && !pinned(*o)) g.multi0.push_back(*o);
            }
        } else {
            // 빈 곳이나 잠긴 위젯에서 끌면 영역 선택. 끌지 않고 떼면 그 자리를 고른다
            g.drag = Drag::Marquee;
            g.marqClick = hit;
            g.marqAdd = io.KeyShift;
            g.create0 = md;
            g.mouse0 = m;
            g.moved = false;
        }
    }
    if (g.groupEnter && ImGui::IsMouseReleased(0)) {   // 묶음 안으로 들어가기
        if (!g.moved && findWidget(s, g.groupEnter)) setSelection({g.groupEnter});
        g.groupEnter = 0;
    }
    if (canvasHover && ImGui::IsMouseDoubleClicked(0) && g.sel && g.armed < 0 && !multi && !g.groupEnter) {
        const Widget* dw = selWidget();
        if (dw && !g.sim && inlineEditable(*dw)) { g.inlineEdit = dw->id; g.inlineFocus = true; g.inlineBuf = *langText(*selWidget(), &selWidget()->text); }
        else g.focusName = g.sel;
    }
    if (canvasHover && !g.sim && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && g.drag == Drag::None) {
        int hit = groupHit(hitTest(md, false), false);
        if (!isSelected(hit)) setSelection({hit});
        g.ctxDev = md;
        ImGui::OpenPopup("##ctx");
    }
}

// 끌기: Esc로 취소, 끄는 것마다 따로
void Frame::drag() {
    g.guides.clear();
    if (g.drag != Drag::None && ImGui::IsKeyPressed(ImGuiKey_Escape)) {   // 끌던 것을 취소
        if ((g.drag == Drag::Move || g.drag == Drag::Resize) && selW && selW->id == g.w0.id) { *selW = g.w0; g.needsBuild = true; }
        if (g.drag == Drag::Resize)
            for (const Widget& o : g.kids0)
                if (Widget* w = findWidget(s, o.id)) *w = o;
        if (g.drag == Drag::Move)
            for (const Widget& o : g.multi0)
                if (Widget* w = findWidget(s, o.id)) { *w = o; g.needsBuild = true; }
        if (g.drag == Drag::Guide && g.guideIdx >= 0) {
            auto& gv = g.guideV ? g.doc.guidesV : g.doc.guidesH;
            if (g.guideIdx < (int)gv.size()) gv[g.guideIdx] = g.guideFrom;
        }
        g.drag = Drag::None;
        g.tplType = -1;
    }
    if (g.drag == Drag::Guide) dragGuide();
    if (g.drag == Drag::Marquee) dragMarquee();
    if (g.drag == Drag::Pan) {
        g.org += io.MouseDelta;
        O = C0 + g.org;
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle) && !ImGui::IsMouseDown(0)) {
            g.drag = Drag::None;
            g.org = ImFloor(g.org + ImVec2(0.5f, 0.5f));
        }
    } else if (g.drag == Drag::Move && selW && g.multi0.empty() && flexParentOf(s, *selW)) {
        dragFlex();
    } else if (g.drag == Drag::Move && selW) {
        dragMove();
    } else if (g.drag == Drag::Resize && selW) {
        dragResize();
    } else if (g.drag == Drag::Create) {
        dragCreate();
    }
    if (g.drag == Drag::Template && !ImGui::IsMouseDown(0)) dropTemplate();
}

// 안내선: 자로 되돌리면 지운다
void Frame::dragGuide() {
    float v = g.guideV ? md.x : md.y;
    v = roundf(v);
    if (g.snapGrid && !io.KeyCtrl) v = gridSnap(v, 0);
    const int iv = (int)v;
    auto& gv = g.guideV ? g.doc.guidesV : g.doc.guidesH;
    if (g.guideIdx >= 0 && g.guideIdx < (int)gv.size()) gv[g.guideIdx] = iv;
    else g.create0 = g.guideV ? ImVec2(v, 0) : ImVec2(0, v);
    ImGui::SetMouseCursor(g.guideV ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
    if (!ImGui::IsMouseDown(0)) {
        const bool backToRuler = g.guideV ? m.x < FR0.x : m.y < FR0.y;
        char b[64];
        if (g.guideIdx < 0) {
            if (!backToRuler) {
                gv.push_back(iv);
                snprintf(b, sizeof b, "안내선 %s %d", g.guideV ? "x" : "y", iv);
                commit(b);
            }
        } else if (g.guideIdx < (int)gv.size()) {
            if (backToRuler) {
                gv.erase(gv.begin() + g.guideIdx);
                commit("안내선 삭제");
            } else if (iv != g.guideFrom) {
                snprintf(b, sizeof b, "안내선 %s %d → %d", g.guideV ? "x" : "y", g.guideFrom, iv);
                commit(b);
            }
        }
        g.drag = Drag::None;
        g.guideIdx = -1;
    }
}

// 영역 선택: 상자 안에 다 든 것을 고른다
void Frame::dragMarquee() {
    if (!g.moved && ImLengthSqr(m - g.mouse0) > px(3) * px(3)) g.moved = true;
    if (!ImGui::IsMouseDown(0)) {
        if (!g.moved) {
            if (!g.marqAdd) setSelection({g.marqClick});
        } else {
            const float L = std::min(g.create0.x, md.x), T = std::min(g.create0.y, md.y);
            const float R = std::max(g.create0.x, md.x), B = std::max(g.create0.y, md.y);
            std::vector<int> got;
            for (const Widget& w : s.widgets) {
                if (w.locked || hiddenChain(s, w.id) || folded(s, w.id)) continue;
                const Rect* r0 = rectOf(w.id);
                if (!r0 || r0->x1 < L || r0->y1 < T || r0->x2 + 1 > R || r0->y2 + 1 > B) continue;
                bool under = false;   // 부모가 이미 들어 있으면 부모만
                for (int p = w.parent; p && !under; ) {
                    if (std::find(got.begin(), got.end(), p) != got.end()) under = true;
                    const Widget* pw = findWidget(s, p);
                    p = pw ? pw->parent : 0;
                }
                if (!under) got.push_back(w.id);
            }
            std::vector<int> v = g.marqAdd ? selection() : std::vector<int>();
            for (int id : got) if (std::find(v.begin(), v.end(), id) == v.end()) v.push_back(id);
            setSelection(v);
        }
        g.drag = Drag::None;
    }
}

// Grid 안의 위젯: 마우스 아래의 셀로 옮긴다(스팬은 그대로, 트랙 밖으로 나가지 않게)
void Frame::dragGrid() {
    const Widget* gp = gridParentOf(s, *selW);
    if (!g.moved && ImLengthSqr(m - g.mouse0) > px(3) * px(3)) g.moved = true;
    g.gridCol = g.gridRow = -1;
    if (g.moved && gp) {
        const GridLines gl = gridLines(s, *gp, lvhost::contentRect(gp->id), lvhost::coords());
        auto pickTrack = [](const std::vector<int>& at, const std::vector<int>& size, float v) {
            int best = 0;
            float bd = 1e9f;
            for (int k = 0; k < (int)at.size(); k++) {
                const float c = at[k] + size[k] * 0.5f, d = fabsf(v - c);
                if (v >= at[k] && v < at[k] + size[k]) return k;
                if (d < bd) { bd = d; best = k; }
            }
            return best;
        };
        g.gridCol = std::min(pickTrack(gl.x, gl.w, md.x), std::max(0, (int)gl.x.size() - std::max(1, selW->x2.cellColSpan)));
        g.gridRow = std::min(pickTrack(gl.y, gl.h, md.y), std::max(0, (int)gl.y.size() - std::max(1, selW->x2.cellRowSpan)));
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    if (!ImGui::IsMouseDown(0)) {
        if (g.moved && g.gridCol >= 0 && (g.gridCol != selW->x2.cellCol || g.gridRow != selW->x2.cellRow)) {
            selW->x2.cellCol = g.gridCol;
            selW->x2.cellRow = g.gridRow;
            char nb[96];
            snprintf(nb, sizeof nb, "%s 셀 %d,%d", selW->name.c_str(), g.gridCol, g.gridRow);
            commit(nb);
        }
        g.gridCol = g.gridRow = -1;
        g.drag = Drag::None;
    }
}

void Frame::dragFlex() {
    if (gridParentOf(s, *selW)) { dragGrid(); return; }
    // 배치 안의 위젯: 자리는 LVGL이 정하므로 끌면 순서를 바꾼다
    const Widget* fp = flexParentOf(s, *selW);
    const bool row = flexRow(fp->x2.flex);
    if (!g.moved && ImLengthSqr(m - g.mouse0) > px(3) * px(3)) g.moved = true;
    g.flexTarget = 0;
    if (g.moved) {
        float best = 1e9f;
        for (const Widget& o : s.widgets) {
            if (o.parent != selW->parent || o.id == selW->id) continue;
            const Rect* r = rectOf(o.id);
            if (!r) continue;
            const float cx = (r->x1 + r->x2 + 1) * 0.5f, cy = (r->y1 + r->y2 + 1) * 0.5f;
            const float d2 = (md.x - cx) * (md.x - cx) + (md.y - cy) * (md.y - cy);
            if (d2 < best) { best = d2; g.flexTarget = o.id; g.flexMode = (row ? md.x > cx : md.y > cy) ? 1 : 0; }
        }
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    if (!ImGui::IsMouseDown(0)) {
        if (g.moved && g.flexTarget) {
            const std::string n = selW->name;
            if (moveSubtree(s, selW->id, g.flexTarget, g.flexMode)) commit(n + " 순서 변경");
        }
        g.flexTarget = 0;
        g.drag = Drag::None;
    }
}

// 옮기기: 다른 위젯·안내선·격자에 붙고, Shift는 한 방향만
void Frame::dragMove() {
    ImVec2 dd = (m - g.mouse0) / Z;
    if (!g.moved && ImLengthSqr(m - g.mouse0) > px(3) * px(3)) g.moved = true;
    if (g.moved) {
        bool lockX = false, lockY = false;
        if (io.KeyShift) { if (fabsf(dd.x) > fabsf(dd.y)) { dd.y = 0; lockY = true; } else { dd.x = 0; lockX = true; } }
        float w = (float)rw(g.r0), h = (float)rh(g.r0);
        float nx = g.r0.x1 + dd.x, ny = g.r0.y1 + dd.y;
        std::vector<EdgeCand> cx, cy;
        if (!io.KeyCtrl) {
            gatherCands(selW->id, selW->parent, true, cx);
            gatherCands(selW->id, selW->parent, false, cy);
            float d;
            float ex[3] = {nx, nx + w * 0.5f, nx + w};
            if (!lockX) { if (snapValue(cx, ex, 3, d)) nx += d; else if (g.snapGrid) nx = gridSnap(nx, (float)g.cont0.x1); }
            float ey[3] = {ny, ny + h * 0.5f, ny + h};
            if (!lockY) { if (snapValue(cy, ey, 3, d)) ny += d; else if (g.snapGrid) ny = gridSnap(ny, (float)g.cont0.y1); }
        }
        nx = roundf(nx); ny = roundf(ny);
        if (!io.KeyCtrl) {
            float fx[3] = {nx, nx + w * 0.5f, nx + w}, fy[3] = {ny, ny + h * 0.5f, ny + h};
            addGuides(cx, fx, 3, true, ny, ny + h);
            addGuides(cy, fy, 3, false, nx, nx + w);
        }
        int nxI = g.w0.x + ((int)nx - g.r0.x1), nyI = g.w0.y + ((int)ny - g.r0.y1);
        if (nxI != selW->x || nyI != selW->y) {
            selW->x = nxI; selW->y = nyI;
            for (const Widget& o : g.multi0)   // 함께 고른 것도 같은 만큼
                if (Widget* ow = findWidget(s, o.id)) { ow->x = o.x + (nxI - g.w0.x); ow->y = o.y + (nyI - g.w0.y); }
            g.needsBuild = true;
        }
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    if (!ImGui::IsMouseDown(0)) {
        if (g.moved && (selW->x != g.w0.x || selW->y != g.w0.y)) {
            char b[96];
            if (g.multi0.empty()) snprintf(b, sizeof b, "%s 이동 (%+d, %+d)", selW->name.c_str(), selW->x - g.w0.x, selW->y - g.w0.y);
            else snprintf(b, sizeof b, "위젯 %d개 이동 (%+d, %+d)", (int)g.multi0.size() + 1, selW->x - g.w0.x, selW->y - g.w0.y);
            commit(b);
        }
        g.multi0.clear();
        g.drag = Drag::None;
    }
}

// 크기: Shift는 비율 유지
void Frame::dragResize() {
    ImVec2 dd = (m - g.mouse0) / Z;
    int h = g.handle;
    bool mL = h == 0 || h == 6 || h == 7, mR = h == 2 || h == 3 || h == 4;
    bool mT = h == 0 || h == 1 || h == 2, mB = h == 4 || h == 5 || h == 6;
    float L = (float)g.r0.x1, T = (float)g.r0.y1, R = (float)g.r0.x2 + 1, B = (float)g.r0.y2 + 1;
    if (mL) L += dd.x;
    if (mR) R += dd.x;
    if (mT) T += dd.y;
    if (mB) B += dd.y;
    // Shift(모서리)나 묶음: 비율 유지. 묶음은 한 덩어리 그림이라 변을 끌어도 비율을 지킨다
    const bool group = isGroupBox(g.w0), square = keepsSquare(g.w0);   // 둥근 스케일은 늘 정사각형
    const bool keepRatio = group || square || (io.KeyShift && h % 2 == 0);
    const float ar = square ? 1.f : (float)rw(g.r0) / std::max(1, rh(g.r0));
    auto fixRatio = [&]() {
        float nw = R - L, nh = B - T;
        const bool wDrives = (mL || mR) && (!(mT || mB) || fabsf(nw / ar) > fabsf(nh));
        if (wDrives) nh = nw / ar; else nw = nh * ar;
        if (mL) L = R - nw; else R = L + nw;
        if (mT) T = B - nh; else B = T + nh;
    };
    if (keepRatio) fixRatio();
    std::vector<EdgeCand> cx, cy;
    if (!io.KeyCtrl) {
        gatherCands(selW->id, selW->parent, true, cx);
        gatherCands(selW->id, selW->parent, false, cy);
        float d;
        auto snapE = [&](float& e, std::vector<EdgeCand>& c, float origin) {
            if (snapValue(c, &e, 1, d)) e += d;
            else if (g.snapGrid) e = gridSnap(e, origin);
        };
        if (mL) snapE(L, cx, (float)g.cont0.x1);
        if (mR) snapE(R, cx, (float)g.cont0.x1);
        if (mT) snapE(T, cy, (float)g.cont0.y1);
        if (mB) snapE(B, cy, (float)g.cont0.y1);
        if (keepRatio) fixRatio();   // 붙은 변을 따라 다른 변도
    }
    L = roundf(L); R = roundf(R); T = roundf(T); B = roundf(B);
    if (R - L < 4) { if (mL) L = R - 4; else R = L + 4; }
    if (B - T < 4) { if (mT) T = B - 4; else B = T + 4; }
    if (!io.KeyCtrl) {
        float ex[2] = {mL ? L : R, mR ? R : L};
        float ey[2] = {mT ? T : B, mB ? B : T};
        addGuides(cx, ex, (mL || mR) ? 1 : 0, true, T, B);
        addGuides(cy, ey, (mT || mB) ? 1 : 0, false, L, R);
    }
    int nw = (int)(R - L), nh = (int)(B - T);
    int nx = (int)L - g.cont0.x1 - alignAnchor(selW->align, false, rw(g.cont0), nw);
    int ny = (int)T - g.cont0.y1 - alignAnchor(selW->align, true, rh(g.cont0), nh);
    if (nw != selW->w || nh != selW->h || nx != selW->x || ny != selW->y || selW->autoSize) {
        selW->w = nw; selW->h = nh; selW->x = nx; selW->y = ny; selW->autoSize = false;
        if (group) scaleGroupKids(s, g.kids0, 0.5 * ((double)nw / std::max(1, rw(g.r0)) + (double)nh / std::max(1, rh(g.r0))));   // 안의 것도 함께
        g.needsBuild = true;
    }
    ImGui::SetMouseCursor(handleCursor(h));
    if (!ImGui::IsMouseDown(0)) {
        if (selW->w != rw(g.r0) || selW->h != rh(g.r0) || selW->x != g.w0.x || selW->y != g.w0.y) {
            char b[96];
            snprintf(b, sizeof b, "%s 크기 %d×%d", selW->name.c_str(), selW->w, selW->h);
            commit(b);
        }
        g.drag = Drag::None;
    }
}

// 그리기 도구: 끌어서 새 위젯. 끌지 않고 누르기만 하면 기본 크기
void Frame::dragCreate() {
    if (!ImGui::IsMouseDown(0)) {
        ImVec2 p1 = ImFloor(md + ImVec2(0.5f, 0.5f));
        if (g.snapGrid && !io.KeyCtrl) p1 = ImVec2(gridSnap(p1.x, 0), gridSnap(p1.y, 0));
        WType t = (WType)g.armed;
        const TypeInfo& ti = typeInfo(t);
        float L = std::min(g.create0.x, p1.x), T = std::min(g.create0.y, p1.y);
        float R = std::max(g.create0.x, p1.x), B = std::max(g.create0.y, p1.y);
        bool clickOnly = (R - L) < 4 && (B - T) < 4;
        if (clickOnly) { L = g.create0.x; T = g.create0.y; R = L + ti.defW; B = T + ti.defH; }
        if (t == WType::Scale) { const float side = std::max(R - L, B - T); R = L + side; B = T + side; }   // 새 스케일은 둥근 모양: 정사각형
        int parent = holderFor(s, hitTest(ImVec2(L, T), true), t);
        Rect cont = lvhost::contentRect(parent);
        int id = addWidget(g.doc, s, t, parent, (int)L - cont.x1, (int)T - cont.y1, (int)(R - L), (int)(B - T));
        if (!clickOnly) findWidget(s, id)->autoSize = false;
        selectWidget(id);
        commit(findWidget(s, id)->name + " 추가");
        if (!io.KeyShift) g.armed = -1;
        g.drag = Drag::None;
    }
}

// 위젯 목록에서 끌어 놓기
void Frame::dropTemplate() {
    if (canvasHover && g.tplType >= 0) {
        const TypeInfo& ti = typeInfo((WType)g.tplType);
        ImVec2 p = ImFloor(md - ImVec2(ti.defW * 0.5f, ti.defH * 0.5f) + ImVec2(0.5f, 0.5f));
        if (g.snapGrid && !io.KeyCtrl) p = ImVec2(gridSnap(p.x, 0), gridSnap(p.y, 0));
        int parent = holderFor(s, hitTest(md, true), (WType)g.tplType);
        Rect cont = lvhost::contentRect(parent);
        int id = addWidget(g.doc, s, (WType)g.tplType, parent, (int)p.x - cont.x1, (int)p.y - cont.y1, ti.defW, ti.defH);
        selectWidget(id);
        commit(findWidget(s, id)->name + " 추가");
    }
    g.drag = Drag::None;
    g.tplType = -1;
}

void Frame::afterDrag() {
    // 모델이 바뀌었으면 즉시 다시 렌더 (겹쳐 그리는 표시가 한 프레임 밀리지 않게)
    if (g.needsBuild && !g.sim) rebuildNow();
    selW = selWidget();
    selR = g.sel ? rectOf(g.sel) : nullptr;
    if (selR) scrRect(*selR, sa, sb);

    // 커서
    if (g.drag == Drag::None && canvasHover) {
        if (space) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        else if (g.armed >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_None);
        else if (handleHover >= 0) ImGui::SetMouseCursor(handleCursor(handleHover));
        else if (guideHover >= 0) ImGui::SetMouseCursor(guideHoverV ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
        else if (g.hover && isSelected(g.hover)) {
            const Widget* hw = findWidget(s, g.hover);
            if (hw && !pinned(*hw)) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }
    }
    if (g.drag == Drag::None && !g.sim && (onTopRuler || onLeftRuler)) {
        ImGui::SetMouseCursor(onLeftRuler ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
        tooltip(onLeftRuler ? "드래그해서 세로 안내선 만들기" : "드래그해서 가로 안내선 만들기");
    }
    if (g.drag == Drag::Create) ImGui::SetMouseCursor(ImGuiMouseCursor_None);
}

}  // namespace canvas
