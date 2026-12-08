// UI 키트: 컨트롤(풍선 도움말, 섹션 머리, 숫자·글자·선택 필드, 스위치, 탭, 정렬 기준점)과 패널 도우미
#include "fontgen.h"
#include "ui.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

// ───────────────────────── 컨트롤 ─────────────────────────
void tooltip(const char* text, const char* shortcut) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(8), px(5)));
    ImGui::BeginTooltip();
    pushFont(F.ui, 14);
    ImGui::PushTextWrapPos(px(360));   // 긴 설명은 접어서
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (shortcut) {
        ImGui::SameLine();
        pushFont(F.mono, 12);
        ImGui::TextColored(v4(col::ink3), "%s", shortcut);
        ImGui::PopFont();
    }
    ImGui::PopFont();
    ImGui::EndTooltip();
    ImGui::PopStyleVar();
}

// 섹션 머리: "01 치수" 가는 한글, 넓은 자간, 흑연 실선
// fold: 머리를 누르면 접고 편다. 접힌 섹션은 숨은선(점선)으로 그린다. 반환: 펼쳐져 있는가
static ImGuiStorage s_folded;   // 창 + 섹션 → 접힘 (프로그램을 켜 둔 동안)
static ImGuiID foldKey(const char* num, const char* title) {
    return ImHashStr(title, 0, ImHashStr(num ? num : "", 0, ImGui::GetCurrentWindow()->ID));
}
void sectionUnfold(const char* num, const char* title) { s_folded.SetBool(foldKey(num, title), false); }
bool sectionHeader(const char* num, const char* title, const char* aside, bool fold, const char* tip, bool startFolded) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = px(28);
    const float base = p.y + px(20);   // 공통 글줄
    bool open = true, hv = false;
    if (fold) {
        const ImGuiID key = foldKey(num, title);
        open = !s_folded.GetBool(key, startFolded);   // startFolded: 고급 섹션은 접힌 채로 시작한다
        ImGui::PushID(title);
        ImGui::SetNextItemAllowOverlap();   // 머리 위에 놓인 링크(스타일 연결 등)가 먼저 눌린다
        if (ImGui::InvisibleButton("##fold", ImVec2(w, open ? h + px(6) : h))) { open = !open; s_folded.SetBool(key, !open); }
        hv = ImGui::IsItemHovered();
        if (tip) tooltip(tip);
        ImGui::PopID();
        if (hv) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            dl->AddRectFilled(p, p + ImVec2(w, h), alpha(col::hover, 0.7f));
        }
    }
    // 아이콘 + 제목 + 접기 세모. 제목 아래는 굵은 표식, 나머지는 가는 선(색인 탭처럼 읽힌다). num은 접힘 상태의 열쇠로만 쓴다
    const ImU32 tc = open ? col::ink : col::ink2;
    float nx = p.x;
    const int icon = sectionIconFor(title);
    if (icon >= 0) {
        uiIcon(dl, icon, ImVec2(p.x + px(9), p.y + px(13)), hv ? col::ink : tc);
        nx += px(24);
    }
    const float tw = textW(F.med, 15, title, 0.4f);
    textAt(dl, F.med, 15, ImVec2(nx, base - px(15.5f)), tc, title, 0.4f);
    float markEnd = nx + tw + px(6);
    if (fold) {   // 펼침 ▾ / 접힘 ▸
        ImVec2 c(nx + tw + px(10), base - px(6.5f));
        const ImU32 cc = hv ? col::ink : col::ink3;
        const float a = px(3.5f), b = px(2.f);
        if (open) dl->AddTriangleFilled(c + ImVec2(-a, -b), c + ImVec2(a, -b), c + ImVec2(0, a - b + px(1)), cc);
        else dl->AddTriangleFilled(c + ImVec2(-b, -a), c + ImVec2(-b, a), c + ImVec2(a - b + px(1), 0), cc);
        markEnd = c.x + px(9);
    }
    if (aside) {   // 자리가 모자라면(좁은 패널) 그리지 않는다
        const float aw = textW(F.ui, 14, aside);
        if (p.x + w - aw > markEnd + px(8)) textAt(dl, F.ui, 14, ImVec2(p.x + w - aw, base - px(14)), col::ink3, aside);
    }
    const float ly = floorf(p.y + h) - 0.5f;
    if (open) {
        dl->AddRectFilled(ImVec2(p.x, ly - px(1.5f)), ImVec2(ImMin(markEnd, p.x + w), ly + 0.5f), col::ink);
        dl->AddLine(ImVec2(ImMin(markEnd, p.x + w), ly), ImVec2(p.x + w, ly), col::hair2);
    } else dashLine(dl, ImVec2(p.x, ly), ImVec2(p.x + w, ly), hv ? col::ink2 : col::hair2, px(6), px(3));
    if (!fold) ImGui::Dummy(ImVec2(w, h + px(6)));
    return open;
}

