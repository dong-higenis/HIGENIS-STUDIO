// Higenis Studio for LVGL — 데이터 모델: 위젯 형식 표, 도면 구조, 트리 조작
#pragma once
#include <climits>
#include <functional>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

enum class WType : int {
    Container, Label, Button, Switch, Checkbox, Slider, Bar, Arc,
    Dropdown, Roller, Textarea, Led, Spinner, Image,
    Modal, Tabview, TabPage,          // 모달 창: 화면 전체를 덮는 어두운 막(안에 위젯). 탭 뷰: 탭 페이지(TabPage)만 담는다
    Keyboard, Qrcode, Scale, Chart,   // 키보드: value 0 글자·1 숫자, text 연결 텍스트 영역(비면 누른 텍스트 영역), checked 누를 때만 보이기
                                      // QR 코드: text 내용, color 점 색. 스케일(lv_scale): min~max, value 바늘, checked 바늘, color 바늘 색
                                      // 차트: value 0 라인·1 바, text2 값("20,45,30"), min~max, color 선 색
    AnimImg,       // 애니메이션 이미지(lv_animimg): text2 이미지 이름(한 줄에 하나), minv 맞추기, x2.animMs 재생 시간, checked 무한 반복
    ButtonMatrix,  // 버튼 매트릭스: text2 버튼(줄은 행, '|'로 나눔), checked 단일 체크
    Calendar,      // 캘린더: text 오늘 날짜("2026-12-02"), text2 강조 날짜들, x2.calHeader 0 없음·1 화살표·2 드롭다운, checked 한글 요일
    Canvas,        // 캔버스: color 바탕색(그리기는 사용자 코드)
    ImageButton,   // 이미지 버튼: text 평소 그림, text2 눌린 그림(비면 평소 그림), minv 맞추기
    // 스케일의 text: 이미지 바늘의 이미지 이름(비면 선 바늘). x2.tabSize 바늘 두께, x2.pivotX 회전축(길이의 %)
    Line,          // 선: text2 점("0,50 40,10"), color 선 색, value 두께, checked 둥근 끝
    List,          // 목록: text2 항목(한 줄에 하나, "# "로 시작하면 소제목, 맨 앞 기호는 아이콘)
    Menu, MenuPage,// 메뉴: text 첫 화면 제목, checked 사이드바, x2.tabSize 헤더 높이. 메뉴 페이지: text 제목(메뉴에만 놓인다)
    Msgbox,        // 메시지 박스: text 제목, text2 텍스트, text3 푸터 버튼(한 줄에 하나), checked 닫기(X), x2.btnClose 버튼 클릭 시 숨김
    Span,          // 스팬: text 스팬 글자(한 줄에 하나), text2 스팬 스타일(줄마다 "RRGGBB 크기 꾸밈", 색 "-"는 물려받기)
    Spinbox,       // 스핀박스: value·min·max, x2.digits 자리 수, x2.decimals 소수 자리, checked 끝에서 돌아가기
    Table,         // 표: text2 칸(줄은 행, '|'로 나눔)
    Tileview, Tile,// 타일 뷰: checked 세로로 넘기기, value 처음 타일. 타일: text 이름(타일 뷰에만 놓인다)
    Win,           // 윈도우: text 제목, checked 닫기 버튼, x2.tabSize 헤더 높이. 안의 위젯은 콘텐츠 영역에 놓인다
    Count
};

struct TypeInfo {
    const char* key;      // 저장/코드용 키: "button"
    const char* ko;       // 템플릿 표기: "버튼"
    const char* abbr;     // 부품표 약어: "btn"
    const char* creator;  // LVGL 생성 함수
    int defW, defH;
    bool canParent;       // 자식을 가질 수 있는가
    bool touch;           // 터치 대상(검도: 최소 크기)
};
const TypeInfo& typeInfo(WType t);
int typeFromKey(const char* key);
bool inPalette(WType t);              // 위젯 목록에 나오는가(탭 페이지는 탭 뷰에서 만든다)

// 앞의 다섯은 상태 탭, 나머지는 "다른 상태"에서 고른다. 순서는 저장 형식과 상관없다(키 이름으로 저장)
enum StateIdx { ST_DEFAULT, ST_PRESSED, ST_CHECKED, ST_FOCUSED, ST_DISABLED,
                ST_HOVERED, ST_FOCUS_KEY, ST_EDITED, ST_SCROLLED, ST_USER_1, ST_USER_2, ST_USER_3, ST_USER_4, ST_COUNT };
enum { ST_TABS = 5 };
const char* stateKo(int s);
const char* stateLv(int s);
const char* stateKey(int s);

enum StyleProp { SP_BG_COLOR, SP_BG_OPA, SP_BORDER_COLOR, SP_BORDER_WIDTH, SP_RADIUS,
                 SP_TEXT_COLOR, SP_TEXT_FONT, SP_PAD, SP_SHADOW, SP_ARC_COLOR, SP_ARC_WIDTH,
                 SP_OPA, SP_TEXT_OPA, SP_FACE, SP_LETTER, SP_LINE, SP_TALIGN, SP_DECOR, SP_IMG_OPA, SP_IMG_TINT, SP_IMG_TINT_OPA,
                 SP_GRAD_COLOR, SP_GRAD_DIR,
                 // 아래는 LVGL 스타일 이름 그대로(lv_obj_set_style_이름)
                 SP_PAD_TOP, SP_PAD_BOTTOM, SP_PAD_LEFT, SP_PAD_RIGHT, SP_PAD_ROW, SP_PAD_COLUMN,
                 SP_MARGIN_TOP, SP_MARGIN_BOTTOM, SP_MARGIN_LEFT, SP_MARGIN_RIGHT,
                 SP_BG_MAIN_STOP, SP_BG_GRAD_STOP, SP_BG_MAIN_OPA, SP_BG_GRAD_OPA,
                 SP_BG_IMAGE_SRC, SP_BG_IMAGE_OPA, SP_BG_IMAGE_RECOLOR, SP_BG_IMAGE_RECOLOR_OPA, SP_BG_IMAGE_TILED,
                 SP_BORDER_OPA, SP_BORDER_SIDE, SP_BORDER_POST,
                 SP_OUTLINE_WIDTH, SP_OUTLINE_COLOR, SP_OUTLINE_OPA, SP_OUTLINE_PAD,
                 SP_SHADOW_OFS_X, SP_SHADOW_OFS_Y, SP_SHADOW_SPREAD, SP_SHADOW_COLOR, SP_SHADOW_OPA,
                 SP_LINE_WIDTH, SP_LINE_DASH_WIDTH, SP_LINE_DASH_GAP, SP_LINE_ROUNDED, SP_LINE_COLOR, SP_LINE_OPA,
                 SP_ARC_ROUNDED, SP_ARC_OPA,
                 SP_TR_WIDTH, SP_TR_HEIGHT, SP_TRANSLATE_X, SP_TRANSLATE_Y, SP_TR_SCALE_X, SP_TR_SCALE_Y, SP_TR_ROTATION,
                 SP_TR_PIVOT_X, SP_TR_PIVOT_Y, SP_TR_SKEW_X, SP_TR_SKEW_Y,
                 SP_CLIP_CORNER, SP_OPA_LAYERED, SP_COLOR_FILTER_OPA, SP_BLEND_MODE, SP_BASE_DIR, SP_ANIM_DURATION, SP_TRANSITION,
                 SP_COUNT };
enum { SP_FIRST_LV = SP_PAD_TOP };    // 여기부터는 LVGL 스타일 속성 하나에 그대로 대응한다
// SK_SCALE: 256이 100%, SK_DEG10: 0.1°, SK_IMAGE: 그림 이름(StyleSet::Item::s), SK_ENUM: opts 가운데 하나
enum StyleKind { SK_NUM, SK_COLOR, SK_PCT, SK_FONT, SK_FACE, SK_ALIGN, SK_DECOR, SK_GRAD, SK_BOOL, SK_ENUM, SK_IMAGE, SK_SCALE, SK_DEG10, SK_MS };
struct EnumOpt { int v; const char* ko; const char* c; };
struct StylePropInfo { const char* key; const char* ko; bool color; int minv, maxv; int kind = SK_NUM; const EnumOpt* opts = nullptr; int optCount = 0; };
int stateFromKey(const std::string& key);   // 없으면 -1
int propFromKey(const std::string& key);    // 없으면 -1
const char* enumC(int p, int v);            // SK_ENUM 값의 C 이름
const char* enumKo(int p, int v);
bool partShown(int part, WType t);           // 이 형식에 있는 파트인가
bool stylePartShown(int p, WType t, int part);   // 그 파트에서 속성 칸을 보여 주는가
const StylePropInfo& stylePropInfo(int p);
bool radiusOnIndicator(WType t);      // 모서리를 값 부분에도 함께 주는 형식
bool styleApplies(int p, WType t);   // 이 형식에 뜻이 있는 속성인가
bool styleShown(int p, WType t);     // 속성 칸을 보여 줄 형식인가
extern const int kFontSizes[];
extern const int kFontSizeCount;

// LVGL 내장 기호 (LV_SYMBOL_*)
struct SymbolInfo { const char* macro; uint32_t cp; const char* ko; };
extern const SymbolInfo kSymbols[];
extern const int kSymbolCount;
const SymbolInfo* symbolOf(uint32_t cp);

// 이벤트: 저장 키는 LVGL 이름의 소문자. 앞 일곱은 예전 순서 그대로
enum EventCode { EV_CLICKED, EV_PRESSED, EV_RELEASED, EV_LONG_PRESSED, EV_VALUE_CHANGED,
                 EV_FOCUSED, EV_DEFOCUSED,
                 EV_PRESSING, EV_PRESS_LOST, EV_SHORT_CLICKED, EV_SINGLE_CLICKED, EV_DOUBLE_CLICKED, EV_TRIPLE_CLICKED, EV_LONG_PRESSED_REPEAT,
                 EV_SCROLL_BEGIN, EV_SCROLL, EV_SCROLL_END,
                 EV_GESTURE, EV_GESTURE_LEFT, EV_GESTURE_RIGHT, EV_GESTURE_UP, EV_GESTURE_DOWN,
                 EV_KEY, EV_ROTARY, EV_LEAVE, EV_HOVER_OVER, EV_HOVER_LEAVE,
                 EV_READY, EV_CANCEL, EV_INSERT, EV_CHECKED, EV_UNCHECKED,
                 EV_SIZE_CHANGED, EV_STYLE_CHANGED, EV_LAYOUT_CHANGED, EV_CHILD_CHANGED, EV_DELETE,
                 EV_SCREEN_LOAD_START, EV_SCREEN_LOADED, EV_SCREEN_UNLOAD_START, EV_SCREEN_UNLOADED,
                 EV_COUNT };
// 목록에 보이는 묶음(구분선으로 나눈다)
enum { EG_PRESS, EG_SCROLL, EG_GESTURE, EG_INPUT, EG_WIDGET, EG_OBJECT, EG_SCREEN };
struct EventInfo {
    const char* name;      // CLICKED (화면에 그대로)
    const char* key;       // clicked (저장)
    const char* lv;        // 실제로 등록하는 LVGL 코드. GESTURE_LEFT는 LV_EVENT_GESTURE, CHECKED는 LV_EVENT_VALUE_CHANGED
    const char* filter;    // 그 코드에서 이 이벤트만 걸러 내는 C 조건(e는 lv_event_t *). 없으면 nullptr
    const char* what;      // 한 줄 설명
    int group;             // EG_*
    int minor;             // 필요한 LVGL 9.x (1이면 9.1)
};
const EventInfo& eventInfo(int e);
extern const int kEventOrder[EV_COUNT];   // 목록 순서
bool eventForSheet(int e);   // 시트(화면 객체)의 이벤트로 고를 수 있는가
bool eventForWidget(int e);  // 위젯의 이벤트로 고를 수 있는가
const char* eventLv(int e);
const char* eventKey(int e);
const char* eventKo(int e);

struct StyleVal { bool set = false; int v = 0; };
// 스타일 값 모음: 파트 × 상태 × 속성 가운데 정한 것만 담는다(히스토리가 도면을 통째로 들고 있어서 가볍게)
enum StylePart { PT_MAIN, PT_INDICATOR, PT_KNOB, PT_SELECTED, PT_ITEMS, PT_SCROLLBAR, PT_CURSOR, PT_COUNT };
const char* partName(int part);       // MAIN INDICATOR …
const char* partLv(int part);         // LV_PART_MAIN …
struct StyleSet {
    struct Item { uint32_t key; int v; std::string s; };   // s: 그림 이름(배경 그림 등)
    std::vector<Item> items;          // key 순
    static uint32_t key(int st, int p, int part) { return (uint32_t)part << 16 | (uint32_t)st << 8 | (uint32_t)p; }
    static int partOf(uint32_t k) { return (int)(k >> 16); }
    static int stateOf(uint32_t k) { return (int)((k >> 8) & 255); }
    static int propOf(uint32_t k) { return (int)(k & 255); }
    const Item* find(uint32_t k) const;
    const Item* find(int st, int p, int part = PT_MAIN) const { return find(key(st, p, part)); }
    bool has(int st, int p, int part = PT_MAIN) const { return find(st, p, part) != nullptr; }
    StyleVal get(int st, int p, int part = PT_MAIN) const { const Item* i = find(st, p, part); return i ? StyleVal{true, i->v} : StyleVal{}; }
    int value(int st, int p, int def, int part = PT_MAIN) const { const Item* i = find(st, p, part); return i ? i->v : def; }
    std::string str(int st, int p, int part = PT_MAIN) const { const Item* i = find(st, p, part); return i ? i->s : std::string(); }
    void set(int st, int p, int v, int part = PT_MAIN) { setKey(key(st, p, part), v); }
    void setStr(int st, int p, const std::string& s, int part = PT_MAIN);
    void setKey(uint32_t k, int v, const std::string& s = std::string());
    void put(int st, int p, StyleVal v, int part = PT_MAIN) { if (v.set) set(st, p, v.v, part); else unset(st, p, part); }
    void unset(int st, int p, int part = PT_MAIN) { unsetKey(key(st, p, part)); }
    void unsetKey(uint32_t k);
    bool empty() const { return items.empty(); }
    bool any(int part, int st) const;   // 그 파트·상태에 정한 것이 있는가
    bool operator==(const StyleSet& o) const;
};
bool sameItem(const StyleSet::Item* a, const StyleSet::Item* b);   // 둘 다 없거나 값이 같다
std::vector<uint32_t> styleKeys(const StyleSet& a, const StyleSet& b);   // 두 모음에 있는 키(겹침 없이, 순서대로)
// 시트를 옮길 때의 전환 효과 (LV_SCREEN_LOAD_ANIM_*)
enum TransKind { TR_NONE, TR_FADE, TR_MOVE_LEFT, TR_MOVE_RIGHT, TR_MOVE_TOP, TR_MOVE_BOTTOM,
                 TR_OVER_LEFT, TR_OVER_RIGHT, TR_OVER_TOP, TR_OVER_BOTTOM,
                 TR_FADE_OUT, TR_OUT_LEFT, TR_OUT_RIGHT, TR_OUT_TOP, TR_OUT_BOTTOM, TR_COUNT };
const char* transKo(int t);
const char* transKey(int t);
const char* transLv(int t);
const char* transWhat(int t);         // 한 줄 설명
extern const int kTransOrder[TR_COUNT];   // 목록 순서
// 이벤트의 이동에서 "이전 시트": 화면 스택에서 하나 꺼낸다
extern const char* const kGoBack;
// 코드 없이 하는 동작: 같은 시트의 위젯이나 변수를 바꾼다. 저장은 키로 하므로 뒤에 더한다
enum ActKind { ACT_NONE, ACT_SHOW, ACT_HIDE, ACT_TOGGLE_SHOW, ACT_CHECK, ACT_UNCHECK, ACT_TOGGLE_CHECK, ACT_SET_VALUE, ACT_ADD_VALUE,
               ACT_VAR_SET, ACT_VAR_ADD, ACT_VAR_TOGGLE,
               ACT_STYLE_ADD, ACT_STYLE_REMOVE,   // 대상 위젯에 공유 스타일(var에 이름) 추가·제거
               ACT_THEME,                         // 색 테마 변경(val: 테마 번호)
               ACT_FLAG_ADD, ACT_FLAG_REMOVE,     // prop: kObjFlags 번호
               ACT_STATE_ADD, ACT_STATE_REMOVE,   // prop: kObjStates 번호
               ACT_SET_TEXT,                      // expr: 텍스트(\n은 줄바꿈)
               ACT_SET_PROP, ACT_ANIM_PROP,       // prop: AP_*, 값 val 또는 식 expr. 애니메이션은 dur ms, ease
               ACT_KB_TEXTAREA,                   // 키보드(target)를 텍스트 영역(target2)에 연결
               ACT_COUNT };
extern const int kActOrder[];         // 목록 순서. -1은 구분선
extern const int kActOrderCount;
const char* actKo(int a);
const char* actKey(int a);
const char* actWhat(int a);           // 한 줄 설명
bool actOnVar(int a);        // 대상이 변수인가(아니면 위젯)
bool actUsesVal(int a);      // 값 칸이 있는가
bool actUsesStyle(int a);    // 공유 스타일을 고르는가(var에 이름)
bool actUsesExpr(int a);     // 값 칸에 식을 쓸 수 있는가(변수 동작, 속성 설정·애니메이션)
// 동작으로 바꾸는 속성(lv_obj_set_x … lv_image_set_scale)
enum ActProp { AP_X, AP_Y, AP_WIDTH, AP_HEIGHT, AP_OPA, AP_ROTATION, AP_SCALE, AP_COUNT };
const char* apKo(int p);              // X Y 너비 높이 불투명도 회전 스케일
const char* apKey(int p);
const char* apWhat(int p);            // 단위 설명
bool apFits(int p, WType t);          // 회전·스케일은 이미지만
bool actFitsType(int act, WType t);   // 이 동작을 이 형식의 위젯에 할 수 있는가    // 공유 스타일을 고르는가(var에 이름)
struct EventBind {
    int code = EV_CLICKED;
    std::string cb, go;               // go: 옮겨 갈 시트 이름(비면 없음)
    int anim = TR_NONE, animMs = 300; // go의 전환 효과
    int act = ACT_NONE;
    int target = 0;                   // 동작 대상 위젯 id(같은 시트)
    std::string var;                  // 동작 대상 변수
    int val = 0;
    std::string expr;                 // 변수·속성 동작의 값: 식(temp + 5). 문자열 변수와 텍스트 설정은 텍스트 그대로. 비면 val
    int animDelay = 0;                // go의 전환 지연 ms
    int prop = 0;                     // 플래그·상태 번호나 속성(AP_*)
    int dur = 500, ease = 1;          // 속성 애니메이션: 시간 ms, 이징(ME_*)
    int target2 = 0;                  // 둘째 대상 위젯 id(키보드 연결의 텍스트 영역)
};

// 상태 조건: 변수 값에 따라 플래그·상태를 켜고 끈다(lv_obj_bind_flag_if_*, lv_obj_bind_state_if_*)
enum { SB_HIDDEN, SB_CLICKABLE, SB_CHECKED, SB_DISABLED, SB_COUNT };
enum { SBO_EQ, SBO_NE, SBO_GT, SBO_GE, SBO_LT, SBO_LE, SBO_COUNT };
struct StateBind {
    std::string var;                  // 비면 없음
    int op = SBO_EQ, val = 0;
    bool operator==(const StateBind& o) const { return var == o.var && op == o.op && val == o.val; }
};
const char* sbKey(int what);          // hidden clickable checked disabled
const char* sbLv(int what);           // LV_OBJ_FLAG_HIDDEN … LV_STATE_DISABLED
bool sbIsState(int what);
const char* sboKey(int op);           // eq ne gt ge lt le
const char* sboSym(int op);           // == != > >= < <=

// LVGL 객체 플래그·상태. 비트 순서는 저장 형식이라 바꾸지 않는다
struct LvName { const char* name; const char* ko; };   // LV_OBJ_FLAG_·LV_STATE_ 뒤의 이름, 설명
extern const LvName kObjFlags[];
extern const int kObjFlagCount;
extern const LvName kObjStates[];
extern const int kObjStateCount;
enum { OF_CLICKABLE = 0, OF_CHECKABLE = 2, OF_SCROLLABLE = 3 };
enum { OS_CHECKED = 0, OS_DISABLED = 1 };
bool checkedIsField(WType t);         // 체크됨을 설정(checked)으로 정하는 형식(스위치·체크박스)

