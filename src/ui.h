// UI 공용: 도면 팔레트, 글꼴, 앱 상태, 제도 도구
#pragma once
#define IMGUI_DEFINE_MATH_OPERATORS
#include "model.h"
#include "history.h"
#include "lint.h"
#include "export.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_stdlib.h"

// ── 팔레트: 트레이싱지 · 흑연 · 빨간 연필 · 무사진 청색 ──
namespace col {
constexpr ImU32 paper = IM_COL32(0xEC, 0xE8, 0xDE, 255);    // 제도판(패널)
constexpr ImU32 sheet = IM_COL32(0xF6, 0xF3, 0xEC, 255);    // 도면 시트
constexpr ImU32 plate = IM_COL32(0xE2, 0xDD, 0xCF, 255);    // 템플릿 자 판
constexpr ImU32 ink = IM_COL32(0x2A, 0x29, 0x26, 255);      // 흑연
constexpr ImU32 ink2 = IM_COL32(0x50, 0x4C, 0x46, 255);     // 보조 글자 (7:1)
constexpr ImU32 ink3 = IM_COL32(0x6C, 0x67, 0x5D, 255);     // 희미한 글자 (4.6:1)
constexpr ImU32 hair = IM_COL32(0xCF, 0xC9, 0xBB, 255);     // 가는 선
constexpr ImU32 hair2 = IM_COL32(0xB3, 0xAC, 0x9D, 255);    // 조금 진한 선
constexpr ImU32 hover = IM_COL32(0xE3, 0xDE, 0xD2, 255);
constexpr ImU32 press = IM_COL32(0xD8, 0xD2, 0xC4, 255);
constexpr ImU32 well = IM_COL32(0xF4, 0xF1, 0xE9, 255);     // 입력 칸에 마우스를 올렸을 때의 바탕(평소에는 밑줄만)
constexpr ImU32 wellHi = IM_COL32(0xFC, 0xFA, 0xF5, 255);   // 고치는 중
constexpr ImU32 red = IM_COL32(0xC8, 0x37, 0x2D, 255);      // 빨간 연필: 선택·치수·주의
constexpr ImU32 redWash = IM_COL32(0xC8, 0x37, 0x2D, 26);
constexpr ImU32 blue = IM_COL32(0x6F, 0xA8, 0xDC, 255);     // 무사진 청색: 가이드·스냅
constexpr ImU32 blueInk = IM_COL32(0x2F, 0x6F, 0xA8, 255);
constexpr ImU32 blueWash = IM_COL32(0x6F, 0xA8, 0xDC, 40);
}  // namespace col

struct Fonts {
    ImFont* ui = nullptr;    // Barlow Condensed + IBM Plex Sans KR
    ImFont* med = nullptr;   // Barlow Condensed Medium + IBM Plex Sans KR Medium
    ImFont* mono = nullptr;  // Chivo Mono + IBM Plex Sans KR
    ImFont* head = nullptr;  // IBM Plex Sans KR Light: 섹션 머리
};
extern Fonts F;

enum class Drag { None, Move, Resize, Create, Pan, Template, Marquee, Guide };
struct Guide { bool vertical; float pos, a, b; };   // 장치 px

struct App {
    Document doc;
    History hist;
    int screen = 0, sel = 0, hover = 0;
    std::vector<int> extra;      // 함께 고른 위젯(sel 말고). sel이 다른 곳에서 바뀌면 비운다
    int selSeen = 0;             // extra가 따라가는 sel
    int editState = ST_DEFAULT;
    int editPart = PT_MAIN;      // 스타일을 고치는 파트
    int theme = 0;               // 미리보기·시뮬레이터의 색 테마
    bool styleMore = false;      // 스타일: 속성 더 보기
    std::wstring path;
    bool dirty = false;

    // 보기
    float zoom = 2.f, zoomTarget = 2.f;
    int scaleIdx = 3;
    ImVec2 org{0, 0}, zoomAnchor{0, 0}, lastCanvas{0, 0};
    bool needFit = true;

