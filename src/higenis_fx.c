/* Higenis Studio for LVGL — 글자 꾸밈(그림자·외곽선·번짐)과 움직임. 이 파일은 자유롭게 고쳐 써도 됩니다. */
#include "higenis_fx.h"
#include <string.h>

typedef struct {
    int kind, size, dx, dy;
    lv_color_t color;
    lv_opa_t opa;
} fx_t;

/* 원 둘레 16방향 (×64) */
static const int8_t ring[16][2] = {{64, 0}, {59, 24}, {45, 45}, {24, 59}, {0, 64}, {-24, 59}, {-45, 45}, {-59, 24},
    {-64, 0}, {-59, -24}, {-45, -45}, {-24, -59}, {0, -64}, {24, -59}, {45, -45}, {59, -24}};

static int round64(int v) { return v >= 0 ? (v + 32) / 64 : -((-v + 32) / 64); }

static void draw_at(lv_layer_t * layer, lv_draw_label_dsc_t * d, const lv_area_t * a, int x, int y)
{
    lv_area_t m = *a;
    m.x1 += x; m.x2 += x;
    m.y1 += y; m.y2 += y;
    lv_draw_label(layer, d, &m);
}

static void draw_fx(lv_obj_t * obj, lv_layer_t * layer, const fx_t * fx, bool text_too)
{
    lv_draw_label_dsc_t d;
    lv_area_t a;
    lv_draw_label_dsc_init(&d);
    d.base.layer = layer;
    lv_obj_init_draw_label_dsc(obj, LV_PART_MAIN, &d);
    d.text = lv_label_get_text(obj);
    lv_obj_get_content_coords(obj, &a);
    /* 자르기 라벨은 줄을 바꾸지 않고 제 칸 안에서만 그린다 */
    const lv_area_t clip_ori = layer->_clip_area;
    if (lv_label_get_long_mode(obj) == LV_LABEL_LONG_CLIP) {
        layer->_clip_area.x1 = LV_MAX(clip_ori.x1, a.x1);
        layer->_clip_area.y1 = LV_MAX(clip_ori.y1, a.y1);
        layer->_clip_area.x2 = LV_MIN(clip_ori.x2, a.x2);
        layer->_clip_area.y2 = LV_MIN(clip_ori.y2, a.y2);
        if (layer->_clip_area.x1 > layer->_clip_area.x2 || layer->_clip_area.y1 > layer->_clip_area.y2) {
            layer->_clip_area = clip_ori;
            return;
        }
        if (d.align != LV_TEXT_ALIGN_CENTER && d.align != LV_TEXT_ALIGN_RIGHT) a.x2 = a.x1 + 8000;
    }
    const lv_color_t color = d.color;
    const lv_opa_t opa = d.opa;
    d.color = fx->color;
    d.opa = (lv_opa_t)((int)fx->opa * opa / 255);
    if (fx->kind == 1) {
        draw_at(layer, &d, &a, fx->dx, fx->dy);
    }
    else if (fx->kind == 2) {
        const int step = fx->size <= 1 ? 2 : 1;   /* 얇으면 8방향이면 충분하다 */
        for (int r = fx->size; r > 0; r -= 2)
            for (int i = 0; i < 16; i += step) {
                int x = round64(ring[i][0] * r), y = round64(ring[i][1] * r);
                if (fx->size <= 1) { x = ring[i][0] > 20 ? 1 : ring[i][0] < -20 ? -1 : 0; y = ring[i][1] > 20 ? 1 : ring[i][1] < -20 ? -1 : 0; }
                draw_at(layer, &d, &a, x, y);
            }
    }
    else {
        /* 세 겹의 고리를 옅게 겹쳐 부드럽게 번지게 한다 */
        const int o = d.opa;
        for (int k = 3; k > 0; k--) {
            const int r64 = fx->size * 64 * k / 3;
            d.opa = (lv_opa_t)(o / (6 + k * 4) + 1);
            for (int i = 0; i < 16; i++) draw_at(layer, &d, &a, fx->dx + round64(ring[i][0] * r64 / 64), fx->dy + round64(ring[i][1] * r64 / 64));
        }
    }
    if (text_too) {
        d.color = color;
        d.opa = opa;
        draw_at(layer, &d, &a, 0, 0);
    }
    layer->_clip_area = clip_ori;
}

