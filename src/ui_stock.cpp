// 스톡 에셋 창: 테마와 종류를 골라 시트에 넣는다.
// 배경과 판은 그려 낸 이미지로, 게이지·컨트롤은 테마 스타일을 입힌 실제 LVGL 위젯으로 들어간다.
// 값이 움직이는 부분(호, 바늘, 바)은 그림에 박지 않고 위젯으로 두어 변수에 바인딩된다
#include "ui.h"
#include "image.h"
#include "lvhost.h"
#include "platform.h"
#include "stock.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

enum Item {
    IT_BG_GLOW, IT_BG_BEAM, IT_BG_HORIZON, IT_BG_DOTS, IT_BG_WAVES, IT_BG_RINGS,
    IT_GAUGE_ARC, IT_KNOB, IT_GAUGE_NEEDLE, IT_DIAL_PLAIN, IT_DIAL_TICKS,
    IT_BUTTON, IT_BUTTON2, IT_SWITCH, IT_SLIDER, IT_BAR, IT_PANEL,
    IT_CLOCK_NUM, IT_CLOCK_TICKS,
    IT_COUNT
};
enum { GR_BG, GR_GAUGE, GR_CONTROL, GR_CLOCK, GR_ICON, GR_COUNT };
const char* const kGroupName[GR_COUNT] = {"배경", "게이지", "컨트롤", "시계", "아이콘"};
const int kIconBase = 100;   // 아이콘은 종류 번호 100부터(stock::iconCount()개)
struct ItemInfo { const char* name; int group; int image; };   // image: 그려 낸 이미지 하나로 들어가는 것(stock::Kind), 아니면 -1
const ItemInfo kItems[IT_COUNT] = {
    {"모눈", GR_BG, stock::BG_GRID}, {"등고선", GR_BG, stock::BG_CONTOUR}, {"빗금", GR_BG, stock::BG_HATCH},
    {"도트", GR_BG, stock::BG_DOTS}, {"방사 눈금", GR_BG, stock::BG_RADIAL}, {"무지", GR_BG, stock::BG_PLAIN},
    {"호 게이지", GR_GAUGE, -1}, {"노브", GR_GAUGE, -1}, {"바늘 게이지", GR_GAUGE, -1},
    {"민무늬 판", GR_GAUGE, stock::DIAL_PLAIN}, {"눈금 판", GR_GAUGE, stock::DIAL_TICKS},
    {"버튼", GR_CONTROL, -1}, {"보조 버튼", GR_CONTROL, -1}, {"스위치", GR_CONTROL, -1},
    {"슬라이더", GR_CONTROL, -1}, {"바", GR_CONTROL, -1}, {"패널", GR_CONTROL, -1},
    {"숫자 시계", GR_CLOCK, -1}, {"눈금 시계", GR_CLOCK, -1},
};

int mixRgb(uint32_t a, uint32_t b, float t) {
    auto ch = [&](int sh) { return (int)std::lround(((a >> sh) & 255) + (((int)((b >> sh) & 255)) - (int)((a >> sh) & 255)) * t); };
    return ch(16) << 16 | ch(8) << 8 | ch(0);
}
float lum(uint32_t c) { return (0.299f * ((c >> 16) & 255) + 0.587f * ((c >> 8) & 255) + 0.114f * (c & 255)) / 255.f; }
int fontFor(int px) {   // 쓸 수 있는 글꼴 크기 가운데 가까운 것
    static const int sz[] = {10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48};
    int best = sz[0];
    for (int v : sz) if (std::abs(v - px) < std::abs(best - px)) best = v;
    return best;
}
void setVar(Document& d, const std::string& name, int init, int lo, int hi) {
    for (Var& v : d.vars) if (v.name == name) { v.init = init; v.minv = lo; v.maxv = hi; }
}
// 묶음 상자: 보이지 않는 컨테이너. 안의 것들이 함께 움직인다
int addGroupBox(Document& d, Screen& s, const char* name, int x, int y, int w, int h) {
    const int id = addWidget(d, s, WType::Container, 0, x, y, w, h);
    Widget& c = *findWidget(s, id);
    c.name = uniqueName(s, name, id);
    c.autoSize = false;
    c.align = 0;
    c.style.set(ST_DEFAULT, SP_BG_OPA, 0);
    c.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 0);
    c.style.set(ST_DEFAULT, SP_PAD, 0);
    c.style.set(ST_DEFAULT, SP_RADIUS, 0);
    c.style.set(ST_DEFAULT, SP_SHADOW, 0);
    c.x2.flagsOff |= 1 << OF_SCROLLABLE;
    c.x2.group = 1;   // 도면에서 통째로 선택되고 움직인다
    return id;
}
int addDialImage(Document& d, Screen& s, int parent, int kind, int theme, int S, const std::string& label) {
    const int src = std::min(720, S * 2);   // 키워도 또렷하게 두 배로 그려 둔다
    auto a = image::fromPixels(d, std::string("stock_") + stock::themeKey(theme) + "_" + stock::kindKey(kind), label + ".png", src, src, stock::render(kind, theme, src, src));
    if (!a) return 0;
    d.images.push_back(a);
    const int id = addWidget(d, s, WType::Image, parent, 0, 0, S, S);
    Widget& w = *findWidget(s, id);
    w.name = uniqueName(s, stock::kindGroup(kind) == stock::G_CLOCK ? "img_clock" : "img_dial", id);
    w.text = a->name;
    w.autoSize = false;
    w.align = 0;
    w.minv = image::FIT_CONTAIN;
    return id;
}
int addLabel(Document& d, Screen& s, int parent, const char* name, const char* text, int dy, int font, int color, int opa = 255) {
    const int id = addWidget(d, s, WType::Label, parent, 0, dy, 60, 20);
    Widget& l = *findWidget(s, id);
    l.name = uniqueName(s, name, id);
    l.text = text;
    l.autoSize = true;
    l.align = 4;   // 부모의 정가운데에서 dy만큼
    l.style.set(ST_DEFAULT, SP_TEXT_FONT, fontFor(font));
    l.style.set(ST_DEFAULT, SP_TEXT_COLOR, color);
    if (opa < 255) l.style.set(ST_DEFAULT, SP_TEXT_OPA, opa);
    return id;
}

