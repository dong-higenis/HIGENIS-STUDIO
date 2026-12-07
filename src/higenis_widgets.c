/* 리스트·윈도우·메뉴(기본 위젯으로), 메시지 박스·스팬·캘린더(버전 차이 맞추기). higenis_widgets.h 참고 */
#include "higenis_widgets.h"

#include <string.h>

#define HG_LEGACY (LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 2)   /* 9.1: 몇몇 함수의 옛 이름 */

/* 밝은 테마에서도 어두운 테마에서도 보이는 회색 덧칠 */
static void tint(lv_obj_t * o, lv_opa_t opa, lv_style_selector_t sel)
{
    lv_obj_set_style_bg_color(o, lv_color_hex(0x808080), sel);
    lv_obj_set_style_bg_opa(o, opa, sel);
}

static void line_below(lv_obj_t * o)
{
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_side(o, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(0x808080), 0);
    lv_obj_set_style_border_opa(o, LV_OPA_40, 0);
}

/* 머리: 가로로 놓는 띠 */
static lv_obj_t * header(lv_obj_t * parent, int32_t h)
{
    lv_obj_t * o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, lv_pct(100), h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_left(o, 12, 0);
    lv_obj_set_style_pad_right(o, 4, 0);
    lv_obj_set_style_pad_column(o, 6, 0);
    tint(o, LV_OPA_20, 0);
    line_below(o);
    return o;
}

static lv_obj_t * square_button(lv_obj_t * parent, int32_t h, const char * symbol)
{
    lv_obj_t * b = lv_button_create(parent);
    const int32_t s = h > 16 ? h - 8 : h;
    lv_obj_set_size(b, s, s);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_t * l = lv_label_create(b);
    lv_label_set_text(l, symbol);
    lv_obj_center(l);
    return b;
}