// 섹션 머리 오른쪽의 개수와 + 단추(머리의 접기 단추 위에 겹쳐 놓는다). 빈 섹션은 머리 한 줄만 남고, 추가는 여기서 한다
bool headerPlus(const char* id, ImVec2 hp, float W, const char* count, const char* tip) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 back = ImGui::GetCursorScreenPos();
    const float s = px(22);
    const ImVec2 a = ImFloor(ImVec2(hp.x + W - s, hp.y + px(3)));
    ImGui::SetCursorScreenPos(a);
    const bool hit = ImGui::InvisibleButton(id, ImVec2(s, s));
    const bool hv = ImGui::IsItemHovered();
    if (hv) { dl->AddRectFilled(a, a + ImVec2(s, s), col::press); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
    const ImVec2 c = a + ImVec2(s, s) * 0.5f;
    dl->AddLine(c - ImVec2(px(5), 0), c + ImVec2(px(5), 0), hv ? col::ink : col::ink2, 1.3f);
    dl->AddLine(c - ImVec2(0, px(5)), c + ImVec2(0, px(5)), hv ? col::ink : col::ink2, 1.3f);
    tooltip(tip);
    if (count) textAt(dl, F.ui, 14, ImVec2(a.x - px(8) - textW(F.ui, 14, count), hp.y + px(6)), col::ink3, count);
    ImGui::SetCursorScreenPos(back);
    return hit;
}

// 설명이 달린 목록 줄(comboField 안에서): 이름(진하게) · 한 줄 설명(흐리게), mark면 오른쪽에 빨간 점.
// 낱말만으로는 뜻을 알 수 없는 선택지(상태, 파트, 동작 종류 등)에 쓴다
bool describedItem(const char* name, const char* what, bool mark, bool selected) {
    const ImVec2 rp = ImGui::GetCursorScreenPos();
    ImGui::PushID(name);
    const bool hit = ImGui::Selectable("##pick", selected, 0, ImVec2(0, px(20)));   // 폭 0: 목록의 안쪽 폭만큼(다른 목록과 같다)
    ImGui::PopID();
    ImDrawList* pd = ImGui::GetWindowDrawList();
    const float nw = textW(F.med, 15, name);
    textAt(pd, F.med, 15, rp + ImVec2(px(2), px(0)), col::ink, name);
    textAt(pd, F.ui, 14, rp + ImVec2(px(2) + nw + px(10), px(1)), col::ink3, what);
    if (mark) pd->AddCircleFilled(ImVec2(ImGui::GetItemRectMax().x - px(8), rp.y + px(10)), px(2.5f), col::red);
    return hit;
}
// 목록의 폭을 가장 긴 줄(이름 + 설명 + 빨간 점)에 맞춰 미리 잡는다. 첫 줄을 그리기 전에 부른다
void describedItemsWidth(const char* const* names, const char* const* whats, int n) {
    float w = 0;
    for (int k = 0; k < n; k++) w = std::max(w, textW(F.med, 15, names[k]) + textW(F.ui, 14, whats[k]));
    ImGui::Dummy(ImVec2(w + px(40), 0));
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);   // 폭만 잡고 줄은 차지하지 않는다
}