static void fx_event(lv_event_t * e)
{
    fx_t * fx = (fx_t *)lv_event_get_user_data(e);
    lv_obj_t * obj = (lv_obj_t *)lv_event_get_current_target(e);
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_DELETE) {
        lv_free(fx);
        return;
    }
    if (code == LV_EVENT_REFR_EXT_DRAW_SIZE) {
        const int d = LV_MAX(LV_ABS(fx->dx), LV_ABS(fx->dy));
        lv_event_set_ext_draw_size(e, (fx->kind == 1 ? 0 : fx->size) + (fx->kind == 2 ? 0 : d) + 1);
        return;
    }
    /* 바탕이 없으면 글자보다 먼저, 있으면 바탕이 그려진 뒤에 그리고 글자를 다시 얹는다 */
    const bool plate = lv_obj_get_style_bg_opa(obj, LV_PART_MAIN) > LV_OPA_MIN;
    if (code == LV_EVENT_DRAW_MAIN_BEGIN && !plate) draw_fx(obj, lv_event_get_layer(e), fx, false);
    if (code == LV_EVENT_DRAW_MAIN && plate) draw_fx(obj, lv_event_get_layer(e), fx, true);
}

void higenis_fx(lv_obj_t * label, int kind, int size, int dx, int dy, uint32_t rgb, int opa)
{
    fx_t * fx = (fx_t *)lv_malloc(sizeof(fx_t));
    if (fx == NULL) return;
    fx->kind = kind;
    fx->size = size;
    fx->dx = dx;
    fx->dy = dy;
    fx->color = lv_color_hex(rgb);
    fx->opa = (lv_opa_t)opa;
    lv_obj_add_event_cb(label, fx_event, LV_EVENT_DRAW_MAIN_BEGIN, fx);
    lv_obj_add_event_cb(label, fx_event, LV_EVENT_DRAW_MAIN, fx);
    lv_obj_add_event_cb(label, fx_event, LV_EVENT_REFR_EXT_DRAW_SIZE, fx);
    lv_obj_add_event_cb(label, fx_event, LV_EVENT_DELETE, fx);
    lv_obj_refresh_ext_draw_size(label);
}

/* ───────────────────────── 움직임 ───────────────────────── */

/* 위젯 하나에 건 움직임들. 숨었다가 다시 보일 때(higenis_show) 처음부터 다시 하려고 기억해 둔다.
 * lv_anim의 var는 이 목록이다. 그래서 이 위젯의 움직임만 골라 지울 수 있고, 위젯 자체에 걸린 LVGL 애니메이션(스피너 등)은 건드리지 않는다. */
typedef struct {
    int kind, ease, dir, amount, repeat;
    uint32_t delay, dur;
} mo_spec_t;

typedef struct {
    lv_obj_t * obj;
    mo_spec_t * specs;
    uint32_t count;
    lv_opa_t base_opa;      /* 움직이기 전의 모습 */
    int32_t base_tx, base_ty, base_sx, base_sy, base_rot;
    char * text;            /* 글자 치기: 전체 글 */
    uint32_t chars;         /* 글자 수(UTF-8) */
} mo_list_t;

typedef struct {
    mo_list_t * list;
    int kind, dir, amount;
    bool hid;               /* 펼치기: 너무 얇아 잠시 감췄다 */
} motion_t;

#define MO_FULL 1024        /* 진행 정도: 0 → 1024 */
#define MO_MIN_SCALE 16     /* 이보다 작게(256 = 100 %) 줄이지 않는다. 아주 작은 배율은 변환 그리기에 무리가 된다 */

static void mo_exec(lv_anim_t * a, int32_t v);

static lv_opa_t mo_opa(const motion_t * m, int32_t v)
{
    if (v < 0) v = 0;
    if (v > MO_FULL) v = MO_FULL;
    return (lv_opa_t)((int32_t)m->list->base_opa * v / MO_FULL);
}