    // 상호작용
    Drag drag = Drag::None;
    int handle = -1;
    ImVec2 mouse0{0, 0};
    Widget w0;
    std::vector<Widget> kids0;   // 크기를 바꾸는 묶음 안의 위젯(바꾸기 전)
    Rect r0, cont0;
    bool moved = false;
    int armed = -1;          // 템플릿에서 고른 형식(그리기 도구)
    int tplType = -1;        // 템플릿에서 끌고 있는 형식
    ImVec2 create0{0, 0};    // 장치 좌표
    std::vector<Widget> multi0;  // 함께 옮기는 위젯의 처음 모습
    int flexTarget = 0, flexMode = 0;   // 배치 안에서 끌 때 끼울 자리(그 위젯의 앞 0 / 뒤 1)
    int gridCol = -1, gridRow = -1;     // Grid 안에서 끌 때 놓을 셀
    int groupEnter = 0;      // 묶음을 더블클릭했을 때 그 자리의 안쪽 위젯(끌지 않고 떼면 고른다)
    int marqClick = 0;       // 영역 선택을 시작한 곳의 위젯(움직이지 않고 떼면 그것을 고른다)
    bool marqAdd = false;    // Shift: 지금 선택에 더하기
    bool guideV = false;     // 끄는 안내선이 세로선인가
    int guideIdx = -1;       // 끄는 안내선(-1: 새로 만드는 중)
    int guideFrom = 0;       // 끌기 전 위치
    std::vector<Guide> guides;
    bool snapGrid = true;
    int grid = 8;
    bool balloons = false;
    bool trace = false;      // 비침: 다른 시트를 청색 밑그림으로
    int prevScreen = -1;     // 직전에 보던 시트
    std::string traceKey;    // 비침 텍스처가 어느 개정의 것인지

    // 화면 상태
    bool needsBuild = true;
    int focusName = 0;
    std::vector<int> bomFolded;  // 부품표에서 접어 둔 위젯(안에 든 줄을 감춘다). 보기 상태라 도면에 저장하지 않는다
    int inlineEdit = 0;          // 도면 위에서 바로 글자를 고치는 위젯
    bool inlineFocus = false;
    std::string inlineBuf;
    int renameId = 0;
    std::string renameBuf;
    bool openExport = false, openLint = false, openRevs = false, openStd = false;
    int stdSel = 0;              // 표준도 창에서 고른 것
    int pendingStd = 0;
    int pending = 0;
    ImVec2 lintAnchor{0, 0};
    std::vector<GenFile> gen;
    int genTab = 0;
    bool openAbout = false;      // 프로그램 정보
    bool openKeys = false;       // 단축키 창
    bool openStock = false;      // 스톡 에셋 창
    int stockTheme = 0, stockGroup = 0, stockSel = 0;   // 스톡 창에서 고른 테마·종류 묶음·종류
    bool openTr = false;         // 번역 표
    ImVec2 ctxDev{0, 0};         // 오른쪽 클릭한 자리(장치 좌표)
    int lang = 0;                // 미리 보는 언어(doc.langs 번호)
    bool openFonts = false;      // PC 글꼴 고르기 창
    int fontFor = 0, fontState = 0;
    bool fontsPending = false;   // 견본을 아직 그리는 중
    int genMode = 0;             // 0 C 코드, 1 아두이노
    double stampT = -10;
    std::vector<Issue> issues;
    int lintHover = 0;
    bool lintOpen = false;
    double selAnimT = 0, flashSheetT = -10;
    int animSel = -1;
    std::string toast;
    double toastT = -10;
    bool live = false;           // 편집 중이라 아직 개정으로 남기지 않은 변경이 있다
    std::string liveNote;
    int liveSel = 0;
    int nameEdit = 0, sheetEdit = -1;   // 이름을 고치는 중인 부품 / 시트
    std::string nameBefore;
    std::string mergeKey;
    double revAnimT = -10;                       // 새 개정이 표에 써지는 연출
    int motionT = -1;                            // 움직임 표의 바늘(ms). -1: 움직임 없이 놓인 모습
    struct Ghost { Rect r; double t; };
    std::vector<Ghost> ghosts;                   // 지운 자리의 연필 자국
    // 시운전
    bool sim = false, simTouch = true, simSlow = false;
    int simBack = 0;                             // 시운전을 시작한 시트
    int simFrameNo = -1;                         // 시운전을 끝낸 프레임
    double simBusy = -10;                        // 이때까지는 계속 그린다
    bool simDown = false;
    ImVec2 simPt{0, 0};

    int texPre = 1;                              // 텍스처 선배율(3:2 척도용)
    bool pixelView = false;                      // 장치 픽셀 그대로 보기
    float viewK = -1.f;                          // 지금 텍스처를 그린 배율(0: 장치 픽셀)
    bool openScale = false;
    double mergeT = 0;

