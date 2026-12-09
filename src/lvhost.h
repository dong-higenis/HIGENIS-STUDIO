// Higenis Studio for LVGL — LVGL 호스트: 미리보기와 시뮬레이터
#pragma once
#include <map>
#include "model.h"

namespace lvhost {
void init(int w, int h, int depth);
void build(const Document& d, int screenIndex, int previewId, int previewState);
void setMotionTime(int ms);          // 다음 build()만: 움직임을 ms 시점에 멈춘 모습으로 그린다(-1 움직임 없이)
void manualClock();                  // 입력 재생: 프레임마다 1/60초씩
void update();                       // 매 프레임: 타이머·애니메이션
bool takeFrame();                    // 새 픽셀이 있으면 true
const uint32_t* pixels();            // BGRA
int  width();
int  height();
void setView(float k);               // 매끈하게 보기의 배율(0이면 장치 픽셀 그대로)
void redraw();
bool smoothOn();
const uint32_t* smoothPixels();
int  smoothWidth();
int  smoothHeight();
bool animating();
const std::map<int, Rect>& coords(); // 위젯 id → 절대 좌표 (0 = 화면)
Rect contentRect(int id);            // 부모 기준 정렬용 콘텐츠 영역
// 도면의 첫 시트를 줄인 그림(BGRA). 화면 객체를 새로 만드므로 부른 뒤 build()를 다시 해야 한다
void thumbnail(const Document& d, int maxW, int maxH, std::vector<uint32_t>& out, int& w, int& h);
int  styleValue(int id, int prop);   // 현재 미리보기 상태에서 실제 적용 값
int  styleValuePart(int id, int prop, int part);   // 파트를 골라서

// 시운전: 도면을 살아 있는 LVGL 화면으로 돌린다
struct SimEvent {
    double t = 0;                    // 시운전 시계(초)
    int screen = 0, widget = 0, code = 0, count = 1;
    std::string name, cb, go, value;
    std::string act;                 // 코드 없이 한 동작
};
void simStart(const Document& d, int screen, int theme = 0);   // theme: 색 테마(동작으로 바꿀 수 있다)
bool varValue(const std::string& name, int& out);   // 지금 변수 값(미리보기·시운전)
std::string varText(const std::string& name);
std::string objRange(int id);     // 슬라이더·바·아크의 "최소,최대"
std::string objOptions(int id);   // 드롭다운·롤러의 선택지       // 지금 변수 값을 글로(실수 %g, 색 RRGGBB, 없으면 -)
std::string objText(int id);                        // 지금 화면의 위젯: 라벨 글자
int objValue(int id);                               // 지금 화면의 위젯: 값(슬라이더·아크·바·롤러·목록·켬)
bool objHidden(int id);
int objStyle(int id, int prop, int part);            // 지금 화면의 위젯: 실제로 적용된 스타일 값(없으면 -1)
int objProp(int id, int prop);                       // 지금 화면의 위젯: 속성(AP_*) 값
int simStackDepth();
double logicHit(int sheet, int node);                // 시뮬레이터: 그 로직 노드를 마지막으로 실행한 시각(simTime, 없으면 -1)                                 // 시뮬레이터의 화면 스택 깊이(이전 시트)
int objFlags(int id);                                // 지금 화면의 위젯: 플래그(kObjFlags 비트, 없으면 -1)
int objStates(int id);                               // 지금 화면의 위젯: 상태(kObjStates 비트, 없으면 -1)
int baseFlags(int id);                               // 미리보기: 켬·끔을 덧씌우기 전의 플래그(모르면 -1)
void simStop();
bool simActive();
void simShow(int screen);            // 시트를 처음 상태로 띄운다
int  simScreen();
void simPointer(int x, int y, bool down);
void simType(const std::string& utf8);
enum SimKey { SK_BACK, SK_DEL, SK_ENTER, SK_LEFT, SK_RIGHT, SK_HOME, SK_END };
void simKey(int k);
bool simHas(uint32_t cp);            // 장치 글꼴에 담긴 글자인가
bool simWantsText();                 // 글자를 받을 텍스트 영역이 있는가
void simSpeed(float k);
double simTime();
bool simMoving();                    // 애니메이션이나 스크롤이 남았는가
int simNextTimerMs();                // 다음 타이머(로직 플로우의 타이머·지연 등)가 돌 때까지 ms. 없으면 -1
std::vector<SimEvent>& simLog();
}