// 스케일에 이미지 바늘을 단다: 바늘 그림을 두 배로 그려 도면에 담고, 스케일의 text에 그 이름을 적는다
void setNeedle(Document& d, Widget& w, int theme, int kind, int thick) {
    w.checked = true;
    w.x2.pivotX = (int)std::lround(stock::needlePivot(kind) * 100);
    w.x2.tabSize = std::max(3, thick);
    int L, T, p0;
    needleSize(w, L, T, p0);
    auto a = image::fromPixels(d, std::string("stock_") + stock::themeKey(theme) + "_" + stock::needleKey(kind), std::string(stock::themeName(theme)) + " 바늘.png", L * 2, T * 2,
                               stock::renderNeedle(kind, theme, L * 2, T * 2));
    if (!a) return;
    d.images.push_back(a);
    w.text = a->name;
}
// 시곗바늘 하나: 눈금·숫자·선이 보이지 않는 스케일에 이미지 바늘. 한 바퀴가 0~range
int addHand(Document& d, Screen& s, int box, int theme, int kind, const char* name, int A, int thick, int dy, int range, int value, const std::string& var) {
    const int id = addWidget(d, s, WType::Scale, box, 0, dy, A, A);
    Widget& w = *findWidget(s, id);
    w.name = uniqueName(s, name, id);
    w.autoSize = false;
    w.align = 4;
    w.minv = 0; w.maxv = range; w.value = value;
    w.x2.sclMode = 0;
    w.x2.ticks = 2; w.x2.major = 1;
    w.x2.sclAngle = 360; w.x2.sclRot = 270;   // 12시에서 시작해 시계 방향
    w.x2.sclLabels = 0;
    w.style.set(ST_DEFAULT, SP_BG_OPA, 0);
    w.style.set(ST_DEFAULT, SP_ARC_OPA, 0);
    w.style.set(ST_DEFAULT, SP_LINE_OPA, 0, PT_INDICATOR);
    w.style.set(ST_DEFAULT, SP_LINE_OPA, 0, PT_ITEMS);
    w.style.set(ST_DEFAULT, SP_TEXT_OPA, 0, PT_INDICATOR);
    setNeedle(d, w, theme, kind, thick);
    findWidget(s, id)->bind = var;
    return id;
}