    float S = 1.f;
    double now = 0;
    float dt = 0.016f;

    // 캡처(자체 점검용)
    bool fakeAlt = false;

    // 패널 폭(배율 1 기준). 경계선을 끌어 바꾸고, 두 번 누르면 처음 폭
    float leftW = 260.f, rightW = 292.f;
    bool panelsHidden = false;   // 좌우 패널 숨기기(Ctrl+\): 가운데를 창 전체로
    bool hud = false;            // 도면 장식(테두리·구역 표시·히스토리 표·표제란). 보기 메뉴에서 켠다
    float fitFill = 0.70f;       // 화면에 맞출 때 시트가 영역 폭에서 차지할 수 있는 가장 큰 비율(둘레에 여백을 둔다)

    // 로직 플로우(F6): 가운데 영역이 지금 시트의 노드 캔버스가 된다
    bool logic = false;
    int logicSel = 0, logicLink = -1;            // 고른 노드 id, 고른 연결선(시트의 links 번호)
    bool logicCommon = false;                    // 공통 로직을 보는 중(시트 탭 줄의 "공통")
    ImVec2 logicPan{48, 48};                     // 캔버스 원점의 자리(px, 배율 1)
    float logicZoom = 1.f;
};
extern App g;
inline float px(float v) { return v * g.S; }

// ── 동작 ──
Screen& curScreen();
Widget* selWidget();
int  widgetNumber(int id);
void commit(const std::string& note);
void flushLive();                // 편집 중이던 변경을 개정으로 남긴다
void commitMerge(const std::string& note, const std::string& key);
void undo();
void redo();
void gotoRevision(int i);
void selectWidget(int id);
// 로직 플로우 (ui_logic.cpp)
void logicToggle();
void drawLogicCanvas(ImVec2 pos, ImVec2 size);
void drawLogicLeft(ImVec2 p, ImVec2 sz);
void drawLogicProps();
bool logicShortcuts();   // 로직 플로우의 단축키를 처리했으면 true
bool logicHasSel();      // 로직 플로우에서 노드를 골랐는가
void switchScreen(int i);
void rebuildNow();
int  traceSheet();          // 비쳐 볼 시트(-1: 없음)
void toggleTrace();
void fitView();
void setScale(int idx, ImVec2 anchorScreen);
ImVec2 canvasCenter();
ImVec2 canvasTitleLeft();   // 표제란의 왼쪽 끝
ImVec2 canvasDevToScreen(float x, float y);
bool canvasMouseDev(ImVec2& out);
void requestAction(int a);   // 1 닫기, 2 새 도면, 3 열기, 4 표준도로 시작 — 저장 안 된 개정이 있으면 확인
int  standardCount();
void startStandard(int i);
bool addStandardSheet(int i);
void newDocument();
void openDocumentDialog();
bool saveCurrent(bool saveAs);
void openExportDialog();
void dropFile(const std::wstring& path, ImVec2 screen);   // 창에 놓은 파일
void showToast(const std::string& t);
const Document& viewDoc();      // 미리보기·시뮬레이터가 쓰는 도면(고른 언어로 바꾼 것)
const Document& viewDocRaw();          // 색 테마를 적용하기 전
void compMenuItems(ImVec2 dev);   // 오른쪽 클릭 메뉴: 컴포넌트 만들기·넣기
void compIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col);
std::string* langText(Widget& w, std::string* base);   // 고른 언어로 고칠 글자
void deleteSelected();
void duplicateSelected();
void syncPreview();              // 매 프레임: 도면 텍스처를 지금 도면·보기와 맞춘다
std::string identOrWarn(const std::string& in);   // C 이름으로 다듬는다. 쓸 수 없으면 알리고 빈 문자열
void resetTo(const Document& d, const std::wstring& path, const char* note);   // 도면을 통째로 바꾸고 히스토리를 새로
void doAction(int a);            // requestAction의 동작을 확인 없이
struct Standard;
const std::vector<Standard>& standards();
void regenerateExport();         // 내보낼 파일을 다시 만든다(g.genMode)
void drawExportDialog(ImGuiViewport* vp);
void drawStock(ImGuiViewport* vp);            // 스톡 에셋 창 (ui_stock.cpp)
void insertStockByKey(int kind, int theme);   // 스톡을 지금 시트에 넣는다
// 그림·배경 (editor.cpp)
void sizeToImage(Widget& w, const ImageAsset& a, double maxFrac);
void importImage(Widget& w);     // 파일을 골라 그림 위젯에 넣는다
int  backdropWidget(const Screen& s);   // 시트 배경 그림 위젯(없으면 0)
void applyBackdrop(int k);
void removeBackdrop();
void backdropSwatch(ImDrawList* dl, int k, ImVec2 a, ImVec2 b);
// 여러 위젯 선택 (ui_select.cpp)
std::vector<int> selection();          // sel이 앞, 이어서 함께 고른 위젯
std::vector<int> selectionRoots();     // 조상이 함께 골리지 않은 것만, 부품표 순서
bool isSelected(int id);
void setSelection(const std::vector<int>& ids);   // 첫째가 sel
void toggleSelected(int id);
void syncSelection();                  // 매 프레임: 없어진 위젯을 빼고, sel이 바뀌었으면 비운다
void selectAll();
enum AlignOp { AO_LEFT, AO_HCENTER, AO_RIGHT, AO_TOP, AO_VCENTER, AO_BOTTOM, AO_DIST_H, AO_DIST_V, AO_SAME_W, AO_SAME_H, AO_COUNT };
const char* alignOpKo(int op);
bool alignOpReady(int op);             // 지금 선택으로 할 수 있는가
void alignSelection(int op);
void alignIcon(ImDrawList* dl, ImVec2 c, int op, ImU32 col);
void lockIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col, bool locked);
void toggleLockSelected();
void toggleHideSelected();
void nudgeSelected(int dx, int dy);
void copySelected(bool cut);
void pasteClip();
bool clipEmpty();
bool moveSubtree(Screen& s, int id, int target, int mode);  // 0 앞, 1 뒤, 2 안으로
extern const float kScales[];
extern const char* kScaleTxt[];   // 표제란의 척도 표기("3 : 2")
extern const char* kScalePct[];   // 막대와 메뉴의 배율 표기("150%")
extern const int kScaleCount;