// 그림을 장치에 넣기 전에 미리 손보는 것(실행 중 부담 없음)
struct ImageFx {
    int focusX = 50, focusY = 50;     // 채움일 때 보이는 자리(%)
    int blur = 0, bright = 0, sat = 0, shade = 0, shadeDir = 0, crisp = 0, cut = 0;
    bool operator==(const ImageFx& o) const {
        return focusX == o.focusX && focusY == o.focusY && blur == o.blur && bright == o.bright && sat == o.sat && shade == o.shade && shadeDir == o.shadeDir && crisp == o.crisp && cut == o.cut;
    }
};
// 형식에 따라 쓰는 덧붙임
struct Extra {
    int longMode = 0;                 // 라벨 롱 모드: 0 줄바꿈(WRAP), 1 말줄임(DOTS), 2 순환 스크롤(SCROLL_CIRCULAR), 3 자르기(CLIP), 4 스크롤(SCROLL)
    int fx = 0, fxSize = 2, fxDx = 1, fxDy = 2, fxColor = 0x000000, fxOpa = 220;   // 글자 꾸밈
    int group = 0;                    // 컨테이너: 묶음. 도면에서 안의 위젯을 클릭하면 이 컨테이너가 선택되어 통째로 움직인다(더블클릭하면 안으로)
    int flex = 0;                     // 컨테이너 레이아웃: 0 없음, Flex 1 ROW, 2 COLUMN, 3 ROW_WRAP, 4 COLUMN_WRAP, 5 Grid(열은 text2, 행은 text3)
    int flexRev = 0;                  // Flex: 반대 방향(_REVERSE)
    int flexTrack = 0;                // Flex 줄바꿈: 트랙 정렬(0 교차 축 정렬과 같게, 1부터 START CENTER END SPACE_BETWEEN SPACE_EVENLY SPACE_AROUND)
    int newTrack = 0;                 // Flex 안의 위젯: 여기서 새 줄(FLEX_IN_NEW_TRACK)
    int gridColAlign = 0, gridRowAlign = 0;   // Grid: 트랙 정렬 0 START 1 CENTER 2 END 3 SPACE_EVENLY 4 SPACE_AROUND 5 SPACE_BETWEEN
    int cellCol = 0, cellRow = 0, cellColSpan = 1, cellRowSpan = 1;   // Grid 안의 위젯: 셀 자리와 스팬
    int cellX = 0, cellY = 0;         // Grid 안의 위젯: 셀 안 정렬 0 START 1 CENTER 2 END 3 STRETCH
    int flexMain = 0, flexCross = 0;  // 주축: 처음 가운데 끝 사이 고르게 둘레 / 교차축: 처음 가운데 끝
    int flexGap = 8;                  // 위젯 사이 간격
    int grow = 0;                     // 배치 안에서 남는 자리를 나눠 갖는 몫
    int tabPos = 0;                   // 탭 뷰: 탭 바 위치 0 위, 1 아래, 2 왼쪽, 3 오른쪽, 4 없음(밀어서 넘기기)
    int tabSize = 40;                 // 탭 뷰: 탭 바 두께(위·아래면 높이, 왼쪽·오른쪽이면 너비). 메뉴·윈도우: 헤더 높이
    int animMs = 1000;                // 애니메이션 이미지: 재생 시간
    int calHeader = 1;                // 달력 머리: 0 없음, 1 화살표, 2 드롭다운
    int digits = 4, decimals = 0;     // 스핀박스: 자리 수, 그 가운데 소수 자리
    int btnClose = 1;                 // 메시지 박스: 버튼 클릭 시 숨김
    int arcMode = 0;                  // 아크: 0 보통, 1 가운데에서 양쪽, 2 거꾸로
    int arcBgStart = 135, arcBgEnd = 45, arcRot = 0;   // 아크: 바탕 호의 시작·끝 각도, 전체 회전
    int barMode = 0, startValue = 0;  // 바·슬라이더: 0 일반, 1 대칭(0에서 양쪽), 2 범위(startValue~value)
    int pwd = 0, maxLen = 0;          // 텍스트 영역: 비밀번호 모드, 최대 길이(0 제한 없음). 허용 문자는 text3
    int ddDir = 0;                    // 드롭다운 방향: 0 아래, 1 위, 2 왼쪽, 3 오른쪽
    int rollInf = 0;                  // 롤러 모드: 0 일반, 1 무한
    int imgRot = 0, imgScale = 100;   // 이미지: 실행 중 회전(도), 확대(%)
    int pivotX = 50, pivotY = 50;     // 이미지: 회전·확대 중심(위젯 안 %)
    int sclMode = 0;                  // 스케일: 0 둥근 안쪽, 1 둥근 바깥, 2 가로(숫자 아래), 3 가로(숫자 위), 4 세로(숫자 왼쪽), 5 세로(숫자 오른쪽)
    int ticks = 21, major = 5;        // 스케일: 눈금 수, 굵은 눈금 간격
    int sclAngle = 270, sclRot = 135; // 스케일: 둥근 눈금의 각도 범위와 시작 각도
    int sclLabels = 1;                // 스케일: 숫자 보이기. 글자는 text2(한 줄에 하나), 색 구간은 text3("최소 최대 RRGGBB")
    int divH = 3, divV = 5;           // 차트: 가로·세로 구분선 수
    int recolor = 0;                  // 라벨: 글자 안의 #RRGGBB 글자# 색 바꾸기
    int spanOverflow = 0, spanLines = 0, spanIndent = 0;   // 스팬: 오버플로 0 자르기·1 말줄임, 최대 줄 수(0 제한 없음), 첫 줄 들여쓰기
    int tileCols = 0;                 // 타일 뷰: 한 줄에 놓을 타일 수(0이면 한 줄로 길게)
    int step = 1;                     // 스핀박스: 한 번에 바뀌는 크기(1, 10, 100 …)
    // 모든 위젯 공통
    int ux = 0, uy = 0, uw = 0, uh = 0;       // X·Y·W·H 단위: 0 px, 1 %(부모 콘텐츠 영역 기준, lv_pct)
    int pcx = 0, pcy = 0, pcw = 100, pch = 100;   // % 단위일 때의 값. px 칸(x, y, w, h)은 마지막으로 그린 크기
    int minW = 0, maxW = 0, minH = 0, maxH = 0;   // 최소·최대 크기 px(0 없음)
    int flagsOn = 0, flagsOff = 0;    // 플래그(kObjFlags 순서의 비트): 켬·끔. 둘 다 아니면 LVGL 기본
    int states = 0;                   // 시작 상태(kObjStates 순서의 비트)
    int sbMode = 0;                   // 스크롤바 모드: 0 기본, 1 OFF, 2 ON, 3 ACTIVE, 4 AUTO
    int scrDir = 0;                   // 스크롤 방향: 0 기본, 1 NONE, 2 LEFT, 3 RIGHT, 4 TOP, 5 BOTTOM, 6 HOR, 7 VER, 8 ALL
    int snapX = 0, snapY = 0;         // 스크롤 스냅: 0 기본, 1 NONE, 2 START, 3 END, 4 CENTER
    int seenX = INT_MIN, seenY = INT_MIN, seenW = INT_MIN, seenH = INT_MIN;   // 저장 안 함: % 단위를 맞춘 뒤의 px(다르면 사용자가 px를 바꾼 것)
    ImageFx img;
};
struct ExtraField { const char* key; int& (*get)(Extra&); int minv, maxv; };