// 필드 이름: 왼쪽 열. mark = 기본값을 덮어쓴 속성(빨간 표시)
void fieldLabel(const char* label, bool mark) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = px(26);
    if (mark) dl->AddRectFilled(ImVec2(p.x - px(8), p.y + px(8)), ImVec2(p.x - px(6), p.y + h - px(8)), col::red);
    textAt(dl, F.ui, 15, ImVec2(p.x, p.y + px(4)), mark ? col::ink : col::ink2, label);
    ImGui::Dummy(ImVec2(std::max(px(96), textW(F.ui, 15, label) + px(10)), h));   // 긴 이름은 칸을 밀어낸다(겹치지 않게)
    ImGui::SameLine(0, 0);
}

// 끌어서 바꾸는 숫자 필드. 반환: 0 없음, 1 변경 중, 2 확정
static double stepOf(int dec) { double s = 1; for (int i = 0; i < dec; i++) s /= 10; return s; }
static double roundTo(double v, int dec) { const double k = 1 / stepOf(dec); return floor(v * k + 0.5) / k; }

// 숫자 칸(정수·실수 공용): 좌우로 드래그해서 바꾸고, 클릭해서 입력한다. dec: 소수 자리(0이면 정수)
static int scrubNum(const char* id, const char* label, double* v, double vmin, double vmax, int dec, float width, bool dim) {
    static ImGuiID editing = 0, dragging = 0;
    static double startVal = 0;
    static float accum = 0;
    static char buf[32];
    static bool focusSet = false;
    static int editFrame = 0;
    if (editing && ImGui::GetFrameCount() - editFrame > 1) editing = 0;   // 필드가 사라졌으면 입력 상태도 버린다
    ImGuiID gid = ImGui::GetID(id);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = px(26);
    const float lw = label && *label ? textW(F.med, 14, label) + px(10) : 0.f;
    int result = 0;

    if (editing == gid) {
        editFrame = ImGui::GetFrameCount();
        dl->AddRectFilled(ImVec2(p.x + lw, p.y + px(1)), ImVec2(p.x + width, p.y + h), col::wellHi);
        ImGui::SetCursorScreenPos(ImVec2(p.x + lw, p.y));
        ImGui::SetNextItemWidth(width - lw);
        if (!focusSet) { ImGui::SetKeyboardFocusHere(); focusSet = true; }
        pushFont(F.mono, 13);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(3), px(5)));
        bool enter = ImGui::InputText("##edit", buf, sizeof buf,
                                      ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CharsScientific |
                                          ImGuiInputTextFlags_AutoSelectAll);
        ImGui::PopStyleVar();
        ImGui::PopFont();
        bool done = enter || ImGui::IsItemDeactivated();
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { editing = 0; done = false; }
        if (done) {
            double nv = ImClamp(dec ? atof(buf) : (double)atoi(buf), vmin, vmax);
            nv = roundTo(nv, dec);
            if (nv != *v) { *v = nv; result = 2; }
            editing = 0;
        }
        textAt(dl, F.med, 14, ImVec2(p.x, p.y + px(5)), col::ink2, label);
        dl->AddLine(ImVec2(p.x, p.y + h - 0.5f), ImVec2(p.x + width, p.y + h - 0.5f), col::red);
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(ImVec2(width, h));
        return result;
    }

    ImGui::InvisibleButton(id, ImVec2(width, h));
    bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    if (hov || act) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (ImGui::IsItemActivated()) { startVal = *v; accum = 0; dragging = 0; }
    if (act) {
        float dx = ImGui::GetIO().MouseDelta.x;
        if (dragging != gid && fabsf(ImGui::GetMouseDragDelta(0).x) > px(3)) dragging = gid;
        if (dragging == gid) {
            accum += dx / px(3.f) * (ImGui::GetIO().KeyShift ? 10.f : 1.f);
            double nv = ImClamp(roundTo(startVal + (int)accum * stepOf(dec), dec), vmin, vmax);
            if (nv != *v) { *v = nv; result = 1; }
        }
    }
    if (ImGui::IsItemDeactivated()) {
        if (dragging == gid) {
            if (*v != startVal) result = 2;
            dragging = 0;
        } else {
            editing = gid;
            editFrame = ImGui::GetFrameCount();
            focusSet = false;
            snprintf(buf, sizeof buf, "%.*f", dec, *v);
        }
    }
    // 그리기
    ImU32 lc = dim ? col::ink3 : col::ink2;
    if (hov || act) dl->AddRectFilled(ImVec2(p.x + lw, p.y + px(1)), ImVec2(p.x + width, p.y + h), col::well);   // 올리면 값 칸이 밝아진다(평소에는 밑줄만)
    if (lw > 0) textAt(dl, F.med, 14, ImVec2(p.x, p.y + px(5)), lc, label);
    char vb[32];
    snprintf(vb, sizeof vb, "%.*f", dec, *v);
    float vw = textW(F.mono, 13, vb);
    textAt(dl, F.mono, 13, ImVec2(p.x + width - vw - px(3), p.y + px(5)), dim ? col::ink3 : col::ink, vb);
    ImU32 uc = act ? col::red : hov ? col::ink2 : col::hair2;
    dl->AddLine(ImVec2(p.x, p.y + h - 0.5f), ImVec2(p.x + width, p.y + h - 0.5f), uc);
    if (hov || act) {
        // 스케일 자 눈금: 값에 따라 미끄러진다
        float step = px(4);
        float off = fmodf((float)(*v / stepOf(dec)) * px(1.5f), step);
        if (off < 0) off += step;
        for (float x = p.x + lw + off; x < p.x + width; x += step) {
            int k = (int)((x - p.x - lw - off) / step + 0.5f);
            float tl = (k % 5 == 0) ? px(4) : px(2);
            dl->AddLine(ImVec2(x, p.y + h - 1 - tl), ImVec2(x, p.y + h - 1), alpha(act ? col::red : col::ink3, 0.7f));
        }
    }
    return result;
}

