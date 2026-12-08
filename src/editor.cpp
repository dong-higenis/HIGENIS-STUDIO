// 편집 동작: 개정, 선택, 시트 전환, 미리보기 동기화, 도면 열기·저장, 템플릿, 그림·배경, 파일 놓기
#include "ui.h"
#include "backdrop.h"
#include "docio.h"
#include "fontface.h"
#include "image.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

App g;

static void pctFromPx(Screen& s);   // % 단위 맞추기(아래)
static void pxFromPct(Screen& s);

// ───────────────────────── 동작 ─────────────────────────
Screen& curScreen() { return g.doc.screens[ImClamp(g.screen, 0, (int)g.doc.screens.size() - 1)]; }

Widget* selWidget() { return g.sel ? findWidget(curScreen(), g.sel) : nullptr; }

int widgetNumber(int id) { return widgetIndex(curScreen(), id) + 1; }

// 3:2 척도는 정수배가 아니라서 그대로 늘리면 흐려진다.
// 3배로 선명하게 키운 텍스처를 절반으로 줄여 그리면 픽셀 면적이 정확히 보존된다.
// 픽셀 미리보기에서 1.5배·1.25배도 픽셀이 고르게: 3배·5배로 올린 그림을 절반·1/4로 보인다
static int wantPrescale() { return g.zoomTarget == 1.5f ? 3 : g.zoomTarget == 1.25f && g.doc.resW * 5 <= 4096 && g.doc.resH * 5 <= 4096 ? 5 : 1; }

// 매끈하게 보기: 척도만큼 다시 그린다. 1:1에서는 장치 픽셀이 곧 화면 픽셀이다
static float wantView() {
    if (g.pixelView || fabsf(g.zoomTarget - 1.f) < 1e-3f) return 0.f;
    const float cap = sqrtf(6.0e6f / ((float)g.doc.resW * g.doc.resH));   // 너무 크면 조금 작게 그려 늘린다
    return std::min(g.zoomTarget, std::max(cap, 1.f));
}

static void uploadCanvas() {
    if (lvhost::smoothOn()) {
        g.texPre = 1;
        g.viewK = wantView();
        platformUploadCanvas(lvhost::smoothPixels(), lvhost::smoothWidth(), lvhost::smoothHeight(), 1);
        return;
    }
    g.viewK = 0.f;
    g.texPre = wantPrescale();
    platformUploadCanvas(lvhost::pixels(), lvhost::width(), lvhost::height(), g.texPre);
}

static bool viewStale() { return wantView() != g.viewK || (g.viewK == 0.f && wantPrescale() != g.texPre); }

// 비쳐 볼 시트: 직전에 보던 시트, 없으면 이웃 시트
int traceSheet() {
    int n = (int)g.doc.screens.size();
    if (n < 2) return -1;
    if (g.prevScreen >= 0 && g.prevScreen < n && g.prevScreen != g.screen) return g.prevScreen;
    return g.screen > 0 ? g.screen - 1 : 1;
}

void toggleTrace() {
    if (!g.trace && traceSheet() < 0) { showToast("겹쳐 볼 다른 시트가 없습니다"); return; }
    g.trace = !g.trace;
    g.traceKey.clear();
    g.needsBuild = true;
}

// 다른 시트를 렌더한 뒤 윤곽선만 청색 연필로 따라 그린다
static void buildTrace() {
    int ts = traceSheet();
    if (!g.trace || ts < 0) return;
    char key[96];
    snprintf(key, sizeof key, "%d/%d/%d/%dx%d/%d", ts, g.hist.base, g.hist.cur, g.doc.resW, g.doc.resH, wantPrescale());
    if (g.traceKey == key) return;
    g.traceKey = key;
    lvhost::setView(0);
    lvhost::build(viewDoc(), ts, 0, ST_DEFAULT);
    lvhost::takeFrame();
    const int n = lvhost::width() * lvhost::height();
    std::vector<uint32_t> out(n);
    const uint32_t* p = lvhost::pixels();
    const int W = lvhost::width(), H = lvhost::height();
    auto diff = [](uint32_t a, uint32_t b) {
        return std::max({abs((int)((a >> 16) & 255) - (int)((b >> 16) & 255)), abs((int)((a >> 8) & 255) - (int)((b >> 8) & 255)),
                         abs((int)(a & 255) - (int)(b & 255))});
    };
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const uint32_t c = p[y * W + x];
            int e = 0;
            if (x + 1 < W) e = std::max(e, diff(c, p[y * W + x + 1]));
            if (y + 1 < H) e = std::max(e, diff(c, p[(y + 1) * W + x]));
            uint32_t al = e < 6 ? 0u : (uint32_t)std::min(235, 40 + e * 2);   // 여린 테두리도 선으로
            out[y * W + x] = (al << 24) | 0x00559BD8u;
        }
    platformUploadCanvas(out.data(), lvhost::width(), lvhost::height(), wantPrescale(), 1);
}