// 스톡 하나를 (cx, cy)를 가운데로 해서 넣는다. 돌려주는 것: 맨 위 위젯 id (배경은 img_bg)
int buildItem(Document& d, Screen& s, int item, int theme, int cx, int cy, int backdropId) {
    const stock::Palette P = stock::palette(theme);
    const std::string label = std::string(stock::themeName(theme)) + " " + kItems[item].name;
    const int accent = (int)P.accent, accentLo = mixRgb(P.accent, 0x000000, 0.28f), accentHi = mixRgb(P.accent, 0xFFFFFF, 0.30f);
    const int onAccent = lum(P.accent) > 0.62f ? (int)P.bg0 : 0xFFFFFF;
    const int track = mixRgb(P.dark ? P.face1 : P.bg1, P.ink, P.dark ? 0.16f : 0.12f);
    const int shadowCol = P.dark ? 0x000000 : mixRgb(P.bezelLo, 0x000000, 0.35f);
    const int minRes = std::min(d.resW, d.resH);
    const int kind = kItems[item].image;

    if (kItems[item].group == GR_BG) {   // 시트 크기로 그려 맨 뒤에
        auto a = image::fromPixels(d, std::string("stock_") + stock::themeKey(theme) + "_" + stock::kindKey(kind), label + ".png", d.resW, d.resH, stock::render(kind, theme, d.resW, d.resH));
        if (!a) return 0;
        d.images.push_back(a);
        int id = backdropId;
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
        return id;
    }
    if (kind >= 0) {   // 판 이미지 하나
        const int S = std::max(48, (int)(minRes * 0.8f) / 2 * 2);
        const int id = addDialImage(d, s, 0, kind, theme, S, label);
        if (Widget* w = findWidget(s, id)) { w->x = cx - S / 2; w->y = cy - S / 2; }
        return id;
    }

    switch (item) {
    case IT_GAUGE_ARC: case IT_KNOB: case IT_GAUGE_NEEDLE: {
        // 판(이미지) 위에 실제 위젯을 올린다. 판 그림의 치수는 stock.h의 kDial*
        const int S = std::max(96, (int)(minRes * (item == IT_KNOB ? 0.62f : 0.8f)) / 2 * 2);
        const float R = S * stock::kDialR, ccy = S * stock::kDialCy;
        const int box = addGroupBox(d, s, item == IT_KNOB ? "knob" : "gauge", cx - S / 2, cy - S / 2, S, S);
        addDialImage(d, s, box, stock::DIAL_PLAIN, theme, S, std::string(stock::themeName(theme)) + " 민무늬 판");
        const int dy = (int)std::lround(ccy - S * 0.5f);   // 상자 가운데에서 판 가운데까지
        if (item == IT_GAUGE_NEEDLE) {
            const int A = (int)std::lround(R * 1.56f) / 2 * 2;
            const int id = addWidget(d, s, WType::Scale, box, 0, dy, A, A);
            Widget& w = *findWidget(s, id);
            w.name = uniqueName(s, "scale_gauge", id);
            w.autoSize = false;
            w.align = 4;
            w.minv = 0; w.maxv = 100; w.value = 68;
            w.color = accent;
            w.x2.sclMode = 0;
            w.x2.ticks = 21; w.x2.major = 5;
            w.x2.sclAngle = 270; w.x2.sclRot = 135;
            w.style.set(ST_DEFAULT, SP_BG_OPA, 0);
            w.style.set(ST_DEFAULT, SP_ARC_COLOR, mixRgb(P.face1, P.ink, 0.35f));
            w.style.set(ST_DEFAULT, SP_ARC_WIDTH, 2);
            w.style.set(ST_DEFAULT, SP_LINE_COLOR, mixRgb(P.face1, P.ink, 0.35f));   // 둥근 눈금의 바깥 선
            w.style.set(ST_DEFAULT, SP_LINE_WIDTH, 2);
            w.style.set(ST_DEFAULT, SP_LINE_COLOR, (int)P.ink, PT_INDICATOR);
            w.style.set(ST_DEFAULT, SP_LINE_WIDTH, 2, PT_INDICATOR);
            w.style.set(ST_DEFAULT, SP_TEXT_COLOR, (int)P.ink, PT_INDICATOR);
            w.style.set(ST_DEFAULT, SP_TEXT_FONT, fontFor(S / 18), PT_INDICATOR);
            w.style.set(ST_DEFAULT, SP_LINE_COLOR, mixRgb(P.face1, P.ink, 0.6f), PT_ITEMS);
            w.style.set(ST_DEFAULT, SP_LINE_WIDTH, 1, PT_ITEMS);
            setNeedle(d, w, theme, stock::N_GAUGE, std::max(8, A / 15));   // 이미지 바늘, 변수에 바인딩
            const std::string var = addVar(d, "gauge");
            setVar(d, var, 68, 0, 100);
            findWidget(s, id)->bind = var;
            return box;
        }
        const int aw = std::max(4, (int)std::lround(R * 0.072f));
        const int A = (int)std::lround(R * stock::kDialArc * 2 + aw) / 2 * 2;
        const int id = addWidget(d, s, WType::Arc, box, 0, dy, A, A);
        Widget& w = *findWidget(s, id);
        w.name = uniqueName(s, item == IT_KNOB ? "arc_knob" : "arc_gauge", id);
        w.autoSize = false;
        w.align = 4;
        w.minv = 0; w.maxv = 100; w.value = item == IT_KNOB ? 40 : 68;
        w.checked = item != IT_KNOB;   // 게이지: 손잡이 없이 보여 주기만
        w.style.set(ST_DEFAULT, SP_PAD, 0);
        w.style.set(ST_DEFAULT, SP_ARC_COLOR, mixRgb(P.face1, P.ink, P.dark ? 0.22f : 0.16f));
        w.style.set(ST_DEFAULT, SP_ARC_WIDTH, aw);
        w.style.set(ST_DEFAULT, SP_ARC_ROUNDED, 0);
        w.style.set(ST_DEFAULT, SP_ARC_COLOR, accent, PT_INDICATOR);
        w.style.set(ST_DEFAULT, SP_ARC_WIDTH, aw, PT_INDICATOR);
        w.style.set(ST_DEFAULT, SP_ARC_ROUNDED, 0, PT_INDICATOR);
        if (item == IT_KNOB) {
            w.style.set(ST_DEFAULT, SP_BG_COLOR, (int)P.face0, PT_KNOB);   // 판 색 손잡이에 굵은 테
            w.style.set(ST_DEFAULT, SP_PAD, std::max(2, aw / 2), PT_KNOB);
            w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 2, PT_KNOB);
            w.style.set(ST_DEFAULT, SP_BORDER_COLOR, (int)P.bezelHi, PT_KNOB);
        }
        // 값 글자와 변수: 호와 숫자가 같은 변수를 따른다
        const std::string var = addVar(d, item == IT_KNOB ? "knob" : "gauge");
        setVar(d, var, w.value, 0, 100);
        findWidget(s, id)->bind = var;
        const int lv = addLabel(d, s, box, "lbl_value", "%d", dy - S / 40, S / 5, (int)P.ink);
        findWidget(s, lv)->bind = var;
        addLabel(d, s, box, "lbl_unit", "%", dy + (int)(S * 0.135f), S / 14, (int)P.ink, 150);
        return box;
    }
    case IT_CLOCK_NUM: case IT_CLOCK_TICKS: {
        // 판(이미지) 위에 시침·분침·초침. 저마다 변수에 바인딩되어 펌웨어에서 값만 넣으면 돈다
        const int S = std::max(96, (int)(minRes * 0.8f) / 2 * 2);
        const float R = S * stock::kDialR;
        const int dy = (int)std::lround(S * stock::kDialCy - S * 0.5f);
        const int box = addGroupBox(d, s, "clock", cx - S / 2, cy - S / 2, S, S);
        addDialImage(d, s, box, item == IT_CLOCK_NUM ? stock::CLOCK_NUM : stock::CLOCK_TICKS, theme, S, label);
        const std::string vh = addVar(d, "clock_hour"), vm = addVar(d, "clock_min"), vs = addVar(d, "clock_sec");
        setVar(d, vh, 610, 0, 719);   // 시 × 60 + 분 (12시간)
        setVar(d, vm, 10, 0, 59);
        setVar(d, vs, 30, 0, 59);
        auto even = [](float v) { return (int)std::lround(v) / 2 * 2; };
        addHand(d, s, box, theme, stock::N_HOUR, "hand_hour", even(R * 1.10f), (int)std::lround(R * 0.075f), dy, 720, 610, vh);
        addHand(d, s, box, theme, stock::N_MINUTE, "hand_min", even(R * 1.62f), (int)std::lround(R * 0.055f), dy, 60, 10, vm);
        addHand(d, s, box, theme, stock::N_SECOND, "hand_sec", even(R * 1.78f), std::max(4, (int)std::lround(R * 0.045f)), dy, 60, 30, vs);
        return box;
    }
    case IT_BUTTON: case IT_BUTTON2: {
        const int W = 160, H = 46;
        const int id = addWidget(d, s, WType::Button, 0, cx - W / 2, cy - H / 2, W, H);
        Widget& w = *findWidget(s, id);
        w.name = uniqueName(s, "btn_stock", id);
        w.autoSize = false;
        w.text = item == IT_BUTTON ? "START" : "CANCEL";
        const bool pri = item == IT_BUTTON;
        const int ledge = pri ? accentLo : (int)P.bezelLo;   // 아래의 턱
        w.style.set(ST_DEFAULT, SP_BG_COLOR, pri ? accent : (int)P.face0);
        w.style.set(ST_DEFAULT, SP_RADIUS, 8);
        w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, pri ? 0 : 1);
        if (!pri) w.style.set(ST_DEFAULT, SP_BORDER_COLOR, (int)P.bezelHi);
        w.style.set(ST_DEFAULT, SP_SHADOW, 0);
        w.style.set(ST_DEFAULT, SP_SHADOW_OFS_Y, 4);
        w.style.set(ST_DEFAULT, SP_SHADOW_COLOR, ledge);
        w.style.set(ST_DEFAULT, SP_SHADOW_OPA, 255);
        w.style.set(ST_DEFAULT, SP_TEXT_COLOR, pri ? onAccent : (int)P.ink);
        w.style.set(ST_DEFAULT, SP_TEXT_FONT, 14);
        w.style.set(ST_DEFAULT, SP_LETTER, 2);
        // 눌림: 턱만큼 내려앉는다
        w.style.set(ST_PRESSED, SP_BG_COLOR, pri ? mixRgb(P.accent, 0x000000, 0.10f) : (int)P.face1);
        w.style.set(ST_PRESSED, SP_SHADOW_OFS_Y, 1);
        w.style.set(ST_PRESSED, SP_TRANSLATE_Y, 3);
        return id;
    }
    case IT_SWITCH: {
        const int W = 60, H = 30;
        const int id = addWidget(d, s, WType::Switch, 0, cx - W / 2, cy - H / 2, W, H);
        Widget& w = *findWidget(s, id);
        w.name = uniqueName(s, "sw_stock", id);
        w.autoSize = false;
        w.checked = true;
        w.style.set(ST_DEFAULT, SP_BG_COLOR, track);
        w.style.set(ST_DEFAULT, SP_RADIUS, 7);
        w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 1);
        w.style.set(ST_DEFAULT, SP_BORDER_COLOR, (int)P.bezelLo);
        w.style.set(ST_CHECKED, SP_BG_COLOR, accent, PT_INDICATOR);
        w.style.set(ST_DEFAULT, SP_RADIUS, 7, PT_INDICATOR);
        w.style.set(ST_DEFAULT, SP_BG_COLOR, (int)P.face0, PT_KNOB);
        w.style.set(ST_DEFAULT, SP_RADIUS, 5, PT_KNOB);
        w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 1, PT_KNOB);
        w.style.set(ST_DEFAULT, SP_BORDER_COLOR, (int)P.bezelHi, PT_KNOB);
        return id;
    }
    case IT_SLIDER: case IT_BAR: {
        const bool bar = item == IT_BAR;
        const int W = std::min(240, d.resW - 40), H = bar ? 16 : 6;
        const int id = addWidget(d, s, bar ? WType::Bar : WType::Slider, 0, cx - W / 2, cy - H / 2, W, H);
        Widget& w = *findWidget(s, id);
        w.name = uniqueName(s, bar ? "bar_stock" : "sl_stock", id);
        w.autoSize = false;
        w.minv = 0; w.maxv = 100; w.value = bar ? 68 : 40;
        if (bar) {   // 가는 테 안에 든 계기 막대
            w.style.set(ST_DEFAULT, SP_BG_OPA, 0);
            w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 1);
            w.style.set(ST_DEFAULT, SP_BORDER_COLOR, (int)P.bezelHi);
            w.style.set(ST_DEFAULT, SP_PAD, 3);
            w.style.set(ST_DEFAULT, SP_RADIUS, 4);
            w.style.set(ST_DEFAULT, SP_BG_COLOR, accent, PT_INDICATOR);
            w.style.set(ST_DEFAULT, SP_RADIUS, 1, PT_INDICATOR);
        } else {     // 가는 길 위의 네모난 손잡이
            w.style.set(ST_DEFAULT, SP_BG_COLOR, track);
            w.style.set(ST_DEFAULT, SP_BG_OPA, 255);
            w.style.set(ST_DEFAULT, SP_RADIUS, 3);
            w.style.set(ST_DEFAULT, SP_BG_COLOR, accent, PT_INDICATOR);
            w.style.set(ST_DEFAULT, SP_RADIUS, 3, PT_INDICATOR);
            w.style.set(ST_DEFAULT, SP_BG_COLOR, (int)P.face0, PT_KNOB);
            w.style.set(ST_DEFAULT, SP_RADIUS, 4, PT_KNOB);
            w.style.set(ST_DEFAULT, SP_PAD, 8, PT_KNOB);
            w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 2, PT_KNOB);
            w.style.set(ST_DEFAULT, SP_BORDER_COLOR, (int)P.bezelHi, PT_KNOB);
        }
        const std::string var = addVar(d, bar ? "progress" : "level");
        setVar(d, var, w.value, 0, 100);
        findWidget(s, id)->bind = var;
        return id;
    }
    default: {   // IT_PANEL: 가는 테의 평평한 판
        const int W = std::min(260, d.resW - 40), H = std::min(150, d.resH - 40);
        const int id = addWidget(d, s, WType::Container, 0, cx - W / 2, cy - H / 2, W, H);
        Widget& w = *findWidget(s, id);
        w.name = uniqueName(s, "panel", id);
        w.autoSize = false;
        w.style.set(ST_DEFAULT, SP_BG_COLOR, (int)P.face0);
        w.style.set(ST_DEFAULT, SP_RADIUS, 10);
        w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 1);
        w.style.set(ST_DEFAULT, SP_BORDER_COLOR, (int)P.bezelLo);
        w.style.set(ST_DEFAULT, SP_SHADOW, 0);
        w.style.set(ST_DEFAULT, SP_SHADOW_OFS_Y, 4);
        w.style.set(ST_DEFAULT, SP_SHADOW_COLOR, P.dark ? mixRgb(P.bg0, 0x000000, 0.35f) : (int)P.bezelLo);
        w.style.set(ST_DEFAULT, SP_SHADOW_OPA, P.dark ? 255 : 110);
        w.style.set(ST_DEFAULT, SP_PAD, 16);
        w.x2.flagsOff |= 1 << OF_SCROLLABLE;
        return id;
    }
    }
}

