// UI 키트: 글꼴, ImGui 스타일, 글자. 제도 도구는 ui_kit_draw.cpp, 컨트롤은 ui_kit_controls.cpp, 색 고르기는 ui_kit_color.cpp
#include "fontgen.h"
#include "ui.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"
#include "stock.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

Fonts F;

ImU32 alpha(ImU32 c, float a) {
    int al = (int)(((c >> IM_COL32_A_SHIFT) & 0xFF) * ImClamp(a, 0.f, 1.f));
    return (c & ~IM_COL32_A_MASK) | ((ImU32)al << IM_COL32_A_SHIFT);
}
float easeOut(float t) {
    t = ImClamp(t, 0.f, 1.f);
    return 1.f - (1.f - t) * (1.f - t) * (1.f - t);
}

// ───────────────────────── 글꼴 ─────────────────────────
// size는 CSS처럼 em(px)로 다룬다. ImGui는 줄높이로 크기를 재므로 글꼴별 비율을 곱한다.
static float emScale(ImFont* f) { return f == F.mono ? 1.19f : f == F.head ? 1.50f : 1.20f; }

static std::vector<char> readFile(const std::string& path) {
    std::vector<char> d;
    if (FILE* f = _wfopen(utf8ToWide(path).c_str(), L"rb")) {
        fseek(f, 0, SEEK_END);
        d.resize(ftell(f));
        fseek(f, 0, SEEK_SET);
        if (fread(d.data(), 1, d.size(), f) != d.size()) d.clear();
        fclose(f);
    }
    return d;
}

// 라틴 글꼴에 한글을 합친다. krEm: 라틴 em 대비 한글 em 비율
static ImFont* addPair(const std::string& latin, std::vector<char>& kr, std::vector<char>& sym, float latinRatio, float krEm, bool krSpace = true) {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig a;
    a.OversampleH = 2;
    // 한글 사이의 빈칸이 너무 좁지 않게 빈칸은 한글 글꼴 것을 쓴다
    static const ImWchar noSpace[] = {0x20, 0x20, 0};
    if (krSpace) a.GlyphExcludeRanges = noSpace;
    ImFont* f = io.Fonts->AddFontFromFileTTF(latin.c_str(), 16.f, &a);
    ImFontConfig b;
    b.MergeMode = true;
    b.PixelSnapH = true;              // 한글은 획과 자리를 픽셀에 맞춘다(번지지 않게)
    b.FontLoader = vellumFontLoader();
    b.FontDataOwnedByAtlas = false;   // 한글 글꼴은 메모리에 한 벌만
    float size = 16.f * (1.5f * krEm) / latinRatio;
    io.Fonts->AddFontFromMemoryTTF(kr.data(), (int)kr.size(), size, &b);
    b.FontLoader = nullptr;
    b.PixelSnapH = false;
    if (!sym.empty()) io.Fonts->AddFontFromMemoryTTF(sym.data(), (int)sym.size(), 16.f * 0.98f / latinRatio, &b);   // LVGL 기호
    return f;
}

void uiInit(float dpi, const std::string& assets) {
    g.S = dpi;
    const std::string dir = assets + "/fonts/";
    static std::vector<char> krLight, sym;
    sym = readFile(dir + "HigenisSymbols.ttf");
    std::vector<char>& krRegular = fontgen::data();   // 내보내기용으로 읽어 둔 것을 함께 쓴다
    krLight = readFile(dir + "IBMPlexSansKR-Light.ttf");
    F.ui = addPair(dir + "BarlowCondensed-Regular.ttf", krRegular, sym, 1.20f, 0.96f);
    F.med = addPair(dir + "BarlowCondensed-Medium.ttf", krRegular, sym, 1.20f, 0.96f);
    F.mono = addPair(dir + "ChivoMono-Regular.ttf", krRegular, sym, 1.19f, 1.04f, false);
    ImFontConfig c;
    c.FontDataOwnedByAtlas = false;
    c.PixelSnapH = true;
    c.FontLoader = vellumFontLoader();
    F.head = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(krLight.data(), (int)krLight.size(), 16.f, &c);
    ImGui::GetIO().FontDefault = F.ui;
    stock::setFont(utf8ToWide(dir + "Montserrat-Medium.ttf"));   // 스톡 시계 판의 숫자
    styleImGui();
}

static ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