// 고른 언어로 바꾼 사본. lvhost가 그리는 동안 이 도면을 계속 보므로 여기 둔다
static Document g_viewDoc;

// 테마는 빼고: 시뮬레이터가 테마를 바꿀 수 있게
const Document& viewDocRaw() {
    if (g.lang <= 0 || g.lang >= (int)g.doc.langs.size()) { g.lang = 0; return g.doc; }
    g_viewDoc = translatedDoc(g.doc, g.lang);
    return g_viewDoc;
}

const Document& viewDoc() {
    if (g.theme < 0 || g.theme >= (int)g.doc.themes.size()) g.theme = 0;
    const Document& v = viewDocRaw();
    if (g.theme <= 0) return v;
    g_viewDoc = themedDoc(v, g.theme);
    return g_viewDoc;
}

std::string* langText(Widget& w, std::string* base) {
    if (g.lang <= 0 || g.lang >= (int)g.doc.langs.size() || base != trSource(w)) return base;
    if ((int)w.tr.size() < (int)g.doc.langs.size() - 1) w.tr.resize(g.doc.langs.size() - 1);
    return &w.tr[g.lang - 1];
}

static std::string g_viewKey;   // 지금 그린 모달·탭 펼침

void rebuildNow() {
    buildTrace();
    if (g.sel && !findWidget(curScreen(), g.sel)) g.sel = 0;
    lvhost::setView(wantView());
    lvhost::setMotionTime(g.motionT);
    pctFromPx(curScreen());
    lvhost::build(viewDoc(), g.screen, g.sel, g.editState);
    pxFromPct(curScreen());
    g_viewKey = editorViewKey(curScreen(), g.sel);
    g.issues = runLint(g.doc, curScreen(), LintView{lvhost::coords(), lvhost::styleValue});
    if (lvhost::takeFrame()) uploadCanvas();
    g.needsBuild = false;
}

// 매 프레임: 도면 텍스처를 지금 도면·보기와 맞춘다(시뮬레이터면 새 프레임만 올린다)
void syncPreview() {
    if (g.sim) {
        if (wantView() != g.viewK) { lvhost::setView(wantView()); lvhost::redraw(); }
        if (lvhost::takeFrame() || (g.viewK == 0.f && wantPrescale() != g.texPre)) uploadCanvas();
        return;
    }
    if (g.needsBuild || viewStale() || editorViewKey(curScreen(), g.sel) != g_viewKey) rebuildNow();
    else if (lvhost::takeFrame()) uploadCanvas();
}

// 새 이름을 다듬어 돌려준다. 쓸 수 없으면 알리고 빈 문자열
std::string identOrWarn(const std::string& in) {
    std::string n = sanitizeIdent(in);
    if (n.empty()) showToast("C 이름이 되므로 영문·숫자·밑줄을 쓰세요");
    return n;
}

// % 단위: px 칸(x, y, w, h)은 마지막으로 그린 크기다.
// 사용자가 px를 바꿨으면(끌기·숫자·정렬 …) %를 거기에 맞추고, 아니면 %가 기준이라 부모를 키우면 따라 커진다
static void pctFromPx(Screen& s) {
    for (Widget& w : s.widgets) {
        Extra& x = w.x2;
        if (!(x.ux | x.uy | x.uw | x.uh)) continue;
        const Rect c = lvhost::contentRect(w.parent);
        const double cw = std::max(1, rw(c)), ch = std::max(1, rh(c));
        auto fix = [](int on, int px, int& seen, int& pct, double size) {
            if (on && seen != INT_MIN && px != seen) { pct = (int)std::lround(px * 100.0 / size); seen = px; }
        };
        fix(x.ux, w.x, x.seenX, x.pcx, cw);
        fix(x.uy, w.y, x.seenY, x.pcy, ch);
        fix(x.uw && !w.autoSize, w.w, x.seenW, x.pcw, cw);
        fix(x.uh && !w.autoSize, w.h, x.seenH, x.pch, ch);
    }
}
// 그린 뒤: %에서 px를 다시 구한다(LVGL처럼 내림)
static void pxFromPct(Screen& s) {
    for (Widget& w : s.widgets) {
        Extra& x = w.x2;
        if (!(x.ux | x.uy | x.uw | x.uh)) continue;
        const Rect c = lvhost::contentRect(w.parent);
        const int cw = std::max(1, rw(c)), ch = std::max(1, rh(c));
        if (x.ux) x.seenX = w.x = x.pcx * cw / 100;
        if (x.uy) x.seenY = w.y = x.pcy * ch / 100;
        if (x.uw && !w.autoSize) x.seenW = w.w = std::max(1, x.pcw * cw / 100);
        if (x.uh && !w.autoSize) x.seenH = w.h = std::max(1, x.pch * ch / 100);
    }
}

// 마지막 개정과 내용이 같으면 개정을 만들지 않는다
static bool unchanged() {
    return g.hist.cur >= 0 && serializeDocument(g.hist.revs[g.hist.cur].doc, false) == serializeDocument(g.doc, false);
}

void flushLive() {
    // 이름을 고치다 다른 곳으로 간 경우: 쓸 수 있는 이름으로 다듬어 확정한다
    if (g.nameEdit) {
        for (Screen& s : g.doc.screens)
            if (Widget* w = findWidget(s, g.nameEdit)) {
                std::string n = identOrWarn(w->name);
                w->name = n.empty() ? g.nameBefore : uniqueName(s, n, w->id);
                if (w->name != g.nameBefore) { g.live = true; g.liveNote = g.nameBefore + " → " + w->name; g.liveSel = w->id; }
            }
        g.nameEdit = 0;
        g.needsBuild = true;
    }
    if (g.sheetEdit >= 0) {
        if (g.sheetEdit < (int)g.doc.screens.size()) {
            Screen& s = g.doc.screens[g.sheetEdit];
            std::string n = identOrWarn(s.name);
            s.name = n.empty() ? g.nameBefore : n;
            if (s.name != g.nameBefore) { renameSheetRefs(g.doc, g.nameBefore, s.name); g.live = true; g.liveNote = "시트 이름 " + s.name; g.liveSel = 0; }
        }
        g.sheetEdit = -1;
    }
    if (!g.live) return;
    g.live = false;
    pctFromPx(curScreen());
    if (unchanged()) return;
    g.hist.commit(g.doc, g.screen, g.liveSel, g.liveNote);
    g.revAnimT = g.now;
    g.dirty = true;
    g.needsBuild = true;
    g.mergeKey.clear();
}

void commit(const std::string& note) {
    g.live = false;
    g.nameEdit = 0;
    g.sheetEdit = -1;
    pctFromPx(curScreen());
    if (unchanged()) return;
    g.hist.commit(g.doc, g.screen, g.sel, note);
    g.revAnimT = g.now;
    g.dirty = true;
    g.needsBuild = true;
    g.mergeKey.clear();
}

void commitMerge(const std::string& note, const std::string& key) {
    if (key == g.mergeKey && g.now - g.mergeT < 1.2 && g.hist.cur == (int)g.hist.revs.size() - 1 && g.hist.cur > 0) {
        Revision& r = g.hist.revs[g.hist.cur];
        pctFromPx(curScreen());
        r.doc = g.doc; r.note = note; r.sel = g.sel; r.time = nowStamp();
        if (g.hist.saved == g.hist.cur) g.hist.saved = -1;
        g.dirty = true;
        g.needsBuild = true;
    } else {
        commit(note);
        g.mergeKey = key;
    }
    g.mergeT = g.now;
}

static void applyRevision(int from, int to) {
    g.hist.cur = to;
    const Revision& r = g.hist.revs[to];
    g.doc = r.doc;
    g.screen = ImClamp(r.screen, 0, (int)g.doc.screens.size() - 1);
    int want = g.hist.revs[std::max(from, to)].sel;
    g.sel = (want && findWidget(curScreen(), want)) ? want : (r.sel && findWidget(curScreen(), r.sel) ? r.sel : 0);
    g.dirty = g.hist.cur != g.hist.saved;
    g.needsBuild = true;
    g.mergeKey.clear();
}

void undo() { flushLive(); if (g.hist.canUndo()) applyRevision(g.hist.cur, g.hist.cur - 1); }

void redo() { flushLive(); if (g.hist.canRedo()) applyRevision(g.hist.cur, g.hist.cur + 1); }

void gotoRevision(int i) {
    flushLive();
    if (i >= 0 && i < (int)g.hist.revs.size() && i != g.hist.cur) applyRevision(g.hist.cur, i);
}

void selectWidget(int id) {
    if (g.sel == id) return;
    flushLive();
    g.sel = id;
    g.editState = ST_DEFAULT;
    g.renameId = 0;
    g.needsBuild = true;
}

void switchScreen(int i) {
    if (i == g.screen || i < 0 || i >= (int)g.doc.screens.size()) return;
    flushLive();
    g.prevScreen = g.screen;
    g.screen = i;
    g.motionT = -1;
    g.sel = 0;
    g.editState = ST_DEFAULT;
    g.needsBuild = true;
}

void showToast(const std::string& t) { g.toast = t; g.toastT = g.now; }

void resetTo(const Document& d, const std::wstring& path, const char* note) {
    if (g.sim) simToggle();
    g.doc = d;
    g.path = path;
    g.screen = 0;
    g.sel = 0;
    g.armed = -1;
    g.bomFolded.clear();
    g.editState = ST_DEFAULT;
    g.hist.reset(g.doc, 0, 0, note);
    g.dirty = false;
    g.needsBuild = true;
    g.needFit = true;
}

void newDocument() { resetTo(makeEmptyDocument(), L"", "새 도면"); }

void openDocumentDialog() {
    std::wstring p;
    if (!platformOpenDialog(p)) return;
    Document d;
    std::string err;
    if (!loadDocument(d, p, err)) { showToast("열 수 없음 · " + err); return; }
    resetTo(d, p, "도면 열기");
    showToast("열림 · " + wideToUtf8(p.substr(p.find_last_of(L"\\/") + 1)));
}

bool saveCurrent(bool saveAs) {
    flushLive();
    std::wstring p = g.path;
    if (p.empty() || saveAs) {
        if (p.size() > 7 && p.substr(p.size() - 7) == L".vellum") p = p.substr(0, p.size() - 7) + L".hg";
        std::string base = sanitizeIdent(g.doc.project);
        p = utf8ToWide((base.empty() ? std::string("untitled") : base) + ".hg");
        if (!platformSaveDialog(p)) return false;
    }
    std::string err;
    if (!saveDocument(g.doc, p, err)) { showToast("저장 실패 · " + err); return false; }
    g.path = p;
    g.dirty = false;
    g.hist.saved = g.hist.cur;
    showToast("저장됨 · " + wideToUtf8(p.substr(p.find_last_of(L"\\/") + 1)));
    return true;
}

// ───────────────────────── 표준도 ─────────────────────────
static std::vector<Standard> g_stds;

static bool g_stdsLoaded = false;

const std::vector<Standard>& standards() {
    if (!g_stdsLoaded) { g_stds = loadStandards(platformAssetsDir() + L"\\standards"); g_stdsLoaded = true; }
    return g_stds;
}

int standardCount() { return (int)standards().size(); }

static void openStandardNow(int i) {
    if (i < 0 || i >= standardCount()) return;
    Document d = standards()[i].doc;
    resetTo(d, L"", ("템플릿 " + d.project).c_str());
    showToast("템플릿으로 시작 · " + d.project);
}

void startStandard(int i) { g.pendingStd = i; requestAction(4); }

// 지금 도면에 시트로 더한다 (해상도가 같을 때만)
bool addStandardSheet(int i) {
    if (i < 0 || i >= standardCount()) return false;
    const Document& t = standards()[i].doc;
    if (t.resW != g.doc.resW || t.resH != g.doc.resH || t.screens.empty()) return false;
    flushLive();
    Screen s = t.screens[0];
    for (auto& a : t.images) {
        if (image::find(g.doc, a->name)) {   // 이름이 겹치면 바꿔서 담는다
            auto c = std::make_shared<ImageAsset>(*a);
            for (int k = 2; image::find(g.doc, c->name) || image::find(t, c->name); k++) c->name = a->name + "_" + std::to_string(k);
            for (auto& w : s.widgets) renameImageRefs(w, a->name, c->name);
            g.doc.images.push_back(c);
        } else g.doc.images.push_back(a);
    }
    std::map<int, int> faceMap;
    for (auto& f : t.fonts) {
        int id = 1;
        bool have = false;
        for (auto& x : g.doc.fonts) { if (x->key == f->key && x->index == f->index) { faceMap[f->id] = x->id; have = true; } id = std::max(id, x->id + 1); }
        if (have) continue;
        auto c = std::make_shared<FontAsset>(*f);
        c->id = id;
        faceMap[f->id] = id;
        g.doc.fonts.push_back(c);
    }
    for (auto& w : s.widgets)
        for (auto& i : w.style.items) if (StyleSet::propOf(i.key) == SP_FACE && faceMap.count(i.v)) i.v = faceMap[i.v];
    std::map<int, int> remap;
    for (auto& w : s.widgets) remap[w.id] = g.doc.nextId++;
    for (auto& w : s.widgets) { w.id = remap[w.id]; if (w.parent) w.parent = remap[w.parent]; }
    std::string base = s.name;
    for (int k = 2;; k++) {
        bool dup = false;
        for (auto& x : g.doc.screens) if (x.name == s.name) dup = true;
        if (!dup) break;
        s.name = base + "_" + std::to_string(k);
    }
    if (!t.credit.empty() && g.doc.credit.find(t.credit) == std::string::npos) g.doc.credit += (g.doc.credit.empty() ? "" : " / ") + t.credit;
    g.doc.screens.insert(g.doc.screens.begin() + g.screen + 1, s);
    g.prevScreen = g.screen;
    g.screen++;
    g.sel = 0;
    commit("템플릿 시트 " + t.project);
    return true;
}

void doAction(int a) {
    if (a == 1) platformRequestClose();
    if (a == 2) newDocument();
    if (a == 3) openDocumentDialog();
    if (a == 4) openStandardNow(g.pendingStd);
}

void requestAction(int a) {
    flushLive();
    if (g.dirty) g.pending = a;
    else doAction(a);
}

void regenerateExport() {
    const std::string rev = g.hist.label(g.hist.cur);
    g.gen = g.genMode == 1 ? generateArduino(g.doc, rev) : generateCode(g.doc, rev);
    g.genTab = g.genMode == 1 ? std::min(1, (int)g.gen.size() - 1) : std::min(2, (int)g.gen.size() - 1);
}

void openExportDialog() {
    flushLive();
    regenerateExport();
    g.stampT = -10;
    g.openExport = true;
}

// ── 그림 ──
// 처음 넣은 그림은 화면에 알맞은 크기로
void sizeToImage(Widget& w, const ImageAsset& a, double maxFrac) {
    const double s = std::min({1.0, g.doc.resW * maxFrac / a.w, g.doc.resH * maxFrac / a.h});
    w.w = std::max(8, (int)lround(a.w * s));
    w.h = std::max(8, (int)lround(a.h * s));
    w.autoSize = false;
}

static bool setImage(Widget& w, const std::wstring& path) {
    std::string err;
    auto a = image::load(path, g.doc, err);
    if (!a) { showToast("불러올 수 없음 · " + err); return false; }
    const TypeInfo& ti = typeInfo(WType::Image);
    const bool fresh = w.text.empty() && w.w == ti.defW && w.h == ti.defH;
    g.doc.images.push_back(a);
    w.text = a->name;
    w.text2.clear();
    if (fresh) sizeToImage(w, *a, 0.6);
    commit(w.name + " 이미지 " + a->file);
    showToast("이미지 " + a->file + " · " + std::to_string(a->w) + " × " + std::to_string(a->h));
    return true;
}

