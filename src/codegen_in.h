// Higenis Studio for LVGL — C 코드 내보내기를 나눈 파일들(codegen*.cpp)만 함께 쓰는 것
#pragma once
#include "export.h"
#include "fontgen.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace codegen {

std::string cmt(const std::string& s, int maxChars = 60);   // 주석에 넣는 글: 주석을 끊는 글자와 줄바꿈을 없애고 길이를 줄인다
std::string cstr(const std::string& s);   // 문자열 리터럴. LVGL 기호는 매크로로 쓴다: LV_SYMBOL_HOME " 집"
std::string col(int v);                   // 색: 팔레트에 이름이 있으면 UI_COLOR_이름, 아니면 0xRRGGBB
std::string upper(std::string s);
std::string fontRef(const fontgen::Plan& pl, int size, int face);   // 위젯에 붙일 글꼴 이름
std::string varIdent(const std::string& name);                      // 변수의 C 이름
// 이동 함수 이름: 전환 효과가 없으면 go_to_시트, 있으면 go_to_시트_효과_ms
std::string goFn(const std::string& target, int anim, int ms);

// 스타일 값 하나 → (속성 이름, C 값) 목록. lv_obj_set_style_이름 · lv_style_set_이름에 함께 쓴다. 글꼴은 위젯마다 따로.
// images: 선언할 그림 이름을 더한다
std::vector<std::pair<std::string, std::string>> styleCalls(const Document& d, int p, const StyleSet::Item& it, std::vector<std::string>& images);
bool styleNeedsWg(const StyleSet& s);
inline bool themesOn(const Document& d) { return d.themes.size() > 1 && !d.colors.empty(); }   // 색 테마를 실행 중에 바꾼다       // higenis_widgets가 필요한 값(트랜지션)이 있는가
std::string styleSel(int part, int st);     // 0, LV_STATE_PRESSED, (lv_style_selector_t)LV_PART_KNOB | …

using TextTable = std::vector<std::pair<std::string, std::vector<std::string>>>;   // 번역 표: 글자 번호 → 언어별 글자

// 도면 하나를 내보내는 동안 시트들이 함께 보고 채우는 것
struct DocGen {
    const Document& d;
    const fontgen::Plan plan;
    const std::vector<std::string> idents;   // 시트마다 겹치지 않는 파일·함수 이름
    const std::string stamp, rev;
    const bool langs;                        // 번역이 있다
    const char* fmt;                         // "RGB565" / "XRGB8888"
    TextTable texts;
    std::set<int> fonts;                     // ui.h에 적을 몬세라트 글꼴 크기
    bool usesFx = false;                     // higenis_fx를 함께 낸다
    bool usesLogic = false;                  // higenis_logic(로직 플로우)을 함께 낸다
    bool usesWg = false;                     // higenis_widgets(목록·창·메뉴 등)를 함께 낸다
};

// 시트 하나의 .c와 .h (codegen_sheet.cpp)
void generateSheet(DocGen& g, size_t si, std::vector<GenFile>& files);
void generateCommon(DocGen& g, std::vector<GenFile>& files);   // 공통 로직(ui_logic.c)

}  // namespace codegen
