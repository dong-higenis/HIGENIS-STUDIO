// Win32 창, Direct3D 11, 입력기, 메시지 루프, 파일 대화상자 (platform.h, win32host.h 구현)
#include "win32host.h"
#include "agentpipe.h"
#include "automation.h"
#include "export.h"
#include "lvhost.h"
#include "platform.h"
#include "ui.h"

#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <commdlg.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <imm.h>
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <algorithm>
#include <cstdio>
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
struct Tex { ID3D11Texture2D* tex = nullptr; ID3D11ShaderResourceView* srv = nullptr; int w = 0, h = 0; } g_texs[6];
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

void renderFrame() {
    if (g_resizeW && g_resizeH) {
        release(g_rtv);
        g_swap->ResizeBuffers(0, g_resizeW, g_resizeH, DXGI_FORMAT_UNKNOWN, 0);
        g_resizeW = g_resizeH = 0;
        createRtv();
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    if (IsIconic(g_hwnd)) {   // 최소화한 창은 크기가 0이다: 마지막 크기(백버퍼)로 배치한다
        DXGI_SWAP_CHAIN_DESC sd{};
        if (SUCCEEDED(g_swap->GetDesc(&sd)) && sd.BufferDesc.Width && sd.BufferDesc.Height)
            ImGui::GetIO().DisplaySize = ImVec2((float)sd.BufferDesc.Width, (float)sd.BufferDesc.Height);
    }
    automation::beforeFrame();
    ImGui::NewFrame();
    uiFrame();
    ImGui::Render();
    const float cc[4] = {0xEC / 255.f, 0xE8 / 255.f, 0xDE / 255.f, 1.f};
    g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_ctx->ClearRenderTargetView(g_rtv, cc);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    const std::wstring shot = automation::takeShot();
    if (!shot.empty()) automation::shotSaved(shot, saveBackbuffer(shot));
    HRESULT hr = g_swap->Present(automation::scripted() ? 0 : 1, 0);
    g_occluded = hr == DXGI_STATUS_OCCLUDED;
    std::vector<Deferred> later;
    later.swap(g_deferred);
    for (const Deferred& m : later) ImGui_ImplWin32_WndProcHandler(g_hwnd, m.msg, m.w, m.l);
    syncIme(ImGui::GetIO().WantTextInput);
}
}  // namespace

namespace win32 {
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

HWND window() { return g_hwnd; }
bool imeContext() {
    HIMC ic = ImmGetContext(g_hwnd);
    if (ic) ImmReleaseContext(g_hwnd, ic);
    return ic != nullptr;
}
std::string imeDebug() {
    char b[96];
    snprintf(b, sizeof b, "on=%d context=%d composing=%d deferred=%d", g_imeOn, imeContext(), g_composing, (int)g_deferred.size());
    return b;
}

bool open(HINSTANCE inst, int winW, int winH, float dpi, bool scripted) {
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
        return false;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_dev, g_ctx);
    return true;
}

void show(bool visible) {
    if (visible) { ShowWindow(g_hwnd, SW_SHOWDEFAULT); UpdateWindow(g_hwnd); }
    g_ready = true;
}

void run() {
    // 할 일이 없으면 잔다: 입력이 끝난 뒤 0.4초, 애니메이션 중, 시뮬레이터의 타이머가 돌 때에만 다시 그린다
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
        if (!automation::scripted()) {
            bool busy = GetTickCount64() - last < 400 || !g_deferred.empty() || uiWantsAnimation() || g.needsBuild || g.pending ||
                        automation::busy();
            if (!busy) {
                bool anim = lvhost::animating() || lvhost::simMoving(), caret = ImGui::GetIO().WantTextInput;
                DWORD wait = anim ? (g.sim ? 16 : 33) : caret ? 250 : INFINITE;
                const int timer = lvhost::simNextTimerMs();   // 시뮬레이터: 로직 플로우의 타이머·지연이 돌 때 깨어난다
                if (timer >= 0) wait = std::min(wait, (DWORD)std::max(timer, 1));
                DWORD r = MsgWaitForMultipleObjectsEx(0, nullptr, wait, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                if (r != WAIT_TIMEOUT) continue;   // 메시지부터 처리
            }
            // 창을 최소화했거나 다른 창에 가려져 있으면 그리지 않는다. 다만 에이전트 파이프의 명령이 기다리면 그 프레임은 돈다
            // (그러지 않으면 창을 내려 둔 동안 파이프가 답하지 않는다)
            const bool agent = automation::busy();
            if (IsIconic(g_hwnd) && !agent) { WaitMessage(); continue; }
            if (!agent && g_occluded && g_swap->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) { Sleep(30); continue; }
        }
        renderFrame();
    }
}

void close() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    for (Tex& t : g_texs) { release(t.srv); release(t.tex); }
    release(g_rtv); release(g_swap); release(g_ctx); release(g_dev);
    DestroyWindow(g_hwnd);
}
}  // namespace win32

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
double platformAgentIdle() { return agentpipe::idleSeconds(); }
std::string platformAgentPipe() { return wideToUtf8(agentpipe::pipeName()); }
std::wstring platformAssetsDir() { return win32::exeDir() + L"\\assets"; }
bool replaceFile(const std::wstring& from, const std::wstring& to) {
    return MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
std::string fontLicenseText(const char* oflFile) {
    std::string t = win32::readAll(platformAssetsDir() + L"\\fonts\\" + utf8ToWide(oflFile));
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
