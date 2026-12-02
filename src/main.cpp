// Higenis Studio 진입점: Win32 창, Direct3D 11, 파일 대화상자
//
//   HigenisStudio.exe [도면.hg]                         도면 열기
//   HigenisStudio.exe 도면.hg --export 폴더              창 없이 C 코드 내보내기 (빌드 스크립트용)
//   HigenisStudio.exe --script 파일 [--size 1600x1000]   입력을 재생하고 화면을 PNG로 저장 (자체 점검용)
#include "fontface.h"
#include "fontgen.h"
#include "agentpipe.h"
#include "image.h"
#include "ui.h"
#include "docio.h"
#include "lvhost.h"
#include "platform.h"

#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <windows.h>
#include <algorithm>
#include <commdlg.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <imm.h>
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {
HWND g_hwnd = nullptr;
ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
IDXGISwapChain* g_swap = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
struct Tex { ID3D11Texture2D* tex = nullptr; ID3D11ShaderResourceView* srv = nullptr; int w = 0, h = 0; } g_texs[5];
UINT g_resizeW = 0, g_resizeH = 0;
bool g_ready = false, g_quit = false, g_occluded = false;

// 한글 입력기: 글자 칸에 있을 때만 켠다(그래야 한글 모드에서도 G·N·T 단축키가 먹는다)
bool g_imeOn = true, g_composing = false;
struct Deferred { UINT msg; WPARAM w; LPARAM l; };
std::vector<Deferred> g_deferred;   // 조합 중에 눌린 마우스: 글자를 먼저 넣고 다음 프레임에 처리

template <class T> void release(T*& p) { if (p) { p->Release(); p = nullptr; } }

void createRtv() {
    ID3D11Texture2D* bb = nullptr;
    if (SUCCEEDED(g_swap->GetBuffer(0, IID_PPV_ARGS(&bb)))) {
        g_dev->CreateRenderTargetView(bb, nullptr, &g_rtv);
        bb->Release();
    }
}

bool createDevice(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    const D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got;
    HRESULT hr = E_FAIL;
    for (D3D_DRIVER_TYPE t : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, t, nullptr, 0, want, 2, D3D11_SDK_VERSION, &sd, &g_swap, &g_dev, &got, &g_ctx);
        if (SUCCEEDED(hr)) break;
    }
    if (FAILED(hr)) return false;
    createRtv();
    return true;
}

void renderFrame();

bool isMouseButton(UINT m) {
    return m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDOWN || m == WM_RBUTTONUP ||
           m == WM_RBUTTONDBLCLK || m == WM_MBUTTONDOWN || m == WM_MBUTTONUP || m == WM_MBUTTONDBLCLK;
}
void completeComposition(HWND h) {
    if (HIMC c = ImmGetContext(h)) {
        ImmNotifyIME(c, NI_COMPOSITIONSTR, CPS_COMPLETE, 0);
        ImmReleaseContext(h, c);
    }
    g_composing = false;
}
void syncIme(bool want) {
    if (want == g_imeOn) return;
    if (!want && g_composing) completeComposition(g_hwnd);
    ImmAssociateContextEx(g_hwnd, nullptr, want ? IACE_DEFAULT : 0);
    g_imeOn = want;
}