static void mo_translate(lv_obj_t * obj, int dir, int32_t d)
{
    if (dir == HIGENIS_DIR_LEFT || dir == HIGENIS_DIR_RIGHT) lv_obj_set_style_translate_x(obj, dir == HIGENIS_DIR_LEFT ? -d : d, 0);
    else lv_obj_set_style_translate_y(obj, dir == HIGENIS_DIR_UP ? -d : d, 0);
}

static void mo_scale(lv_obj_t * obj, int32_t pct1024)
{
    /* 256 = 100 %. 이만큼 작으면 거의 투명하다(커지기·작아지기는 함께 흐려진다) */
    int32_t s = 256 * pct1024 / (100 * MO_FULL);
    if (s < MO_MIN_SCALE) s = MO_MIN_SCALE;
    lv_obj_set_style_transform_scale_x(obj, s, 0);
    lv_obj_set_style_transform_scale_y(obj, s, 0);
}

/* UTF-8 앞에서 n글자의 바이트 수 */
static uint32_t mo_bytes(const char * t, uint32_t n)
{
    uint32_t i = 0;
    while (t[i] && n) {
        i++;
        while ((t[i] & 0xC0) == 0x80) i++;
        n--;
    }
    return i;
}

static void mo_exec(lv_anim_t * a, int32_t v)
{
    motion_t * m = (motion_t *)lv_anim_get_user_data(a);
    mo_list_t * l = m->list;
    lv_obj_t * obj = l->obj;
    switch (m->kind) {
    case HIGENIS_MO_FADE_IN: lv_obj_set_style_opa(obj, mo_opa(m, v), 0); break;
    case HIGENIS_MO_FADE_OUT: lv_obj_set_style_opa(obj, mo_opa(m, MO_FULL - v), 0); break;
    case HIGENIS_MO_SLIDE_IN:
        mo_translate(obj, m->dir, m->amount * (MO_FULL - v) / MO_FULL);
        lv_obj_set_style_opa(obj, mo_opa(m, v * 2), 0);   /* 앞쪽 절반에 또렷해진다 */
        break;
    case HIGENIS_MO_SLIDE_OUT:
        mo_translate(obj, m->dir, m->amount * v / MO_FULL);
        lv_obj_set_style_opa(obj, mo_opa(m, (MO_FULL - v) * 2), 0);
        break;
    case HIGENIS_MO_GROW:
        mo_scale(obj, m->amount * MO_FULL + (100 - m->amount) * v);
        lv_obj_set_style_opa(obj, mo_opa(m, v * 3), 0);
        break;
    case HIGENIS_MO_SHRINK:
        mo_scale(obj, 100 * MO_FULL - (100 - m->amount) * v);
        lv_obj_set_style_opa(obj, mo_opa(m, MO_FULL - v), 0);
        break;
    case HIGENIS_MO_WIPE: {
        int32_t s = 256 * v / MO_FULL;
        /* 아직 너무 얇으면 줄이지 말고 감춘다 */
        if (s < MO_MIN_SCALE) {
            s = MO_MIN_SCALE;
            if (!m->hid) { lv_obj_set_style_opa(obj, LV_OPA_TRANSP, 0); m->hid = true; }
        }
        else if (m->hid) { lv_obj_set_style_opa(obj, l->base_opa, 0); m->hid = false; }
        if (m->dir == HIGENIS_DIR_LEFT || m->dir == HIGENIS_DIR_RIGHT) lv_obj_set_style_transform_scale_x(obj, s, 0);
        else lv_obj_set_style_transform_scale_y(obj, s, 0);
        break;
    }
    case HIGENIS_MO_TYPE: {
        if (l->text == NULL) break;
        int32_t n = (int32_t)l->chars * v / MO_FULL;
        if (n < 0) n = 0;
        if (n > (int32_t)l->chars) n = (int32_t)l->chars;
        const uint32_t len = mo_bytes(l->text, (uint32_t)n);
        const char keep = l->text[len];
        l->text[len] = 0;
        if (strcmp(lv_label_get_text(obj), l->text) != 0) lv_label_set_text(obj, l->text);
        l->text[len] = keep;
        break;
    }
    case HIGENIS_MO_PULSE: mo_scale(obj, 100 * MO_FULL + m->amount * v); break;
    case HIGENIS_MO_BLINK: lv_obj_set_style_opa(obj, (v < MO_FULL / 2 || v >= MO_FULL) ? l->base_opa : LV_OPA_TRANSP, 0); break;
    case HIGENIS_MO_SPIN: lv_obj_set_style_transform_rotation(obj, (int32_t)m->amount * 10 * v / MO_FULL, 0); break;
    default: break;
    }
}