// ── 제도 도구 / 컨트롤 ──
ImU32 alpha(ImU32 c, float a);
float easeOut(float t);
float textW(ImFont* f, float size, const char* s, float tracking = 0.f);
float textH(ImFont* f, float size);
void  pushFont(ImFont* f, float size);   // size = em(px)
std::string ellipsize(ImFont* f, float size, const std::string& s, float maxw);
void  textAt(ImDrawList* dl, ImFont* f, float size, ImVec2 pos, ImU32 c, const char* s, float tracking = 0.f);
void  textRot(ImDrawList* dl, ImFont* f, float size, ImVec2 center, ImU32 c, const char* s, float angle);
void  rotateVerts(ImDrawList* dl, int start, ImVec2 center, float angle);
void  hline(ImDrawList* dl, float x0, float x1, float y, ImU32 c, float th = 1.f);   // 픽셀에 맞춘 실선
void  vline(ImDrawList* dl, float x, float y0, float y1, ImU32 c, float th = 1.f);
void  dashLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float dash, float gap, float th = 1.f);
void  dashRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float dash, float gap);
void  arrowHead(ImDrawList* dl, ImVec2 tip, ImVec2 dir, ImU32 c);
void  dimH(ImDrawList* dl, float x1, float x2, float y, float extFrom, const char* txt, ImU32 c, float t);
void  dimV(ImDrawList* dl, float y1, float y2, float x, float extFrom, const char* txt, ImU32 c, float t);
void  revisionCloud(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float r, float th);
void  stamp(ImDrawList* dl, ImVec2 center, float r, const char* top, const char* bottom, float angle, float a);

// 화면의 작은 선 아이콘(16px 안팎). 섹션 머리와 속성 패널의 바로가기 줄이 쓴다. 앞의 여섯은 위젯 속성의 섹션 순서
enum UiIcon { UI_SIZE, UI_SETTINGS, UI_STYLE, UI_EVENT, UI_MOTION, UI_ADVANCED,
              UI_WIDGETS, UI_TREE, UI_SHEET, UI_DOC, UI_VAR, UI_COLOR, UI_LANG, UI_COMP, UI_FONT, UI_VIEW, UI_HAND, UI_LOG, UI_ALIGN,
              UI_FLOW, UI_TIMER, UI_BRANCH, UI_SWITCH, UI_DELAY, UI_LOOP, UI_COUNTER, UI_ACTION, UI_GOTO, UI_CALL, UI_NOTE, UI_PLAY, UI_STOP, UI_ICON_COUNT };