// 움직임: 시트가 뜬 때(숨어 있던 위젯은 '보이기'로 나타난 때)부터 delay ms 뒤에 dur ms 동안. 미리보기(도면)는 움직임 없이 놓인 모습, 시운전과 내보낸 코드에서 움직인다
enum MotionKind { MO_FADE_IN, MO_SLIDE_IN, MO_GROW, MO_WIPE, MO_TYPE, MO_FADE_OUT, MO_SLIDE_OUT, MO_SHRINK,
                  MO_PULSE, MO_BLINK, MO_SPIN, MO_COUNT };
enum MotionEase { ME_LINEAR, ME_OUT, ME_IN_OUT, ME_OVERSHOOT, ME_BOUNCE, ME_COUNT };
struct Motion {
    int kind = MO_FADE_IN;
    int delay = 0, dur = 500;
    int ease = ME_OUT;
    int dir = 3;                      // 0 왼쪽 1 오른쪽 2 위 3 아래 (밀려오기: 어디서, 밀려나기: 어디로, 펼치기: 어디서부터)
    int amount = 40;                  // 밀기: 거리 px, 커지기·작아지기: 시작 크기 %, 두근: 부푸는 %, 돌기: 도
    bool repeat = false;              // 계속 되풀이(돌기·깜빡이기 말고는 갔다가 돌아온다)
    bool operator==(const Motion& o) const {
        return kind == o.kind && delay == o.delay && dur == o.dur && ease == o.ease && dir == o.dir && amount == o.amount && repeat == o.repeat;
    }
};
struct MotionInfo { const char* key; const char* ko; const char* macro; bool enter, exit, loop, usesDir; const char* amountKo; int amountMin, amountMax, defAmount, defDur, defEase; };
const MotionInfo& motionInfo(int k);
const char* motionEaseKo(int e);
const char* motionEaseKey(int e);
const char* motionEaseMacro(int e);
const char* motionDirKo(int kind, int dir);
const char* motionDirMacro(int dir);
Motion defaultMotion(int kind);
int  motionEnd(const Motion& m);      // 끝나는 때(ms). 되풀이는 시작 + 한 번
bool motionApplies(int kind, WType t);
extern const ExtraField kExtraFields[];
extern const int kExtraFieldCount;

struct Widget {
    int id = 0, parent = 0;           // parent 0 = 화면
    WType type = WType::Container;
    std::string name;
    int x = 0, y = 0, w = 100, h = 40;
    int align = 0;                    // 0..8 : 좌상 중상 우상 / 좌중 중앙 우중 / 좌하 중하 우하
    bool autoSize = false;
    bool hidden = false;
    bool locked = false;              // 도면에서 끌어 옮기지 않게(내보내기와는 상관없음)
    std::string text, text2;          // 글자 / 자리표시·선택지
    std::string text3;                // 셋째 글자(메시지 박스 버튼, 텍스트 영역 허용 문자, 스케일 섹션, 차트 시리즈 색, 테이블 열 너비, 이미지 버튼 체크 이미지)
    int value = 0, minv = 0, maxv = 100;
    bool checked = false;             // 스위치·체크박스: 체크, LED: 켜짐, 텍스트 영역: 한 줄 모드, 아크: 게이지(손잡이 없음), 모달: 바깥을 누르면 닫기
                                      // value: 탭 뷰는 처음 보이는 탭
    int color = 0x2196F3;             // LED 색
    Extra x2;
    StyleSet style;
    std::vector<EventBind> events;
    std::vector<Motion> motions;
    std::string bind;                 // 값을 묶은 변수 이름(비면 없음)
    std::string bindMin, bindMax;     // 범위(최소·최대)를 따르는 정수 변수
    std::string bindOpts;             // 드롭다운·롤러: 선택지를 따르는 문자열 변수(줄마다 하나)
    std::string bindColor;            // 색을 따르는 색 변수
    int bindColorProp = 0;            // 0 배경색, 1 텍스트 색, 2 테두리 색
    StateBind sb[SB_COUNT];           // 상태 조건
    std::string styleName;            // 연결한 공유 스타일(비면 없음). 값은 style에 그대로 들어 있다
    std::vector<std::string> tr;      // 번역: langs[1..]의 글자(비면 첫 언어 글자를 쓴다)
    std::string compName;             // 컴포넌트 인스턴스의 위젯이면 그 컴포넌트
    int compId = 0;                   // 정의 안의 번호(맨 위는 1)
};

// 로직 플로우: 시트마다 노드와 연결선. 트리거(이벤트, 타이머)에서 시작해 연결선을 따라 차례로 실행한다.
// 실행은 higenis_logic.c(시뮬레이터와 내보낸 코드가 함께 쓴다)
enum LogicKind { LK_EVENT, LK_TIMER, LK_IF, LK_SWITCH, LK_DELAY, LK_LOOP, LK_COUNTER, LK_ACTION, LK_GOTO, LK_CALL, LK_LOG, LK_NOTE, LK_COUNT };   // LK_NOTE: 주석(실행하지 않음)
struct LogicNode {
    int id = 0, kind = LK_ACTION;
    int x = 0, y = 0;                 // 캔버스 자리(px)
    int widget = 0, code = EV_CLICKED;   // 이벤트: 위젯 id(0은 시트)와 이벤트
    int ms = 1000;                    // 타이머 주기, 지연 시간(ms), 카운터 횟수
    bool repeat = true;               // 타이머: 계속(끄면 한 번)
    std::string expr;                 // 조건, 반복 횟수
    std::vector<std::string> cases;   // 스위치: 갈래마다 조건
    std::string var;                  // 반복: 번호(0부터)를 담을 정수 변수(비면 없음)
    std::string text;                 // 함수 이름, 로그 텍스트
    EventBind act;                    // 동작(act, target, var, val, expr …), 시트 이동(go, anim, animMs, animDelay)
};
struct LogicLink { int from = 0, out = 0, to = 0; };   // from 노드의 out번 출력 → to 노드의 입력
const char* lkKo(int k);              // 이벤트 타이머 조건 …
const char* lkKey(int k);             // event timer if …
const char* lkWhat(int k);            // 한 줄 설명
int lkGroup(int k);                   // 0 트리거, 1 판단, 2 순서, 3 실행, 4 메모
bool lkHasInput(int k);               // 트리거와 주석은 입력이 없다
int logicOuts(const LogicNode& n);
std::string logicOutLabel(const LogicNode& n, int out);   // 참·거짓, 반복·끝 … (하나뿐이면 빈 글)