static void mo_deleted(lv_anim_t * a)
{
    motion_t * m = (motion_t *)lv_anim_get_user_data(a);
    if (m) lv_free(m);
}

/* 위젯이 지워지면 움직임도 멈추고 목록을 버린다 */
static void mo_obj_deleted(lv_event_t * e)
{
    mo_list_t * l = (mo_list_t *)lv_event_get_user_data(e);
    lv_anim_delete(l, NULL);
    if (l->specs) lv_free(l->specs);
    if (l->text) lv_free(l->text);
    lv_free(l);
}

static mo_list_t * mo_list_of(lv_obj_t * obj)
{
    const uint32_t n = lv_obj_get_event_count(obj);
    for (uint32_t i = 0; i < n; i++) {
        lv_event_dsc_t * d = lv_obj_get_event_dsc(obj, i);
        if (d && lv_event_dsc_get_cb(d) == mo_obj_deleted) return (mo_list_t *)lv_event_dsc_get_user_data(d);
    }
    return NULL;
}

/* obj나 그 부모 가운데 숨은 것이 있는가 */
static bool mo_hidden(lv_obj_t * obj)
{
    for (; obj; obj = lv_obj_get_parent(obj))
        if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return true;
    return false;
}

static void mo_start(mo_list_t * l, const mo_spec_t * s)
{
    lv_obj_t * obj = l->obj;
    motion_t * m = (motion_t *)lv_malloc(sizeof(motion_t));
    if (m == NULL) return;
    lv_memzero(m, sizeof(motion_t));
    m->list = l;
    m->kind = s->kind;
    m->dir = s->dir;
    m->amount = s->amount;
    /* 크기와 회전은 가운데를, 펼치기는 시작하는 쪽을 축으로 */
    if (s->kind == HIGENIS_MO_GROW || s->kind == HIGENIS_MO_SHRINK || s->kind == HIGENIS_MO_PULSE || s->kind == HIGENIS_MO_SPIN) {
        lv_obj_set_style_transform_pivot_x(obj, lv_pct(50), 0);
        lv_obj_set_style_transform_pivot_y(obj, lv_pct(50), 0);
    }
    if (s->kind == HIGENIS_MO_WIPE) {
        lv_obj_set_style_transform_pivot_x(obj, s->dir == HIGENIS_DIR_RIGHT ? lv_pct(100) : 0, 0);
        lv_obj_set_style_transform_pivot_y(obj, s->dir == HIGENIS_DIR_DOWN ? lv_pct(100) : 0, 0);
    }

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, l);
    lv_anim_set_custom_exec_cb(&a, mo_exec);
    lv_anim_set_user_data(&a, m);
    lv_anim_set_deleted_cb(&a, mo_deleted);
    lv_anim_set_values(&a, 0, MO_FULL);
    lv_anim_set_duration(&a, s->dur ? s->dur : 1);
    lv_anim_set_delay(&a, s->delay);
    switch (s->ease) {
    case HIGENIS_EASE_OUT: lv_anim_set_path_cb(&a, lv_anim_path_ease_out); break;
    case HIGENIS_EASE_IN_OUT: lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out); break;
    case HIGENIS_EASE_OVERSHOOT: lv_anim_set_path_cb(&a, lv_anim_path_overshoot); break;
    case HIGENIS_EASE_BOUNCE: lv_anim_set_path_cb(&a, lv_anim_path_bounce); break;
    default: lv_anim_set_path_cb(&a, lv_anim_path_linear); break;
    }
    /* 들어오는 움직임만 기다리는 동안 첫 모습(숨김)을 미리 보인다 */
    const bool enter = s->kind <= HIGENIS_MO_TYPE;
    lv_anim_set_early_apply(&a, enter);
    if (s->repeat) {
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        if (s->kind != HIGENIS_MO_SPIN && s->kind != HIGENIS_MO_BLINK) {
#if LVGL_VERSION_MAJOR > 9 || (LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR >= 3)
            lv_anim_set_reverse_duration(&a, s->dur);
#elif LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR == 2
            lv_anim_set_playback_duration(&a, s->dur);
#else
            lv_anim_set_playback_time(&a, s->dur);
#endif
        }
    }
    else if (s->kind == HIGENIS_MO_PULSE) {
        /* 한 번이면 부풀었다가 돌아온다 */
#if LVGL_VERSION_MAJOR > 9 || (LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR >= 3)
        lv_anim_set_reverse_duration(&a, s->dur);
#elif LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR == 2
        lv_anim_set_playback_duration(&a, s->dur);
#else
        lv_anim_set_playback_time(&a, s->dur);
#endif
    }
    lv_anim_start(&a);
}

void higenis_motion(lv_obj_t * obj, int kind, uint32_t delay, uint32_t dur, int ease, int dir, int amount, int repeat)
{
    if (obj == NULL) return;
    if (kind == HIGENIS_MO_TYPE && !lv_obj_check_type(obj, &lv_label_class)) return;
    mo_list_t * l = mo_list_of(obj);
    if (l == NULL) {   /* 처음 거는 움직임: 움직이기 전의 모습을 기억한다 */
        l = (mo_list_t *)lv_malloc(sizeof(mo_list_t));
        if (l == NULL) return;
        lv_memzero(l, sizeof(mo_list_t));
        l->obj = obj;
        l->base_opa = lv_obj_get_style_opa(obj, LV_PART_MAIN);
        l->base_tx = lv_obj_get_style_translate_x(obj, LV_PART_MAIN);
        l->base_ty = lv_obj_get_style_translate_y(obj, LV_PART_MAIN);
        l->base_sx = lv_obj_get_style_transform_scale_x(obj, LV_PART_MAIN);
        l->base_sy = lv_obj_get_style_transform_scale_y(obj, LV_PART_MAIN);
        l->base_rot = lv_obj_get_style_transform_rotation(obj, LV_PART_MAIN);
        lv_obj_add_event_cb(obj, mo_obj_deleted, LV_EVENT_DELETE, l);
    }
    if (kind == HIGENIS_MO_TYPE && l->text == NULL) {
        const char * t = lv_label_get_text(obj);
        const uint32_t len = (uint32_t)lv_strlen(t);
        l->text = (char *)lv_malloc(len + 1);
        if (l->text == NULL) return;
        lv_memcpy(l->text, t, len + 1);
        for (uint32_t i = 0; i < len; i++) if ((t[i] & 0xC0) != 0x80) l->chars++;
    }
    mo_spec_t * specs = (mo_spec_t *)lv_realloc(l->specs, sizeof(mo_spec_t) * (l->count + 1));
    if (specs == NULL) return;
    l->specs = specs;
    mo_spec_t * s = &specs[l->count++];
    s->kind = kind;
    s->delay = delay;
    s->dur = dur;
    s->ease = ease;
    s->dir = dir;
    s->amount = amount;
    s->repeat = repeat;
    /* 숨어 있으면 보일 때(higenis_show) 시작한다 */
    if (!mo_hidden(obj)) mo_start(l, s);
}