void styleImGui() {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    s.FontSizeBase = 18.f;   // Barlow 15em
    s.WindowPadding = ImVec2(0, 0);
    s.FramePadding = ImVec2(6, 4);
    s.ItemSpacing = ImVec2(8, 6);
    s.ItemInnerSpacing = ImVec2(6, 4);
    s.WindowRounding = s.ChildRounding = s.FrameRounding = s.PopupRounding = 0;
    s.ScrollbarRounding = s.GrabRounding = s.TabRounding = 0;
    s.WindowBorderSize = 0;
    s.ChildBorderSize = 0;
    s.PopupBorderSize = 1;
    s.FrameBorderSize = 0;
    s.ScrollbarSize = 6;
    s.GrabMinSize = 18;
    s.SelectableTextAlign = ImVec2(0, 0.5f);
    s.DisabledAlpha = 0.45f;
    s.ScaleAllSizes(g.S);
    s.FontScaleDpi = g.S;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = v4(col::ink);
    c[ImGuiCol_TextDisabled] = v4(col::ink3);
    c[ImGuiCol_WindowBg] = v4(col::paper);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = v4(col::sheet);
    c[ImGuiCol_Border] = v4(col::ink);
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBgHovered] = v4(alpha(col::hover, 0.6f));
    c[ImGuiCol_FrameBgActive] = v4(col::sheet);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = v4(col::hair);
    c[ImGuiCol_ScrollbarGrabHovered] = v4(col::hair2);
    c[ImGuiCol_ScrollbarGrabActive] = v4(col::ink3);
    c[ImGuiCol_CheckMark] = v4(col::red);
    c[ImGuiCol_SliderGrab] = v4(col::ink);
    c[ImGuiCol_SliderGrabActive] = v4(col::red);
    c[ImGuiCol_Button] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ButtonHovered] = v4(col::hover);
    c[ImGuiCol_ButtonActive] = v4(col::press);
    c[ImGuiCol_Header] = v4(col::hover);
    c[ImGuiCol_HeaderHovered] = v4(col::hover);
    c[ImGuiCol_HeaderActive] = v4(col::press);
    c[ImGuiCol_Separator] = v4(col::hair);
    c[ImGuiCol_InputTextCursor] = v4(col::red);
    c[ImGuiCol_TextSelectedBg] = v4(alpha(col::blue, 0.35f));
    c[ImGuiCol_NavCursor] = v4(col::red);
    c[ImGuiCol_ModalWindowDimBg] = v4(IM_COL32(0x2A, 0x29, 0x26, 70));
    c[ImGuiCol_DragDropTarget] = v4(col::red);
}

// ───────────────────────── 글자 ─────────────────────────
float textH(ImFont* f, float size) { return size * g.S * emScale(f); }
void pushFont(ImFont* f, float size) { ImGui::PushFont(f, size * emScale(f)); }

float textW(ImFont* f, float size, const char* s, float tracking) {
    float w = f->CalcTextSizeA(size * g.S * emScale(f), FLT_MAX, 0.f, s).x;
    if (tracking > 0) {
        int n = 0;
        for (const char* p = s; *p; p++)
            if ((*p & 0xC0) != 0x80) n++;
        w += tracking * g.S * (n > 0 ? n - 1 : 0);
    }
    return w;
}

std::string ellipsize(ImFont* f, float size, const std::string& s, float maxw) {
    if (textW(f, size, s.c_str()) <= maxw) return s;
    std::string o = s;
    while (!o.empty()) {
        do o.pop_back(); while (!o.empty() && (o.back() & 0xC0) == 0x80);
        if (!o.empty() && ((unsigned char)o.back() & 0xC0) == 0xC0) o.pop_back();
        if (textW(f, size, (o + "…").c_str()) <= maxw) break;
    }
    return o + "…";
}

void textAt(ImDrawList* dl, ImFont* f, float size, ImVec2 pos, ImU32 c, const char* s, float tracking) {
    const float sz = size * g.S * emScale(f);
    if (tracking <= 0) {
        dl->AddText(f, sz, ImFloor(pos), c, s);
        return;
    }
    float x = pos.x;
    const char* p = s;
    while (*p) {
        const char* q = p + 1;
        while (*q && (*q & 0xC0) == 0x80) q++;
        dl->AddText(f, sz, ImFloor(ImVec2(x, pos.y)), c, p, q);
        x += f->CalcTextSizeA(sz, FLT_MAX, 0.f, p, q).x + tracking * g.S;
        p = q;
    }
}

void rotateVerts(ImDrawList* dl, int start, ImVec2 center, float angle) {
    const float cs = cosf(angle), sn = sinf(angle);
    for (int i = start; i < dl->VtxBuffer.Size; i++) {
        ImVec2 p = dl->VtxBuffer[i].pos - center;
        dl->VtxBuffer[i].pos = ImVec2(center.x + p.x * cs - p.y * sn, center.y + p.x * sn + p.y * cs);
    }
}

void textRot(ImDrawList* dl, ImFont* f, float size, ImVec2 center, ImU32 c, const char* s, float angle) {
    const float sz = size * g.S * emScale(f);
    ImVec2 ts = f->CalcTextSizeA(sz, FLT_MAX, 0.f, s);
    int start = dl->VtxBuffer.Size;
    dl->AddText(f, sz, ImVec2(center.x - ts.x * 0.5f, center.y - ts.y * 0.5f), c, s);
    rotateVerts(dl, start, center, angle);
}