int scrubInt(const char* id, const char* label, int* v, int vmin, int vmax, float width, bool dim) {
    double d = *v;
    const int r = scrubNum(id, label, &d, vmin, vmax, 0, width, dim);
    *v = (int)d;
    return r;
}

int scrubFloat(const char* id, const char* label, double* v, double vmin, double vmax, int decimals, float width, bool dim) {
    return scrubNum(id, label, v, vmin, vmax, std::clamp(decimals, 0, 6), width, dim);
}

// 가는 선 버튼. kind: 0 보통, 1 주요(빨간 연필), 2 테두리 없음
bool lineButton(const char* label, ImVec2 size, int kind, const char* hint) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImFont* f = F.med;
    float tw = textW(f, 15, label);
    float hw = hint ? textW(F.mono, 11, hint) + px(8) : 0.f;
    if (size.x <= 0) size.x = tw + hw + px(24);
    if (size.y <= 0) size.y = px(30);
    bool r = ImGui::InvisibleButton(label, size);
    bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    float push = act ? px(1) : 0.f;
    ImU32 border = kind == 1 ? col::red : (hov ? col::ink2 : col::hair2);
    ImU32 text = kind == 1 ? col::red : col::ink;
    if (hov) dl->AddRectFilled(p, p + size, act ? col::press : col::hover);
    if (kind != 2) dl->AddRect(p + ImVec2(0, push), p + size + ImVec2(0, push), border, 0, kind == 1 ? px(1.4f) : 1.f);
    float th = textH(f, 15);
    float x = p.x + (size.x - tw - hw) * 0.5f;
    textAt(dl, f, 15, ImVec2(x, p.y + (size.y - th) * 0.5f + push), text, label);
    if (hint) textAt(dl, F.mono, 11, ImVec2(x + tw + px(8), p.y + (size.y - th) * 0.5f + px(3) + push), col::ink3, hint);
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return r;
}

bool textLink(const char* label, ImU32 c) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float tw = textW(F.med, 14, label);
    float th = textH(F.med, 14);
    bool r = ImGui::InvisibleButton(label, ImVec2(tw, th + px(4)));
    bool hov = ImGui::IsItemHovered();
    textAt(dl, F.med, 14, p, hov ? col::red : c, label);
    if (hov) {
        dl->AddLine(ImVec2(p.x, p.y + th + px(1)), ImVec2(p.x + tw, p.y + th + px(1)), col::red);
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    return r;
}