/* 하던 움직임을 지우고 움직이기 전 모습으로 돌린 뒤 처음부터 */
static void mo_replay(mo_list_t * l)
{
    lv_obj_t * obj = l->obj;
    lv_anim_delete(l, NULL);
    bool opa = false, move = false, scale = false, rot = false;
    for (uint32_t i = 0; i < l->count; i++) {
        const int k = l->specs[i].kind;
        if (k != HIGENIS_MO_TYPE && k != HIGENIS_MO_PULSE && k != HIGENIS_MO_SPIN) opa = true;
        if (k == HIGENIS_MO_SLIDE_IN || k == HIGENIS_MO_SLIDE_OUT) move = true;
        if (k == HIGENIS_MO_GROW || k == HIGENIS_MO_SHRINK || k == HIGENIS_MO_PULSE || k == HIGENIS_MO_WIPE) scale = true;
        if (k == HIGENIS_MO_SPIN) rot = true;
    }
    if (opa) lv_obj_set_style_opa(obj, l->base_opa, 0);
    if (move) {
        lv_obj_set_style_translate_x(obj, l->base_tx, 0);
        lv_obj_set_style_translate_y(obj, l->base_ty, 0);
    }
    if (scale) {
        lv_obj_set_style_transform_scale_x(obj, l->base_sx, 0);
        lv_obj_set_style_transform_scale_y(obj, l->base_sy, 0);
    }
    if (rot) lv_obj_set_style_transform_rotation(obj, l->base_rot, 0);
    if (l->text && strcmp(lv_label_get_text(obj), l->text) != 0) lv_label_set_text(obj, l->text);
    for (uint32_t i = 0; i < l->count; i++) mo_start(l, &l->specs[i]);
}

static void mo_replay_tree(lv_obj_t * obj)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return;   /* 숨은 가지는 그것이 보일 때 */
    mo_list_t * l = mo_list_of(obj);
    if (l) mo_replay(l);
    const uint32_t n = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < n; i++) mo_replay_tree(lv_obj_get_child(obj, (int32_t)i));
}

void higenis_show(lv_obj_t * obj)
{
    if (obj == NULL || !lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return;
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    if (!mo_hidden(obj)) mo_replay_tree(obj);
}

void higenis_motion_stop(lv_obj_t * obj)
{
    mo_list_t * l = obj ? mo_list_of(obj) : NULL;
    if (l) lv_anim_delete(l, NULL);
}

/* 다음 화면으로 넘어가기 */
typedef struct {
    lv_obj_t * scr;
    lv_timer_t * timer;
    void (*go)(void);
} after_t;

static void after_scr_deleted(lv_event_t * e)
{
    after_t * a = (after_t *)lv_event_get_user_data(e);
    lv_timer_delete(a->timer);
    lv_free(a);
}

static void after_fire(lv_timer_t * t)
{
    after_t * a = (after_t *)lv_timer_get_user_data(t);
    void (*go)(void) = a->go;
    lv_obj_remove_event_cb_with_user_data(a->scr, after_scr_deleted, a);
    lv_timer_delete(t);
    lv_free(a);
    go();   /* 보통 이 화면을 지우고 다음 화면을 띄운다 */
}

void higenis_after(lv_obj_t * scr, uint32_t ms, void (*go)(void))
{
    if (scr == NULL || go == NULL) return;
    after_t * a = (after_t *)lv_malloc(sizeof(after_t));
    if (a == NULL) return;
    a->scr = scr;
    a->go = go;
    a->timer = lv_timer_create(after_fire, ms ? ms : 1, a);
    lv_obj_add_event_cb(scr, after_scr_deleted, LV_EVENT_DELETE, a);
}

/* ───────── 속성 설정·속성 애니메이션 ───────── */
static void prop_x(void * o, int32_t v) { lv_obj_set_x((lv_obj_t *)o, v); }
static void prop_y(void * o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, v); }
static void prop_w(void * o, int32_t v) { lv_obj_set_width((lv_obj_t *)o, v); }
static void prop_h(void * o, int32_t v) { lv_obj_set_height((lv_obj_t *)o, v); }
static void prop_opa(void * o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, (lv_opa_t)LV_CLAMP(0, v, 255), 0); }
static void prop_rot(void * o, int32_t v) { lv_image_set_rotation((lv_obj_t *)o, v); }
static void prop_scale(void * o, int32_t v) { lv_image_set_scale((lv_obj_t *)o, (uint32_t)LV_MAX(v, 1)); }