LRESULT WINAPI wndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_IME_STARTCOMPOSITION) g_composing = true;
    if (msg == WM_IME_ENDCOMPOSITION) g_composing = false;
    if (g_ready && isMouseButton(msg) && (g_composing || !g_deferred.empty())) {
        // 조합 중인 글자를 확정해 글자 칸에 먼저 넣고, 누른 것은 한 프레임 뒤에 처리한다
        if (g_composing) completeComposition(h);
        g_deferred.push_back({msg, w, l});
        return 0;
    }
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(h, msg, w, l)) return true;
    switch (msg) {
    case WM_SIZE:
        if (w != SIZE_MINIMIZED) { g_resizeW = LOWORD(l); g_resizeH = HIWORD(l); }
        return 0;
    case WM_ENTERSIZEMOVE: SetTimer(h, 1, 16, nullptr); return 0;
    case WM_EXITSIZEMOVE: KillTimer(h, 1); return 0;
    case WM_TIMER: if (g_ready) renderFrame(); return 0;
    case WM_GETMINMAXINFO: {
        auto* mm = (MINMAXINFO*)l;
        mm->ptMinTrackSize = {(LONG)(1180 * g.S), (LONG)(720 * g.S)};
        return 0;
    }
    case WM_SYSCOMMAND:
        if ((w & 0xfff0) == SC_KEYMENU) return 0;   // Alt는 거리 재기에 쓴다
        break;
    case WM_DROPFILES: {
        HDROP d = (HDROP)w;
        POINT pt;
        DragQueryPoint(d, &pt);
        wchar_t path[2048];
        if (g_ready && DragQueryFileW(d, 0, path, 2048)) dropFile(path, ImVec2((float)pt.x, (float)pt.y));
        DragFinish(d);
        return 0;
    }
    case WM_CLOSE: if (g_ready) requestAction(1); else g_quit = true; return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

// ── PNG ──
void pngWrite(void* ctx, void* data, int size) { fwrite(data, 1, size, (FILE*)ctx); }
bool saveBackbuffer(const std::wstring& path) {
    ID3D11Texture2D *bb = nullptr, *st = nullptr;
    if (FAILED(g_swap->GetBuffer(0, IID_PPV_ARGS(&bb)))) return false;
    D3D11_TEXTURE2D_DESC d;
    bb->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
    bool ok = false;
    if (SUCCEEDED(g_dev->CreateTexture2D(&d, nullptr, &st))) {
        g_ctx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(g_ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            std::vector<uint8_t> px((size_t)d.Width * d.Height * 4);
            for (UINT y = 0; y < d.Height; y++) {
                memcpy(&px[(size_t)y * d.Width * 4], (uint8_t*)m.pData + (size_t)y * m.RowPitch, (size_t)d.Width * 4);
                for (UINT x = 0; x < d.Width; x++) px[((size_t)y * d.Width + x) * 4 + 3] = 255;
            }
            g_ctx->Unmap(st, 0);
            if (FILE* f = _wfopen(path.c_str(), L"wb")) {
                ok = stbi_write_png_to_func(pngWrite, f, (int)d.Width, (int)d.Height, 4, px.data(), (int)d.Width * 4) != 0;
                fclose(f);
            }
        }
        st->Release();
    }
    bb->Release();
    return ok;
}

// ── 입력 재생(자체 점검) ──
struct Script {
    std::vector<std::string> lines;
    size_t at = 0;
    int wait = 0;
    bool on = false;
    FILE* log = nullptr;
    std::wstring shot;
    std::string dir;
    int checks = 0, fails = 0;
} g_script;

ImGuiKey keyByName(const std::string& n) {
    if (n.size() == 1 && n[0] >= 'a' && n[0] <= 'z') return (ImGuiKey)(ImGuiKey_A + (n[0] - 'a'));
    if (n.size() == 1 && n[0] >= '0' && n[0] <= '9') return (ImGuiKey)(ImGuiKey_0 + (n[0] - '0'));
    static const std::pair<const char*, ImGuiKey> k[] = {
        {"ctrl", ImGuiMod_Ctrl}, {"shift", ImGuiMod_Shift}, {"alt", ImGuiMod_Alt}, {"space", ImGuiKey_Space},
        {"esc", ImGuiKey_Escape}, {"f5", ImGuiKey_F5}, {"del", ImGuiKey_Delete}, {"enter", ImGuiKey_Enter}, {"tab", ImGuiKey_Tab},
        {"left", ImGuiKey_LeftArrow}, {"right", ImGuiKey_RightArrow}, {"up", ImGuiKey_UpArrow},
        {"down", ImGuiKey_DownArrow}, {"[", ImGuiKey_LeftBracket}, {"]", ImGuiKey_RightBracket}, {"back", ImGuiKey_Backspace}};
    for (auto& e : k) if (n == e.first) return e.second;
    return ImGuiKey_None;
}

void dumpState(FILE* f, const std::string& tag) {
    fprintf(f, "== %s rev=%s(%d/%d) screen=%d sel=%d dirty=%d armed=%d drag=%d widgets=%d errors=", tag.c_str(),
            g.hist.label(g.hist.cur).c_str(), g.hist.cur, (int)g.hist.revs.size(), g.screen, g.sel, g.dirty, g.armed,
            (int)g.drag, (int)curScreen().widgets.size());
    int e = 0;
    for (auto& i : g.issues) e += i.error;
    fprintf(f, "%d\n", e);
    for (auto& w : curScreen().widgets) {
        auto it = lvhost::coords().find(w.id);
        Rect r = it == lvhost::coords().end() ? Rect{} : it->second;
        fprintf(f, "  %d p%d %s %s xy=%d,%d wh=%d,%d al=%d auto=%d hid=%d abs=[%d,%d..%d,%d]\n", w.id, w.parent,
                typeInfo(w.type).key, w.name.c_str(), w.x, w.y, w.w, w.h, w.align, w.autoSize, w.hidden, r.x1, r.y1, r.x2, r.y2);
    }
    if (g.hist.cur >= 0) fprintf(f, "  note: %s\n", g.hist.revs[g.hist.cur].note.c_str());
    fflush(f);
}

// 지금 상태 읽기: key[:위젯이름]. 재생의 expect와 에이전트의 get이 함께 쓴다
std::string queryState(std::string key) {
    std::string got = "?";
    std::string name;
    size_t co = key.find(':');
    if (co != std::string::npos) { name = key.substr(co + 1); key = key.substr(0, co); }
    const Widget* w = nullptr;
    for (auto& x : curScreen().widgets) if (x.name == name) w = &x;
    Rect r;
    if (w) { auto it = lvhost::coords().find(w->id); if (it != lvhost::coords().end()) r = it->second; }
    char b[96];
    if (key == "note") got = g.hist.cur >= 0 ? g.hist.revs[g.hist.cur].note : "";
    else if (key == "rev") got = std::to_string(g.hist.cur);
    else if (key == "revs") got = std::to_string(g.hist.revs.size());
    else if (key == "sel") { const Widget* sw = selWidget(); got = sw ? sw->name : "-"; }
    else if (key == "selset") {   // 고른 위젯 이름(부품표 순서)
        got.clear();
        for (auto& sw : curScreen().widgets) if (isSelected(sw.id)) got += (got.empty() ? "" : ",") + sw.name;
        if (got.empty()) got = "-";
    }
    else if (key == "var") { int v = 0; got = lvhost::varValue(name, v) ? std::to_string(v) : "-"; }
    else if (key == "comps") { got.clear(); for (auto& c : g.doc.comps) got += (got.empty() ? "" : ",") + c.name + ":" + std::to_string(compUsers(g.doc, c.name)) + "/" + std::to_string(c.widgets.size()); if (got.empty()) got = "-"; }
    else if (key == "primary") { snprintf(b, sizeof b, "%06X", g.doc.primary & 0xFFFFFF); got = b; }
    else if (key == "styles") { got.clear(); for (auto& s : g.doc.styles) got += (got.empty() ? "" : ",") + s.name + ":" + std::to_string(styleUsers(g.doc, s.name)); if (got.empty()) got = "-"; }
    else if (key == "vars") { got.clear(); for (auto& v : g.doc.vars) got += (got.empty() ? "" : ",") + v.name; if (got.empty()) got = "-"; }
    else if (key == "guides") {
        got = "v";
        for (int v : g.doc.guidesV) got += " " + std::to_string(v);
        got += " h";
        for (int v : g.doc.guidesH) got += " " + std::to_string(v);
    }
    else if (key == "dirty") got = g.dirty ? "1" : "0";
    else if (key == "res") { snprintf(b, sizeof b, "%dx%d", g.doc.resW, g.doc.resH); got = b; }
    else if (key == "project") got = g.doc.project;
    else if (key == "round") got = g.doc.round ? "1" : "0";
    else if (key == "standards") got = std::to_string(standardCount());
    else if (key == "stdsel") got = std::to_string(g.stdSel);
    else if (key == "advice") { int n = 0; for (auto& i : g.issues) n += !i.error; got = std::to_string(n); }
    else if (key == "screen") got = std::to_string(g.screen);
    else if (key == "screens") got = std::to_string(g.doc.screens.size());
    else if (key == "sheet") got = curScreen().name;
    else if (key == "next") got = curScreen().next + "/" + std::to_string(curScreen().nextMs);
    else if (key == "widgets") got = std::to_string(curScreen().widgets.size());
    else if (key == "armed") got = std::to_string(g.armed);
    else if (key == "drag") got = std::to_string((int)g.drag);
    else if (key == "popup") got = std::to_string(ImGui::GetCurrentContext()->OpenPopupStack.Size);
    else if (key == "trace") got = g.trace ? "1" : "0";
    else if (key == "errors") { int e = 0; for (auto& i : g.issues) e += i.error; got = std::to_string(e); }
    else if (key == "ime") { HIMC ic = ImmGetContext(g_hwnd); got = ic ? "1" : "0"; if (ic) ImmReleaseContext(g_hwnd, ic); }
    else if (key == "fonts") { got.clear(); for (auto& [sz, cps] : fontgen::plan(g.doc).sizes) got += (got.empty() ? "" : ",") + std::to_string(sz) + ":" + std::to_string(cps.size()); }
    else if (key == "sim") got = g.sim ? "1" : "0";
    else if (key == "simsheet") got = g.sim ? g.doc.screens[lvhost::simScreen()].name : "-";
    else if (key == "simlog") got = std::to_string(lvhost::simLog().size());
    else if (key == "simtext") got = lvhost::simWantsText() ? "1" : "0";
    else if (key == "simlast") {   // 마지막 기록: 부품/사건/콜백/이동/값/횟수>1
        got = "-";
        if (!lvhost::simLog().empty()) { auto& e = lvhost::simLog().back(); got = e.name + "/" + (e.code < 0 ? "after" : eventKey(e.code)) + "/" + e.cb + "/" + e.go + "/" + e.value; }
    }
    else if (key == "images") got = std::to_string(g.doc.images.size());
    else if (key == "gen") got = std::to_string(g.gen.size());
    else if (key == "gencode") {   // gencode:코드조각 1 — 내보낸 C 코드에 그 조각이 있는가
        got = "0";
        for (auto& f : generateCode(g.doc, "A")) if (f.text.find(name) != std::string::npos) got = "1";
    }
    else if (key == "board") { got = "?"; for (int i = 0; i < kBoardFieldCount; i++) if (name == kBoardFields[i].key) got = std::to_string(g.doc.board.*kBoardFields[i].p); }
    else if (key == "view") { snprintf(b, sizeof b, "%g", g.viewK); got = b; }
    else if (key == "exists") got = w ? "1" : "0";
    else if (!w) got = "(no widget)";
    else if (key == "text") got = w->text;
    else if (key == "text2") got = w->text2;
    else if (key == "xy") { snprintf(b, sizeof b, "%d,%d", w->x, w->y); got = b; }
    else if (key == "wh") { snprintf(b, sizeof b, "%d,%d", w->w, w->h); got = b; }
    else if (key == "abs") { snprintf(b, sizeof b, "%d,%d,%d,%d", r.x1, r.y1, rw(r), rh(r)); got = b; }
    else if (key == "align") got = std::to_string(w->align);
    else if (key == "hidden") got = w->hidden ? "1" : "0";
    else if (key == "locked") got = w->locked ? "1" : "0";
    else if (key == "objtext") got = lvhost::objText(w->id);
    else if (key == "objvalue") got = std::to_string(lvhost::objValue(w->id));
    else if (key == "objhidden") got = lvhost::objHidden(w->id) ? "1" : "0";
    else if (key == "bind") got = w->bind.empty() ? "-" : w->bind;
    else if (key == "style") got = w->styleName.empty() ? "-" : w->styleName;
    else if (key == "diffs") got = std::to_string(styleDiffs(g.doc, *w));
    else if (key == "comp") got = w->compName.empty() ? "-" : w->compName + "#" + std::to_string(w->compId);
    else if (key == "compdiffs") { const int r = compRootOf(curScreen(), w->id); got = std::to_string(r ? compDiffs(g.doc, curScreen(), r) : -1); }
    else if (key == "parent") { const Widget* p = findWidget(curScreen(), w->parent); got = p ? p->name : "-"; }
    else if (key == "index") got = std::to_string(widgetIndex(curScreen(), w->id));
    else if (key == "pressedbg") { const StyleVal& v = w->style[ST_PRESSED][SP_BG_COLOR]; got = v.set ? (v.v == 0x0D47A1 ? "original" : "changed") : "unset"; }
    else if (key == "events") got = std::to_string(w->events.size());
    else if (key == "motions") got = std::to_string(w->motions.size());
    else if (key == "image") { const auto* as = image::find(g.doc, w->text); got = as ? (*as)->file + " " + std::to_string((*as)->w) + "x" + std::to_string((*as)->h) : "-"; }
    else if (key == "font") {   // 실제로 쓰는 글꼴 이름과 크기
        int fs, ff;
        resolveFont(curScreen(), *w, ST_DEFAULT, fs, ff);
        const auto* fa = fontface::find(g.doc, ff);
        got = (fa ? (*fa)->name : std::string("기본")) + " " + std::to_string(fs);
    }
    else if (key.compare(0, 2, "x.") == 0) { Extra ex = w->x2; for (int i = 0; i < kExtraFieldCount; i++) if (key.substr(2) == kExtraFields[i].key) got = std::to_string(kExtraFields[i].get(ex)); }
    else if (key == "place") got = std::to_string(w->value);
    else if (key == "fit") got = std::to_string(w->minv);
    else if (key == "go") { got = w->events.empty() ? "-" : w->events[0].go; }
    else if (key == "checked") got = w->checked ? "1" : "0";
    else if (key.compare(0, 3, "st.") == 0) {   // 기본 상태의 속성 값
        for (int p = 0; p < SP_COUNT; p++)
            if (key.substr(3) == stylePropInfo(p).key) { const StyleVal& v = w->style[ST_DEFAULT][p]; got = v.set ? std::to_string(v.v) : "unset"; }
    }
    return got;
}

// expect <무엇> <값>: 지금 상태가 값과 같은지 따진다. 다르면 종료 코드가 1
void expectState(const std::string& arg) {
    size_t sp = arg.find(' ');
    std::string key = arg.substr(0, sp), want = sp == std::string::npos ? "" : arg.substr(sp + 1);
    const std::string got = queryState(key);
    std::string name;
    size_t co = key.find(':');
    if (co != std::string::npos) { name = key.substr(co + 1); key = key.substr(0, co); }
    g_script.checks++;
    bool ok = got == want;
    if (!ok) g_script.fails++;
    if (g_script.log) { fprintf(g_script.log, "%s %s%s%s = '%s'%s\n", ok ? "PASS" : "FAIL", key.c_str(), name.empty() ? "" : ":", name.c_str(), got.c_str(), ok ? "" : (" (want '" + want + "')").c_str()); fflush(g_script.log); }
}

// @로 시작하면: 그림은 재생 파일 옆, tmp는 임시 폴더
std::string atScript(const std::string& f) {
    if (f.empty() || f[0] != '@') return f;
    if (f.compare(0, 4, "@tmp") == 0) {
        wchar_t t[MAX_PATH];
        GetTempPathW(MAX_PATH, t);
        return wideToUtf8(t) + "higenis_" + f.substr(1);
    }
    return g_script.dir + f.substr(1);
}

std::string g_cmdErr;   // 명령이 실패한 까닭(에이전트에게 알린다)

// 명령 한 줄 실행(재생·에이전트 공용). 모르는 명령이면 false
bool runCommand(const std::string& c, const std::string& a) {
    ImGuiIO& io = ImGui::GetIO();
    if (c == "move") { float x = 0, y = 0; sscanf(a.c_str(), "%f %f", &x, &y); io.AddMousePosEvent(x, y); }
    else if (c == "dev") {   // 장치 좌표로 이동
        float x = 0, y = 0; sscanf(a.c_str(), "%f %f", &x, &y);
        ImVec2 p = canvasDevToScreen(x, y);
        io.AddMousePosEvent(p.x, p.y);
    }
    else if (c == "down") io.AddMouseButtonEvent(atoi(a.c_str()), true);
    else if (c == "up") io.AddMouseButtonEvent(atoi(a.c_str()), false);
    else if (c == "wheel") io.AddMouseWheelEvent(0, (float)atof(a.c_str()));
    else if (c == "keydown") io.AddKeyEvent(keyByName(a), true);
    else if (c == "keyup") io.AddKeyEvent(keyByName(a), false);
    else if (c == "text") io.AddInputCharactersUTF8(a.c_str());
    else if (c == "wait") g_script.wait = atoi(a.c_str());
    else if (c == "select") {
        for (auto& w : curScreen().widgets) if (w.name == a) selectWidget(w.id);
    }
    else if (c == "state") { g.editState = atoi(a.c_str()); g.needsBuild = true; }
    else if (c == "ime") {
        if (!g_script.log) return true;
        HIMC ic = ImmGetContext(g_hwnd);
        fprintf(g_script.log, "ime %s: on=%d context=%d composing=%d deferred=%d want=%d\n", a.c_str(), g_imeOn, ic != nullptr, g_composing, (int)g_deferred.size(), io.WantTextInput);
        if (ic) ImmReleaseContext(g_hwnd, ic);
    }
    else if (c == "composestart") SendMessageW(g_hwnd, WM_IME_STARTCOMPOSITION, 0, 0);
    else if (c == "click") {   // 실제 창 메시지로 누르기
        float x = 0, y = 0; sscanf(a.c_str(), "%f %f", &x, &y);
        LPARAM lp = MAKELPARAM((int)x, (int)y);
        SendMessageW(g_hwnd, WM_MOUSEMOVE, 0, lp);
        SendMessageW(g_hwnd, WM_LBUTTONDOWN, MK_LBUTTON, lp);
        SendMessageW(g_hwnd, WM_LBUTTONUP, 0, lp);
    }
    else if (c == "standard") startStandard(atoi(a.c_str()));
    else if (c == "addvar") {   // addvar 이름 처음 최소 최대
        char n[64] = ""; Var v; sscanf(a.c_str(), "%63s %d %d %d", n, &v.init, &v.minv, &v.maxv); v.name = n;
        g.doc.vars.push_back(v); commit("변수 " + v.name + " 추가");
    }
    else if (c == "bind") {     // bind 위젯 변수
        char n[64] = "", v[64] = ""; sscanf(a.c_str(), "%63s %63s", n, v);
        for (auto& w : curScreen().widgets) if (w.name == n) { w.bind = v; commit(w.name + " 변수 " + v); }
    }
    else if (c == "settext") {  // settext 위젯 글자
        size_t q = a.find(' ');
        for (auto& w : curScreen().widgets) if (w.name == a.substr(0, q)) { w.text = a.substr(q + 1); commit(w.name + " 글자"); }
    }
    else if (c == "addevent") { // addevent 위젯 사건 동작 대상 값  (대상: 위젯 이름이나 변수 이름, 없으면 -)
        char n[64] = "", ev[32] = "", ac[32] = "", tg[64] = ""; int val = 0;
        sscanf(a.c_str(), "%63s %31s %31s %63s %d", n, ev, ac, tg, &val);
        for (auto& w : curScreen().widgets) if (w.name == n) {
            EventBind e;
            for (int i = 0; i < EV_COUNT; i++) if (!strcmp(ev, eventKey(i))) e.code = i;
            for (int i = 0; i < ACT_COUNT; i++) if (!strcmp(ac, actKey(i))) e.act = i;
            if (actOnVar(e.act)) e.var = tg;
            else for (auto& o : curScreen().widgets) if (o.name == tg) e.target = o.id;
            e.val = val;
            w.events.push_back(e);
            commit(w.name + " 동작");
        }
    }
    else if (c == "setanim") {  // setanim 위젯 효과 ms  (첫 이벤트)
        char n[64] = "", k[32] = ""; int ms = 300; sscanf(a.c_str(), "%63s %31s %d", n, k, &ms);
        for (auto& w : curScreen().widgets) if (w.name == n && !w.events.empty())
            for (int i = 0; i < TR_COUNT; i++) if (!strcmp(k, transKey(i))) { w.events[0].anim = i; w.events[0].animMs = ms; commit("전환"); }
    }
    else if (c == "align") alignSelection(atoi(a.c_str()));   // 정렬·간격·크기 맞추기(AlignOp 번호)
    else if (c == "add") {       // add 형식키 이름 부모(-: 시트) x y w h
        char tk[32] = "", n[64] = "", pn[64] = ""; int x = 0, y = 0, ww = 100, hh = 40;
        sscanf(a.c_str(), "%31s %63s %63s %d %d %d %d", tk, n, pn, &x, &y, &ww, &hh);
        const int t = typeFromKey(tk);
        int parent = 0;
        for (auto& o : curScreen().widgets) if (o.name == pn) parent = o.id;
        if (t >= 0) {
            const int id = addWidget(g.doc, curScreen(), (WType)t, parent, x, y, ww, hh);
            Widget* nw = findWidget(curScreen(), id);
            nw->name = n; nw->autoSize = false;
            commit(nw->name + " 추가");
        }
    }
    else if (c == "addlang") {   // addlang 이름 (처음이면 ko도 함께)
        if (g.doc.langs.empty()) g.doc.langs.push_back("ko");
        g.doc.langs.push_back(a); commit("언어 " + a);
    }
    else if (c == "settr") {     // settr 위젯 언어번호 글자
        char n[64] = ""; int li = 0, used = 0; sscanf(a.c_str(), "%63s %d %n", n, &li, &used);
        for (auto& w : curScreen().widgets) if (w.name == n && li >= 1) {
            if ((int)w.tr.size() < li) w.tr.resize(li);
            w.tr[li - 1] = a.substr(used); commit(w.name + " 번역");
        }
    }
    else if (c == "lang") { g.lang = atoi(a.c_str()); g.needsBuild = true; }   // 미리 보는 언어
    else if (c == "opentr") g.openTr = true;
    else if (c == "mkcomp" || c == "pushcomp" || c == "revertcomp" || c == "unlinkcomp") {   // mkcomp 위젯 이름 / pushcomp 위젯 …
        char n[64] = "", k[64] = ""; sscanf(a.c_str(), "%63s %63s", n, k);
        Screen& s = curScreen();
        int id = 0;
        for (auto& w : s.widgets) if (w.name == n) id = w.id;
        if (id) {
            if (c == "mkcomp") makeComponent(g.doc, s, id, k);
            else if (const int r = compRootOf(s, id)) {
                if (c == "pushcomp") pushComponent(g.doc, s, r);
                if (c == "revertcomp") revertComponent(g.doc, s, r);
                if (c == "unlinkcomp") unlinkInstance(s, r);
            }
            commit(c + " " + n);
        }
    }
    else if (c == "inscomp") {   // inscomp 컴포넌트 x y
        char k[64] = ""; int x = 0, y = 0; sscanf(a.c_str(), "%63s %d %d", k, &x, &y);
        if (const int id = insertComponent(g.doc, curScreen(), k, 0, x, y)) { setSelection({id}); commit(std::string("넣기 ") + k); }
    }
    else if (c == "rmlang") { removeLang(g.doc, atoi(a.c_str())); if (g.lang >= (int)g.doc.langs.size()) g.lang = 0; commit("언어 삭제"); }
    else if (c == "setst") {     // setst 위젯 속성키 값 (기본 상태)
        char n[64] = "", k[32] = ""; int v = 0; sscanf(a.c_str(), "%63s %31s %d", n, k, &v);
        for (auto& w : curScreen().widgets) if (w.name == n)
            for (int p = 0; p < SP_COUNT; p++) if (!strcmp(k, stylePropInfo(p).key)) { w.style[ST_DEFAULT][p] = {true, v}; commit(w.name + " " + k); }
    }
    else if (c == "newstyle") {  // newstyle 위젯 스타일이름
        char n[64] = "", s[64] = ""; sscanf(a.c_str(), "%63s %63s", n, s);
        for (auto& w : curScreen().widgets) if (w.name == n) {
            SharedStyle ss; ss.name = s;
            for (int st = 0; st < ST_COUNT; st++) for (int p = 0; p < SP_COUNT; p++) ss.v[st][p] = w.style[st][p];
            g.doc.styles.push_back(ss); w.styleName = s; commit("스타일 " + ss.name);
        }
    }
    else if (c == "link" || c == "pushstyle" || c == "revertstyle") {   // link 위젯 스타일 / pushstyle 위젯 / revertstyle 위젯
        char n[64] = "", s[64] = ""; sscanf(a.c_str(), "%63s %63s", n, s);
        for (auto& w : curScreen().widgets) if (w.name == n) {
            if (c == "link") linkStyle(g.doc, w, s);
            if (c == "pushstyle") pushStyle(g.doc, w);
            if (c == "revertstyle") revertToStyle(g.doc, w);
            commit(c + " " + w.name);
        }
    }
    else if (c == "addcolor") {  // addcolor 이름 RRGGBB
        char n[64] = ""; unsigned v = 0; sscanf(a.c_str(), "%63s %x", n, &v);
        g.doc.colors.push_back({n, (int)v}); commit(std::string("색 ") + n);
    }
    else if (c == "setcolor") {  // setcolor 이름 RRGGBB: 팔레트 색을 바꾸면 쓰던 곳도
        char n[64] = ""; unsigned v = 0; sscanf(a.c_str(), "%63s %x", n, &v);
        for (auto& pc : g.doc.colors) if (pc.name == n) {
            for (int* s : colorSlots(g.doc, pc.rgb)) *s = (int)v;
            pc.rgb = (int)v; commit(std::string("색 ") + n);
        }
    }
    else if (c == "addstandard") addStandardSheet(atoi(a.c_str()));
    else if (c == "openstd") g.openStd = true;
    else if (c == "openabout") g.openAbout = true;
    else if (c == "openfonts") { g.openFonts = true; g.fontFor = g.sel; g.fontState = ST_DEFAULT; }
    else if (c == "stamp") g.stampT = g.now;
    else if (c == "scale") setScale(atoi(a.c_str()), canvasCenter());
    else if (c == "screen") switchScreen(atoi(a.c_str()));
    else if (c == "save") { std::string e; saveDocument(g.doc, utf8ToWide(atScript(a)), e); }
    else if (c == "load") { Document d; std::string e; if (loadDocument(d, utf8ToWide(atScript(a)), e)) { g.doc = d; g.screen = 0; g.sel = 0; g.hist.reset(d, 0, 0, "열기"); g.dirty = false; g.needsBuild = true; } else if (g_script.log) fprintf(g_script.log, "load failed: %s\n", e.c_str()); }
    else if (c == "pixels") {   // 미리보기 원본 픽셀(BGRA)을 그대로 저장
        if (FILE* f = _wfopen(utf8ToWide(a).c_str(), L"wb")) { fwrite(lvhost::pixels(), 4, (size_t)lvhost::width() * lvhost::height(), f); fclose(f); }
    }
    else if (c == "smooth") {   // 매끈하게 그린 픽셀(BGRA)
        if (FILE* f = _wfopen(utf8ToWide(a).c_str(), L"wb")) { if (lvhost::smoothOn()) fwrite(lvhost::smoothPixels(), 4, (size_t)lvhost::smoothWidth() * lvhost::smoothHeight(), f); fclose(f); }
    }
    else if (c == "setgo") {   // setgo 부품 시트
        size_t q = a.find(' ');
        for (auto& w : curScreen().widgets) if (w.name == a.substr(0, q) && !w.events.empty()) { w.events[0].go = a.substr(q + 1); commit("이동"); }
    }
    else if (c == "drop") {   // drop x y 파일
        float x = 0, y = 0; int used = 0;
        sscanf(a.c_str(), "%f %f %n", &x, &y, &used);
        dropFile(utf8ToWide(atScript(a.substr(used))), ImVec2(x, y));
    }
    else if (c == "setface") {   // setface 부품 글꼴키
        size_t q = a.find(' ');
        const int id = q == std::string::npos ? 0 : fontface::add(g.doc, a.substr(q + 1), 0, a.substr(q + 1));
        for (auto& w : curScreen().widgets) if (w.name == a.substr(0, q)) { w.style[ST_DEFAULT][SP_FACE] = {true, id}; commit("글꼴"); }
    }
    else if (c == "setx") {      // setx 부품 이름 값
        char n[64] = "", k[64] = ""; int v = 0;
        sscanf(a.c_str(), "%63s %63s %d", n, k, &v);
        for (auto& w : curScreen().widgets) if (w.name == n) for (int i = 0; i < kExtraFieldCount; i++) if (!strcmp(k, kExtraFields[i].key)) { kExtraFields[i].get(w.x2) = v; commit(k); }
    }
    else if (c == "pixelview") g.pixelView = atoi(a.c_str()) != 0;
    else if (c == "motiont") { g.motionT = atoi(a.c_str()); g.needsBuild = true; }   // 움직임 표의 바늘(ms, -1 끝)
    else if (c == "dump") { if (g_script.log) dumpState(g_script.log, a); }
    else if (c == "shot") g_script.shot = utf8ToWide(atScript(a));
    else if (c == "set") {       // set 위젯 항목 값  (x y w h value min max color checked hidden locked align auto text text2 name)
        char n[64] = "", f[32] = ""; int used = 0;
        sscanf(a.c_str(), "%63s %31s %n", n, f, &used);
        const std::string v = used > 0 && used <= (int)a.size() ? a.substr(used) : "";
        Screen& s = curScreen();
        Widget* w = nullptr;
        for (auto& o : s.widgets) if (o.name == n) w = &o;
        if (!w) { g_cmdErr = std::string("no widget ") + n; return true; }
        const std::string k = f;
        const int iv = atoi(v.c_str());
        const bool bv = v == "1" || v == "true" || v == "on";
        if (k == "x") w->x = iv;
        else if (k == "y") w->y = iv;
        else if (k == "w") { w->w = std::max(1, iv); w->autoSize = false; }
        else if (k == "h") { w->h = std::max(1, iv); w->autoSize = false; }
        else if (k == "value") w->value = iv;
        else if (k == "min") w->minv = iv;
        else if (k == "max") w->maxv = iv;
        else if (k == "color") w->color = (int)strtoul(v.c_str() + (v.rfind("0x", 0) == 0 ? 2 : v.rfind("#", 0) == 0 ? 1 : 0), nullptr, 16);
        else if (k == "checked") w->checked = bv;
        else if (k == "hidden") w->hidden = bv;
        else if (k == "locked") w->locked = bv;
        else if (k == "align") w->align = std::clamp(iv, 0, 8);
        else if (k == "auto") w->autoSize = bv;
        else if (k == "text") *langText(*w, &w->text) = v;
        else if (k == "text2") *langText(*w, &w->text2) = v;
        else if (k == "name") {
            if (!validIdent(v)) { g_cmdErr = "bad name " + v; return true; }
            w->name = uniqueName(s, v, w->id);
        } else { g_cmdErr = "unknown field " + k; return true; }
        commit(w->name + " " + k);
    }
    else if (c == "del") {       // del 위젯 (안에 든 것도 함께)
        Screen& s = curScreen();
        int id = 0;
        for (auto& o : s.widgets) if (o.name == a) id = o.id;
        if (!id) { g_cmdErr = "no widget " + a; return true; }
        deleteWidget(s, id);
        if (g.sel == id) g.sel = 0;
        commit(a + " 삭제");
    }
    else if (c == "undo") undo();
    else if (c == "redo") redo();
    else if (c == "quit") g_quit = true;
    else return false;
    return true;
}

// ── 에이전트 파이프 ──
// 재생 명령에 더해 읽기 명령(get, list, sheets, doc, help)을 받는다. 답은 agentpipe.h 참고
int g_agentWait = 0;        // wait N: N프레임 뒤에 답한다
bool g_agentShot = false;   // shot: 저장한 뒤에 답한다

const char* kAgentHelp =
    "읽기: get 키[:위젯] · list · sheets · doc · help\n"
    "  키: sel widgets screen sheet res rev note errors advice dirty text xy wh abs hidden locked parent index …\n"
    "고치기: add 형식 이름 부모|- x y w h · set 위젯 항목 값 · del 위젯 · settext 위젯 글자\n"
    "  set 항목: x y w h value min max color(RRGGBB) checked hidden locked align(0-8) auto text text2 name\n"
    "  형식: container label button switch checkbox slider bar arc dropdown roller textarea led spinner image modal tabview keyboard qrcode scale chart\n"
    "  setst 위젯 속성 값(bg_color bg_opa radius text_color bg_grad_color bg_grad_dir …) · setx 위젯 키 값\n"
    "  addevent 위젯 사건 동작 대상 값 · addvar 이름 처음 최소 최대 · bind 위젯 변수 · addcolor 이름 RRGGBB\n"
    "  select 위젯 · screen 번호 · addstandard 번호 · undo · redo · save 경로\n"
    "화면: shot 경로.png (지금 창을 그림으로) · wait 프레임 · move/dev/down/up/keydown/keyup/text (입력 흉내)";

std::string agentOk(const std::string& v = "") { return v.empty() ? "ok" : "ok " + v; }
std::string agentData(const std::string& text) {   // 여러 줄 결과: 줄마다 "> "
    std::string o;
    size_t st = 0;
    while (st < text.size()) {
        size_t e = text.find('\n', st);
        if (e == std::string::npos) e = text.size();
        o += "> " + text.substr(st, e - st) + "\n";
        st = e + 1;
    }
    return o + "ok";
}

// 빈 문자열을 돌려주면 답을 미룬다(wait, shot)
std::string agentLine(const std::string& ln, bool& yieldFrame) {
    if (ln.empty() || ln[0] == '#') return agentOk();
    size_t sp = ln.find(' ');
    const std::string c = ln.substr(0, sp), a = sp == std::string::npos ? "" : ln.substr(sp + 1);
    char b[256];
    if (c == "help") return agentData(kAgentHelp);
    if (c == "get") return agentOk(queryState(a));
    if (c == "expect") {
        size_t q = a.find(' ');
        const std::string got = queryState(a.substr(0, q)), want = q == std::string::npos ? "" : a.substr(q + 1);
        return got == want ? agentOk() : "error got '" + got + "'";
    }
    if (c == "list") {
        const Screen& s = curScreen();
        std::string o;
        for (const Widget& w : s.widgets) {
            const Widget* pw = findWidget(s, w.parent);
            snprintf(b, sizeof b, "%s %s %d %d %d %d parent=%s", w.name.c_str(), typeInfo(w.type).key, w.x, w.y, w.w, w.h, pw ? pw->name.c_str() : "-");
            o += b;
            if (!w.text.empty()) o += " text=" + w.text.substr(0, w.text.find('\n'));
            if (w.autoSize) o += " auto";
            if (w.hidden) o += " hidden";
            if (w.locked) o += " locked";
            o += "\n";
        }
        return agentData(o.empty() ? "(위젯 없음)" : o);
    }
    if (c == "sheets") {
        std::string o;
        for (size_t i = 0; i < g.doc.screens.size(); i++) {
            snprintf(b, sizeof b, "%02d %s%s\n", (int)i + 1, g.doc.screens[i].name.c_str(), (int)i == g.screen ? " *" : "");
            o += b;
        }
        return agentData(o);
    }
    if (c == "doc") return agentData(serializeDocument(g.doc, false));
    if (c == "wait") { g_agentWait = std::max(1, atoi(a.c_str())); return ""; }
    if (c == "shot") {
        if (a.empty()) return "error shot needs a .png path";
        g_script.shot = utf8ToWide(a);
        g_agentShot = true;
        return "";
    }
    if (c == "quit" || c == "pixels" || c == "smooth" || c == "dump" || c == "ime" || c == "composestart") return "error not available over the pipe";
    if ((c == "load" || c == "standard") && g.dirty) return "error the drawing has unsaved changes";
    static const char* inputs[] = {"move", "dev", "down", "up", "wheel", "keydown", "keyup", "text", "click"};
    for (const char* k : inputs) if (c == k) yieldFrame = true;
    // 첫 낱말이 위젯 이름인 명령은 없는 이름을 알려 준다
    static const char* byWidget[] = {"settext", "setst", "setx", "select", "bind", "addevent", "setanim", "setgo", "setface", "link", "pushstyle", "revertstyle", "newstyle", "mkcomp", "pushcomp", "revertcomp", "unlinkcomp", "settr"};
    for (const char* k : byWidget)
        if (c == k) {
            const std::string n = a.substr(0, a.find(' '));
            bool have = false;
            for (const Widget& w : curScreen().widgets) have = have || w.name == n;
            if (!have) return "error no widget " + n;
        }
    g_cmdErr.clear();
    if (!runCommand(c, a)) return "error unknown command " + c + " (help)";
    if (!g_cmdErr.empty()) return "error " + g_cmdErr;
    return agentOk();
}

void pumpAgent() {
    if (g_agentShot) return;
    if (g_agentWait > 0) {
        if (--g_agentWait == 0) agentpipe::reply("ok");
        return;
    }
    std::string ln;
    for (int n = 0; n < 200 && agentpipe::next(ln); n++) {
        bool yieldFrame = false;
        const std::string r = agentLine(ln, yieldFrame);
        if (!r.empty()) agentpipe::reply(r);
        if (yieldFrame || g_agentWait > 0 || g_agentShot) break;   // 입력 흉내는 한 프레임에 하나
    }
}

void stepScript() {
    if (g_script.wait > 0) { g_script.wait--; return; }
    while (g_script.at < g_script.lines.size()) {
        std::string ln = g_script.lines[g_script.at++];
        if (ln.empty() || ln[0] == '#') continue;
        size_t sp = ln.find(' ');
        std::string c = ln.substr(0, sp), a = sp == std::string::npos ? "" : ln.substr(sp + 1);
        if (c == "expect") { expectState(a); continue; }
        if (!runCommand(c, a) && g_script.log) fprintf(g_script.log, "unknown command: %s\n", c.c_str());
        return;   // 한 프레임에 한 줄
    }
    g_quit = true;
}

void renderFrame() {
    if (g_resizeW && g_resizeH) {
        release(g_rtv);
        g_swap->ResizeBuffers(0, g_resizeW, g_resizeH, DXGI_FORMAT_UNKNOWN, 0);
        g_resizeW = g_resizeH = 0;
        createRtv();
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    if (g_script.on) {
        ImGui::GetIO().DeltaTime = 1.f / 60.f;   // 재생은 고정 시간 간격으로
        stepScript();
    }
    pumpAgent();
    ImGui::NewFrame();
    uiFrame();
    ImGui::Render();
    const float cc[4] = {0xEC / 255.f, 0xE8 / 255.f, 0xDE / 255.f, 1.f};
    g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_ctx->ClearRenderTargetView(g_rtv, cc);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if (!g_script.shot.empty()) {
        bool ok = saveBackbuffer(g_script.shot);
        if (g_script.log) fprintf(g_script.log, "shot %s %s\n", wideToUtf8(g_script.shot).c_str(), ok ? "ok" : "FAILED");
        g_script.shot.clear();
        if (g_agentShot) { g_agentShot = false; agentpipe::reply(ok ? "ok" : "error could not save the picture"); }
    }
    HRESULT hr = g_swap->Present(g_script.on ? 0 : 1, 0);
    g_occluded = hr == DXGI_STATUS_OCCLUDED;
    std::vector<Deferred> later;
    later.swap(g_deferred);
    for (const Deferred& m : later) ImGui_ImplWin32_WndProcHandler(g_hwnd, m.msg, m.w, m.l);
    syncIme(ImGui::GetIO().WantTextInput);
}

std::wstring exeDir() {
    wchar_t b[MAX_PATH];
    GetModuleFileNameW(nullptr, b, MAX_PATH);
    std::wstring s = b;
    return s.substr(0, s.find_last_of(L"\\/"));
}

std::string readAll(const std::wstring& p) {
    std::string d;
    if (FILE* f = _wfopen(p.c_str(), L"rb")) {
        char b[4096];
        size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) d.append(b, n);
        fclose(f);
    }
    return d;
}
}  // namespace