// 상태 탭: 선택은 흑연 + 빨간 밑줄, 덮어쓴 상태엔 빨간 점
bool segTabs(const char* id, const char* const* items, int n, int* sel, const bool* marks) {
    ImGui::PushID(id);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool changed = false;
    ImVec2 start = ImGui::GetCursorScreenPos();
    float total = ImGui::GetContentRegionAvail().x;
    float x = start.x;
    const float h = px(28);
    for (int i = 0; i < n; i++) {
        float tw = textW(F.med, 14, items[i]);
        float w = tw + px(16);
        ImGui::SetCursorScreenPos(ImVec2(x, start.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##t", ImVec2(w, h))) { *sel = i; changed = true; }
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();
        bool on = *sel == i;
        textAt(dl, F.med, 14, ImVec2(x + px(8), start.y + px(5)), on ? col::ink : hov ? col::ink : col::ink2, items[i]);
        if (on) dl->AddRectFilled(ImVec2(x + px(4), start.y + h - px(2)), ImVec2(x + w - px(4), start.y + h), col::red);
        if (marks && marks[i]) dl->AddCircleFilled(ImVec2(x + w - px(4), start.y + px(7)), px(2.2f), col::red);
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        x += w;
    }
    dl->AddLine(ImVec2(start.x, start.y + h - 0.5f), ImVec2(start.x + total, start.y + h - 0.5f), col::hair);
    ImGui::SetCursorScreenPos(start);
    ImGui::Dummy(ImVec2(total, h + px(4)));
    ImGui::PopID();
    return changed;
}

// 제도 스위치: 가는 사각 트랙 + 사각 노브
bool toggleField(const char* id, bool* v) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = px(26), tw = px(30), th = px(14);
    bool r = ImGui::InvisibleButton(id, ImVec2(tw + px(4), h));
    if (r) *v = !*v;
    bool hov = ImGui::IsItemHovered();
    if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImVec2 a = ImFloor(ImVec2(p.x, p.y + (h - th) * 0.5f)), b = a + ImVec2(tw, th);
    // 켜짐은 트랙을 흑연으로 채우고 노브를 오른쪽에, 꺼짐은 빈 트랙에 테두리 노브를 왼쪽에: 한눈에 갈린다
    if (*v) dl->AddRectFilled(a, b, hov ? col::ink2 : col::ink);
    else dl->AddRect(a, b, hov ? col::ink : col::ink2);
    float k = th - px(4);
    float kx = *v ? b.x - px(2) - k : a.x + px(2);
    kx = floorf(kx);
    if (*v) dl->AddRectFilled(ImVec2(kx, a.y + px(2)), ImVec2(kx + k, a.y + px(2) + k), col::wellHi);
    else dl->AddRect(ImVec2(kx, a.y + px(2)), ImVec2(kx + k, a.y + px(2) + k), col::ink2);
    return r;
}

// 정렬 기준점 고르기: 3×3 점, 선택점에 빨간 기준선
bool alignPicker(const char* id, int* a) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float s = px(52);
    ImGui::InvisibleButton(id, ImVec2(s, s));
    bool hov = ImGui::IsItemHovered();
    bool changed = false;
    ImVec2 m = ImGui::GetIO().MousePos;
    int hi = -1;
    const float pad = px(9), step = (s - pad * 2) * 0.5f;
    for (int i = 0; i < 9; i++) {
        ImVec2 c(p.x + pad + (i % 3) * step, p.y + pad + (i / 3) * step);
        if (hov && fabsf(m.x - c.x) < step * 0.5f && fabsf(m.y - c.y) < step * 0.5f) hi = i;
    }
    if (hi >= 0 && ImGui::IsItemClicked()) { *a = hi; changed = true; }
    dl->AddRect(p, p + ImVec2(s, s), hov ? col::ink2 : col::hair2);
    ImVec2 sc(p.x + pad + (*a % 3) * step, p.y + pad + (*a / 3) * step);
    dl->AddLine(ImVec2(p.x + 1, sc.y), ImVec2(p.x + s - 1, sc.y), alpha(col::red, 0.5f));
    dl->AddLine(ImVec2(sc.x, p.y + 1), ImVec2(sc.x, p.y + s - 1), alpha(col::red, 0.5f));
    for (int i = 0; i < 9; i++) {
        ImVec2 c(p.x + pad + (i % 3) * step, p.y + pad + (i / 3) * step);
        if (i == *a) dl->AddCircleFilled(c, px(3.5f), col::red);
        else dl->AddCircleFilled(c, i == hi ? px(3.f) : px(1.8f), i == hi ? col::ink : col::ink3);
    }
    if (hi >= 0) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (hi != *a) tooltip(alignKo(hi));
    }
    return changed;
}