static lv_anim_exec_xcb_t prop_exec(int prop)
{
    switch (prop) {
    case HIGENIS_PROP_X: return prop_x;
    case HIGENIS_PROP_Y: return prop_y;
    case HIGENIS_PROP_WIDTH: return prop_w;
    case HIGENIS_PROP_HEIGHT: return prop_h;
    case HIGENIS_PROP_OPA: return prop_opa;
    case HIGENIS_PROP_ROTATION: return prop_rot;
    case HIGENIS_PROP_SCALE: return prop_scale;
    default: return NULL;
    }
}

static bool prop_is_image(lv_obj_t * obj)
{
    return lv_obj_has_class(obj, &lv_image_class);   /* 애니메이션 이미지도 */
}

int32_t higenis_prop_get(lv_obj_t * obj, int prop)
{
    if (obj == NULL) return 0;
    switch (prop) {
    case HIGENIS_PROP_X: return lv_obj_get_x_aligned(obj);
    case HIGENIS_PROP_Y: return lv_obj_get_y_aligned(obj);
    case HIGENIS_PROP_WIDTH: return lv_obj_get_width(obj);
    case HIGENIS_PROP_HEIGHT: return lv_obj_get_height(obj);
    case HIGENIS_PROP_OPA: return lv_obj_get_style_opa(obj, LV_PART_MAIN);
    case HIGENIS_PROP_ROTATION: return prop_is_image(obj) ? lv_image_get_rotation(obj) : 0;
    case HIGENIS_PROP_SCALE: return prop_is_image(obj) ? (int32_t)lv_image_get_scale(obj) : 256;
    default: return 0;
    }
}

void higenis_prop_set(lv_obj_t * obj, int prop, int32_t v)
{
    lv_anim_exec_xcb_t f = prop_exec(prop);
    if (obj == NULL || f == NULL) return;
    if ((prop == HIGENIS_PROP_ROTATION || prop == HIGENIS_PROP_SCALE) && !prop_is_image(obj)) return;
    f(obj, v);
}

void higenis_prop_anim(lv_obj_t * obj, int prop, int32_t to, uint32_t time, int ease)
{
    lv_anim_exec_xcb_t f = prop_exec(prop);
    if (obj == NULL || f == NULL) return;
    if ((prop == HIGENIS_PROP_ROTATION || prop == HIGENIS_PROP_SCALE) && !prop_is_image(obj)) return;
    const int32_t from = higenis_prop_get(obj, prop);
    lv_anim_delete(obj, f);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_exec_cb(&a, f);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, time ? time : 1);
    switch (ease) {
    case HIGENIS_EASE_OUT: lv_anim_set_path_cb(&a, lv_anim_path_ease_out); break;
    case HIGENIS_EASE_IN_OUT: lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out); break;
    case HIGENIS_EASE_OVERSHOOT: lv_anim_set_path_cb(&a, lv_anim_path_overshoot); break;
    case HIGENIS_EASE_BOUNCE: lv_anim_set_path_cb(&a, lv_anim_path_bounce); break;
    default: lv_anim_set_path_cb(&a, lv_anim_path_linear); break;
    }
    lv_anim_start(&a);
}

/* ───────── 화면 스택 ───────── */
#define HIGENIS_SCREEN_STACK 16
static higenis_screen_fn_t screen_stack[HIGENIS_SCREEN_STACK];
static int screen_depth = 0;

void higenis_screen_push(higenis_screen_fn_t from)
{
    if (from == NULL) return;
    if (screen_depth == HIGENIS_SCREEN_STACK) {   /* 가득 차면 가장 오래된 것을 버린다 */
        for (int i = 1; i < HIGENIS_SCREEN_STACK; i++) screen_stack[i - 1] = screen_stack[i];
        screen_depth--;
    }
    screen_stack[screen_depth++] = from;
}

higenis_screen_fn_t higenis_screen_pop(void)
{
    return screen_depth > 0 ? screen_stack[--screen_depth] : NULL;
}