struct Screen {
    std::string name = "screen";
    bool bgSet = false;
    int bg = 0xFFFFFF;
    std::string next;                 // 저절로 넘어갈 시트(비면 없음)
    int nextMs = 0;                   // 뜬 뒤 몇 ms에
    int nextAnim = TR_NONE, nextAnimMs = 300;
    bool keep = false;                // 언로드 시 삭제하지 않음(처음 한 번 만들고 그대로 다시 씀). LVGL auto_del의 반대
    std::vector<EventBind> events;    // 시트(화면 객체)의 이벤트: SCREEN_LOADED, GESTURE …
    std::vector<LogicNode> nodes;     // 로직 플로우
    std::vector<LogicLink> links;
    std::vector<Widget> widgets;      // 전위 순서(부모 → 하위 트리), 같은 부모 안에서는 z 순서
};

struct FontAsset;                     // fontface.h

// 변수: 내보낸 코드에서는 lv_subject_t. 위젯에 묶으면 값이 함께 바뀐다
enum VarKind { VK_INT, VK_FLOAT, VK_BOOL, VK_STRING, VK_COLOR, VK_COUNT };
const char* varKindKo(int k);         // 정수 실수 논리변수 문자열 색
const char* varKindKey(int k);        // int float bool string color
struct Var {
    std::string name;
    int kind = VK_INT;
    int init = 0, minv = 0, maxv = 100;   // 정수·논리변수(0, 1). 색은 init에 0xRRGGBB
    double finit = 0, fmin = 0, fmax = 100;   // 실수
    std::string sinit;                // 문자열: 초깃값(\n은 줄바꿈)
    int len = 32;                     // 문자열: 담을 수 있는 바이트 수
};
bool varNumeric(int kind);            // 정수·실수·논리변수: 식에 쓸 수 있다
std::string unescNl(const std::string& s);   // 문자열 변수의 글: \n을 줄바꿈으로(선택지는 줄마다 하나)
// 공유 스타일: 여러 위젯이 같은 모양을 쓴다. 위젯에는 값이 복사되어 있고, 스타일을 고치면 같은 값이던 곳만 따라 바뀐다
struct SharedStyle { std::string name; StyleSet v; std::string parent; };   // parent: 물려받는 공유 스타일(비면 없음). v에는 이 스타일이 정한 것만
// 팔레트: 이름 붙인 색. 내보낸 코드에서는 UI_COLOR_이름
struct NamedColor { std::string name; int rgb = 0; std::vector<int> alt; };   // alt: 색 테마 1, 2 …의 값(없으면 rgb)

// 도면에 담은 그림. 원본 파일을 그대로 품는다
struct ImageAsset {
    std::string name, file;           // C 이름 / 원래 파일 이름
    int w = 0, h = 0, bytes = 0;
    bool alpha = false;
    std::vector<uint32_t> px;         // BGRA (곱하지 않은 알파)
    std::string b64;                  // 저장용 원본
};

// 아두이노 보드 설정. -1은 쓰지 않음
struct Board {
    int driver = 0, rotation = 1, mhz = 40;             // 0 TFT_eSPI, 1 Adafruit ILI9341, 2 Adafruit ST7789, 3 직접, 4 JD9165 MIPI-DSI(ESP32-P4)
    int sck = 14, mosi = 13, miso = 12, cs = 15, dc = 2, rst = -1, bl = 21, invert = 0;
    int touch = 0, tcs = 33, tirq = 36, tsck = 25, tmosi = 32, tmiso = 39;   // 0 없음, 1 XPT2046, 2 TFT_eSPI, 3 GT911(I²C)
    int tx0 = 200, tx1 = 3700, ty0 = 240, ty1 = 3800, tswap = 0;
    int tsda = 7, tscl = 8, trst = 22, tint = 21;        // GT911
    int buf = 0, dbl = 0, psram = 0, period = 33;
    int sd = 0, sdcs = 5, sdsck = 18, sdmosi = 23, sdmiso = 19, sdmhz = 20;
    int sdmmc = 0, sdclk = 43, sdcmd = 44, sdd0 = 39, sdd1 = 40, sdd2 = 41, sdd3 = 42;   // 1: SDMMC 4비트(ESP32-P4·S3)
};
struct BoardField { const char* key; int Board::*p; };
extern const BoardField kBoardFields[];
extern const int kBoardFieldCount;

struct Document {
    std::string project = "untitled";
    int resW = 480, resH = 272, depth = 16;
    bool dark = false;
    int primary = 0x2196F3;
    bool round = false;               // 원형 화면(가로세로가 같을 때)
    std::string about, credit;        // 표준도 설명과 참고 출처
    std::vector<std::shared_ptr<const ImageAsset>> images;
    std::vector<std::shared_ptr<const FontAsset>> fonts;
    Board board;
    std::vector<Screen> screens;
    int nextId = 1;
    std::vector<Var> vars;
    std::vector<SharedStyle> styles;
    std::vector<NamedColor> colors;
    std::vector<std::string> langs;   // 언어(첫째가 위젯 글자의 언어). 둘 이상이면 번역
    std::vector<std::string> themes;  // 색 테마 이름(첫째가 기본). 둘 이상이면 실행 중에 바꿀 수 있다
    std::vector<Screen> comps;        // 컴포넌트 정의: 이름과 위젯 묶음(번호는 1부터, 맨 위가 1)
    Screen common;                    // 공통 로직: 어느 시트에 있든 앱이 켜져 있는 동안 도는 로직 플로우(nodes·links만 쓴다)
    std::vector<int> guidesV, guidesH;   // 자에서 끌어낸 안내선(장치 px): 세로선의 x, 가로선의 y
};

Document makeDemoDocument();
Document makeEmptyDocument();