static void underline(bool active) {
    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    bool hov = ImGui::IsItemHovered();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(a.x, b.y - 0.5f), ImVec2(b.x, b.y - 0.5f),
                                        active ? col::red : hov ? col::ink2 : col::hair2);
}

int fieldText(const char* id, std::string* s, float width, const char* hint) {
    ImGui::SetNextItemWidth(width);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(3), px(5)));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, v4(col::well));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, v4(col::wellHi));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImGui::ColorConvertU32ToFloat4(col::ink3));
    bool edited = hint ? ImGui::InputTextWithHint(id, hint, s) : ImGui::InputText(id, s);
    int r = ImGui::IsItemDeactivatedAfterEdit() ? 2 : edited ? 1 : 0;
    underline(ImGui::IsItemActive());
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    return r;
}

int fieldMultiline(const char* id, std::string* s, float width, float height) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(6), px(5)));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(col::sheet));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImGui::ColorConvertU32ToFloat4(col::sheet));
    bool edited = ImGui::InputTextMultiline(id, s, ImVec2(width, height));
    int done = ImGui::IsItemDeactivatedAfterEdit() ? 2 : edited ? 1 : 0;
    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImGui::GetWindowDrawList()->AddRect(a, b, ImGui::IsItemActive() ? col::red : col::hair2);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    return done;
}

void endComboField() {
    ImGui::Unindent(px(8));
    ImGui::PopStyleVar();
    ImGui::EndCombo();
}
bool comboField(const char* id, const char* preview, float width) {
    ImGui::SetNextItemWidth(width);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(3), px(5)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(12), px(10)));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, v4(col::well));
    // 펼친 목록: 뒤의 내용과 섞이지 않게 흰 종이에 검은 테두리 (창 안에서 테두리를 꺼 둔 경우에도)
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(1.f, 0.995f, 0.98f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(col::ink2));
    bool open = ImGui::BeginCombo(id, preview, ImGuiComboFlags_HeightLarge | ImGuiComboFlags_NoArrowButton);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    if (!open) {
        ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        bool hv = ImGui::IsItemHovered();
        hline(dl, a.x, b.x, b.y - 1, hv ? col::ink2 : col::hair2);
        ImVec2 t(b.x - px(8), (a.y + b.y) * 0.5f);
        dl->AddTriangleFilled(t + ImVec2(-px(3.5f), -px(1.5f)), t + ImVec2(px(3.5f), -px(1.5f)), t + ImVec2(0, px(2.5f)), hv ? col::ink : col::ink2);
        if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);
    if (open) {   // 목록 줄 사이를 넉넉히, 글자는 테두리에서 조금 떨어지게 (endComboField에서 푼다)
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(8), px(10)));
        ImGui::Indent(px(8));
        // 고른 줄의 칠이 오른쪽 테두리까지 닿지 않게, 왼쪽 들여쓰기만큼 오른쪽도 비운다
        ImGui::GetCurrentWindow()->WorkRect.Max.x -= px(8);
    }
    return open;
}

// ───────────────────────── 패널 도우미 ─────────────────────────
void gap(float h) { ImGui::Dummy(ImVec2(1, px(h))); }

// 보조 설명 글(줄바꿈)
void noteText(const char* t) {
    pushFont(F.ui, 14);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col::ink2));
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(t);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

// 입력 칸의 결과: 1 편집 중(아직 개정 아님), 2 확정(개정으로 남긴다)
void handleField(int r, const std::string& note) {
    if (r == 1) { g.needsBuild = true; g.live = true; g.liveNote = note; g.liveSel = g.sel; }
    if (r == 2) commit(note);
}