// 아이콘 하나: 테마의 글자색으로 그린 이미지(세 배로 그려 두어 키워도 또렷하다)
int buildIcon(Document& d, Screen& s, int icon, int theme, int cx, int cy) {
    const stock::Palette P = stock::palette(theme);
    const int S = 32, src = S * 3;
    auto a = image::fromPixels(d, std::string("ic_") + stock::iconKey(icon), std::string(stock::iconName(icon)) + ".png", src, src, stock::renderIcon(icon, src, P.ink));
    if (!a) return 0;
    d.images.push_back(a);
    const int id = addWidget(d, s, WType::Image, 0, cx - S / 2, cy - S / 2, S, S);
    Widget& w = *findWidget(s, id);
    w.name = uniqueName(s, std::string("ic_") + stock::iconKey(icon), id);
    w.text = a->name;
    w.autoSize = false;
    w.align = 0;
    w.minv = image::FIT_CONTAIN;
    return id;
}

// 고른 스톡을 지금 시트에 넣는다
void insertItem(int item, int theme) {
    Document& d = g.doc;
    Screen& s = curScreen();
    if (item >= kIconBase) {   // 아이콘
        const int ic = std::clamp(item - kIconBase, 0, stock::iconCount() - 1);
        const int id = buildIcon(d, s, ic, theme, d.resW / 2, d.resH / 2);
        if (!id) return;
        g.needsBuild = true;
        selectWidget(id);
        commit(std::string("아이콘 ") + stock::iconName(ic) + " 추가");
        return;
    }
    item = std::clamp(item, 0, (int)IT_COUNT - 1);
    const std::string label = std::string(stock::themeName(theme)) + " " + kItems[item].name;
    const bool bg = kItems[item].group == GR_BG;
    const int id = buildItem(d, s, item, theme, d.resW / 2, d.resH / 2, bg ? backdropWidget(s) : 0);
    if (!id) return;
    g.needsBuild = true;
    if (bg) commit("배경 이미지 " + label);
    else {
        selectWidget(id);
        commit(label + " 추가");
    }
}

