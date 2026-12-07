// LVGL 호스트: 모델 → 실제 LVGL 객체 → 프레임버퍼 → 텍스처
// 표시 장치와 시계, 미리보기 그리기, 그린 결과 읽기. 글꼴·그림은 lvhost_assets.cpp,
// 위젯 만들기는 lvhost_build.cpp, 시운전은 lvhost_sim.cpp
#include "lvhost_in.h"
#include "higenis_fx.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

namespace lvhost {

lv_display_t* g_disp = nullptr;
int g_w = 0, g_h = 0, g_depth = 0;
double g_speed = 1.0;          // 시운전 느리게 보기
lv_obj_t* g_scr = nullptr;
std::map<int, lv_obj_t*> g_objs;
bool g_view = false;   // 매끈하게 보기

namespace {
std::vector<uint8_t> g_buf;
std::vector<uint32_t> g_out;
bool g_ready = false, g_smoothReady = false;
uint32_t g_tickOffset = 0;
bool g_manual = false;
double g_manualMs = 0;
uint32_t g_lastTimer = 0;
std::map<int, Rect> g_coords, g_content;
int g_motionT = -1;   // 다음 build에서 보일 움직임 시점(ms)
bool g_themeInit = false, g_themeDark = false;
int g_themePrimary = 0;

void refrStartCb(lv_event_t*) { smooth::begin(g_w, g_h, g_depth); }

void flushCb(lv_display_t* d, const lv_area_t*, uint8_t* px) {
    const int n = g_w * g_h;
    if (g_depth == 16) {
        const uint16_t* s = (const uint16_t*)px;
        for (int i = 0; i < n; i++) {
            uint32_t c = s[i];
            uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
            r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2);
            g_out[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    } else {
        const uint32_t* s = (const uint32_t*)px;
        for (int i = 0; i < n; i++) g_out[i] = s[i] | 0xFF000000u;
    }
    g_smoothReady = smooth::end();
    g_ready = true;
    lv_display_flush_ready(d);
}

void configure(int w, int h, int depth) {
    g_w = w; g_h = h; g_depth = depth;
    lv_display_set_resolution(g_disp, w, h);
    lv_display_set_color_format(g_disp, depth == 16 ? LV_COLOR_FORMAT_RGB565 : LV_COLOR_FORMAT_XRGB8888);
    const uint32_t bpp = depth == 16 ? 2 : 4;
    const uint32_t size = (uint32_t)w * h * bpp;
    g_buf.assign(size + 64, 0);
    uint8_t* p = g_buf.data();
    p += (64 - ((uintptr_t)p & 63)) & 63;
    lv_display_set_buffers(g_disp, p, nullptr, size, LV_DISPLAY_RENDER_MODE_FULL);
    g_out.assign((size_t)w * h, 0xFFFFFFFFu);
}

Rect toRect(const lv_area_t& a) { return {a.x1, a.y1, a.x2, a.y2}; }
}  // namespace

uint32_t tickCb() {
    static const auto t0 = std::chrono::steady_clock::now();
    static double last = 0, virt = 0;
    if (g_manual) return (uint32_t)g_manualMs + g_tickOffset;
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    virt += (ms - last) * g_speed;
    last = ms;
    return (uint32_t)virt + g_tickOffset;
}

// 해상도와 테마
void prepare(const Document& d) {
    if (d.resW != g_w || d.resH != g_h || d.depth != g_depth) configure(d.resW, d.resH, d.depth);
    if (!g_themeInit || d.dark != g_themeDark || d.primary != g_themePrimary) {
        lv_theme_t* th = lv_theme_default_init(g_disp, lv_color_hex((uint32_t)d.primary),
                                               lv_palette_main(LV_PALETTE_RED), d.dark, LV_FONT_DEFAULT);
        lv_display_set_theme(g_disp, th);
        g_themeInit = true; g_themeDark = d.dark; g_themePrimary = d.primary;
    }
}

void init(int w, int h, int depth) {
    lv_init();
    lv_tick_set_cb(tickCb);
    g_disp = lv_display_create(w, h);
    lv_display_set_flush_cb(g_disp, flushCb);
    lv_display_add_event_cb(g_disp, refrStartCb, LV_EVENT_REFR_START, nullptr);
    smooth::init(sizeOfFont, glyphSource, bigImage);
    configure(w, h, depth);
}

void setMotionTime(int ms) { g_motionT = ms; }

void build(const Document& d, int si, int previewId, int previewState) {
    const int motionT = g_motionT;
    g_motionT = -1;
    smooth::enable(false);   // 마지막 한 장만 매끈하게 그린다
    if (g_simOn) simStop();
    prepare(d);
    const fontgen::Plan pl = fontgen::plan(d);
    applyFonts(pl, d);
    beginImages();
    initSubjects(d);
    lv_obj_t* scr = makeScreen(d, si, pl, g_objs, std::max(previewId, 0));
    lv_obj_t* preview = nullptr;
    if (previewState != ST_DEFAULT) {
        auto it = g_objs.find(previewId);
        if (previewId && it != g_objs.end()) preview = it->second;
    }
    lv_screen_load(scr);
    if (g_scr) lv_obj_delete(g_scr);
    g_scr = scr;
    dropUnusedImages();

    // 상태 전환 애니메이션을 즉시 끝냄: 시계를 앞으로 돌리고 타이머를 한 번 돌린다
    g_tickOffset += 5000;
    lv_timer_handler();
    lv_obj_update_layout(scr);
    if (preview) {   // 장치에서처럼 평소 모습을 한 번 그린 다음에 상태를 바꾼다
        lv_refr_now(g_disp);
        lv_obj_add_state(preview, lvState(previewState));
        g_tickOffset += 5000;
        lv_timer_handler();
        lv_obj_update_layout(scr);
    }
    if (motionT >= 0) {   // 움직임 표의 바늘: 그 순간까지 움직임을 돌리고 멈춘다(그리지 않고 값만)
        const Screen& s = d.screens[si];
        for (const Widget& w : s.widgets) {
            auto it = g_objs.find(w.id);
            if (it == g_objs.end()) continue;
            for (const Motion& m : w.motions)
                if (motionApplies(m.kind, w.type)) higenis_motion(it->second, m.kind, (uint32_t)m.delay, (uint32_t)m.dur, m.ease, m.dir, m.amount, m.repeat ? 1 : 0);
        }
        const int step = std::max(16, motionT / 400);
        for (int left = motionT; left > 0; left -= step) {
            g_tickOffset += (uint32_t)std::min(step, left);
            lv_anim_refr_now();
        }
        for (auto& [id, o] : g_objs) { higenis_motion_stop(o); lv_anim_delete(o, nullptr); }
        lv_obj_update_layout(scr);
    }

    g_coords.clear();
    g_content.clear();
    for (auto& [id, o] : g_objs) {
        lv_area_t a, c;
        lv_obj_get_coords(o, &a);
        lv_obj_get_content_coords(childParent(findWidget(d.screens[si], id), o), &c);   // 창은 내용 칸이 자식의 기준
        g_coords[id] = toRect(a);
        g_content[id] = toRect(c);
    }
    smooth::enable(g_view);
    lv_obj_invalidate(scr);
    lv_refr_now(g_disp);
}

void setView(float k) {
    g_view = k > 0.f;
    smooth::setScale(k);
    smooth::enable(g_view);
    if (!g_view) g_smoothReady = false;
}
void redraw() {
    if (!g_scr) return;
    lv_obj_invalidate(g_scr);
    lv_refr_now(g_disp);
}
bool smoothOn() { return g_view && g_smoothReady; }
const uint32_t* smoothPixels() { return smooth::pixels().data(); }
int smoothWidth() { return smooth::width(); }
int smoothHeight() { return smooth::height(); }

void manualClock() { g_manual = true; }
void update() {
    if (g_manual) g_manualMs += 1000.0 / 60.0 * g_speed;
    uint32_t now = tickCb();
    if (now - g_lastTimer >= 15) {
        lv_timer_handler();
        g_lastTimer = now;
    }
}

bool takeFrame() {
    if (!g_ready) return false;
    g_ready = false;
    return true;
}
const uint32_t* pixels() { return g_out.data(); }
int width() { return g_w; }
int height() { return g_h; }
bool animating() { return lv_anim_count_running() > 0; }
const std::map<int, Rect>& coords() { return g_coords; }
Rect contentRect(int id) {
    auto it = g_content.find(id);
    return it == g_content.end() ? Rect{0, 0, g_w - 1, g_h - 1} : it->second;
}

void thumbnail(const Document& d, int maxW, int maxH, std::vector<uint32_t>& out, int& w, int& h) {
    setView(0);
    build(d, 0, 0, ST_DEFAULT);
    g_ready = false;
    const double k = std::min({1.0, (double)maxW / g_w, (double)maxH / g_h});
    w = std::max(1, (int)(g_w * k + 0.5));
    h = std::max(1, (int)(g_h * k + 0.5));
    out.assign((size_t)w * h, 0);
    // 면적 평균으로 줄인다(작아도 글자가 뭉개지지 않게)
    for (int y = 0; y < h; y++) {
        const double y0 = (double)y * g_h / h, y1 = (double)(y + 1) * g_h / h;
        for (int x = 0; x < w; x++) {
            const double x0 = (double)x * g_w / w, x1 = (double)(x + 1) * g_w / w;
            double r = 0, g = 0, b = 0, a = 0;
            for (int sy = (int)y0; sy < g_h && sy < y1; sy++) {
                const double wy = std::min(y1, sy + 1.0) - std::max(y0, (double)sy);
                for (int sx = (int)x0; sx < g_w && sx < x1; sx++) {
                    const double wt = wy * (std::min(x1, sx + 1.0) - std::max(x0, (double)sx));
                    const uint32_t c = g_out[(size_t)sy * g_w + sx];
                    r += ((c >> 16) & 255) * wt; g += ((c >> 8) & 255) * wt; b += (c & 255) * wt; a += wt;
                }
            }
            uint32_t al = 255;
            if (d.round && d.resW == d.resH) {   // 원형 화면은 둥글게 오려 낸다
                const double cx = w * 0.5, cy = h * 0.5, rr = w * 0.5, dist = std::sqrt((x + 0.5 - cx) * (x + 0.5 - cx) + (y + 0.5 - cy) * (y + 0.5 - cy));
                al = (uint32_t)(255 * std::clamp(rr - dist + 0.5, 0.0, 1.0));
            }
            out[(size_t)y * w + x] = (al << 24) | ((uint32_t)(r / a + 0.5) << 16) | ((uint32_t)(g / a + 0.5) << 8) | (uint32_t)(b / a + 0.5);
        }
    }
}

int styleValue(int id, int prop) { return styleValuePart(id, prop, PT_MAIN); }

int styleValuePart(int id, int prop, int part) {
    auto it = g_objs.find(id);
    return it == g_objs.end() ? 0 : readStyle(it->second, prop, part);
}

int readStyle(lv_obj_t* o, int prop, int part) {
    const lv_part_t m = lvPart(part);
    switch (prop) {
    case SP_BG_COLOR: return (int)(lv_color_to_u32(lv_obj_get_style_bg_color(o, m)) & 0xFFFFFF);
    case SP_BG_OPA: return lv_obj_get_style_bg_opa(o, m);
    case SP_BORDER_COLOR: return (int)(lv_color_to_u32(lv_obj_get_style_border_color(o, m)) & 0xFFFFFF);
    case SP_BORDER_WIDTH: return lv_obj_get_style_border_width(o, m);
    case SP_RADIUS: return lv_obj_get_style_radius(o, m);
    case SP_TEXT_COLOR: return (int)(lv_color_to_u32(lv_obj_get_style_text_color(o, m)) & 0xFFFFFF);
    case SP_TEXT_FONT: return sizeOfFont(lv_obj_get_style_text_font(o, m));
    case SP_PAD: return lv_obj_get_style_pad_left(o, m);
    case SP_SHADOW: return lv_obj_get_style_shadow_width(o, m);
    case SP_ARC_COLOR: return (int)(lv_color_to_u32(lv_obj_get_style_arc_color(o, m)) & 0xFFFFFF);
    case SP_ARC_WIDTH: return lv_obj_get_style_arc_width(o, m);
    case SP_OPA: return lv_obj_get_style_opa(o, m);
    case SP_TEXT_OPA: return lv_obj_get_style_text_opa(o, m);
    case SP_LETTER: return lv_obj_get_style_text_letter_space(o, m);
    case SP_LINE: return lv_obj_get_style_text_line_space(o, m);
    case SP_IMG_OPA: return lv_obj_get_style_image_opa(o, m);
    case SP_IMG_TINT: return (int)(lv_color_to_u32(lv_obj_get_style_image_recolor(o, m)) & 0xFFFFFF);
    case SP_IMG_TINT_OPA: return lv_obj_get_style_image_recolor_opa(o, m);
    case SP_GRAD_COLOR: return (int)(lv_color_to_u32(lv_obj_get_style_bg_grad_color(o, m)) & 0xFFFFFF);
    case SP_GRAD_DIR: { const lv_grad_dir_t d = lv_obj_get_style_bg_grad_dir(o, m); return d == LV_GRAD_DIR_VER ? 1 : d == LV_GRAD_DIR_HOR ? 2 : 0; }
    case SP_TALIGN: { const lv_text_align_t a = lv_obj_get_style_text_align(o, m); return a == LV_TEXT_ALIGN_LEFT ? 1 : a == LV_TEXT_ALIGN_CENTER ? 2 : a == LV_TEXT_ALIGN_RIGHT ? 3 : 0; }
    case SP_DECOR: { const int d = lv_obj_get_style_text_decor(o, m); return (d & LV_TEXT_DECOR_UNDERLINE ? 1 : 0) | (d & LV_TEXT_DECOR_STRIKETHROUGH ? 2 : 0); }
    case SP_BG_IMAGE_SRC: case SP_TRANSITION: case SP_FACE: return 0;
    case SP_COLOR_FILTER_OPA: return lv_obj_get_style_color_filter_opa(o, m);
    }
    if (prop >= SP_FIRST_LV && prop < SP_COUNT) {   // 나머지는 LVGL 속성 하나 그대로
        const lv_style_value_t v = lv_obj_get_style_prop(o, m, lvStyleProp(prop));
        return stylePropInfo(prop).kind == SK_COLOR ? (int)(lv_color_to_u32(v.color) & 0xFFFFFF) : (int)v.num;
    }
    return 0;
}

}  // namespace lvhost