int  widgetIndex(const Screen& s, int id);
Widget*       findWidget(Screen& s, int id);
const Widget* findWidget(const Screen& s, int id);
LogicNode* findNode(Screen& s, int id);
const LogicNode* findNode(const Screen& s, int id);
int nodeIndex(const Screen& s, int id);   // 없으면 -1
int addNode(Screen& s, int kind, int x, int y);   // 새 노드(종류마다 알맞은 처음 값). id를 돌려준다
void removeNode(Screen& s, int id);               // 노드와 거기 닿은 연결선
int  widgetDepth(const Screen& s, int id);
int  subtreeEnd(const Screen& s, int index);               // [index, end) 가 하위 트리
// 묶음(x2.group인 컨테이너)은 한 덩어리 그림처럼 크기를 바꾼다: 비율을 지키고 안의 것도 함께 키운다
bool isGroupBox(const Widget& w);
bool keepsSquare(const Widget& w);   // 둥근 스케일: LVGL은 정사각형일 때만 선 바늘을 그린다(lv_scale_set_line_needle_value)
std::vector<Widget> groupKids(const Screen& s, int id);                         // 안의 위젯 전부(묶음 자신은 빼고)
void scaleGroupKids(Screen& s, const std::vector<Widget>& kids0, double k);   // 바꾸기 전 모습(kids0)을 k배로: 자리·크기·선 굵기·글자 크기
bool isAncestor(const Screen& s, int anc, int id);
bool isLastSibling(const Screen& s, int index);
std::string uniqueName(const Screen& s, const std::string& base, int ignoreId = 0);
bool validIdent(const std::string& s);
std::string sanitizeIdent(const std::string& s);
int  addWidget(Document& d, Screen& s, WType t, int parent, int x, int y, int w, int h);
void deleteWidget(Screen& s, int id);
int  duplicateWidget(Document& d, Screen& s, int id);
void renameSheetRefs(Document& d, const std::string& from, const std::string& to);   // 시트 이름이 바뀌면 이동 대상도
const Var* findVar(const Document& d, const std::string& name);
bool bindFits(WType t, int kind);     // 위젯의 값에 이 종류의 변수를 바인딩할 수 있는가
bool rangeBindable(WType t);          // 범위(최소·최대)를 바인딩할 수 있는가
bool optsBindable(WType t);           // 선택지를 바인딩할 수 있는가
const char* bindColorKo(int p);       // 배경색 텍스트 색 테두리 색
const char* bindColorLv(int p);       // LV_STYLE_BG_COLOR …
int varUses(const Document& d, const std::string& name);   // 위젯·동작이 몇 곳에서 쓰는가
namespace expr { struct Value; }
std::function<bool(const std::string&, expr::Value&)> varLookup(const Document& d);   // 식에서 숫자 변수의 초깃값과 종류
std::string uniqueVarName(const Document& d, std::string base);     // 새 이름(C 이름으로 다듬고, 있으면 _2 …)
std::string uniqueStyleName(const Document& d, std::string base);
std::string uniqueColorName(const Document& d, std::string base);
std::string uniqueCompName(const Document& d, std::string base);
std::string addVar(Document& d, const std::string& base);          // 새 변수를 만들고 이름을 돌려준다
std::string addVarFor(Document& d, const Widget& w);               // 위젯의 지금 값으로 새 변수(이름은 위젯 이름에서 약어를 뗀 것)
SharedStyle* findStyle(Document& d, const std::string& name);
const SharedStyle* findStyle(const Document& d, const std::string& name);
int  styleDiffs(const Document& d, const Widget& w);            // 연결한 스타일과 다른 속성 수(-1: 연결 없음)
void linkStyle(Document& d, Widget& w, const std::string& name);  // 위젯 모양을 스타일과 똑같이 하고 연결
void revertToStyle(const Document& d, Widget& w);                // 위젯을 스타일과 똑같이
int  pushStyle(Document& d, const Widget& w);                    // 위젯 모양을 스타일로, 같은 스타일 위젯에 퍼뜨린다(바뀐 위젯 수)
int  styleUsers(const Document& d, const std::string& name);
void renameStyleRefs(Document& d, const std::string& from, const std::string& to);
StyleSet effectiveStyle(const Document& d, const std::string& name);   // 물려받은 것까지 합친 공유 스타일 값
bool styleDescends(const Document& d, const std::string& name, const std::string& ancestor);   // name이 ancestor이거나 그것을 물려받는가
bool setStyleParent(Document& d, const std::string& name, const std::string& parent);   // 부모 바꾸기(돌고 돌면 거절), 쓰는 위젯이 따라온다
std::map<std::string, StyleSet> allEffective(const Document& d);
int  followStyles(Document& d, const std::map<std::string, StyleSet>& before, int skipId);   // 공유 스타일을 고친 뒤 위젯이 따라오게
const NamedColor* paletteOf(const Document& d, int rgb);        // 이 색에 붙인 이름
std::vector<int*> colorSlots(Document& d, int rgb);              // 이 색을 쓰는 모든 자리(팔레트 색을 바꾸면 함께)
void renameVarRefs(Document& d, const std::string& from, const std::string& to);
bool bindable(WType t);                                    // 변수에 묶을 수 있는 형식
// 페이지를 담는 위젯(탭 뷰·메뉴·타일 뷰)과 그 페이지(탭 페이지·메뉴 페이지·타일)
inline bool isPage(WType t) { return t == WType::TabPage || t == WType::MenuPage || t == WType::Tile; }
inline bool isPager(WType t) { return t == WType::Tabview || t == WType::Menu || t == WType::Tileview; }
WType pageType(WType pager);                                // 탭 뷰 → 탭 페이지 … (아니면 Count)
const char* pageKo(WType pager);                            // "탭", "페이지", "타일"
// 모달·페이지: 어디에 담을 수 있는가, 편집 화면에서 무엇을 펼쳐 보이는가
bool canHold(const Screen& s, int parentId, WType child);   // parentId 0: 시트
inline bool pinned(const Widget& w) { return w.locked || w.type == WType::Modal || isPage(w.type); }   // 도면에서 끌어 옮기거나 크기를 바꾸지 않는다
int  modalOf(const Screen& s, int id);                      // 이 위젯이나 조상인 모달(없으면 0)
int  pageIndex(const Screen& s, int pageId);                // 담는 위젯 안에서 몇 번째 페이지인가
std::vector<int> pagesOf(const Screen& s, int pagerId);     // 담는 위젯의 페이지 id(차례대로)
// 보일 페이지: 고른 위젯이 든 페이지, 아니면 처음 것(탭·타일은 value, 메뉴는 목록 -1, 옆 목록이면 0)
int  shownPage(const Screen& s, const Widget& pager, int sel);
bool editorShown(const Screen& s, int id, int sel);         // 닫힌 모달이나 안 보이는 탭에 들지 않았는가
std::string editorViewKey(const Screen& s, int sel);        // 위 펼침 상태가 바뀌면 달라진다(다시 그릴 때)
const Widget* flexParentOf(const Screen& s, const Widget& w);   // 레이아웃(Flex·Grid)이 자리를 정하는 위젯이면 그 부모
const Widget* gridParentOf(const Screen& s, const Widget& w);   // Grid 안이면 그 부모(아니면 Flex거나 없음)
enum { LAYOUT_GRID = 5 };
inline bool isFlexBox(const Widget& w) { return w.type == WType::Container && w.x2.flex >= 1 && w.x2.flex <= 4; }
inline bool isGridBox(const Widget& w) { return w.type == WType::Container && w.x2.flex == LAYOUT_GRID; }
// Grid 트랙: "1fr 100 content"처럼 띄어 쓴다. kind 0 px, 1 fr, 2 content
struct GridTrack { int kind = 1, v = 1; };
std::vector<GridTrack> parseTracks(const std::string& s);   // 비면 1fr 하나
std::string* trSource(Widget& w);                   // 번역할 글자(라벨·버튼·체크박스 글자, 드롭다운·롤러 옵션, 텍스트 영역 플레이스홀더). 없으면 nullptr
const std::string* trSource(const Widget& w);
Document translatedDoc(const Document& d, int lang); // 그 언어로 글자를 바꾼 사본(미리보기·시뮬레이터용)
Document themedDoc(const Document& d, int theme);    // 그 색 테마로 팔레트 색을 바꾼 사본
int themeColor(const NamedColor& c, int theme);      // 그 테마에서의 값
void removeLang(Document& d, int lang);
// 컴포넌트 (comp.cpp)
Screen* findComp(Document& d, const std::string& name);
const Screen* findComp(const Document& d, const std::string& name);
int  compRootOf(const Screen& s, int id);                 // 속한 인스턴스의 맨 위(없으면 0)
int  compUsers(const Document& d, const std::string& name);
void renameCompRefs(Document& d, const std::string& from, const std::string& to);   // to가 비면 연결 끊기
bool makeComponent(Document& d, Screen& s, int rootId, const std::string& name);
int  insertComponent(Document& d, Screen& s, const std::string& name, int parent, int x, int y);   // 맨 위 id
int  compDiffs(const Document& d, const Screen& s, int rootId);   // 정의와 다른 곳 수(-1: 인스턴스 아님)
int  pushComponent(Document& d, Screen& s, int rootId);          // 이 인스턴스를 정의로, 다른 인스턴스에 퍼뜨린다
void revertComponent(Document& d, Screen& s, int rootId);
void unlinkInstance(Screen& s, int rootId);
bool flexRow(int flex);                 // 주축이 가로인가
std::string bindFormat(const Widget& w, int kind = VK_INT, int decimals = 1);   // 라벨: 값을 넣을 틀(%d·%.1f·%s 하나)
std::string bindFormatFor(const Document& d, const Widget& w);                  // 바인딩한 변수의 종류로
int  sheetMotionEnd(const Screen& s);   // 시트의 움직임이 모두 끝나는 때(ms)
int  screenByName(const Document& d, const std::string& name);
void moveZ(Screen& s, int id, int dir);                    // -2 맨 뒤, -1 뒤로, +1 앞으로, +2 맨 앞
bool moveSiblingTo(Screen& s, int id, int pos);            // 형제 사이에서 pos번째로 옮긴다(하위 트리째). 바뀌면 true
std::vector<int> chartPoints(const std::string& text);      // 차트 값 "20, 45 30" → 20 45 30 (최대 100개)
inline bool labelScrolls(const Widget& w) { return w.x2.longMode == 2 || w.x2.longMode == 4; }   // 스크롤(왕복)·순환 스크롤
// 버튼 매트릭스 칸: "OK*2"(너비 2), "~OK"(누를 수 없음), "^OK"(켜고 끄기), "!OK"(켜진 채 시작), 빈칸은 숨은 자리
struct BmCell { std::string text; int width = 1; bool disabled = false, checkable = false, checked = false, hidden = false; };
BmCell bmCell(const std::string& raw);
struct ScaleSection { int minv = 0, maxv = 0, color = 0; };
std::vector<ScaleSection> scaleSections(const std::string& t);          // "70 100 E53935" 한 줄에 하나
std::vector<int> hexColors(const std::string& t);                        // "E53935 43A047" → 색들
const int* chartPalette();                                               // 시리즈 기본 색 8개
std::vector<std::vector<int>> chartSeries(const Widget& w);              // 차트 text2의 줄마다 시리즈 하나
int  chartColor(const Widget& w, int i);                                 // 시리즈 색: 첫째는 color, 다음은 text3, 없으면 기본 색
std::vector<int> tableWidths(const Widget& w, int cols);                 // 표 열 너비: text3의 수(px), 없는 열은 남은 너비를 똑같이
struct TilePos { int col = 0, row = 0, dir = 0; };                       // dir: LV_DIR_* 값(이웃 타일 쪽)
TilePos tilePos(const Screen& s, const Widget& tileview, int tileId);
// 새 위젯의 글자 풀기
std::vector<std::string> splitLines(const std::string& t);              // 줄마다(맨 끝 빈 줄은 버림)
std::vector<std::vector<std::string>> splitCells(const std::string& t); // 줄은 행, '|'는 칸(앞뒤 빈칸은 버림)
struct LinePt { int x = 0, y = 0; };
std::vector<LinePt> linePoints(const std::string& t);                    // "0,50 40,10" → 점(최대 100개)
struct SpanPart { std::string text; int color = -1, size = 0, decor = 0; };   // color -1, size 0: 물려받기
std::vector<SpanPart> spanParts(const Widget& w);
void setSpanParts(Widget& w, const std::vector<SpanPart>& parts);
struct Ymd { int y = 0, m = 0, d = 0; };
bool parseDate(const std::string& t, Ymd& out);                          // "2026-12-02"
std::vector<Ymd> parseDates(const std::string& t);                       // 띄어쓰기·쉼표·줄로 나눈 날짜들(최대 31개)
const char* const* koDayNames();                                         // 일 월 화 수 목 금 토
// 그림: 이미지·애니 이미지·이미지 버튼이 쓰는 도면 그림 이름과, 그 하나를 이미지 위젯처럼 본 것(크기·맞추기 같게)
std::vector<std::string> imageNames(const Widget& w);
Widget imageProxy(const Widget& w, const std::string& name);
// 스케일의 이미지 바늘(text가 이미지 이름): 길이 L, 두께 T(x2.tabSize), 회전축까지의 거리 p0(길이의 x2.pivotX %). 끝은 반지름의 90%에 닿는다
void needleSize(const Widget& w, int& L, int& T, int& p0);
bool usesImage(const Widget& w, const std::string& name);
Widget bgImageProxy(const std::string& name);       // 배경 이미지(스타일)를 원래 크기의 이미지처럼
std::vector<std::string> styleImages(const StyleSet& s);   // 스타일이 쓰는 그림 이름
void renameImageRefs(Widget& w, const std::string& from, const std::string& to);
std::string lineAt(const std::string& t, int k);               // k번째 줄(앞뒤 빈칸 뺌, 없으면 빈 글자)
void setLineAt(std::string& t, int k, const std::string& v);   // k번째 줄을 바꾼다(모자라면 빈 줄을 채운다)
void resolveFont(const Screen& s, const Widget& w, int state, int& size, int& face, int part = PT_MAIN);   // 실제로 쓰일 글꼴(지정이 없으면 물려받은 것)
const char* alignLv(int a);
const char* alignKo(int a);
std::vector<const std::string*> renderedTexts(const Widget& w);   // 장치 화면에 실제로 그려지는 글자들
int  alignAnchor(int a, bool vertical, int parentSize, int size);

// 위젯이 차지하는 칸(장치 px)
struct Rect { int x1 = 0, y1 = 0, x2 = -1, y2 = -1; };   // 포함 좌표(장치 px)
inline int rw(const Rect& r) { return r.x2 - r.x1 + 1; }
inline int rh(const Rect& r) { return r.y2 - r.y1 + 1; }
// 편집기용: 그린 결과로 트랙 자리(콘텐츠 영역 기준 절대 좌표)를 셈한다. LVGL과 같은 규칙(px, fr, content, 간격, 트랙 정렬)
struct GridLines { std::vector<int> x, w, y, h; };
GridLines gridLines(const Screen& s, const Widget& grid, const Rect& content, const std::map<int, Rect>& coords);

bool wantsClick(const Widget& w);      // 눌러도 반응이 없는 형식인데 이벤트를 걸었다