// 견본 하나(tw × th, BGRA). 위젯으로 들어가는 것은 작은 도면에 넣어 LVGL로 그린다
std::vector<uint32_t> thumb(int item, int theme, int tw, int th, bool& usedLvgl) {
    if (item >= kIconBase) return stock::renderIcon(item - kIconBase, std::min(tw, th), 0x2A2926);
    const int kind = kItems[item].image;
    if (kind >= 0) return stock::render(kind, theme, tw, th);
    const stock::Palette P = stock::palette(theme);
    Document td;
    if (td.screens.empty()) td.screens.push_back({});
    const bool gauge = kItems[item].group == GR_GAUGE;
    td.resW = gauge ? 240 : 300;
    td.resH = gauge ? 240 : std::max(120, 300 * th / std::max(1, tw));
    td.dark = P.dark;
    td.primary = (int)P.accent;
    td.screens[0].bgSet = true;
    td.screens[0].bg = mixRgb(P.bg0, P.bg1, P.dark ? 0.55f : 0.35f);
    buildItem(td, td.screens[0], item, theme, td.resW / 2, td.resH / 2, 0);
    std::vector<uint32_t> one, out((size_t)tw * th, 0xFF000000u | (uint32_t)td.screens[0].bg);
    int w = 0, h = 0;
    lvhost::thumbnail(td, tw, th, one, w, h);
    usedLvgl = true;
    const int ox = (tw - w) / 2, oy = (th - h) / 2;
    for (int y = 0; y < h && y + oy < th; y++)
        if (y + oy >= 0) memcpy(&out[(size_t)(y + oy) * tw + std::max(0, ox)], &one[(size_t)y * w], (size_t)std::min(w, tw) * 4);
    return out;
}

}  // namespace

