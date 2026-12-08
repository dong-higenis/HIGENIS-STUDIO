// Higenis Studio for LVGL — LVGL 호스트를 나눈 파일들(lvhost*.cpp)만 함께 쓰는 것
#pragma once
#include "lvhost.h"
#include "fontgen.h"
#include "smooth.h"
#include "lvgl.h"

#include <map>
#include <string>

namespace lvhost {

// 표시 장치와 미리보기 (lvhost.cpp)
extern lv_display_t* g_disp;
extern int g_w, g_h, g_depth;
extern double g_speed;                   // 시운전 느리게 보기
extern lv_obj_t* g_scr;                  // 지금 띄운 화면
extern std::map<int, lv_obj_t*> g_objs;  // 미리보기 화면의 위젯(시운전 중에는 비어 있다)
extern bool g_view;                      // 매끈하게 보기
uint32_t tickCb();
void prepare(const Document& d);         // 해상도와 테마

// 글꼴과 그림 (lvhost_assets.cpp)
const lv_font_t* fontFor(int size);
const lv_font_t* fontFor(int size, int face);
int sizeOfFont(const lv_font_t* f);
bool glyphSource(const lv_font_t* f, smooth::GlyphSource& out);
void applyFonts(const fontgen::Plan& pl, const Document& doc);
const lv_image_dsc_t* hostImage(const Document& d, const Widget& w);
const uint32_t* bigImage(const void* src, int W, int H);
void beginImages();                      // build 시작: 이번에 쓰는 그림에 새 번호
void dropUnusedImages();                 // build 끝: 이제 아무 화면도 쓰지 않는 그림을 치운다

// 도면 → LVGL 객체 (lvhost_build.cpp)
extern std::map<std::string, lv_subject_t> g_subj;   // 변수마다 subject 하나
extern std::map<std::string, int> g_kind;            // 변수 종류(VK_*)
extern std::map<int, int> g_baseFlags;               // 위젯 id → 덧씌우기 전 플래그(kObjFlags 비트)
int flagBits(lv_obj_t* o);                           // kObjFlags 비트
extern const lv_obj_flag_t kLvFlags[];             // kObjFlags 순서의 LVGL 값
extern const lv_state_t kLvStates[];                 // kObjStates 순서의 LVGL 값
lv_part_t lvPart(int part);
int readStyle(lv_obj_t* o, int prop, int part);      // 객체에 실제로 적용된 값(lvhost.cpp)
lv_style_prop_t lvStyleProp(int p);                  // SP_FIRST_LV부터: 대응하는 LVGL 속성
void addHostStyle(lv_obj_t* o, const std::string& name, int depth = 0);      // 공유 스타일 붙이기(물려받는 것부터)
void removeHostStyle(lv_obj_t* o, const std::string& name, int depth = 0);
int stateBits(lv_obj_t* o);                          // kObjStates 비트
lv_state_t lvState(int s);
lv_obj_t* childParent(const Widget* parent, lv_obj_t* o);   // 자식을 놓을 객체(창은 내용 칸)
void initSubjects(const Document& d);
lv_obj_t* makeScreen(const Document& d, int si, const fontgen::Plan& pl, std::map<int, lv_obj_t*>& objs, int sel = -1);

// 시운전 (lvhost_sim.cpp)
extern bool g_simOn;

}  // namespace lvhost
