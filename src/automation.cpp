// 입력 재생(자체 점검)과 에이전트 파이프 명령: 같은 명령을 스크립트 파일과 파이프에서 받는다
#include "automation.h"
#include "agentpipe.h"
#include "docio.h"
#include "fontface.h"
#include "fontgen.h"
#include "image.h"
#include "lvhost.h"
#include "platform.h"
#include "stock.h"
#include "ui.h"
#include "win32host.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <unordered_map>

namespace {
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
        {"down", ImGuiKey_DownArrow}, {"[", ImGuiKey_LeftBracket}, {"\\", ImGuiKey_Backslash}, {"]", ImGuiKey_RightBracket}, {"back", ImGuiKey_Backspace}};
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

// 로직 노드 명령이 고치는 곳: 공통 로직이나 지금 시트
static Screen& nodeScreen() { return g.logicCommon ? g.doc.common : curScreen(); }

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
    else if (key == "var") got = lvhost::varText(name);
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
    else if (key == "sheetevents") got = std::to_string(curScreen().events.size());
    else if (key == "nodes") got = std::to_string(nodeScreen().nodes.size());
    else if (key == "links") got = std::to_string(nodeScreen().links.size());
    else if (key == "logic") got = g.logic ? "1" : "0";
    else if (key == "logichit") got = g.sim && lvhost::logicHit(g.logicCommon ? -1 : lvhost::simScreen(), atoi(name.c_str())) >= 0 ? "1" : "0";   // logichit:노드id
    else if (key == "keep") got = curScreen().keep ? "1" : "0";
    else if (key == "simstack") got = std::to_string(lvhost::simStackDepth());
    else if (key == "next") got = curScreen().next + "/" + std::to_string(curScreen().nextMs);
    else if (key == "widgets") got = std::to_string(curScreen().widgets.size());
    else if (key == "editstate") got = std::to_string(g.editState);   // 스타일 패널에서 고른 상태
    else if (key == "editpart") got = partName(g.editPart);
    else if (key == "armed") got = std::to_string(g.armed);
    else if (key == "drag") got = std::to_string((int)g.drag);
    else if (key == "popup") got = std::to_string(ImGui::GetCurrentContext()->OpenPopupStack.Size);
    else if (key == "trace") got = g.trace ? "1" : "0";
    else if (key == "errors") { int e = 0; for (auto& i : g.issues) e += i.error; got = std::to_string(e); }
    else if (key == "issues") { got.clear(); for (auto& i : g.issues) if (i.error) got += (got.empty() ? "" : " | ") + i.msg; if (got.empty()) got = "-"; }   // 오류 글
    else if (key == "ime") got = win32::imeContext() ? "1" : "0";
    else if (key == "fonts") { got.clear(); for (auto& [sz, cps] : fontgen::plan(g.doc).sizes) got += (got.empty() ? "" : ",") + std::to_string(sz) + ":" + std::to_string(cps.size()); }
    else if (key == "sim") got = g.sim ? "1" : "0";
    else if (key == "simtimer") got = lvhost::simNextTimerMs() < 0 ? "none" : "waiting";   // 시뮬레이터: 기다리는 타이머가 있는가(창이 쉬다가 깨어날 때)
    else if (key == "simsheet") got = g.sim ? g.doc.screens[lvhost::simScreen()].name : "-";
    else if (key == "simlog") got = std::to_string(lvhost::simLog().size());
    else if (key == "simtext") got = lvhost::simWantsText() ? "1" : "0";
    else if (key == "simlast") {   // 마지막 기록: 부품/사건/콜백/이동/값/횟수>1
        got = "-";
        if (!lvhost::simLog().empty()) { auto& e = lvhost::simLog().back(); got = e.name + "/" + (e.code < 0 ? "after" : eventKey(e.code)) + "/" + e.cb + "/" + e.go + "/" + e.value; }
    }
    else if (key == "images") got = std::to_string(g.doc.images.size());
    else if (key == "gen") got = std::to_string(g.gen.size());
    else if (key == "flash" || key == "sdmove") {   // flash: 아두이노 펌웨어가 앱 칸에 들어가는가(fit|over) · sdmove: 넘칠 때 SD로 옮기자고 할 이미지 수
        const FlashPlan fp = flashPlan(g.doc, generateArduino(g.doc, ""));
        got = key == "flash" ? (fp.scheme.empty() ? "over" : "fit") : std::to_string(sdMove(g.doc, fp).images);
    }
    else if (key == "hasissue") {   // hasissue:글자 1 — 검사 결과(오류·권고)에 그 글자가 있는가
        got = "0";
        for (auto& i : g.issues) if (i.msg.find(name) != std::string::npos) got = "1";
    }
    else if (key == "gencode") {   // gencode:코드조각 1 — 내보낸 C 코드에 그 조각이 있는가
        got = "0";
        for (auto& f : generateCode(g.doc, "A")) if (f.text.find(name) != std::string::npos) got = "1";
    }
    else if (key == "board") { got = "?"; for (int i = 0; i < kBoardFieldCount; i++) if (name == kBoardFields[i].key) got = std::to_string(g.doc.board.*kBoardFields[i].p); }
    else if (key == "hud") got = g.hud ? "1" : "0";
    else if (key == "panels") got = g.panelsHidden ? "0" : "1";
    else if (key == "scalepct") got = kScalePct[std::clamp(g.scaleIdx, 0, kScaleCount - 1)];
    else if (key == "view") { snprintf(b, sizeof b, "%g", g.viewK); got = b; }
    else if (key == "exists") got = w ? "1" : "0";
    else if (!w) got = "(no widget)";
    else if (key == "text") got = w->text;
    else if (key == "text2") got = w->text2;
    else if (key == "text3") got = w->text3;
    else if (key == "xy") { snprintf(b, sizeof b, "%d,%d", w->x, w->y); got = b; }
    else if (key == "wh") { snprintf(b, sizeof b, "%d,%d", w->w, w->h); got = b; }
    else if (key == "abs") { snprintf(b, sizeof b, "%d,%d,%d,%d", r.x1, r.y1, rw(r), rh(r)); got = b; }
    else if (key == "align") got = std::to_string(w->align);
    else if (key == "hidden") got = w->hidden ? "1" : "0";
    else if (key == "locked") got = w->locked ? "1" : "0";
    else if (key == "folded") got = std::find(g.bomFolded.begin(), g.bomFolded.end(), w->id) != g.bomFolded.end() ? "1" : "0";   // 부품표에서 접혔는가
    else if (key == "objtext") got = lvhost::objText(w->id);
    else if (key == "objvalue") got = std::to_string(lvhost::objValue(w->id));
    else if (key == "objrange") got = lvhost::objRange(w->id);   // 최소,최대
    else if (key == "objopts") {   // 선택지(줄바꿈은 |)
        got = lvhost::objOptions(w->id);
        for (char& ch : got) if (ch == '\n') ch = '|';
    }
    else if (key == "objhidden") got = lvhost::objHidden(w->id) ? "1" : "0";
    else if (key.compare(0, 8, "objprop.") == 0) {   // objprop.x|y|width|height|opa|rotation|scale: 지금 LVGL 객체의 값
        for (int p = 0; p < AP_COUNT; p++) if (key.substr(8) == apKey(p)) got = std::to_string(lvhost::objProp(w->id, p));
    }
    else if (key.compare(0, 9, "objstyle.") == 0) {   // objstyle.속성키[.파트]: 객체에 실제로 적용된 값(색은 RRGGBB)
        const std::string rest = key.substr(9);
        const size_t dot = rest.find('.');
        const int p = propFromKey(rest.substr(0, dot));
        int part = PT_MAIN;
        if (dot != std::string::npos) for (int i = 0; i < PT_COUNT; i++) if (rest.substr(dot + 1) == partName(i)) part = i;
        if (p >= 0) {
            const int v = lvhost::objStyle(w->id, p, part);
            if (stylePropInfo(p).color) { snprintf(b, sizeof b, "%06X", v & 0xFFFFFF); got = b; }
            else got = std::to_string(v);
        }
    }
    else if (key.compare(0, 6, "style.") == 0) {   // style.상태.파트.속성키: 도면에 정한 값(unset)
        char sk[32] = "", pk[32] = "", pr[32] = "";
        if (sscanf(key.c_str() + 6, "%31[^.].%31[^.].%31s", sk, pk, pr) == 3) {
            int part = -1;
            for (int i = 0; i < PT_COUNT; i++) if (!strcmp(pk, partName(i))) part = i;
            const int st = stateFromKey(sk), p = propFromKey(pr);
            if (part >= 0 && st >= 0 && p >= 0) {
                const StyleSet::Item* it = w->style.find(st, p, part);
                got = !it ? "unset" : stylePropInfo(p).kind == SK_IMAGE ? it->s : std::to_string(it->v);
            }
        }
    }
    else if (key == "styleparent") { const SharedStyle* ss = findStyle(g.doc, w->styleName); got = ss ? (ss->parent.empty() ? "-" : ss->parent) : "(none)"; }
    else if (key.compare(0, 8, "objflag.") == 0 || key.compare(0, 9, "objstate.") == 0) {   // 지금 LVGL 객체의 플래그·상태 하나
        const bool fl = key[3] == 'f';
        const std::string nm = key.substr(fl ? 8 : 9);
        const int have = fl ? lvhost::objFlags(w->id) : lvhost::objStates(w->id);
        for (int i = 0; i < (fl ? kObjFlagCount : kObjStateCount); i++)
            if (nm == (fl ? kObjFlags[i].name : kObjStates[i].name)) got = have < 0 ? "-" : ((have >> i) & 1) ? "1" : "0";
    }
    else if (key.compare(0, 3, "if.") == 0) {   // 상태 조건: "변수 op 값" 또는 -
        for (int k = 0; k < SB_COUNT; k++)
            if (key.substr(3) == sbKey(k)) got = w->sb[k].var.empty() ? "-" : w->sb[k].var + "," + sboKey(w->sb[k].op) + "," + std::to_string(w->sb[k].val);
    }
    else if (key == "bind") got = w->bind.empty() ? "-" : w->bind;
    else if (key == "style") got = w->styleName.empty() ? "-" : w->styleName;
    else if (key == "diffs") got = std::to_string(styleDiffs(g.doc, *w));
    else if (key == "comp") got = w->compName.empty() ? "-" : w->compName + "#" + std::to_string(w->compId);
    else if (key == "compdiffs") { const int r = compRootOf(curScreen(), w->id); got = std::to_string(r ? compDiffs(g.doc, curScreen(), r) : -1); }
    else if (key == "parent") { const Widget* p = findWidget(curScreen(), w->parent); got = p ? p->name : "-"; }
    else if (key == "index") got = std::to_string(widgetIndex(curScreen(), w->id));
    else if (key == "pressedbg") { const StyleVal v = w->style.get(ST_PRESSED, SP_BG_COLOR); got = v.set ? (v.v == 0x0D47A1 ? "original" : "changed") : "unset"; }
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
            if (key.substr(3) == stylePropInfo(p).key) { const StyleVal v = w->style.get(ST_DEFAULT, p); got = v.set ? std::to_string(v.v) : "unset"; }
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