void insertStockByKey(int item, int theme) { insertItem(item, theme); }

void drawStock(ImGuiViewport* vp) {
    if (g.openStock) { g.openStock = false; ImGui::OpenPopup("##stock"); }
    const ImVec2 es(std::min(px(1000), vp->Size.x - px(80)), std::min(px(680), vp->Size.y - px(60)));
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(es);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    if (ImGui::BeginPopupModal("##stock", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dl->AddRectFilled(wp, wp + ws, col::sheet);
        dl->AddRect(ImFloor(wp + ImVec2(px(10), px(10))), ImFloor(wp + ws - ImVec2(px(10), px(10))), col::ink);
        const float L = wp.x + px(32), R = wp.x + ws.x - px(32);
        float y = wp.y + px(28);
        textAt(dl, F.head, 26, ImVec2(L, y), col::ink, "스톡", 8.f);
        char b[200];
        snprintf(b, sizeof b, "테마 %d가지  ·  %d종  ·  아이콘 %d개", stock::themeCount(), (int)IT_COUNT, stock::iconCount());
        textAt(dl, F.ui, 15, ImVec2(L + textW(F.head, 26, "스톡", 8.f) + px(28), y + px(13)), col::ink2, b);
        y += px(46);
        hline(dl, L, R, y, col::ink);
        y += px(14);

        // 왼쪽: 테마
        const float leftW = px(176);
        g.stockTheme = std::clamp(g.stockTheme, 0, stock::themeCount() - 1);
        g.stockGroup = std::clamp(g.stockGroup, 0, (int)GR_COUNT - 1);
        for (int t = 0; t < stock::themeCount(); t++) {
            const ImVec2 a(L, y + t * px(46));
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(t);
            if (ImGui::InvisibleButton("##theme", ImVec2(leftW, px(44)))) g.stockTheme = t;
            const bool hv = ImGui::IsItemHovered();
            ImGui::PopID();
            const bool on = t == g.stockTheme;
            if (hv && !on) dl->AddRectFilled(a, a + ImVec2(leftW, px(44)), col::hover);
            if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            // 견본: 그 테마의 글로우 배경 한 조각(텍스처 없이 작은 칸으로 칠한다)
            static std::vector<uint32_t> sw[8];
            static int swS = 0;
            const int S = (int)px(30);
            if (swS != S) { for (auto& v : sw) v.clear(); swS = S; }
            if (t < 8 && sw[t].empty()) sw[t] = stock::render(stock::BG_GRID, t, S * 2, S);
            if (t < 8)
                for (int j = 0; j < S; j += 3)
                    for (int i = 0; i < S; i += 3) {
                        const uint32_t c = sw[t][(size_t)j * (S * 2) + S / 2 + i];
                        dl->AddRectFilled(a + ImVec2(px(8) + i, px(7) + j), a + ImVec2(px(8) + std::min(i + 3, S), px(7) + std::min(j + 3, S)),
                                          IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, 255));
                    }
            const stock::Palette P = stock::palette(t);
            dl->AddCircleFilled(a + ImVec2(px(8) + S - px(6), px(7) + S - px(6)), px(3.5f), IM_COL32((P.accent >> 16) & 255, (P.accent >> 8) & 255, P.accent & 255, 255), 16);   // 강조색
            dl->AddRect(a + ImVec2(px(8), px(7)), a + ImVec2(px(8) + S, px(7) + S), on ? col::red : col::hair2);
            textAt(dl, on ? F.med : F.ui, 16, a + ImVec2(px(50), px(11)), on ? col::red : hv ? col::ink : col::ink2, stock::themeName(t));
            hline(dl, a.x, a.x + leftW, a.y + px(45), on ? col::red : col::hair);
        }
        vline(dl, L + leftW + px(18), y, wp.y + ws.y - px(88), col::hair);

        // 오른쪽: 종류 탭과 견본 격자
        const float GX = L + leftW + px(36), GW = R - GX;
        ImGui::SetCursorScreenPos(ImVec2(GX, y - px(4)));
        ImGui::BeginChild("##stocktabs", ImVec2(GW, px(34)), 0, ImGuiWindowFlags_NoScrollbar);
        segTabs("##sg", kGroupName, GR_COUNT, &g.stockGroup);
        ImGui::EndChild();
        const float gy = y + px(42);
        std::vector<int> items;
        for (int k = 0; k < IT_COUNT; k++) if (kItems[k].group == g.stockGroup) items.push_back(k);
        if (g.stockGroup == GR_ICON) for (int k = 0; k < stock::iconCount(); k++) items.push_back(kIconBase + k);
        auto itemName = [](int it) { return it >= kIconBase ? stock::iconName(it - kIconBase) : kItems[it].name; };
        auto itemImage = [](int it) { return it >= kIconBase ? 0 : kItems[it].image; };
        if (std::find(items.begin(), items.end(), g.stockSel) == items.end()) g.stockSel = items[0];
        const int grp = g.stockGroup;
        const bool sq = grp == GR_GAUGE || grp == GR_CLOCK;
        const bool icons = grp == GR_ICON;
        const int cols = icons ? 9 : 3;
        const float gapX = icons ? px(4) : px(18);
        const int cw = (int)((GW - gapX * (cols - 1)) / cols);
        const int tw = icons ? (int)px(36) : sq ? std::min(cw, (int)px(176)) : cw;
        const int th = icons ? tw : sq ? tw : grp == GR_CONTROL ? (int)(tw * 0.52f) : std::clamp((int)(tw * (float)g.doc.resH / std::max(1, g.doc.resW)), (int)(tw * 0.4f), (int)(tw * 0.8f));
        // 견본 텍스처: 테마·종류 묶음·크기가 바뀌면 다시 그린다
        static int atlasKey[5] = {-1, -1, -1, -1, -1};
        const int key[5] = {g.stockTheme, grp, tw, th, g.doc.resW * 4096 + g.doc.resH};
        const int n = (int)items.size();
        if (memcmp(atlasKey, key, sizeof key)) {
            memcpy(atlasKey, key, sizeof key);
            std::vector<uint32_t> atlas((size_t)tw * n * th, 0);
            bool usedLvgl = false;
            for (int i = 0; i < n; i++) {
                const std::vector<uint32_t> p = thumb(items[i], g.stockTheme, tw, th, usedLvgl);
                for (int yy = 0; yy < th; yy++) memcpy(&atlas[(size_t)yy * tw * n + (size_t)i * tw], &p[(size_t)yy * tw], (size_t)tw * 4);
            }
            platformUploadCanvas(atlas.data(), tw * n, th, 1, 5);
            if (usedLvgl) { g.traceKey.clear(); rebuildNow(); }   // 화면 객체를 지금 도면으로 되돌린다
        }
        bool insert = false;
        const float rowH = th + (icons ? px(34) : px(38));
        for (int i = 0; i < n; i++) {
            const ImVec2 a = ImFloor(ImVec2(GX + (i % cols) * (cw + gapX) + (cw - tw) * 0.5f, gy + (i / cols) * rowH));
            const ImVec2 bq = a + ImVec2((float)tw, (float)th);
            ImGui::SetCursorScreenPos(ImVec2(a.x - (cw - tw) * 0.5f, a.y));
            ImGui::PushID(100 + items[i]);
            if (ImGui::InvisibleButton("##thumb", ImVec2((float)cw, rowH - px(8)))) g.stockSel = items[i];
            const bool hv = ImGui::IsItemHovered();
            if (hv && ImGui::IsMouseDoubleClicked(0)) { g.stockSel = items[i]; insert = true; }
            ImGui::PopID();
            if (hv) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            const bool on = items[i] == g.stockSel;
            if (void* tex = platformCanvasTexture(5)) dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), a, bq, ImVec2((float)i / n, 0), ImVec2((float)(i + 1) / n, 1));
            const bool framed = itemImage(items[i]) < 0 || grp == GR_BG;   // 바탕이 칠해진 견본에는 테두리
            if (framed) dl->AddRect(a, bq, on ? col::red : hv ? col::ink : col::hair2, 0, on ? 1.6f : 1.f);
            else if (on || hv) dl->AddRect(a - ImVec2(px(4), px(4)), bq + ImVec2(px(4), px(4)), on ? col::red : col::hair2, 0, on ? 1.6f : 1.f);
            const char* nm = itemName(items[i]);
            const float fs = icons ? 13.f : 15.f;
            textAt(dl, on ? F.med : F.ui, fs, ImVec2(a.x + (tw - textW(on ? F.med : F.ui, fs, nm)) * 0.5f, bq.y + px(icons ? 6 : 8)), on ? col::red : hv ? col::ink : col::ink2, nm);
        }

        // 아래: 어떻게 들어가는지와 단추
        const float by = wp.y + ws.y - px(64);
        hline(dl, L, R, by - px(24), col::ink);
        snprintf(b, sizeof b, "%s  ·  %s", stock::themeName(g.stockTheme), itemName(g.stockSel));
        textAt(dl, F.med, 16, ImVec2(L, by - px(6)), col::ink, b);
        const int it = g.stockSel;
        if (grp == GR_BG) snprintf(b, sizeof b, "시트 크기 %d × %d로 그려서 맨 뒤에 배경으로 깝니다.", g.doc.resW, g.doc.resH);
        else if (icons) snprintf(b, sizeof b, "테마의 글자색으로 그린 32 × 32 이미지로 넣습니다. 스타일의 리컬러로 색을 바꿀 수 있습니다.");
        else if (kItems[it].image >= 0) snprintf(b, sizeof b, "이미지로 시트 가운데에 넣습니다. 바깥은 투명합니다.");
        else if (it == IT_GAUGE_ARC || it == IT_KNOB) snprintf(b, sizeof b, "판 이미지 위에 실제 아크 위젯을 올립니다. 호와 숫자가 같은 변수에 바인딩됩니다.");
        else if (it == IT_GAUGE_NEEDLE) snprintf(b, sizeof b, "판 이미지 위에 실제 스케일 위젯(눈금·숫자)과 이미지 바늘. 바늘이 변수에 바인딩됩니다.");
        else if (it == IT_CLOCK_NUM || it == IT_CLOCK_TICKS) snprintf(b, sizeof b, "판 이미지 위에 시침·분침·초침. 변수 clock_hour(시×60+분)·clock_min·clock_sec에 바인딩됩니다.");
        else if (it == IT_SLIDER || it == IT_BAR) snprintf(b, sizeof b, "테마 스타일을 입힌 실제 위젯입니다. 값이 변수에 바인딩됩니다.");
        else snprintf(b, sizeof b, "테마 스타일을 입힌 실제 위젯입니다. 넣은 뒤 스타일에서 고칠 수 있습니다.");
        textAt(dl, F.ui, 14, ImVec2(L, by + px(16)), col::ink2, b);
        ImGui::SetCursorScreenPos(ImVec2(R - px(150), by));
        if (lineButton(grp == GR_BG ? "배경으로 적용" : "시트에 넣기", ImVec2(px(150), px(34)), 1)) insert = true;
        ImGui::SetCursorScreenPos(ImVec2(R - px(150) - px(10) - px(100), by));
        if (lineButton("닫기", ImVec2(px(100), px(34))) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        if (insert) {
            insertItem(g.stockSel, g.stockTheme);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}