// 시트 배경 그림: 맨 뒤에 시트 크기의 잠긴 그림 위젯 하나(img_bg)
int backdropWidget(const Screen& s) {
    for (const Widget& w : s.widgets)
        if (w.parent == 0 && w.type == WType::Image && w.name.compare(0, 6, "img_bg") == 0) return w.id;
    return 0;
}

void applyBackdrop(int k) {
    Document& d = g.doc;
    Screen& s = curScreen();
    auto a = image::fromPixels(d, std::string("bg_") + backdrop::key(k), std::string(backdrop::name(k)) + ".png", d.resW, d.resH,
                               backdrop::render(k, d.resW, d.resH));
    if (!a) return;
    d.images.push_back(a);
    int id = backdropWidget(s);
    if (!id) {
        id = addWidget(d, s, WType::Image, 0, 0, 0, d.resW, d.resH);
        findWidget(s, id)->name = uniqueName(s, "img_bg", id);
    }
    moveSiblingTo(s, id, 0);
    Widget& w = *findWidget(s, id);
    w.text = a->name;
    w.text2.clear();
    w.x = 0; w.y = 0; w.w = d.resW; w.h = d.resH;
    w.autoSize = false;
    w.align = 0;
    w.minv = image::FIT_COVER;
    w.locked = true;
    w.hidden = false;
    g.needsBuild = true;
    commit(std::string("배경 이미지 ") + backdrop::name(k));
}

void removeBackdrop() {
    Screen& s = curScreen();
    if (const int id = backdropWidget(s)) {
        deleteWidget(s, id);
        g.needsBuild = true;
        commit("배경 이미지 제거");
    }
}

// 견본: 칸을 잘게 나눠 네 귀퉁이 색으로 칠한다(텍스처 없이)
void backdropSwatch(ImDrawList* dl, int k, ImVec2 a, ImVec2 b) {
    const int NX = 12, NY = 8;
    auto C = [&](int ix, int iy) {
        const uint32_t c = backdrop::sample(k, (float)ix / NX, (float)iy / NY);
        return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, 255);
    };
    const ImVec2 cs((b.x - a.x) / NX, (b.y - a.y) / NY);
    for (int iy = 0; iy < NY; iy++)
        for (int ix = 0; ix < NX; ix++) {
            const ImVec2 p0 = a + ImVec2(cs.x * ix, cs.y * iy);
            dl->AddRectFilledMultiColor(p0, p0 + cs + ImVec2(0.5f, 0.5f), C(ix, iy), C(ix + 1, iy), C(ix + 1, iy + 1), C(ix, iy + 1));
        }
}

void importImage(Widget& w) {
    std::wstring p;
    if (platformOpenImage(p)) setImage(w, p);
}

void dropFile(const std::wstring& path, ImVec2 m) {
    if (g.sim || GImGui->OpenPopupStack.Size > 0) return;
    std::wstring ext = path.substr(path.find_last_of(L'.') == std::wstring::npos ? path.size() : path.find_last_of(L'.'));
    for (wchar_t& c : ext) c = towlower(c);
    flushLive();
    if (ext == L".hg" || ext == L".vellum") {
        Document d;
        std::string err;
        if (g.dirty) { showToast("저장하지 않은 변경 사항이 있어 열지 않았습니다"); return; }
        if (!loadDocument(d, path, err)) { showToast("열 수 없음 · " + err); return; }
        resetTo(d, path, "도면 열기");
        return;
    }

    const ImVec2 o = canvasDevToScreen(0, 0), e = canvasDevToScreen((float)g.doc.resW, (float)g.doc.resH);
    const float Z = (e.x - o.x) / g.doc.resW;
    const ImVec2 dev((m.x - o.x) / Z, (m.y - o.y) / Z);
    // 그림 부품 위에 놓으면 그 그림을 바꾸고, 빈 곳이면 새로 만든다
    Screen& s = curScreen();
    Widget* hit = nullptr;
    for (auto& w : s.widgets) {
        if (w.type != WType::Image || w.hidden) continue;
        auto it = lvhost::coords().find(w.id);
        if (it != lvhost::coords().end() && dev.x >= it->second.x1 && dev.x <= it->second.x2 && dev.y >= it->second.y1 && dev.y <= it->second.y2) hit = &w;
    }
    if (hit) { const int id = hit->id; selectWidget(id); if (Widget* w = findWidget(curScreen(), id)) setImage(*w, path); return; }
    std::string err;
    auto a = image::load(path, g.doc, err);
    if (!a) { showToast("불러올 수 없음 · " + err); return; }
    const int id = addWidget(g.doc, s, WType::Image, 0, 0, 0, 10, 10);
    Widget& w = *findWidget(s, id);
    g.doc.images.push_back(a);
    w.text = a->name;
    sizeToImage(w, *a, 0.6);
    w.x = ImClamp((int)lroundf(dev.x - w.w * 0.5f), 0, std::max(0, g.doc.resW - w.w));
    w.y = ImClamp((int)lroundf(dev.y - w.h * 0.5f), 0, std::max(0, g.doc.resH - w.h));
    g.sel = id;
    g.editState = ST_DEFAULT;
    commit(w.name + " 이미지 " + a->file);
    showToast("이미지 " + a->file + " · " + std::to_string(a->w) + " × " + std::to_string(a->h));
}