void  uiIcon(ImDrawList* dl, int kind, ImVec2 c, ImU32 col, float scale = 1.f);
int   sectionIconFor(const char* title);   // 섹션 제목에 맞는 아이콘(없으면 -1)
bool  sectionHeader(const char* num, const char* title, const char* aside = nullptr, bool fold = true, const char* tip = nullptr, bool startFolded = false);   // 펼쳐져 있으면 true. tip: 머리에 올리면 보이는 한 줄
void  sectionUnfold(const char* num, const char* title);   // 접힌 섹션을 편다(같은 창 안에서 부른다)
bool  headerPlus(const char* id, ImVec2 hp, float W, const char* count, const char* tip);   // 섹션 머리 오른쪽의 개수와 + 단추. hp: sectionHeader를 부르기 전의 자리
bool  describedItem(const char* name, const char* what, bool mark, bool selected);          // comboField 안의 줄: 이름 · 한 줄 설명
void  describedItemsWidth(const char* const* names, const char* const* whats, int n);       // 그 목록의 폭을 미리 잡는다
void  fieldLabel(const char* label, bool mark = false);
int   scrubInt(const char* id, const char* label, int* v, int vmin, int vmax, float width, bool dim = false);
int   scrubFloat(const char* id, const char* label, double* v, double vmin, double vmax, int decimals, float width, bool dim = false);   // 실수: decimals 자리까지
bool  lineButton(const char* label, ImVec2 size, int kind = 0, const char* hint = nullptr);
bool  textLink(const char* label, ImU32 c = col::ink2);
int   colorField(const char* id, int* rgb, bool set, int themeVal, float width, bool resettable = true);
bool  segTabs(const char* id, const char* const* items, int n, int* sel, const bool* marks = nullptr);
bool  toggleField(const char* id, bool* v);
bool  alignPicker(const char* id, int* a);
int   fieldText(const char* id, std::string* s, float width, const char* hint = nullptr);   // 1 편집 중, 2 확정
int   fieldMultiline(const char* id, std::string* s, float width, float height);
bool  comboField(const char* id, const char* preview, float width);
void  endComboField();   // comboField가 열렸을 때 EndCombo 대신
void  tooltip(const char* text, const char* shortcut = nullptr);
void  gap(float h);                      // 세로 빈칸
void  noteText(const char* t);           // 보조 설명 글(줄바꿈)
void  handleField(int r, const std::string& note);   // 입력 칸 결과 r: 1 편집 중, 2 확정
void  styleImGui();

// ── 화면 영역 ──
const ImFontLoader* vellumFontLoader();
void uiInit(float dpi, const std::string& assetsDir);
void uiFrame();
bool uiWantsAnimation();
const double kAgentHold = 5.0;   // 에이전트의 마지막 명령 뒤 "에이전트 연결됨"을 남겨 두는 초(마지막 1초는 흐려진다)
void drawCanvas(ImVec2 pos, ImVec2 size);
void drawTopBar(ImVec2 pos, ImVec2 size);
void drawSheetBar(ImVec2 pos, ImVec2 size);   // 도면 바로 위: 시트 탭과 배율
void drawLeft(ImVec2 pos, ImVec2 size);
void drawRight(ImVec2 pos, ImVec2 size);
void drawStatus(ImVec2 pos, ImVec2 size);
void modeSwitch(float& rx, ImVec2 p, ImVec2 sz);                 // 위쪽 막대: 도면 | 로직 전환
bool runButton(float& rx, ImVec2 p, ImVec2 sz, bool running);    // 위쪽 막대: 시뮬레이터 시작 / 정지
void drawLogicZoom(float& rx, float cy);                         // 시트 탭 줄: 로직 캔버스의 배율(클릭하면 전체 보기)
void drawModals();

// ── 시운전 (ui_sim.cpp) ──
void simToggle();
void simFrame();                                    // 매 프레임: 단축키와 글자 입력
void simCanvas(ImDrawList* dl, bool hover, ImVec2 dev, ImVec2 devA, ImVec2 devB, float zoom);   // 누름 전달과 손가락 자국
void drawSimTop(ImVec2 pos, ImVec2 size);
void drawSimLeft(ImVec2 pos, ImVec2 size);
void drawSimRight(ImVec2 pos, ImVec2 size);
void drawSimStatus(ImVec2 pos, ImVec2 size);
void drawScaleBox(float& rx, float cy);
bool statusToggle(const char* id, const char* label, bool on, const char* tip, const char* key);