/* ───────────── 목록 ───────────── */
lv_obj_t * higenis_list_create(lv_obj_t * parent)
{
    lv_obj_t * list = lv_obj_create(parent);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_style_pad_row(list, 0, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    return list;
}

lv_obj_t * higenis_list_add_text(lv_obj_t * list, const char * txt)
{
    lv_obj_t * l = lv_label_create(list);
    lv_label_set_text(l, txt);
    lv_obj_set_width(l, lv_pct(100));
    lv_obj_set_style_pad_hor(l, 12, 0);
    lv_obj_set_style_pad_ver(l, 6, 0);
    lv_obj_set_style_text_opa(l, LV_OPA_70, 0);
    tint(l, LV_OPA_20, 0);
    return l;
}

lv_obj_t * higenis_list_add_button(lv_obj_t * list, const char * icon, const char * txt)
{
    lv_obj_t * b = lv_obj_create(list);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(b, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_set_style_pad_ver(b, 10, 0);
    lv_obj_set_style_pad_column(b, 10, 0);
    line_below(b);
    tint(b, LV_OPA_40, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(b, lv_theme_get_color_primary(b), LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(b, LV_OPA_30, LV_STATE_CHECKED);
    if (icon && icon[0]) {
        lv_obj_t * i = lv_label_create(b);
        lv_label_set_text(i, icon);
    }
    lv_obj_t * t = lv_label_create(b);
    lv_label_set_text(t, txt);
    lv_obj_set_flex_grow(t, 1);
    return b;
}

/* ───────────── 창 ───────────── */
static void hide_grandparent_cb(lv_event_t * e)
{
    lv_obj_t * b = (lv_obj_t *)lv_event_get_current_target(e);
    lv_obj_add_flag(lv_obj_get_parent(lv_obj_get_parent(b)), LV_OBJ_FLAG_HIDDEN);
}

lv_obj_t * higenis_win_create(lv_obj_t * parent, const char * title, int32_t header_h, bool close_btn)
{
    lv_obj_t * win = lv_obj_create(parent);
    lv_obj_set_style_pad_all(win, 0, 0);
    lv_obj_set_style_pad_row(win, 0, 0);
    lv_obj_set_flex_flow(win, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(win, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t * head = header(win, header_h);
    lv_obj_t * t = lv_label_create(head);
    lv_label_set_text(t, title);
    lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
    lv_obj_set_flex_grow(t, 1);
    if (close_btn) {
        lv_obj_t * b = square_button(head, header_h, LV_SYMBOL_CLOSE);
        lv_obj_add_event_cb(b, hide_grandparent_cb, LV_EVENT_CLICKED, NULL);
    }
    lv_obj_t * body = lv_obj_create(win);
    lv_obj_remove_style_all(body);
    lv_obj_set_width(body, lv_pct(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_pad_all(body, 8, 0);
    return win;
}

lv_obj_t * higenis_win_content(lv_obj_t * win)
{
    return lv_obj_get_child(win, 1);
}

/* ───────────── 메뉴 ───────────── */
/* 메뉴 = [머리: 뒤로, 제목, (숨은)첫 제목] [몸: 목록, 페이지…] */
static bool menu_sidebar(lv_obj_t * menu)
{
    return lv_obj_get_style_layout(lv_obj_get_child(menu, 1), 0) == LV_LAYOUT_FLEX;
}

static void menu_back_cb(lv_event_t * e)
{
    lv_obj_t * b = (lv_obj_t *)lv_event_get_current_target(e);
    higenis_menu_show(lv_obj_get_parent(lv_obj_get_parent(b)), NULL);
}

static void menu_item_cb(lv_event_t * e)
{
    lv_obj_t * item = (lv_obj_t *)lv_event_get_current_target(e);
    lv_obj_t * menu = lv_obj_get_parent(lv_obj_get_parent(lv_obj_get_parent(item)));
    higenis_menu_show(menu, (lv_obj_t *)lv_event_get_user_data(e));
}

lv_obj_t * higenis_menu_create(lv_obj_t * parent, const char * title, int32_t header_h, bool sidebar)
{
    lv_obj_t * menu = lv_obj_create(parent);
    lv_obj_set_style_pad_all(menu, 0, 0);
    lv_obj_set_style_pad_row(menu, 0, 0);
    lv_obj_set_flex_flow(menu, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(menu, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t * head = header(menu, header_h);
    lv_obj_set_style_pad_left(head, 4, 0);
    lv_obj_t * back = square_button(head, header_h, LV_SYMBOL_LEFT);
    lv_obj_add_flag(back, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(back, menu_back_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t * t = lv_label_create(head);
    lv_label_set_text(t, title ? title : "");
    lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_set_style_pad_left(t, 8, 0);
    lv_obj_t * keep = lv_label_create(head);   /* 목록으로 돌아올 때의 제목 */
    lv_label_set_text(keep, title ? title : "");
    lv_obj_add_flag(keep, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t * body = lv_obj_create(menu);
    lv_obj_remove_style_all(body);
    lv_obj_set_width(body, lv_pct(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLLABLE);
    if (sidebar) lv_obj_set_flex_flow(body, LV_FLEX_FLOW_ROW);
    lv_obj_t * list = higenis_list_create(body);
    lv_obj_set_style_radius(list, 0, 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    if (sidebar) {
        lv_obj_set_size(list, lv_pct(35), lv_pct(100));
        lv_obj_set_style_border_width(list, 1, 0);
        lv_obj_set_style_border_side(list, LV_BORDER_SIDE_RIGHT, 0);
    } else {
        lv_obj_set_size(list, lv_pct(100), lv_pct(100));
        lv_obj_set_style_border_width(list, 0, 0);
    }
    return menu;
}

lv_obj_t * higenis_menu_add_page(lv_obj_t * menu, const char * title)
{
    const bool sidebar = menu_sidebar(menu);
    lv_obj_t * body = lv_obj_get_child(menu, 1);
    lv_obj_t * list = lv_obj_get_child(body, 0);
    lv_obj_t * page = lv_obj_create(body);
    lv_obj_remove_style_all(page);
    lv_obj_set_style_pad_all(page, 8, 0);
    if (sidebar) {
        lv_obj_set_height(page, lv_pct(100));
        lv_obj_set_flex_grow(page, 1);
    } else {
        lv_obj_set_size(page, lv_pct(100), lv_pct(100));
    }
    lv_obj_add_flag(page, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t * item = higenis_list_add_button(list, NULL, title);
    if (!sidebar) {
        lv_obj_t * arrow = lv_label_create(item);
        lv_label_set_text(arrow, LV_SYMBOL_RIGHT);
    }
    lv_obj_add_event_cb(item, menu_item_cb, LV_EVENT_CLICKED, page);
    return page;
}

void higenis_menu_show(lv_obj_t * menu, lv_obj_t * page)
{
    const bool sidebar = menu_sidebar(menu);
    lv_obj_t * head = lv_obj_get_child(menu, 0);
    lv_obj_t * back = lv_obj_get_child(head, 0);
    lv_obj_t * title = lv_obj_get_child(head, 1);
    lv_obj_t * keep = lv_obj_get_child(head, 2);
    lv_obj_t * body = lv_obj_get_child(menu, 1);
    lv_obj_t * list = lv_obj_get_child(body, 0);
    const uint32_t n = lv_obj_get_child_count(body);
    for (uint32_t i = 1; i < n; i++) {
        lv_obj_t * pg = lv_obj_get_child(body, (int32_t)i);
        lv_obj_t * item = lv_obj_get_child(list, (int32_t)i - 1);
        if (pg == page) {
            lv_obj_remove_flag(pg, LV_OBJ_FLAG_HIDDEN);
            if (item) lv_label_set_text(title, lv_label_get_text(lv_obj_get_child(item, 0)));
        } else {
            lv_obj_add_flag(pg, LV_OBJ_FLAG_HIDDEN);
        }
        if (item && sidebar) {
            if (pg == page) lv_obj_add_state(item, LV_STATE_CHECKED);
            else lv_obj_remove_state(item, LV_STATE_CHECKED);
        }
    }
    if (page == NULL) lv_label_set_text(title, lv_label_get_text(keep));
    if (sidebar || page == NULL) lv_obj_remove_flag(list, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(list, LV_OBJ_FLAG_HIDDEN);
    if (!sidebar && page) lv_obj_remove_flag(back, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(back, LV_OBJ_FLAG_HIDDEN);
}

/* ───────────── 메시지 박스 ───────────── */
void higenis_msgbox_setup(lv_obj_t * mbox, bool close_btn, bool btn_hides)
{
    if (close_btn) {
        lv_obj_t * b = lv_msgbox_add_header_button(mbox, LV_SYMBOL_CLOSE);
        lv_obj_add_event_cb(b, hide_grandparent_cb, LV_EVENT_CLICKED, NULL);
    }
    lv_obj_t * foot = lv_msgbox_get_footer(mbox);
    if (foot == NULL) return;
    const uint32_t n = lv_obj_get_child_count(foot);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t * b = lv_obj_get_child(foot, (int32_t)i);
        lv_obj_add_flag(b, LV_OBJ_FLAG_EVENT_BUBBLE);
        if (btn_hides) lv_obj_add_event_cb(b, hide_grandparent_cb, LV_EVENT_CLICKED, NULL);
    }
    lv_obj_add_flag(foot, LV_OBJ_FLAG_EVENT_BUBBLE);
}

/* ───────────── 스팬 ───────────── */
lv_style_t * higenis_span_add(lv_obj_t * group, const char * text)
{
#if HG_LEGACY
    lv_span_t * s = lv_spangroup_new_span(group);
    lv_span_set_text(s, text);
    return &s->style;
#else
    lv_span_t * s = lv_spangroup_add_span(group);
    lv_span_set_text(s, text);
    return lv_span_get_style(s);
#endif
}

void higenis_span_done(lv_obj_t * group)
{
#if HG_LEGACY
    lv_spangroup_refr_mode(group);
#else
    lv_spangroup_refresh(group);
#endif
}

/* ───────────── 스케일 섹션 ───────────── */
static void section_free_cb(lv_event_t * e)
{
    lv_style_t * st = (lv_style_t *)lv_event_get_user_data(e);
    for (int i = 0; i < 3; i++) lv_style_reset(&st[i]);
    lv_free(st);
}

#if LV_USE_OBSERVER
static void hg_needle_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    lv_obj_t * needle = lv_observer_get_target_obj(observer);
    lv_obj_t * scale = lv_obj_get_parent(needle);
    int32_t len = (int32_t)(intptr_t)lv_observer_get_user_data(observer);
    if (len > 0) lv_scale_set_line_needle_value(scale, needle, len, lv_subject_get_int(subject));
    else lv_scale_set_image_needle_value(scale, needle, lv_subject_get_int(subject));
}

void higenis_scale_bind_needle(lv_obj_t * scale, lv_obj_t * needle, int32_t len, lv_subject_t * subject)
{
    LV_UNUSED(scale);
    lv_subject_add_observer_obj(subject, hg_needle_cb, needle, (void *)(intptr_t)len);
}

/* ───────────── 변수 바인딩 ───────────── */
#if LV_USE_FLOAT
/* LVGL의 슬라이더 바인딩과 같게 소수점 아래를 버린다 */
static int32_t hg_int(float f)
{
    return (int32_t)f;
}

static void hg_float_value_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    const int32_t v = hg_int(lv_subject_get_float(subject));
    if (lv_obj_check_type(obj, &lv_arc_class)) lv_arc_set_value(obj, v);
    else lv_bar_set_value(obj, v, LV_ANIM_OFF);
}

static void hg_float_changed_cb(lv_event_t * e)
{
    lv_obj_t * obj = (lv_obj_t *)lv_event_get_target(e);
    lv_subject_t * s = (lv_subject_t *)lv_event_get_user_data(e);
    if (hg_int(lv_subject_get_float(s)) != lv_arc_get_value(obj)) lv_subject_set_float(s, (float)lv_arc_get_value(obj));
}

void higenis_bind_value_float(lv_obj_t * obj, lv_subject_t * subject)
{
    lv_subject_add_observer_obj(subject, hg_float_value_cb, obj, NULL);
    if (lv_obj_check_type(obj, &lv_arc_class)) lv_obj_add_event_cb(obj, hg_float_changed_cb, LV_EVENT_VALUE_CHANGED, subject);
}
#endif

static void hg_set_string(lv_subject_t * s, const char * t)
{
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 5
    lv_subject_copy_string(s, t);
#else
    lv_subject_set_string(s, t);
#endif
}

static void hg_ta_text_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    lv_obj_t * ta = lv_observer_get_target_obj(observer);
    const char * t = lv_subject_get_string(subject);
    if (strcmp(lv_textarea_get_text(ta), t) != 0) lv_textarea_set_text(ta, t);
}

static void hg_ta_changed_cb(lv_event_t * e)
{
    lv_obj_t * ta = (lv_obj_t *)lv_event_get_target(e);
    lv_subject_t * s = (lv_subject_t *)lv_event_get_user_data(e);
    if (strcmp(lv_subject_get_string(s), lv_textarea_get_text(ta)) != 0) hg_set_string(s, lv_textarea_get_text(ta));
}

void higenis_textarea_bind_text(lv_obj_t * ta, lv_subject_t * subject)
{
    lv_subject_add_observer_obj(subject, hg_ta_text_cb, ta, NULL);
    lv_obj_add_event_cb(ta, hg_ta_changed_cb, LV_EVENT_VALUE_CHANGED, subject);
}

typedef struct {
    lv_subject_t * min;
    lv_subject_t * max;
    int32_t lo, hi;   /* 바인딩하지 않은 쪽의 값 */
} hg_range_t;

static void hg_range_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    LV_UNUSED(subject);
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    const hg_range_t * r = (const hg_range_t *)lv_observer_get_user_data(observer);
    const int32_t lo = r->min ? lv_subject_get_int(r->min) : r->lo;
    const int32_t hi = r->max ? lv_subject_get_int(r->max) : r->hi;
    if (lv_obj_check_type(obj, &lv_arc_class)) lv_arc_set_range(obj, lo, hi);
    else if (lv_obj_check_type(obj, &lv_slider_class)) lv_slider_set_range(obj, lo, hi);
    else if (lv_obj_check_type(obj, &lv_spinbox_class)) lv_spinbox_set_range(obj, lo, hi);
    else lv_bar_set_range(obj, lo, hi);
}

static void hg_free_cb(lv_event_t * e)
{
    lv_free(lv_event_get_user_data(e));
}

void higenis_bind_range(lv_obj_t * obj, lv_subject_t * min, lv_subject_t * max)
{
    hg_range_t * r = (hg_range_t *)lv_malloc(sizeof(hg_range_t));
    if (r == NULL) return;
    r->min = min;
    r->max = max;
    if (lv_obj_check_type(obj, &lv_arc_class)) { r->lo = lv_arc_get_min_value(obj); r->hi = lv_arc_get_max_value(obj); }
    else if (lv_obj_check_type(obj, &lv_slider_class)) { r->lo = lv_slider_get_min_value(obj); r->hi = lv_slider_get_max_value(obj); }
    else if (lv_obj_check_type(obj, &lv_spinbox_class)) { r->lo = INT32_MIN / 2; r->hi = INT32_MAX / 2; }
    else { r->lo = lv_bar_get_min_value(obj); r->hi = lv_bar_get_max_value(obj); }
    lv_obj_add_event_cb(obj, hg_free_cb, LV_EVENT_DELETE, r);
    if (min) lv_subject_add_observer_obj(min, hg_range_cb, obj, r);
    if (max) lv_subject_add_observer_obj(max, hg_range_cb, obj, r);
}

static void hg_options_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    if (lv_obj_check_type(obj, &lv_roller_class)) lv_roller_set_options(obj, lv_subject_get_string(subject), LV_ROLLER_MODE_NORMAL);
    else lv_dropdown_set_options(obj, lv_subject_get_string(subject));
}

void higenis_bind_options(lv_obj_t * obj, lv_subject_t * subject)
{
    lv_subject_add_observer_obj(subject, hg_options_cb, obj, NULL);
}

static void hg_color_cb(lv_observer_t * observer, lv_subject_t * subject)
{
    lv_obj_t * obj = lv_observer_get_target_obj(observer);
    const uint32_t ps = (uint32_t)(uintptr_t)lv_observer_get_user_data(observer);   /* 속성 << 24 | 선택자 */
    lv_style_value_t v;
    v.color = lv_subject_get_color(subject);
    lv_obj_set_local_style_prop(obj, (lv_style_prop_t)(ps >> 24), v, (lv_style_selector_t)(ps & 0xFFFFFF));
}

void higenis_bind_style_color(lv_obj_t * obj, lv_subject_t * subject, lv_style_prop_t prop, lv_style_selector_t selector)
{
    lv_subject_add_observer_obj(subject, hg_color_cb, obj, (void *)(uintptr_t)(((uint32_t)prop << 24) | (selector & 0xFFFFFF)));
}
#endif

void higenis_scale_section(lv_obj_t * scale, int32_t min, int32_t max, uint32_t rgb)
{
    lv_style_t * st = (lv_style_t *)lv_malloc(sizeof(lv_style_t) * 3);   /* 바탕선, 굵은 눈금·숫자, 가는 눈금 */
    if (st == NULL) return;
    const lv_color_t c = lv_color_hex(rgb);
    for (int i = 0; i < 3; i++) {
        lv_style_init(&st[i]);
        lv_style_set_line_color(&st[i], c);
        lv_style_set_arc_color(&st[i], c);
    }
    lv_style_set_text_color(&st[1], c);
    lv_style_set_line_width(&st[0], 4);
    lv_style_set_arc_width(&st[0], 4);
    lv_scale_section_t * sec = lv_scale_add_section(scale);
    lv_scale_section_set_range(sec, min, max);
    lv_scale_section_set_style(sec, LV_PART_MAIN, &st[0]);
    lv_scale_section_set_style(sec, LV_PART_INDICATOR, &st[1]);
    lv_scale_section_set_style(sec, LV_PART_ITEMS, &st[2]);
    lv_obj_add_event_cb(scale, section_free_cb, LV_EVENT_DELETE, st);
}

/* ───────────── 달력 ───────────── */
void higenis_calendar_setup(lv_obj_t * cal, int header, uint32_t year, uint32_t month, uint32_t day)
{
#if HG_LEGACY
    if (header == 1) lv_calendar_header_arrow_create(cal);
    if (header == 2) lv_calendar_header_dropdown_create(cal);
    lv_calendar_set_today_date(cal, year, month, day);
    lv_calendar_set_showed_date(cal, year, month);
#else
    if (header == 1) lv_calendar_add_header_arrow(cal);
    if (header == 2) lv_calendar_add_header_dropdown(cal);
    lv_calendar_set_today_date(cal, year, month, day);
    lv_calendar_set_month_shown(cal, year, month);
#endif
}

void higenis_calendar_korean(lv_obj_t * cal)
{
    static const char * names[7] = {"일", "월", "화", "수", "목", "금", "토"};
    lv_calendar_set_day_names(cal, names);
}

/* ───────────── 트랜지션 ───────────── */
const lv_style_transition_dsc_t * higenis_transition_dsc(uint32_t ms)
{
    static const lv_style_prop_t props[] = {LV_STYLE_BG_COLOR, LV_STYLE_BG_OPA, LV_STYLE_BORDER_COLOR, LV_STYLE_BORDER_WIDTH, LV_STYLE_TEXT_COLOR,
                                            LV_STYLE_OUTLINE_WIDTH, LV_STYLE_OUTLINE_OPA, LV_STYLE_SHADOW_WIDTH, LV_STYLE_SHADOW_OPA,
                                            LV_STYLE_OPA, LV_STYLE_IMAGE_RECOLOR_OPA, LV_STYLE_TRANSFORM_WIDTH, LV_STYLE_TRANSFORM_HEIGHT,
                                            LV_STYLE_TRANSLATE_X, LV_STYLE_TRANSLATE_Y, LV_STYLE_TRANSFORM_SCALE_X, LV_STYLE_TRANSFORM_SCALE_Y,
                                            LV_STYLE_TRANSFORM_ROTATION, LV_STYLE_PROP_INV};
    static struct { uint32_t ms; lv_style_transition_dsc_t dsc; } cache[8];
    static int n = 0;
    for (int i = 0; i < n; i++) if (cache[i].ms == ms) return &cache[i].dsc;
    const int k = n < 8 ? n++ : 7;   /* 시간이 여덟 가지를 넘으면 마지막 칸을 다시 쓴다 */
    cache[k].ms = ms;
    lv_style_transition_dsc_init(&cache[k].dsc, props, lv_anim_path_ease_out, ms, 0, NULL);
    return &cache[k].dsc;
}
