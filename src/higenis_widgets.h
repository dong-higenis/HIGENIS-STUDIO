/* 리스트·윈도우·메뉴: LVGL 9.6에서 lv_list·lv_win·lv_menu가 사라질 예정이라 기본 위젯(lv_obj, lv_label, lv_button)으로 만든다.
 * 메시지 박스·스팬·캘린더: LVGL 9.1과 9.2 이후의 함수 이름 차이를 여기서 맞춘다.
 * LVGL 9.1 이상의 공개 함수만 쓴다. Higenis Studio의 미리보기와 내보낸 코드가 이 파일을 함께 쓴다. */
#ifndef HIGENIS_WIDGETS_H
#define HIGENIS_WIDGETS_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 리스트: 세로로 쌓는 컨테이너. 항목(버튼)을 누르면 LV_EVENT_CLICKED가 리스트까지 올라온다(lv_event_get_target이 그 항목) */
lv_obj_t * higenis_list_create(lv_obj_t * parent);
lv_obj_t * higenis_list_add_text(lv_obj_t * list, const char * txt);
lv_obj_t * higenis_list_add_button(lv_obj_t * list, const char * icon, const char * txt);   /* icon: LV_SYMBOL_… 또는 NULL */

/* 윈도우: 헤더(제목, 닫기 버튼)와 콘텐츠 영역. 안에 넣을 위젯은 higenis_win_content(win)에 만든다. 닫기는 윈도우를 숨긴다 */
lv_obj_t * higenis_win_create(lv_obj_t * parent, const char * title, int32_t header_h, bool close_btn);
lv_obj_t * higenis_win_content(lv_obj_t * win);

/* 메뉴: 헤더(뒤로, 제목)와 페이지 리스트. 리스트의 항목을 누르면 그 페이지로, 뒤로를 누르면 리스트로.
 * sidebar면 리스트가 왼쪽에 늘 있고 오른쪽에 페이지가 뜬다 */
lv_obj_t * higenis_menu_create(lv_obj_t * parent, const char * title, int32_t header_h, bool sidebar);
lv_obj_t * higenis_menu_add_page(lv_obj_t * menu, const char * title);   /* 페이지 안에 위젯을 만든다 */
void higenis_menu_show(lv_obj_t * menu, lv_obj_t * page);                /* NULL: 리스트 */

/* 메시지 박스: 제목·텍스트·버튼을 더한 뒤 부른다. close_btn: 헤더에 닫기(X), btn_hides: 푸터 버튼을 누르면 숨기기.
 * 푸터 버튼을 누르면 LV_EVENT_CLICKED가 메시지 박스까지 올라온다(지우지 않고 숨기므로 다시 보이기로 열 수 있다) */
void higenis_msgbox_setup(lv_obj_t * mbox, bool close_btn, bool btn_hides);

/* 스팬: 스팬 하나를 더하고 그 스타일(lv_style_t)을 돌려준다. 스타일을 다 정한 뒤 higenis_span_done */
lv_style_t * higenis_span_add(lv_obj_t * group, const char * text);
void higenis_span_done(lv_obj_t * group);

/* 스케일(lv_scale) 섹션: min~max 범위의 눈금·라벨·메인 선을 rgb 색으로. 스타일은 스케일가 지워질 때 함께 풀린다 */
void higenis_scale_section(lv_obj_t * scale, int32_t min, int32_t max, uint32_t rgb);

#if LV_USE_OBSERVER
/* 스케일 바늘을 변수(lv_subject_t)에 묶는다: 변수 값이 바뀌면 바늘이 따라 움직인다.
 * needle: 스케일 안의 선(lv_line) 또는 오른쪽을 향한 이미지(lv_image). len: 선 바늘의 길이, 이미지 바늘이면 0 */
void higenis_scale_bind_needle(lv_obj_t * scale, lv_obj_t * needle, int32_t len, lv_subject_t * subject);

/* 변수 바인딩 중 LVGL 9.4에 함수가 없는 것들 (변수는 LVGL 9.4 이상) */
#if LV_USE_FLOAT
void higenis_bind_value_float(lv_obj_t * obj, lv_subject_t * subject);   /* 아크·바의 값 ↔ 실수 변수(소수점 아래는 버림) */
#endif
void higenis_textarea_bind_text(lv_obj_t * ta, lv_subject_t * subject);  /* 텍스트 영역의 글 ↔ 문자열 변수 */
/* 슬라이더·바·아크·스핀박스의 범위를 정수 변수에. min·max 중 하나는 NULL이어도 된다(그쪽은 지금 값 그대로) */
void higenis_bind_range(lv_obj_t * obj, lv_subject_t * min, lv_subject_t * max);
void higenis_bind_options(lv_obj_t * obj, lv_subject_t * subject);       /* 드롭다운·롤러의 선택지를 문자열 변수(줄마다 하나)에 */
/* 색 변수가 바뀌면 그 스타일 속성(LV_STYLE_BG_COLOR 등)을 바꾼다 */
void higenis_bind_style_color(lv_obj_t * obj, lv_subject_t * subject, lv_style_prop_t prop, lv_style_selector_t selector);
#endif

/* 캘린더: header 0 없음, 1 화살표, 2 드롭다운. 오늘 날짜와 처음 보일 달 */
void higenis_calendar_setup(lv_obj_t * cal, int header, uint32_t year, uint32_t month, uint32_t day);
void higenis_calendar_korean(lv_obj_t * cal);   /* 요일을 일 월 화 수 목 금 토로 */

/* 트랜지션: 상태가 바뀔 때 ms 동안 부드럽게(배경·테두리·글자 색, 불투명도, 변형). 같은 시간이면 같은 설명을 함께 쓴다 */
const lv_style_transition_dsc_t * higenis_transition_dsc(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif
