/* 로직 플로우 실행. 설명은 higenis_logic.h */
#include "higenis_logic.h"

#define HIGENIS_LOGIC_DEPTH 64      /* 연결선이 돌아 들어와도 끝없이 돌지 않게 */
#define HIGENIS_LOGIC_LOOP_MAX 10000

/* 기다리는 지연과 타이머 트리거. 화면이 지워지면 함께 멈춘다 */
typedef struct pend_t {
    struct pend_t * next;
    higenis_logic_t * flow;
    lv_obj_t * scr;
    lv_timer_t * timer;
    uint16_t node;
    uint8_t trigger;           /* 1: 타이머 트리거, 0: 지연 */
    uint8_t repeat;
} pend_t;

static pend_t * pends = NULL;

static void run_out(higenis_logic_t * f, uint16_t idx, int32_t out, lv_event_t * e, int depth);

static void pend_remove(pend_t * p)
{
    for (pend_t ** pp = &pends; *pp; pp = &(*pp)->next)
        if (*pp == p) { *pp = p->next; break; }
    lv_timer_delete(p->timer);
    lv_free(p);
}

static void pend_fire(lv_timer_t * t)
{
    pend_t * p = (pend_t *)lv_timer_get_user_data(t);
    higenis_logic_t * f = p->flow;
    const uint16_t node = p->node;
    if (p->trigger && p->repeat) {   /* 계속: 타이머는 그대로(실행 중에 화면이 지워지면 함께 지워진다) */
        higenis_logic_start(f, node, NULL);
        return;
    }
    const uint8_t trigger = p->trigger;
    pend_remove(p);
    if (trigger) higenis_logic_start(f, node, NULL);
    else run_out(f, node, 0, NULL, 0);
}

static void pend_add(higenis_logic_t * f, uint16_t node, uint32_t ms, uint8_t trigger, uint8_t repeat)
{
    pend_t * p = (pend_t *)lv_malloc(sizeof(pend_t));
    if (p == NULL) return;
    p->flow = f;
    p->scr = f->scr;
    p->node = node;
    p->trigger = trigger;
    p->repeat = repeat;
    p->timer = lv_timer_create(pend_fire, ms ? ms : 1, p);
    p->next = pends;
    pends = p;
}

void higenis_logic_detach(lv_obj_t * scr)
{
    for (pend_t ** pp = &pends; *pp;) {
        pend_t * p = *pp;
        if (p->scr == scr) {
            *pp = p->next;
            lv_timer_delete(p->timer);
            lv_free(p);
        }
        else pp = &p->next;
    }
}

static void scr_deleted(lv_event_t * e)
{
    higenis_logic_detach((lv_obj_t *)lv_event_get_target(e));
}

static void run_node(higenis_logic_t * f, uint16_t idx, lv_event_t * e, int depth)
{
    if (idx >= f->count || depth > HIGENIS_LOGIC_DEPTH) return;
    const higenis_logic_node_t * n = &f->nodes[idx];
    switch (n->kind) {
    case HIGENIS_LN_DO: {
        const int32_t o = n->fn ? n->fn(n, e) : 0;
        if (o >= 0) run_out(f, idx, o, e, depth + 1);
        break;
    }
    case HIGENIS_LN_DELAY:
        if (n->fn && n->fn(n, e) < 0) break;
        pend_add(f, idx, (uint32_t)LV_MAX(n->n, 0), 0, 0);
        break;
    case HIGENIS_LN_LOOP: {
        const int32_t cnt = n->fn ? n->fn(n, e) : n->n;
        for (int32_t i = 0; i < cnt && i < HIGENIS_LOGIC_LOOP_MAX; i++) {
#if LV_USE_OBSERVER
            if (n->subj) lv_subject_set_int((lv_subject_t *)n->subj, i);
#endif
            run_out(f, idx, 0, e, depth + 1);
        }
        run_out(f, idx, 1, e, depth + 1);
        break;
    }
    case HIGENIS_LN_COUNTER: {
        if (n->fn && n->fn(n, e) < 0) break;
        int32_t * c = &f->state[idx];
        if (++*c <= n->n) run_out(f, idx, 0, e, depth + 1);
        else {
            *c = 0;
            run_out(f, idx, 1, e, depth + 1);
        }
        break;
    }
    default:   /* 트리거로 이어 들어온 것: 그대로 지나간다 */
        run_out(f, idx, 0, e, depth + 1);
        break;
    }
}

static void run_out(higenis_logic_t * f, uint16_t idx, int32_t out, lv_event_t * e, int depth)
{
    const higenis_logic_node_t * n = &f->nodes[idx];
    for (uint16_t k = 0; k < n->links; k++) {
        const higenis_logic_link_t * l = &f->links[n->link + k];
        if (l->out == out) run_node(f, l->to, e, depth);
    }
}

void higenis_logic_start(higenis_logic_t * flow, uint16_t node, lv_event_t * e)
{
    if (flow == NULL || node >= flow->count) return;
    const higenis_logic_node_t * n = &flow->nodes[node];
    if (n->fn && n->fn(n, e) < 0) return;
    run_out(flow, node, 0, e, 0);
}

void higenis_logic_attach(higenis_logic_t * flow, lv_obj_t * scr)
{
    if (flow == NULL || scr == NULL) return;
    flow->scr = scr;
    lv_memzero(flow->state, sizeof(int32_t) * flow->count);
    lv_obj_add_event_cb(scr, scr_deleted, LV_EVENT_DELETE, NULL);
}

/* 이벤트 트리거: obj가 지워질 때 함께 치운다 */
typedef struct {
    higenis_logic_t * flow;
    uint16_t node;
} trig_t;

static void trig_event(lv_event_t * e)
{
    trig_t * t = (trig_t *)lv_event_get_user_data(e);
    higenis_logic_start(t->flow, t->node, e);
}

static void trig_deleted(lv_event_t * e)
{
    lv_free(lv_event_get_user_data(e));
}

void higenis_logic_on(higenis_logic_t * flow, lv_obj_t * obj, lv_event_code_t code, uint16_t node)
{
    if (flow == NULL || obj == NULL) return;
    trig_t * t = (trig_t *)lv_malloc(sizeof(trig_t));
    if (t == NULL) return;
    t->flow = flow;
    t->node = node;
    lv_obj_add_event_cb(obj, trig_event, code, t);
    lv_obj_add_event_cb(obj, trig_deleted, LV_EVENT_DELETE, t);   /* 트리거가 DELETE여도 먼저 등록한 쪽이 먼저 불린다 */
}

void higenis_logic_every(higenis_logic_t * flow, uint32_t ms, bool repeat, uint16_t node)
{
    if (flow == NULL) return;
    pend_add(flow, node, ms, 1, repeat ? 1 : 0);
}
