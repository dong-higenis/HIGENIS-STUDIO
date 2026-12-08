/* 로직 플로우: 노드 표를 따라 실행한다.
 * 트리거(이벤트, 타이머)에서 시작해 연결선을 따라 노드를 차례로 부른다. 노드가 하는 일(조건, 동작 등)은
 * 내보낸 시트 파일의 작은 함수(fn)이고, 이 파일은 순서(갈래, 지연, 반복, 카운터)만 맡는다.
 * LVGL 9.1 이상. Higenis Studio의 시뮬레이터와 내보낸 코드가 이 파일을 함께 쓴다. */
#ifndef HIGENIS_LOGIC_H
#define HIGENIS_LOGIC_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 노드 종류(실행 방식) */
enum {
    HIGENIS_LN_TRIGGER,   /* 시작점: fn이 -1을 돌려주면 시작하지 않는다(이벤트 거르기) */
    HIGENIS_LN_DO,        /* fn을 부르고, 돌려준 번호의 출력으로(조건·스위치·동작 등) */
    HIGENIS_LN_DELAY,     /* n ms 뒤에 출력 0으로(fn이 있으면 먼저 부르고, -1이면 멈춤. 카운터도 같다) */
    HIGENIS_LN_LOOP,      /* fn이 돌려준 횟수(fn이 없으면 n)만큼 출력 0, 그 뒤 출력 1 */
    HIGENIS_LN_COUNTER    /* 들어올 때마다 세어 n번까지는 출력 0, 넘으면 0으로 되돌리고 출력 1 */
};

typedef struct higenis_logic_node_t higenis_logic_node_t;

/* 노드가 하는 일. 다음으로 갈 출력 번호를 돌려준다(-1: 여기서 멈춤).
 * e는 이벤트에서 시작했을 때의 이벤트이고, 타이머나 지연 뒤에는 NULL이다 */
typedef int32_t (*higenis_logic_fn_t)(const higenis_logic_node_t * node, lv_event_t * e);

struct higenis_logic_node_t {
    uint8_t kind;              /* HIGENIS_LN_* */
    uint8_t outs;              /* 출력 수 */
    uint16_t link;             /* 연결선 표에서 이 노드의 첫 연결선 */
    uint16_t links;            /* 이 노드에서 나가는 연결선 수 */
    int32_t n;                 /* 지연 ms, 카운터 횟수, 반복 횟수(fn이 없을 때) */
    higenis_logic_fn_t fn;     /* 하는 일(없으면 NULL) */
    void * subj;               /* 반복: 번호(0부터)를 담을 lv_subject_t(없으면 NULL) */
    void * user;               /* 시뮬레이터가 쓰는 자리(내보낸 코드에서는 NULL) */
};

typedef struct {
    uint8_t out;               /* 출력 번호 */
    uint16_t to;               /* 이어지는 노드 */
} higenis_logic_link_t;

typedef struct {
    const higenis_logic_node_t * nodes;
    const higenis_logic_link_t * links;
    uint16_t count;            /* 노드 수 */
    int32_t * state;           /* 노드마다 하나(카운터) */
    lv_obj_t * scr;            /* 이 로직이 붙은 화면 */
} higenis_logic_t;

/* 화면을 만든 뒤 부른다. 화면이 지워지면 그 화면에서 기다리던 지연과 타이머를 멈춘다 */
void higenis_logic_attach(higenis_logic_t * flow, lv_obj_t * scr);

/* 화면을 지우지 않고 그 화면에서 기다리던 지연과 타이머를 멈춘다 */
void higenis_logic_detach(lv_obj_t * scr);

/* obj에 code 이벤트가 오면 트리거 node부터 실행한다 */
void higenis_logic_on(higenis_logic_t * flow, lv_obj_t * obj, lv_event_code_t code, uint16_t node);

/* ms마다(repeat가 false면 ms 뒤에 한 번) 트리거 node부터 실행한다 */
void higenis_logic_every(higenis_logic_t * flow, uint32_t ms, bool repeat, uint16_t node);

/* 트리거 node부터 바로 실행한다(사용자 코드에서 불러도 된다) */
void higenis_logic_start(higenis_logic_t * flow, uint16_t node, lv_event_t * e);

#ifdef __cplusplus
}
#endif

#endif