// 명령 하나: c 명령 이름(여러 이름이 한 함수를 함께 쓸 때), a 나머지 글자
using Arg = const std::string&;
using Command = void (*)(Arg c, Arg a);

// 컴포넌트: mkcomp 위젯 이름 / pushcomp·revertcomp·unlinkcomp 위젯
void compCmd(Arg c, Arg a) {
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

// 공유 스타일: link 위젯 스타일 / pushstyle 위젯 / revertstyle 위젯
void styleCmd(Arg c, Arg a) {
    char n[64] = "", s[64] = ""; sscanf(a.c_str(), "%63s %63s", n, s);
    for (auto& w : curScreen().widgets) if (w.name == n) {
        if (c == "link") linkStyle(g.doc, w, s);
        if (c == "pushstyle") pushStyle(g.doc, w);
        if (c == "revertstyle") revertToStyle(g.doc, w);
        commit(c + " " + w.name);
    }
}

// 이름이나 번호 하나를 고른다. 빈 칸·"-"는 그대로 두고 true, 알 수 없으면 false
static bool pickIndex(const std::string& s, int count, const char* (*key)(int), int& out) {
    if (s.empty() || s == "-") return true;
    for (int i = 0; i < count; i++) if (s == key(i)) { out = i; return true; }
    char* e = nullptr;
    const long v = strtol(s.c_str(), &e, 10);
    if (*e || v < 0 || v >= count) return false;
    out = (int)v;
    return true;
}
static bool pickNumber(const std::string& s, int& out) {
    if (s.empty() || s == "-") return true;
    char* e = nullptr;
    const long v = strtol(s.c_str(), &e, 10);
    if (*e) return false;
    out = (int)v;
    return true;
}
static const char* motionKey(int k) { return motionInfo(k).key; }
static const char* dirKey(int d) { static const char* k[4] = {"left", "right", "up", "down"}; return k[d & 3]; }

// 움직임 더하기: addmotion 위젯 종류 [지연ms 길이ms 가속 방향 정도 되풀이]
//   빈 칸·"-"는 속성 패널과 같은 기본값. 가속 linear·out·in_out·overshoot·bounce, 방향 left·right·up·down, 되풀이 0·1
void addMotionCmd(Arg c, Arg a) {
    std::istringstream in(a);
    std::string n, k, f[6];
    in >> n >> k;
    for (auto& s : f) in >> s;
    Widget* w = nullptr;
    for (auto& o : curScreen().widgets) if (o.name == n) w = &o;
    if (!w) { g_cmdErr = "no widget " + n; return; }
    int kind = -1;
    if (!pickIndex(k, MO_COUNT, motionKey, kind) || kind < 0) {
        g_cmdErr = "unknown motion '" + k + "' (fade_in slide_in grow wipe type fade_out slide_out shrink pulse blink spin)";
        return;
    }
    if (!motionApplies(kind, w->type)) { g_cmdErr = std::string(motionInfo(kind).key) + " is only for labels"; return; }
    Motion m = defaultMotion(kind);
    int rep = m.repeat ? 1 : 0;
    if (!pickNumber(f[0], m.delay) || !pickNumber(f[1], m.dur)) { g_cmdErr = "delay and length are ms numbers"; return; }
    if (!pickIndex(f[2], ME_COUNT, motionEaseKey, m.ease)) { g_cmdErr = "unknown ease '" + f[2] + "' (linear out in_out overshoot bounce)"; return; }
    if (!pickIndex(f[3], 4, dirKey, m.dir)) { g_cmdErr = "unknown direction '" + f[3] + "' (left right up down)"; return; }
    if (!pickNumber(f[4], m.amount) || !pickNumber(f[5], rep)) { g_cmdErr = "amount and repeat are numbers"; return; }
    const MotionInfo& mi = motionInfo(kind);
    m.delay = std::max(0, m.delay);
    m.dur = std::clamp(m.dur, 1, 60000);
    if (mi.amountKo) m.amount = std::clamp(m.amount, mi.amountMin, mi.amountMax);
    m.repeat = rep != 0;
    w->motions.push_back(m);
    commit(w->name + " 애니메이션 " + mi.ko);
}

// 움직임 지우기: delmotion 위젯 번호(1부터, 패널의 순서)|all
void delMotionCmd(Arg c, Arg a) {
    char n[64] = "", which[16] = "";
    sscanf(a.c_str(), "%63s %15s", n, which);
    Widget* w = nullptr;
    for (auto& o : curScreen().widgets) if (o.name == n) w = &o;
    if (!w) { g_cmdErr = std::string("no widget ") + n; return; }
    if (!strcmp(which, "all")) {
        if (w->motions.empty()) return;
        w->motions.clear();
        commit(w->name + " 애니메이션 모두 삭제");
        return;
    }
    const int i = atoi(which);
    if (i < 1 || i > (int)w->motions.size()) { g_cmdErr = "delmotion " + w->name + " 1-" + std::to_string(w->motions.size()) + " or all"; return; }
    w->motions.erase(w->motions.begin() + (i - 1));
    commit(w->name + " 애니메이션 삭제");
}

// 명령 한 줄 실행(재생·에이전트 공용). 모르는 명령이면 false
bool runCommand(const std::string& c, const std::string& a) {
    static const std::unordered_map<std::string, Command> kCommands = {
        {"move", [](Arg c, Arg a) { float x = 0, y = 0; sscanf(a.c_str(), "%f %f", &x, &y); ImGui::GetIO().AddMousePosEvent(x, y); }},
        {"dev", [](Arg c, Arg a) {   // 장치 좌표로 이동
            float x = 0, y = 0; sscanf(a.c_str(), "%f %f", &x, &y);
            ImVec2 p = canvasDevToScreen(x, y);
            ImGui::GetIO().AddMousePosEvent(p.x, p.y);
        }},
        {"down", [](Arg c, Arg a) { ImGui::GetIO().AddMouseButtonEvent(atoi(a.c_str()), true); }},
        {"up", [](Arg c, Arg a) { ImGui::GetIO().AddMouseButtonEvent(atoi(a.c_str()), false); }},
        {"wheel", [](Arg c, Arg a) { ImGui::GetIO().AddMouseWheelEvent(0, (float)atof(a.c_str())); }},
        {"keydown", [](Arg c, Arg a) { ImGui::GetIO().AddKeyEvent(keyByName(a), true); }},
        {"keyup", [](Arg c, Arg a) { ImGui::GetIO().AddKeyEvent(keyByName(a), false); }},
        {"text", [](Arg c, Arg a) { ImGui::GetIO().AddInputCharactersUTF8(a.c_str()); }},
        {"wait", [](Arg c, Arg a) { g_script.wait = atoi(a.c_str()); }},
        {"select", [](Arg c, Arg a) {
            for (auto& w : curScreen().widgets) if (w.name == a) selectWidget(w.id);
        }},
        {"state", [](Arg c, Arg a) { g.editState = atoi(a.c_str()); g.needsBuild = true; }},
        {"ime", [](Arg c, Arg a) {
            if (!g_script.log) return;
            fprintf(g_script.log, "ime %s: %s want=%d\n", a.c_str(), win32::imeDebug().c_str(), ImGui::GetIO().WantTextInput);
        }},
        {"composestart", [](Arg c, Arg a) { SendMessageW(win32::window(), WM_IME_STARTCOMPOSITION, 0, 0); }},
        {"click", [](Arg c, Arg a) {   // 실제 창 메시지로 누르기
            float x = 0, y = 0; sscanf(a.c_str(), "%f %f", &x, &y);
            LPARAM lp = MAKELPARAM((int)x, (int)y);
            SendMessageW(win32::window(), WM_MOUSEMOVE, 0, lp);
            SendMessageW(win32::window(), WM_LBUTTONDOWN, MK_LBUTTON, lp);
            SendMessageW(win32::window(), WM_LBUTTONUP, 0, lp);
        }},
        {"standard", [](Arg c, Arg a) { startStandard(atoi(a.c_str())); }},
        {"addvar", [](Arg c, Arg a) {   // addvar 이름 처음 최소 최대
            char n[64] = ""; Var v; sscanf(a.c_str(), "%63s %d %d %d", n, &v.init, &v.minv, &v.maxv); v.name = n;
            g.doc.vars.push_back(v); commit("변수 " + v.name + " 추가");
        }},
        {"varkind", [](Arg c, Arg a) {   // varkind 변수 종류 값…  (float 처음 최소 최대 · string 크기 글 · color RRGGBB · bool 0|1)
            char n[64] = "", k[16] = "";
            int used = 0;
            sscanf(a.c_str(), "%63s %15s %n", n, k, &used);
            const std::string rest = used > 0 && used <= (int)a.size() ? a.substr(used) : std::string();
            for (auto& v : g.doc.vars) {
                if (v.name != n) continue;
                for (int t = 0; t < VK_COUNT; t++) if (!strcmp(k, varKindKey(t))) v.kind = t;
                if (v.kind == VK_FLOAT) sscanf(rest.c_str(), "%lf %lf %lf", &v.finit, &v.fmin, &v.fmax);
                if (v.kind == VK_BOOL) { v.init = atoi(rest.c_str()) ? 1 : 0; v.minv = 0; v.maxv = 1; }
                if (v.kind == VK_COLOR) v.init = (int)strtol(rest.c_str(), nullptr, 16);
                if (v.kind == VK_STRING) {
                    int len = 32, u2 = 0;
                    sscanf(rest.c_str(), "%d %n", &len, &u2);
                    v.len = len;
                    v.sinit = u2 > 0 ? rest.substr(u2) : std::string();
                }
                commit("변수 " + v.name + " 종류 " + varKindKo(v.kind));
            }
        }},
        {"bindx", [](Arg c, Arg a) {   // bindx 위젯 min|max|opts|color 변수 [색 속성 0 배경 1 텍스트 2 테두리]  (변수 -: 해제)
            char n[64] = "", slot[16] = "", v[64] = ""; int prop = 0;
            sscanf(a.c_str(), "%63s %15s %63s %d", n, slot, v, &prop);
            const std::string var = strcmp(v, "-") ? v : "";
            for (auto& w : curScreen().widgets) {
                if (w.name != n) continue;
                if (!strcmp(slot, "min")) w.bindMin = var;
                if (!strcmp(slot, "max")) w.bindMax = var;
                if (!strcmp(slot, "opts")) w.bindOpts = var;
                if (!strcmp(slot, "color")) { w.bindColor = var; w.bindColorProp = prop; }
                commit(w.name + " " + slot + " 바인딩 " + var);
            }
        }},
        {"setexpr", [](Arg c, Arg a) {   // setexpr 위젯 식…  (그 위젯의 마지막 이벤트 동작 값)
            const size_t q = a.find(' ');
            for (auto& w : curScreen().widgets)
                if (w.name == a.substr(0, q) && !w.events.empty()) { w.events.back().expr = q == std::string::npos ? "" : a.substr(q + 1); commit(w.name + " 동작 식"); }
        }},
        {"bind", [](Arg c, Arg a) {   // bind 위젯 변수
            char n[64] = "", v[64] = ""; sscanf(a.c_str(), "%63s %63s", n, v);
            for (auto& w : curScreen().widgets) if (w.name == n) { w.bind = v; commit(w.name + " 변수 " + v); }
        }},
        {"settext", [](Arg c, Arg a) {   // settext 위젯 글자
            size_t q = a.find(' ');
            for (auto& w : curScreen().widgets) if (w.name == a.substr(0, q)) { w.text = a.substr(q + 1); commit(w.name + " 텍스트"); }
        }},
        {"addevent", [](Arg c, Arg a) {   // addevent 위젯 사건 동작 대상 값  (위젯이 -면 시트의 이벤트. 대상: 위젯 이름이나 변수 이름, 없으면 -)
            char n[64] = "", ev[32] = "", ac[32] = "", tg[64] = "", sn[64] = ""; int val = 0;
            sscanf(a.c_str(), "%63s %31s %31s %63s %d %63s", n, ev, ac, tg, &val, sn);   // 스타일 동작은 끝에 스타일 이름
            std::vector<EventBind>* evs = nullptr;
            if (!strcmp(n, "-")) evs = &curScreen().events;
            for (auto& w : curScreen().widgets) if (w.name == n) evs = &w.events;
            if (!evs) return;
            EventBind e;
            for (int i = 0; i < EV_COUNT; i++) if (!strcmp(ev, eventKey(i))) e.code = i;
            for (int i = 0; i < ACT_COUNT; i++) if (!strcmp(ac, actKey(i))) e.act = i;
            if (actOnVar(e.act)) e.var = tg;
            else for (auto& o : curScreen().widgets) if (o.name == tg) e.target = o.id;
            if (actUsesStyle(e.act)) e.var = sn;
            e.val = val;
            evs->push_back(e);
            commit(std::string(n) + " 동작");
        }},
        {"evset", [](Arg c, Arg a) {   // evset 위젯|- 항목 값…  (마지막 이벤트의 prop dur ease delay ta text go anim)
            char n[64] = "", f[32] = "", v[128] = ""; int used = 0;
            sscanf(a.c_str(), "%63s %31s %n", n, f, &used);
            const std::string rest = used ? a.substr(used) : std::string();
            sscanf(rest.c_str(), "%127s", v);
            std::vector<EventBind>* evs = !strcmp(n, "-") ? &curScreen().events : nullptr;
            for (auto& w : curScreen().widgets) if (w.name == n) evs = &w.events;
            if (!evs || evs->empty()) return;
            EventBind& e = evs->back();
            const std::string fs = f;
            if (fs == "prop") {
                for (int i = 0; i < AP_COUNT; i++) if (!strcmp(v, apKey(i)) && (e.act == ACT_SET_PROP || e.act == ACT_ANIM_PROP)) e.prop = i;
                for (int i = 0; i < kObjFlagCount; i++) if (!strcmp(v, kObjFlags[i].name) && (e.act == ACT_FLAG_ADD || e.act == ACT_FLAG_REMOVE)) e.prop = i;
                for (int i = 0; i < kObjStateCount; i++) if (!strcmp(v, kObjStates[i].name) && (e.act == ACT_STATE_ADD || e.act == ACT_STATE_REMOVE)) e.prop = i;
            } else if (fs == "dur") e.dur = atoi(v);
            else if (fs == "ease") { for (int i = 0; i < ME_COUNT; i++) if (!strcmp(v, motionEaseKey(i))) e.ease = i; }
            else if (fs == "delay") e.animDelay = atoi(v);
            else if (fs == "ta") { for (auto& o : curScreen().widgets) if (o.name == v) e.target2 = o.id; }
            else if (fs == "text") e.expr = rest;
            else if (fs == "go") e.go = !strcmp(v, "back") ? std::string(kGoBack) : std::string(v);
            else if (fs == "anim") { int ms = 300; sscanf(rest.c_str(), "%*s %d", &ms); for (int i = 0; i < TR_COUNT; i++) if (!strcmp(v, transKey(i))) { e.anim = i; e.animMs = ms; } }
            commit(std::string(n) + " 이벤트 " + fs);
        }},
        {"addsheet", [](Arg c, Arg a) {   // addsheet 이름  (새 시트를 만들고 그 시트로)
            g.doc.screens.push_back({});
            g.doc.screens.back().name = a;
            switchScreen((int)g.doc.screens.size() - 1);
            commit(a + " 시트 추가");
        }},
        {"common", [](Arg c, Arg a) { g.logicCommon = atoi(a.c_str()) != 0; g.logicSel = 0; }},   // common 1|0  공통 로직을 고친다
        {"logic", [](Arg c, Arg a) { if ((atoi(a.c_str()) != 0) != g.logic) logicToggle(); }},   // logic 1|0  로직 플로우 화면
        {"addnode", [](Arg c, Arg a) {   // addnode 종류키 x y  (id는 1부터 차례로)
            char k[32] = ""; int x = 0, y = 0;
            sscanf(a.c_str(), "%31s %d %d", k, &x, &y);
            for (int i = 0; i < LK_COUNT; i++)
                if (!strcmp(k, lkKey(i))) { g.logicSel = addNode(nodeScreen(), i, x, y); commit(std::string("노드 추가 ") + lkKo(i)); }
        }},
        {"linknode", [](Arg c, Arg a) {   // linknode 보내는id 출력 받는id
            int f = 0, o = 0, t = 0;
            sscanf(a.c_str(), "%d %d %d", &f, &o, &t);
            nodeScreen().links.push_back({f, o, t});
            commit("연결선 추가");
        }},
        {"nodeset", [](Arg c, Arg a) {   // nodeset id 항목 값…  (widget code ms repeat expr var text cases act actexpr go)
            int id = 0, used = 0; char f[32] = "", v[128] = "";
            sscanf(a.c_str(), "%d %31s %n", &id, f, &used);
            const std::string rest = used ? a.substr(used) : std::string();
            sscanf(rest.c_str(), "%127s", v);
            LogicNode* n = findNode(nodeScreen(), id);
            if (!n) return;
            const std::string fs = f;
            if (fs == "widget") { n->widget = 0; for (auto& o : nodeScreen().widgets) if (o.name == v) n->widget = o.id; }
            else if (fs == "code") { for (int i = 0; i < EV_COUNT; i++) if (!strcmp(v, eventKey(i))) n->code = i; }
            else if (fs == "ms") n->ms = atoi(v);
            else if (fs == "repeat") n->repeat = atoi(v) != 0;
            else if (fs == "expr") n->expr = rest;
            else if (fs == "var") n->var = v;
            else if (fs == "text") n->text = rest;
            else if (fs == "cases") {   // cases 조건|조건…  (갈래를 모두 바꾼다)
                n->cases.clear();
                for (size_t p = 0, q; p <= rest.size(); p = q + 1) {
                    q = rest.find('|', p);
                    if (q == std::string::npos) q = rest.size();
                    n->cases.push_back(rest.substr(p, q - p));
                }
            }
            else if (fs == "act") {   // act 동작키 대상 값
                char ac[32] = "", tg[64] = ""; int val = 0;
                sscanf(rest.c_str(), "%31s %63s %d", ac, tg, &val);
                for (int i = 0; i < ACT_COUNT; i++) if (!strcmp(ac, actKey(i))) n->act.act = i;
                if (actOnVar(n->act.act) || actUsesStyle(n->act.act)) n->act.var = tg;
                else for (auto& o : nodeScreen().widgets) if (o.name == tg) n->act.target = o.id;
                n->act.val = val;
            }
            else if (fs == "actexpr") n->act.expr = rest;
            else if (fs == "go") n->act.go = !strcmp(v, "back") ? std::string(kGoBack) : std::string(v);
            commit("노드 " + fs);
        }},
        {"keep", [](Arg c, Arg a) {   // keep 1|0  지금 시트: 언로드 시 삭제하지 않음
            curScreen().keep = atoi(a.c_str()) != 0;
            commit("언로드 시 삭제");
        }},
        {"setanim", [](Arg c, Arg a) {   // setanim 위젯 효과 ms  (첫 이벤트)
            char n[64] = "", k[32] = ""; int ms = 300; sscanf(a.c_str(), "%63s %31s %d", n, k, &ms);
            for (auto& w : curScreen().widgets) if (w.name == n && !w.events.empty())
                for (int i = 0; i < TR_COUNT; i++) if (!strcmp(k, transKey(i))) { w.events[0].anim = i; w.events[0].animMs = ms; commit("전환"); }
        }},
        {"addmotion", addMotionCmd},
        {"delmotion", delMotionCmd},
        {"align", [](Arg c, Arg a) { alignSelection(atoi(a.c_str())); }},   // 정렬·간격·크기 맞추기(AlignOp 번호)
        {"add", [](Arg c, Arg a) {   // add 형식키 이름 부모(-: 시트) x y w h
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
        }},
        {"addlang", [](Arg c, Arg a) {   // addlang 이름 (처음이면 ko도 함께)
            if (g.doc.langs.empty()) g.doc.langs.push_back("ko");
            g.doc.langs.push_back(a); commit("언어 " + a);
        }},
        {"settr", [](Arg c, Arg a) {   // settr 위젯 언어번호 글자
            char n[64] = ""; int li = 0, used = 0; sscanf(a.c_str(), "%63s %d %n", n, &li, &used);
            for (auto& w : curScreen().widgets) if (w.name == n && li >= 1) {
                if ((int)w.tr.size() < li) w.tr.resize(li);
                w.tr[li - 1] = a.substr(used); commit(w.name + " 번역");
            }
        }},
        {"lang", [](Arg c, Arg a) { g.lang = atoi(a.c_str()); g.needsBuild = true; }},   // 미리 보는 언어
        {"opentr", [](Arg c, Arg a) { g.openTr = true; }},
        {"mkcomp", compCmd},
        {"pushcomp", compCmd},
        {"revertcomp", compCmd},
        {"unlinkcomp", compCmd},
        {"inscomp", [](Arg c, Arg a) {   // inscomp 컴포넌트 x y
            char k[64] = ""; int x = 0, y = 0; sscanf(a.c_str(), "%63s %d %d", k, &x, &y);
            if (const int id = insertComponent(g.doc, curScreen(), k, 0, x, y)) { setSelection({id}); commit(std::string("넣기 ") + k); }
        }},
        {"rmlang", [](Arg c, Arg a) { removeLang(g.doc, atoi(a.c_str())); if (g.lang >= (int)g.doc.langs.size()) g.lang = 0; commit("언어 삭제"); }},
        {"setst", [](Arg c, Arg a) {   // setst 위젯 속성키 값 [상태] [파트]  (그림 속성은 값 대신 그림 이름, 색은 10진이나 #RRGGBB)
            char n[64] = "", k[32] = "", val[64] = "", sk[32] = "default", pk[32] = "MAIN";
            sscanf(a.c_str(), "%63s %31s %63s %31s %31s", n, k, val, sk, pk);
            const int p = propFromKey(k), st = stateFromKey(sk);
            int part = -1;
            for (int i = 0; i < PT_COUNT; i++) if (!strcmp(pk, partName(i))) part = i;
            if (p < 0 || st < 0 || part < 0) { g_cmdErr = std::string("bad style ") + k; return; }
            for (auto& w : curScreen().widgets) if (w.name == n) {
                const StylePropInfo& pi = stylePropInfo(p);
                if (pi.kind == SK_IMAGE) w.style.setStr(st, p, val, part);
                else w.style.set(st, p, pi.color && (val[0] == '#' || !strncmp(val, "0x", 2)) ? (int)strtoul(val + (val[0] == '#' ? 1 : 2), nullptr, 16) : atoi(val), part);
                commit(w.name + " " + k);
            }
        }},
        {"unsetst", [](Arg c, Arg a) {   // unsetst 위젯 속성키 [상태] [파트]
            char n[64] = "", k[32] = "", sk[32] = "default", pk[32] = "MAIN";
            sscanf(a.c_str(), "%63s %31s %31s %31s", n, k, sk, pk);
            int part = 0;
            for (int i = 0; i < PT_COUNT; i++) if (!strcmp(pk, partName(i))) part = i;
            for (auto& w : curScreen().widgets) if (w.name == n) { w.style.unset(std::max(0, stateFromKey(sk)), std::max(0, propFromKey(k)), part); commit(w.name + " " + k); }
        }},
        {"linkstyle", [](Arg c, Arg a) {   // linkstyle 위젯 스타일
            char n[64] = "", s[64] = ""; sscanf(a.c_str(), "%63s %63s", n, s);
            for (auto& w : curScreen().widgets) if (w.name == n) { linkStyle(g.doc, w, s); commit(w.name + " 스타일"); }
        }},
        {"pushstyle", [](Arg c, Arg a) {   // pushstyle 위젯: 위젯 모양을 연결한 공유 스타일로
            for (auto& w : curScreen().widgets) if (w.name == a) { pushStyle(g.doc, w); commit(w.name + " → 스타일"); }
        }},
        {"newstyle", [](Arg c, Arg a) {   // newstyle 위젯 스타일이름
            char n[64] = "", s[64] = ""; sscanf(a.c_str(), "%63s %63s", n, s);
            for (auto& w : curScreen().widgets) if (w.name == n) {
                SharedStyle ss; ss.name = s;
                ss.v = w.style;
                g.doc.styles.push_back(ss); w.styleName = s; commit("스타일 " + ss.name);
            }
        }},
        {"link", styleCmd},
        {"pushstyle", styleCmd},
        {"revertstyle", styleCmd},
        {"addcolor", [](Arg c, Arg a) {   // addcolor 이름 RRGGBB
            char n[64] = ""; unsigned v = 0; sscanf(a.c_str(), "%63s %x", n, &v);
            g.doc.colors.push_back({n, (int)v}); commit(std::string("색 ") + n);
        }},
        {"addtheme", [](Arg c, Arg a) {   // addtheme 이름: 색 테마 더하기(처음이면 "기본"도)
            if (g.doc.themes.empty()) g.doc.themes.push_back("기본");
            g.doc.themes.push_back(a);
            commit("테마 " + a);
        }},
        {"themecolor", [](Arg c, Arg a) {   // themecolor 색이름 테마번호 RRGGBB
            char n[64] = ""; int t = 0; unsigned v = 0; sscanf(a.c_str(), "%63s %d %x", n, &t, &v);
            for (auto& pc : g.doc.colors) if (pc.name == n && t >= 1) {
                if ((int)pc.alt.size() < t) pc.alt.resize(t, pc.rgb);
                pc.alt[t - 1] = (int)v; commit(std::string("테마 색 ") + n);
            }
        }},
        {"editpart", [](Arg c, Arg a) { for (int i = 0; i < PT_COUNT; i++) if (a == partName(i)) g.editPart = i; }},   // 스타일 패널의 파트
        {"stylemore", [](Arg c, Arg a) { g.styleMore = atoi(a.c_str()) != 0; }},   // 스타일 패널: 속성 더 보기
        {"viewtheme", [](Arg c, Arg a) { g.theme = atoi(a.c_str()); g.needsBuild = true; }},   // 미리보기 색 테마
        {"styleparent", [](Arg c, Arg a) {   // styleparent 스타일 부모(-: 없음)
            char n[64] = "", p[64] = ""; sscanf(a.c_str(), "%63s %63s", n, p);
            if (!setStyleParent(g.doc, n, strcmp(p, "-") ? p : "")) { g_cmdErr = "bad parent"; return; }
            commit(std::string("스타일 ") + n + " 부모");
        }},
        {"setcolor", [](Arg c, Arg a) {   // setcolor 이름 RRGGBB: 팔레트 색을 바꾸면 쓰던 곳도
            char n[64] = ""; unsigned v = 0; sscanf(a.c_str(), "%63s %x", n, &v);
            for (auto& pc : g.doc.colors) if (pc.name == n) {
                for (int* s : colorSlots(g.doc, pc.rgb)) *s = (int)v;
                pc.rgb = (int)v; commit(std::string("색 ") + n);
            }
        }},
        {"addstandard", [](Arg c, Arg a) { addStandardSheet(atoi(a.c_str())); }},
        {"openstd", [](Arg c, Arg a) { g.openStd = true; }},
        {"openabout", [](Arg c, Arg a) { g.openAbout = true; }},
        {"openkeys", [](Arg c, Arg a) { g.openKeys = true; }},
        {"layout", [](Arg c, Arg a) {   // layout classic: 좌표로 누르는 옛 점검이 쓰는 배치(속성 패널 328, 도면 장식 켬, 영역을 가득 채운 맞춤). layout default: 기본 배치
            const bool classic = a == "classic";
            g.leftW = 260.f;
            g.rightW = classic ? 328.f : 292.f;
            g.hud = classic;
            g.fitFill = classic ? 1.f : 0.70f;
            g.panelsHidden = false;
            g.needFit = true;
        }},
        {"hud", [](Arg c, Arg a) { g.hud = atoi(a.c_str()) != 0; g.needFit = true; }},   // 도면 장식 켜고 끄기
        {"panelw", [](Arg c, Arg a) { float l = 0, r = 0; if (sscanf(a.c_str(), "%f %f", &l, &r) >= 1) { if (l > 0) g.leftW = l; if (r > 0) g.rightW = r; } }},   // panelw 왼쪽폭 [오른쪽폭]
        {"openstock", [](Arg c, Arg a) { int gr = 0, th = 0; sscanf(a.c_str(), "%d %d", &gr, &th); g.stockGroup = gr; g.stockTheme = th; g.openStock = true; }},   // openstock 묶음 테마
        {"stock", [](Arg c, Arg a) { int k = 0, th = 0; sscanf(a.c_str(), "%d %d", &k, &th); insertStockByKey(k, th); }},   // stock 종류 테마: 지금 시트에 넣는다
        {"stockdump", [](Arg c, Arg a) {   // stockdump 종류 테마 W H 파일: 스톡 그림의 픽셀(BGRA)을 그대로 저장
            int k = 0, t = 0, w = 0, h = 0, used = 0;
            sscanf(a.c_str(), "%d %d %d %d %n", &k, &t, &w, &h, &used);
            const std::vector<uint32_t> px = k >= 300 ? stock::renderIcon(k - 300, w, 0x2A2926) : k >= 200 ? stock::renderNeedle(k - 200, t, w, h) : stock::render(k, t, w, h);   // 200+ 바늘, 300+ 아이콘
            if (FILE* f = _wfopen(utf8ToWide(atScript(a.substr(used))).c_str(), L"wb")) { fwrite(px.data(), 4, px.size(), f); fclose(f); }
        }},
        {"openfonts", [](Arg c, Arg a) { g.openFonts = true; g.fontFor = g.sel; g.fontState = ST_DEFAULT; }},
        {"stamp", [](Arg c, Arg a) { g.stampT = g.now; }},
        {"scale", [](Arg c, Arg a) { setScale(atoi(a.c_str()), canvasCenter()); }},
        {"screen", [](Arg c, Arg a) { switchScreen(atoi(a.c_str())); }},
        {"save", [](Arg c, Arg a) { std::string e; saveDocument(g.doc, utf8ToWide(atScript(a)), e); }},
        {"load", [](Arg c, Arg a) { Document d; std::string e; if (loadDocument(d, utf8ToWide(atScript(a)), e)) { g.doc = d; g.screen = 0; g.sel = 0; g.hist.reset(d, 0, 0, "열기"); g.dirty = false; g.needsBuild = true; } else if (g_script.log) fprintf(g_script.log, "load failed: %s\n", e.c_str()); }},
        {"pixels", [](Arg c, Arg a) {   // 미리보기 원본 픽셀(BGRA)을 그대로 저장
            if (FILE* f = _wfopen(utf8ToWide(a).c_str(), L"wb")) { fwrite(lvhost::pixels(), 4, (size_t)lvhost::width() * lvhost::height(), f); fclose(f); }
        }},
        {"smooth", [](Arg c, Arg a) {   // 매끈하게 그린 픽셀(BGRA)
            if (FILE* f = _wfopen(utf8ToWide(a).c_str(), L"wb")) { if (lvhost::smoothOn()) fwrite(lvhost::smoothPixels(), 4, (size_t)lvhost::smoothWidth() * lvhost::smoothHeight(), f); fclose(f); }
        }},
        {"sdmove", [](Arg c, Arg a) {   // sdmove: 플래시가 넘칠 때 큰 이미지의 저장 위치를 SD 카드로(내보내기 창의 링크와 같다)
            const SdMove m = sdMove(g.doc, flashPlan(g.doc, generateArduino(g.doc, "")));
            if (!m.images) return;
            applySdMove(g.doc, m);
            commit("이미지 " + std::to_string(m.images) + "개 저장 위치 SD 카드");
        }},
        {"setgo", [](Arg c, Arg a) {   // setgo 부품 시트
            size_t q = a.find(' ');
            for (auto& w : curScreen().widgets) if (w.name == a.substr(0, q) && !w.events.empty()) { w.events[0].go = a.substr(q + 1); commit("이동"); }
        }},
        {"drop", [](Arg c, Arg a) {   // drop x y 파일
            float x = 0, y = 0; int used = 0;
            sscanf(a.c_str(), "%f %f %n", &x, &y, &used);
            dropFile(utf8ToWide(atScript(a.substr(used))), ImVec2(x, y));
        }},
        {"setface", [](Arg c, Arg a) {   // setface 부품 글꼴키
            size_t q = a.find(' ');
            const int id = q == std::string::npos ? 0 : fontface::add(g.doc, a.substr(q + 1), 0, a.substr(q + 1));
            for (auto& w : curScreen().widgets) if (w.name == a.substr(0, q)) { w.style.set(ST_DEFAULT, SP_FACE, id); commit("글꼴"); }
        }},
        {"setx", [](Arg c, Arg a) {   // setx 부품 이름 값
            char n[64] = "", k[64] = ""; int v = 0;
            sscanf(a.c_str(), "%63s %63s %d", n, k, &v);
            for (auto& w : curScreen().widgets) if (w.name == n) for (int i = 0; i < kExtraFieldCount; i++) if (!strcmp(k, kExtraFields[i].key)) { kExtraFields[i].get(w.x2) = v; commit(k); }
        }},
        {"pixelview", [](Arg c, Arg a) { g.pixelView = atoi(a.c_str()) != 0; }},
        {"motiont", [](Arg c, Arg a) { g.motionT = atoi(a.c_str()); g.needsBuild = true; }},   // 움직임 표의 바늘(ms, -1 끝)
        {"dump", [](Arg c, Arg a) { if (g_script.log) dumpState(g_script.log, a); }},
        {"shot", [](Arg c, Arg a) { g_script.shot = utf8ToWide(atScript(a)); }},
        {"set", [](Arg c, Arg a) {   // set 위젯 항목 값  (x y w h value min max color checked hidden locked align auto text text2 text3 name)
            char n[64] = "", f[32] = ""; int used = 0;
            sscanf(a.c_str(), "%63s %31s %n", n, f, &used);
            const std::string v = used > 0 && used <= (int)a.size() ? a.substr(used) : "";
            Screen& s = curScreen();
            Widget* w = nullptr;
            for (auto& o : s.widgets) if (o.name == n) w = &o;
            if (!w) { g_cmdErr = std::string("no widget ") + n; return; }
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
            else if (k == "text3") w->text3 = v;
            else if (k.compare(0, 3, "if.") == 0) {   // set 위젯 if.hidden 변수 op 값 (op: eq ne gt ge lt le), 비면 풀기
                int what = -1;
                for (int a = 0; a < SB_COUNT; a++) if (k.substr(3) == sbKey(a)) what = a;
                if (what < 0) { g_cmdErr = "unknown field " + k; return; }
                char vn[64] = "", op[8] = "";
                int val = 0;
                StateBind b;
                if (sscanf(v.c_str(), "%63s %7s %d", vn, op, &val) == 3) {
                    b.var = vn;
                    b.val = val;
                    for (int o = 0; o < SBO_COUNT; o++) if (!strcmp(op, sboKey(o))) b.op = o;
                }
                w->sb[what] = b;
            }
            else if (k == "name") {
                if (!validIdent(v)) { g_cmdErr = "bad name " + v; return; }
                w->name = uniqueName(s, v, w->id);
            } else { g_cmdErr = "unknown field " + k; return; }
            commit(w->name + " " + k);
        }},
        {"del", [](Arg c, Arg a) {   // del 위젯 (안에 든 것도 함께)
            Screen& s = curScreen();
            int id = 0;
            for (auto& o : s.widgets) if (o.name == a) id = o.id;
            if (!id) { g_cmdErr = "no widget " + a; return; }
            deleteWidget(s, id);
            if (g.sel == id) g.sel = 0;
            commit(a + " 삭제");
        }},
        {"undo", [](Arg c, Arg a) { undo(); }},
        {"redo", [](Arg c, Arg a) { redo(); }},
        {"quit", [](Arg c, Arg a) { platformRequestClose(); }},
    };
    const auto it = kCommands.find(c);
    if (it == kCommands.end()) return false;
    it->second(c, a);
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
    "  set 항목: x y w h value min max color(RRGGBB) checked hidden locked align(0-8) auto text text2 text3 name\n"
    "  형식: container label button switch checkbox slider bar arc dropdown roller textarea led spinner image modal tabview keyboard qrcode scale chart\n"
    "  setst 위젯 속성 값(bg_color bg_opa radius text_color bg_grad_color bg_grad_dir …) · setx 위젯 키 값\n"
    "  addevent 위젯 사건 동작 대상 값 · addvar 이름 처음 최소 최대 · bind 위젯 변수 · addcolor 이름 RRGGBB\n"
    "  addmotion 위젯 종류 [지연ms 길이ms 가속 방향 정도 되풀이] (빈 칸·- 기본값) · delmotion 위젯 번호|all\n"
    "    종류 fade_in slide_in grow wipe type fade_out slide_out shrink pulse blink spin\n"
    "    가속 linear out in_out overshoot bounce · 방향 left right up down · 되풀이 0 1\n"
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
    static const char* byWidget[] = {"settext", "setst", "setx", "select", "bind", "addevent", "setanim", "setgo", "setface", "link", "pushstyle", "revertstyle", "newstyle", "mkcomp", "pushcomp", "revertcomp", "unlinkcomp", "settr", "addmotion", "delmotion"};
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
    platformRequestClose();   // 재생이 끝났다
}
}  // namespace

