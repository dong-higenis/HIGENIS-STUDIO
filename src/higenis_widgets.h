/* 목록·창·메뉴: LVGL 9.6에서 lv_list·lv_win·lv_menu가 사라질 예정이라 기본 위젯(lv_obj, lv_label, lv_button)으로 만든다.
 * 메시지 상자·스팬·달력: LVGL 9.1과 9.2 이후의 함수 이름 차이를 여기서 맞춘다.
 * LVGL 9.1 이상의 공개 함수만 쓴다. Higenis Studio의 미리보기와 내보낸 코드가 이 파일을 함께 쓴다. */
#ifndef HIGENIS_WIDGETS_H
#define HIGENIS_WIDGETS_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 목록: 세로로 쌓는 컨테이너. 항목(버튼)을 누르면 LV_EVENT_CLICKED가 목록까지 올라온다(lv_event_get_target이 그 항목) */
lv_obj_t * higenis_list_create(lv_obj_t * parent);
lv_obj_t * higenis_list_add_text(lv_obj_t * list, const char * txt);
lv_obj_t * higenis_list_add_button(lv_obj_t * list, const char * icon, const char * txt);   /* icon: LV_SYMBOL_… 또는 NULL */

/* 창: 머리(제목, 닫기 버튼)와 내용. 안에 넣을 위젯은 higenis_win_content(win)에 만든다. 닫기는 창을 숨긴다 */
lv_obj_t * higenis_win_create(lv_obj_t * parent, const char * title, int32_t header_h, bool close_btn);
lv_obj_t * higenis_win_content(lv_obj_t * win);

/* 메뉴: 머리(뒤로, 제목)와 페이지 목록. 목록의 항목을 누르면 그 페이지로, 뒤로를 누르면 목록으로.
 * sidebar면 목록이 왼쪽에 늘 있고 오른쪽에 페이지가 뜬다 */
lv_obj_t * higenis_menu_create(lv_obj_t * parent, const char * title, int32_t header_h, bool sidebar);
lv_obj_t * higenis_menu_add_page(lv_obj_t * menu, const char * title);   /* 페이지 안에 위젯을 만든다 */
void higenis_menu_show(lv_obj_t * menu, lv_obj_t * page);                /* NULL: 목록 */

/* 메시지 상자: 제목·내용·버튼을 더한 뒤 부른다. close_btn: 머리에 닫기(X), btn_hides: 아래 버튼을 누르면 숨기기.
 * 아래 버튼을 누르면 LV_EVENT_CLICKED가 메시지 상자까지 올라온다(지우지 않고 숨기므로 다시 보이기로 열 수 있다) */
void higenis_msgbox_setup(lv_obj_t * mbox, bool close_btn, bool btn_hides);

/* 스팬: 조각 하나를 더하고 그 모양(lv_style_t)을 돌려준다. 모양을 다 정한 뒤 higenis_span_done */
lv_style_t * higenis_span_add(lv_obj_t * group, const char * text);
void higenis_span_done(lv_obj_t * group);

/* 게이지(lv_scale): min~max 구간의 눈금·숫자·바탕선을 rgb 색으로. 모양은 게이지가 지워질 때 함께 풀린다 */
void higenis_scale_section(lv_obj_t * scale, int32_t min, int32_t max, uint32_t rgb);

/* 달력: header 0 없음, 1 화살표, 2 드롭다운. 오늘과 처음 보일 달 */
void higenis_calendar_setup(lv_obj_t * cal, int header, uint32_t year, uint32_t month, uint32_t day);
void higenis_calendar_korean(lv_obj_t * cal);   /* 요일을 일 월 화 수 목 금 토로 */

#ifdef __cplusplus
}
#endif

#endif
