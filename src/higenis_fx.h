/* 글자 꾸밈: 그림 위에서도 라벨이 읽히게 그림자·외곽선·번짐을 더한다.
 * 움직임: 화면이 뜰 때나 숨었던 부품이 보일 때 나타나게·밀려오게·커지게 하는 등의 애니메이션.
 * LVGL 9.1 이상의 공개 함수만 쓴다. Higenis Studio의 미리보기와 내보낸 코드가 이 파일을 함께 쓴다. */
#ifndef HIGENIS_FX_H
#define HIGENIS_FX_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* kind 1 그림자(dx, dy만큼 밀어서) · 2 외곽선(size 두께) · 3 번짐(size 반경으로 부드럽게) */
void higenis_fx(lv_obj_t * label, int kind, int size, int dx, int dy, uint32_t rgb, int opa);

/* 움직임 종류 */
enum {
    HIGENIS_MO_FADE_IN, HIGENIS_MO_SLIDE_IN, HIGENIS_MO_GROW, HIGENIS_MO_WIPE, HIGENIS_MO_TYPE,
    HIGENIS_MO_FADE_OUT, HIGENIS_MO_SLIDE_OUT, HIGENIS_MO_SHRINK,
    HIGENIS_MO_PULSE, HIGENIS_MO_BLINK, HIGENIS_MO_SPIN
};
/* 속도 곡선 */
enum { HIGENIS_EASE_LINEAR, HIGENIS_EASE_OUT, HIGENIS_EASE_IN_OUT, HIGENIS_EASE_OVERSHOOT, HIGENIS_EASE_BOUNCE };
/* 방향: 밀려오기는 어디서, 밀려나기는 어디로, 펼치기는 어디서부터 */
enum { HIGENIS_DIR_LEFT, HIGENIS_DIR_RIGHT, HIGENIS_DIR_UP, HIGENIS_DIR_DOWN };

/* 보이는 때부터 delay ms 뒤에 dur ms 동안 움직인다. 화면을 만들 때 부르면 화면이 뜬 때부터 센다.
 * obj(또는 그 부모)가 숨어 있으면 기억만 해 두었다가 higenis_show()로 보일 때 시작한다.
 * amount: 밀기는 거리(px), 커지기·작아지기는 시작·끝 크기(%), 두근두근은 부푸는 정도(%), 돌기는 각도(도)
 * repeat: 0 한 번, 1 계속 되풀이(돌기·깜빡이기 말고는 갔다가 돌아온다)
 * 들어오는 움직임(나타나기·밀려오기·커지기·펼치기·글자 치기)은 기다리는 동안 숨어 있다. */
void higenis_motion(lv_obj_t * obj, int kind, uint32_t delay, uint32_t dur, int ease, int dir, int amount, int repeat);

/* 숨은 obj를 보이게 하고, obj와 그 안 위젯들의 움직임을 처음부터 다시 한다(모달을 열 때마다 나타나기 등).
 * 이미 보이면 아무것도 하지 않는다. LV_OBJ_FLAG_HIDDEN을 직접 지우면 움직임은 다시 하지 않는다. */
void higenis_show(lv_obj_t * obj);

/* obj의 움직임을 지금 모습에서 멈춘다 */
void higenis_motion_stop(lv_obj_t * obj);

/* 화면 scr가 뜬 뒤 ms가 지나면 go()를 부른다(다음 화면으로 넘어가기). 그 전에 화면이 지워지면 부르지 않는다 */
void higenis_after(lv_obj_t * scr, uint32_t ms, void (*go)(void));

/* 속성: 이벤트 동작(속성 설정·속성 애니메이션)이 바꾸는 값.
 * X·Y는 정렬 기준에서의 거리(lv_obj_set_x), 불투명도는 0~255, 회전은 0.1° 단위, 스케일은 256 = 100%(회전·스케일은 이미지만) */
enum { HIGENIS_PROP_X, HIGENIS_PROP_Y, HIGENIS_PROP_WIDTH, HIGENIS_PROP_HEIGHT, HIGENIS_PROP_OPA, HIGENIS_PROP_ROTATION, HIGENIS_PROP_SCALE };
int32_t higenis_prop_get(lv_obj_t * obj, int prop);
void higenis_prop_set(lv_obj_t * obj, int prop, int32_t v);
/* 지금 값에서 to까지 time ms 동안 바꾼다. 같은 속성의 애니메이션이 돌고 있으면 그 자리에서 새로 시작한다 */
void higenis_prop_anim(lv_obj_t * obj, int prop, int32_t to, uint32_t time, int ease);

/* 화면 스택: "이전 시트"로 돌아갈 수 있게, 다른 시트로 갈 때 지금 시트를 만드는 함수를 쌓는다(최대 16) */
typedef lv_obj_t * (*higenis_screen_fn_t)(void);
void higenis_screen_push(higenis_screen_fn_t from);
higenis_screen_fn_t higenis_screen_pop(void);   /* 비었으면 NULL */

#ifdef __cplusplus
}
#endif

#endif