namespace automation {
void loadScript(const std::wstring& path, const std::wstring& logPath) {
    g_script.on = true;
    const std::string sp8 = wideToUtf8(path);
    g_script.dir = sp8.substr(0, sp8.find_last_of("\\/") + 1);
    std::string t = win32::readAll(path);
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
bool scripted() { return g_script.on; }
void beforeFrame() {
    if (g_script.on) {
        ImGui::GetIO().DeltaTime = 1.f / 60.f;   // 재생은 고정 시간 간격으로
        stepScript();
    }
    pumpAgent();
}
std::wstring takeShot() {
    std::wstring s;
    s.swap(g_script.shot);
    return s;
}
void shotSaved(const std::wstring& path, bool ok) {
    if (g_script.log) fprintf(g_script.log, "shot %s %s\n", wideToUtf8(path).c_str(), ok ? "ok" : "FAILED");
    if (g_agentShot) { g_agentShot = false; agentpipe::reply(ok ? "ok" : "error could not save the picture"); }
}
bool busy() { return agentpipe::pending() || g_agentWait > 0 || g_agentShot; }
int finish() {
    if (g_script.log) {
        fprintf(g_script.log, "RESULT %d checks, %d fails\n", g_script.checks, g_script.fails);
        fclose(g_script.log);
        g_script.log = nullptr;
    }
    return g_script.fails;
}
}  // namespace automation