void deleteSelected() {
    Widget* w = selWidget();
    if (!w) return;
    const std::vector<int> roots = selectionRoots();
    std::string n = roots.size() == 1 ? w->name : "위젯 " + std::to_string(roots.size()) + "개";
    for (int id : roots) {
        auto it = lvhost::coords().find(id);
        if (it != lvhost::coords().end()) g.ghosts.push_back({it->second, g.now});
        deleteWidget(curScreen(), id);
    }
    g.sel = 0;
    g.extra.clear();
    commit(n + " 삭제");
}

void duplicateSelected() {
    Widget* w = selWidget();
    if (!w) return;
    const std::vector<int> roots = selectionRoots();
    std::string n = roots.size() == 1 ? w->name : "위젯 " + std::to_string(roots.size()) + "개";
    std::vector<int> made;
    for (int id : roots) made.push_back(duplicateWidget(g.doc, curScreen(), id));
    setSelection(made);
    commit(n + " 복제");
}

bool moveSubtree(Screen& s, int id, int target, int mode) {
    if (id == target || isAncestor(s, id, target)) return false;
    int i = widgetIndex(s, id);
    if (i < 0) return false;
    {   // 모달은 시트에, 탭 페이지는 자기 탭 뷰에만
        const Widget* tw = findWidget(s, target);
        if (!tw || !canHold(s, mode == 2 ? target : tw->parent, s.widgets[i].type)) return false;
        if (isPage(s.widgets[i].type) && (mode == 2 ? target : tw->parent) != s.widgets[i].parent) return false;
    }
    auto it = lvhost::coords().find(id);
    bool haveAbs = it != lvhost::coords().end();
    Rect abs = haveAbs ? it->second : Rect{};
    int oldParent = s.widgets[i].parent;
    int e = subtreeEnd(s, i);
    std::vector<Widget> blk(s.widgets.begin() + i, s.widgets.begin() + e);
    s.widgets.erase(s.widgets.begin() + i, s.widgets.begin() + e);
    int ti = widgetIndex(s, target);
    if (ti < 0) { s.widgets.insert(s.widgets.begin() + i, blk.begin(), blk.end()); return false; }
    int at, np;
    if (mode == 0) { at = ti; np = s.widgets[ti].parent; }
    else if (mode == 1) { at = subtreeEnd(s, ti); np = s.widgets[ti].parent; }
    else { at = subtreeEnd(s, ti); np = target; }
    blk[0].parent = np;
    if (haveAbs && np != oldParent) {
        Rect c = lvhost::contentRect(np);
        blk[0].x = abs.x1 - c.x1 - alignAnchor(blk[0].align, false, rw(c), rw(abs));
        blk[0].y = abs.y1 - c.y1 - alignAnchor(blk[0].align, true, rh(c), rh(abs));
    }
    s.widgets.insert(s.widgets.begin() + at, blk.begin(), blk.end());
    return true;
}
