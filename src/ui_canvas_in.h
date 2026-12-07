// Higenis Studio for LVGL — 도면 캔버스를 나눈 파일들(ui_canvas*.cpp)만 함께 쓰는 것
#pragma once
#include "ui.h"

#include <vector>

namespace canvas {

// 캔버스 자리와 보기 (ui_canvas.cpp)
extern ImVec2 C0, C1;      // 캔버스 영역
extern ImVec2 FR0, FR1;    // 시트 테두리 안쪽
extern float Z;            // 척도
extern ImVec2 O;           // 장치 원점(화면 좌표)
extern float hudAlphaRev, hudAlphaTitle;
const float kMiniTitle = 30.f, kMiniRev = 26.f, kHudGap = 14.f;   // 접힌 표제란·개정표의 높이와 여백(96dpi)
const float kRevW = 296.f, kTitleW = 318.f;

ImVec2 toScr(float x, float y);
ImVec2 toDev(ImVec2 s);
void scrRect(const Rect& r, ImVec2& a, ImVec2& b);
const Rect* rectOf(int id);
bool hiddenChain(const Screen& s, int id);
// 닫힌 모달이나 지금 안 보이는 탭에 들어 있다: 도면에 그려지지 않으니 고르거나 붙지 않는다
bool folded(const Screen& s, int id);
// 새 위젯을 담을 곳: 누른 곳의 컨테이너에서 시작해 담을 수 있는 조상까지 올라간다
int holderFor(const Screen& s, int hit, WType t);
Rect visibleRect(const Screen& s, int id);
int hitTest(ImVec2 d, bool containersOnly);
int groupHit(int hit, bool enter);   // 묶음 안의 위젯을 클릭했을 때 고를 것(enter: 더블클릭)

// 스냅
struct EdgeCand { float v, a, b; };
void gatherCands(int selfId, int parent, bool xAxis, std::vector<EdgeCand>& out);
bool snapValue(const std::vector<EdgeCand>& c, const float* e, int ne, float& delta);
void addGuides(const std::vector<EdgeCand>& c, const float* e, int ne, bool xAxis, float sa, float sb);
float gridSnap(float v, float origin);

// 도면 위에서 바로 글자 고치기(라벨·버튼·체크박스)
bool inlineEditable(const Widget& w);
bool inlineEditRect(ImVec2& a, ImVec2& b);   // 고치는 칸의 화면 자리. 고칠 것이 없거나 위젯이 사라졌으면 끝낸다
void drawInlineEdit(ImDrawList* dl);

// 자, 개정 이력표, 표제란 (ui_canvas_hud.cpp)
void drawRulers(ImDrawList* dl);
void drawRevTable(ImDrawList* dl, ImVec2 p, float W, int rows);
void drawTitleBlock(ImDrawList* dl, ImVec2 p, float W, bool mini);

// drawCanvas 한 번 동안 단계들이 함께 보는 것
struct Frame {
    ImGuiIO& io;
    ImDrawList* dl;
    Screen& s;
    ImVec2 m, md;                  // 마우스: 화면 좌표, 장치 좌표
    // 개정표와 표제란 자리
    float revW = 0, revH = 0, tbW = 0, tbH = 0;
    ImVec2 revP, tbP;
    int revRows = 0;
    bool tbMini = false;
    // 마우스가 어디 있나
    bool canvasHover = false, space = false, alt = false;
    bool onTopRuler = false, onLeftRuler = false;
    int guideHover = -1;           // 잡을 수 있는 안내선
    bool guideHoverV = false;
    // 선택
    const Rect* selR = nullptr;
    Widget* selW = nullptr;
    bool multi = false;
    ImVec2 sa, sb;                 // 선택 사각형(화면)
    ImVec2 handles[8];
    int handleHover = -1;
    bool dragging = false;         // 옮기기·크기·새로 그리기·끌어 놓기 중
    ImVec2 DA, DB;                 // 장치 화면(화면 좌표)

    Frame(ImDrawList* dl, Screen& s);
    // ui_canvas.cpp
    void layout(ImVec2 size);      // 개정표·표제란 자리, 입력 영역, 마우스가 캔버스 위인가
    void hoverTargets();           // 휠, 호버, 선택 손잡이, 안내선, 자
    void contextMenu();
    // ui_canvas_input.cpp
    void press();
    void drag();
    void dragGuide();
    void dragMarquee();
    void dragFlex();
    void dragGrid();
    void dragMove();
    void dragResize();
    void dragCreate();
    void dropTemplate();
    void afterDrag();              // 바뀐 모델을 바로 그리고 커서 모양
    // ui_canvas_draw.cpp
    void drawSheet();
    void drawEmptyHint();
    void drawGuides();
    void drawGridTracks();         // 고른 Grid(또는 그 안의 위젯)의 트랙을 점선으로
    void drawMarks();
    void drawSelection();
    void drawMeasure();
    void drawDropHints();
    void drawTools();
    void drawHud();
};

}  // namespace canvas