// ───────────────────────── 플랫폼 구현 ─────────────────────────
std::wstring utf8ToWide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
std::string wideToUtf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

void platformUploadCanvas(const uint32_t* px, int w, int h, int k, int slot) {
    if (!g_dev) return;
    Tex& T = g_texs[slot];
    const int tw = w * k, th = h * k;
    if (!T.tex || tw != T.w || th != T.h) {
        release(T.srv);
        release(T.tex);
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = tw; d.Height = th; d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DYNAMIC;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(g_dev->CreateTexture2D(&d, nullptr, &T.tex))) return;
        g_dev->CreateShaderResourceView(T.tex, nullptr, &T.srv);
        T.w = tw; T.h = th;
    }
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(g_ctx->Map(T.tex, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    for (int y = 0; y < h; y++) {
        uint32_t* row = (uint32_t*)((uint8_t*)m.pData + (size_t)y * k * m.RowPitch);
        const uint32_t* src = px + (size_t)y * w;
        if (k == 1) {
            memcpy(row, src, (size_t)w * 4);
        } else {
            for (int x = 0; x < w; x++)
                for (int i = 0; i < k; i++) row[x * k + i] = src[x];
            for (int i = 1; i < k; i++) memcpy((uint8_t*)row + (size_t)i * m.RowPitch, row, (size_t)tw * 4);
        }
    }
    g_ctx->Unmap(T.tex, 0);
}
void* platformCanvasTexture(int slot) { return g_texs[slot].srv; }
void platformSetTitle(const std::wstring& t) { SetWindowTextW(g_hwnd, t.c_str()); }
void platformRequestClose() { g_quit = true; }
bool platformAgentConnected() { return agentpipe::connected(); }
std::string platformAgentPipe() { return wideToUtf8(agentpipe::pipeName()); }
std::wstring platformAssetsDir() { return exeDir() + L"\\assets"; }
bool replaceFile(const std::wstring& from, const std::wstring& to) {
    return MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
std::string fontLicenseText(const char* oflFile) {
    std::string t = readAll(platformAssetsDir() + L"\\fonts\\" + utf8ToWide(oflFile));
    if (t.empty()) t = "SIL Open Font License 1.1: https://openfontlicense.org\n";
    return t;
}

bool platformOpenImage(std::wstring& path) {
    wchar_t buf[2048] = {};
    OPENFILENAMEW o = {sizeof o};
    o.hwndOwner = g_hwnd;
    o.lpstrFilter = L"그림 (*.png *.jpg *.bmp *.gif)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff\0모든 파일\0*.*\0";
    o.lpstrFile = buf;
    o.nMaxFile = 2048;
    o.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_FILEMUSTEXIST;
    if (!GetOpenFileNameW(&o)) return false;
    path = buf;
    return true;
}
void platformOpenNotices() {
    ShellExecuteW(g_hwnd, L"open", (platformAssetsDir() + L"\\THIRD_PARTY_NOTICES.txt").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
bool platformOpenFont(std::wstring& path) {
    wchar_t buf[2048] = {};
    OPENFILENAMEW o = {sizeof o};
    o.hwndOwner = g_hwnd;
    o.lpstrFilter = L"글꼴 (*.ttf *.otf *.ttc)\0*.ttf;*.otf;*.ttc\0모든 파일\0*.*\0";
    o.lpstrFile = buf;
    o.nMaxFile = 2048;
    o.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_FILEMUSTEXIST;
    if (!GetOpenFileNameW(&o)) return false;
    path = buf;
    return true;
}
static bool fileDialog(std::wstring& path, bool save) {
    wchar_t buf[2048] = {};
    wcsncpy_s(buf, path.c_str(), _TRUNCATE);
    OPENFILENAMEW o = {sizeof o};
    o.hwndOwner = g_hwnd;
    o.lpstrFilter = save ? L"Higenis Studio 도면 (*.hg)\0*.hg\0" : L"Higenis Studio 도면 (*.hg)\0*.hg;*.vellum\0모든 파일\0*.*\0";
    o.lpstrFile = buf;
    o.nMaxFile = 2048;
    o.lpstrDefExt = L"hg";
    o.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) return false;
    path = buf;
    return true;
}
bool platformSaveDialog(std::wstring& path) { return fileDialog(path, true); }
bool platformOpenDialog(std::wstring& path) { path.clear(); return fileDialog(path, false); }
bool platformPickFolder(std::wstring& path, const wchar_t* title) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return false;
    DWORD opt = 0;
    dlg->GetOptions(&opt);
    dlg->SetOptions(opt | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    dlg->SetTitle(title);
    bool ok = false;
    if (SUCCEEDED(dlg->Show(g_hwnd))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(dlg->GetResult(&it))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { path = p; CoTaskMemFree(p); ok = true; }
            it->Release();
        }
    }
    dlg->Release();
    return ok;
}

// ───────────────────────── 시작 ─────────────────────────
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring openPath, exportDir, scriptPath, logPath, pipeName;
    int winW = 1520, winH = 940;
    float dpi = 0;
    bool arduino = false;
    for (int i = 1; i < argc; i++) {
        std::wstring a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::wstring(argv[++i]) : std::wstring(); };
        if (a == L"--export") exportDir = next();
        else if (a == L"--arduino") { exportDir = next(); arduino = true; }
        else if (a == L"--script") scriptPath = next();
        else if (a == L"--log") logPath = next();
        else if (a == L"--pipe") pipeName = next();
        else if (a == L"--dpi") dpi = (float)_wtof(next().c_str());
        else if (a == L"--size") swscanf_s(next().c_str(), L"%dx%d", &winW, &winH);
        else openPath = a;
    }
    LocalFree(argv);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    fontface::setDir(exeDir() + L"\\assets\\fonts");
    Document doc = makeDemoDocument();
    if (!openPath.empty()) {
        std::string err;
        if (!loadDocument(doc, openPath, err)) {
            if (exportDir.empty()) MessageBoxW(nullptr, (L"도면을 열 수 없습니다.\n" + openPath + L"\n" + utf8ToWide(err)).c_str(), L"Higenis Studio", MB_ICONWARNING);
            return 2;
        }
    }
    std::wstring assets = exeDir() + L"\\assets";
    const bool fontOk = fontgen::load(assets + L"\\fonts\\IBMPlexSansKR-Regular.ttf");
    fontface::setDir(assets + L"\\fonts");
    fontgen::loadView(assets + L"\\fonts\\Montserrat-Medium.ttf", assets + L"\\fonts\\HigenisSymbols.ttf");
    if (!exportDir.empty()) {   // 창 없이 내보내기
        if (!fontOk) return 4;  // 한글 글꼴 없이 내보내면 장치에서 글자가 빈다
        if (arduino) {
            const std::vector<GenFile> fs = generateArduino(doc, "A");
            int kept = 0;
            const std::wstring sk = exportDir + L"\\" + utf8ToWide(sketchName(doc));
            if (writeFiles(fs, sk, kept) != (int)fs.size()) return 3;
            removeStale(fs, sk);
            return 0;
        }
        const std::vector<GenFile> fs = generateCode(doc, "A");
        int kept = 0;
        if (writeFiles(fs, exportDir, kept) != (int)fs.size()) return 3;
        removeStale(fs, exportDir);
        return 0;
    }

    if (!fontOk || GetFileAttributesW((assets + L"\\fonts\\BarlowCondensed-Regular.ttf").c_str()) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(nullptr, (L"글꼴을 찾을 수 없습니다. HigenisStudio.exe 옆에 assets 폴더가 있어야 합니다.\n" + assets).c_str(), L"Higenis Studio", MB_ICONERROR);
        return 1;
    }

    const bool scripted = !scriptPath.empty();
    if (scripted) {
        g_script.on = true;
        const std::string sp8 = wideToUtf8(scriptPath);
        g_script.dir = sp8.substr(0, sp8.find_last_of("\\/") + 1);
        std::string t = readAll(scriptPath);
        size_t st = 0;
        while (st < t.size()) {
            size_t e = t.find('\n', st);
            if (e == std::string::npos) e = t.size();
            std::string ln = t.substr(st, e - st);
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            g_script.lines.push_back(ln);
            st = e + 1;
        }
        if (!logPath.empty()) g_script.log = _wfopen(logPath.c_str(), L"wb");
    }

    ImGui_ImplWin32_EnableDpiAwareness();
    if (dpi <= 0) dpi = scripted ? 1.f : ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY));
    g.S = dpi;

    HICON icon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    WNDCLASSEXW wc = {sizeof wc, CS_CLASSDC, wndProc, 0, 0, inst, icon, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr, L"HigenisStudio", icon};
    RegisterClassExW(&wc);
    RECT rc = {0, 0, scripted ? winW : (LONG)(winW * dpi), scripted ? winH : (LONG)(winH * dpi)};
    DWORD style = scripted ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    if (!scripted) {
        RECT wa;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        rc.right = std::min<LONG>(rc.right, wa.right - wa.left - 40);
        rc.bottom = std::min<LONG>(rc.bottom, wa.bottom - wa.top - 60);
    }
    AdjustWindowRect(&rc, style, FALSE);
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Higenis Studio", style, scripted ? 0 : CW_USEDEFAULT, scripted ? 0 : CW_USEDEFAULT,
                             rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, inst, nullptr);
    DragAcceptFiles(g_hwnd, TRUE);
    // 제목 막대도 트레이싱지 색으로 (Windows 11)
    COLORREF cap = RGB(0xEC, 0xE8, 0xDE), txt = RGB(0x2A, 0x29, 0x26), brd = RGB(0x8C, 0x87, 0x7C);
    DwmSetWindowAttribute(g_hwnd, 35, &cap, sizeof cap);
    DwmSetWindowAttribute(g_hwnd, 36, &txt, sizeof txt);
    DwmSetWindowAttribute(g_hwnd, 34, &brd, sizeof brd);

    if (!createDevice(g_hwnd)) {
        MessageBoxW(nullptr, L"Direct3D 11을 시작할 수 없습니다.", L"Higenis Studio", MB_ICONERROR);
        return 1;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_dev, g_ctx);
    uiInit(dpi, wideToUtf8(assets));

    if (scripted) lvhost::manualClock();
    lvhost::init(doc.resW, doc.resH, doc.depth);
    g.doc = doc;
    g.path = openPath;
    g.hist.reset(g.doc, 0, 0, openPath.empty() ? "예제 도면" : "도면 열기");

    if (!scripted) { ShowWindow(g_hwnd, SW_SHOWDEFAULT); UpdateWindow(g_hwnd); }
    g_ready = true;
    // 에이전트 파이프: 보통은 켜고, 재생(자체 점검)에서는 --pipe로 이름을 줄 때만
    if (!scripted || !pipeName.empty()) agentpipe::start(g_hwnd, pipeName.empty() ? L"higenis-studio" : pipeName);

    // 할 일이 없으면 잔다: 입력이 끝난 뒤 0.4초, 애니메이션 중에만 다시 그린다
    ULONGLONG last = GetTickCount64();
    while (!g_quit) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
            last = GetTickCount64();
            if (m.message == WM_QUIT) g_quit = true;
        }
        if (g_quit) break;
        if (!g_script.on) {
            bool busy = GetTickCount64() - last < 400 || !g_deferred.empty() || uiWantsAnimation() || g.needsBuild || g.pending ||
                        agentpipe::pending() || g_agentWait > 0 || g_agentShot;
            if (!busy) {
                bool anim = lvhost::animating() || lvhost::simMoving(), caret = ImGui::GetIO().WantTextInput;
                DWORD wait = anim ? (g.sim ? 16 : 33) : caret ? 250 : INFINITE;
                DWORD r = MsgWaitForMultipleObjectsEx(0, nullptr, wait, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                if (r == WAIT_TIMEOUT && !anim && !caret) continue;
                if (r != WAIT_TIMEOUT) continue;   // 메시지부터 처리
            }
            if (IsIconic(g_hwnd)) { WaitMessage(); continue; }
            if (g_occluded && g_swap->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) { Sleep(30); continue; }
        }
        renderFrame();
    }

    agentpipe::stop();
    if (g_script.log) {
        fprintf(g_script.log, "RESULT %d checks, %d fails\n", g_script.checks, g_script.fails);
        fclose(g_script.log);
    }
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    for (Tex& t : g_texs) { release(t.srv); release(t.tex); }
    release(g_rtv); release(g_swap); release(g_ctx); release(g_dev);
    DestroyWindow(g_hwnd);
    CoUninitialize();
    return g_script.fails ? 1 : 0;
}
