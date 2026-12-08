// 모델 표: 위젯 형식, 상태, 스타일 속성, 움직임, 기호, 이벤트, 전환, 동작, 정렬
#include "model.h"

#include <algorithm>
#include <cstring>

static const TypeInfo kTypes[] = {
    {"container", "컨테이너", "obj", "lv_obj_create", 160, 100, true, false},
    {"label", "라벨", "lbl", "lv_label_create", 80, 20, false, false},
    {"button", "버튼", "btn", "lv_button_create", 100, 40, false, true},
    {"switch", "스위치", "sw", "lv_switch_create", 56, 28, false, true},
    {"checkbox", "체크박스", "cb", "lv_checkbox_create", 120, 24, false, true},
    {"slider", "슬라이더", "sl", "lv_slider_create", 160, 8, false, true},
    {"bar", "바", "bar", "lv_bar_create", 160, 12, false, false},
    {"arc", "아크", "arc", "lv_arc_create", 120, 120, false, true},
    {"dropdown", "드롭다운", "dd", "lv_dropdown_create", 140, 40, false, true},
    {"roller", "롤러", "rol", "lv_roller_create", 100, 100, false, true},
    {"textarea", "텍스트 영역", "ta", "lv_textarea_create", 180, 40, false, true},
    {"led", "LED", "led", "lv_led_create", 16, 16, false, false},
    {"spinner", "스피너", "spn", "lv_spinner_create", 48, 48, false, false},
    {"image", "이미지", "img", "lv_image_create", 64, 64, false, false},
    {"modal", "모달 창", "mdl", "lv_obj_create", 240, 160, true, false},
    {"tabview", "탭", "tv", "lv_tabview_create", 280, 180, true, false},
    {"tab", "탭 페이지", "tab", "lv_tabview_add_tab", 0, 0, true, false},
    {"keyboard", "키보드", "kb", "lv_keyboard_create", 320, 150, false, true},
    {"qrcode", "QR 코드", "qr", "lv_qrcode_create", 120, 120, false, false},
    {"scale", "스케일", "scl", "lv_scale_create", 160, 160, false, false},
    {"chart", "차트", "cht", "lv_chart_create", 220, 130, false, false},
    {"animimg", "애니메이션 이미지", "aimg", "lv_animimg_create", 64, 64, false, false},
    {"buttonmatrix", "버튼 매트릭스", "bm", "lv_buttonmatrix_create", 240, 160, false, true},
    {"calendar", "캘린더", "cal", "lv_calendar_create", 240, 240, false, true},
    {"canvas", "캔버스", "cv", "lv_canvas_create", 120, 80, false, false},
    {"imagebutton", "이미지 버튼", "ibtn", "lv_imagebutton_create", 120, 48, false, true},
    {"line", "라인", "line", "lv_line_create", 120, 60, false, false},
    {"list", "리스트", "list", "higenis_list_create", 180, 200, false, true},
    {"menu", "메뉴", "menu", "higenis_menu_create", 280, 200, true, false},
    {"menupage", "메뉴 페이지", "mpg", "higenis_menu_add_page", 0, 0, true, false},
    {"msgbox", "메시지 박스", "msg", "lv_msgbox_create", 260, 160, false, false},
    {"span", "스팬", "span", "lv_spangroup_create", 160, 40, false, false},
    {"spinbox", "스핀박스", "sbx", "lv_spinbox_create", 120, 40, false, true},
    {"table", "테이블", "tbl", "lv_table_create", 240, 120, false, false},
    {"tileview", "타일 뷰", "tlv", "lv_tileview_create", 280, 180, true, false},
    {"tile", "타일", "tile", "lv_tileview_add_tile", 0, 0, true, false},
    {"win", "윈도우", "win", "higenis_win_create", 280, 200, true, false},
};

static_assert(sizeof kTypes / sizeof kTypes[0] == (size_t)WType::Count, "형식 표");

bool inPalette(WType t) { return !isPage(t); }

WType pageType(WType pager) {
    switch (pager) {
    case WType::Tabview: return WType::TabPage;
    case WType::Menu: return WType::MenuPage;
    case WType::Tileview: return WType::Tile;
    default: return WType::Count;
    }
}

const char* pageKo(WType pager) { return pager == WType::Menu ? "페이지" : pager == WType::Tileview ? "타일" : "탭"; }

const TypeInfo& typeInfo(WType t) { return kTypes[(int)t]; }

int typeFromKey(const char* key) {
    for (int i = 0; i < (int)WType::Count; i++)
        if (!strcmp(kTypes[i].key, key)) return i;
    return -1;
}

static const char* kStateKo[ST_COUNT] = {"기본", "눌림", "체크됨", "포커스", "비활성", "호버", "키 포커스", "편집", "스크롤", "USER_1", "USER_2", "USER_3", "USER_4"};

static const char* kStateLv[ST_COUNT] = {"LV_STATE_DEFAULT", "LV_STATE_PRESSED", "LV_STATE_CHECKED", "LV_STATE_FOCUSED", "LV_STATE_DISABLED",
                                         "LV_STATE_HOVERED", "LV_STATE_FOCUS_KEY", "LV_STATE_EDITED", "LV_STATE_SCROLLED",
                                         "LV_STATE_USER_1", "LV_STATE_USER_2", "LV_STATE_USER_3", "LV_STATE_USER_4"};

static const char* kStateKey[ST_COUNT] = {"default", "pressed", "checked", "focused", "disabled", "hovered", "focus_key", "edited", "scrolled",
                                          "user_1", "user_2", "user_3", "user_4"};

int stateFromKey(const std::string& key) {
    for (int i = 0; i < ST_COUNT; i++) if (key == kStateKey[i]) return i;
    return -1;
}

static const char* kPartName[PT_COUNT] = {"MAIN", "INDICATOR", "KNOB", "SELECTED", "ITEMS", "SCROLLBAR", "CURSOR"};
static const char* kPartLv[PT_COUNT] = {"LV_PART_MAIN", "LV_PART_INDICATOR", "LV_PART_KNOB", "LV_PART_SELECTED", "LV_PART_ITEMS", "LV_PART_SCROLLBAR", "LV_PART_CURSOR"};
const char* partName(int part) { return kPartName[std::clamp(part, 0, PT_COUNT - 1)]; }
const char* partLv(int part) { return kPartLv[std::clamp(part, 0, PT_COUNT - 1)]; }

// 형식마다 있는 파트(LVGL 문서의 Parts)
bool partShown(int part, WType t) {
    switch (part) {
    case PT_MAIN: return true;
    case PT_INDICATOR:
        return t == WType::Slider || t == WType::Bar || t == WType::Arc || t == WType::Switch || t == WType::Checkbox || t == WType::Spinner ||
               t == WType::Scale || t == WType::Chart || t == WType::Dropdown;
    case PT_KNOB: return t == WType::Slider || t == WType::Arc || t == WType::Switch;
    case PT_SELECTED: return t == WType::Roller || t == WType::Textarea || t == WType::Label || t == WType::Spinbox;
    case PT_ITEMS: return t == WType::ButtonMatrix || t == WType::Table || t == WType::Keyboard || t == WType::Scale || t == WType::Chart;
    case PT_SCROLLBAR:
        return t == WType::Container || t == WType::Modal || t == WType::Label || t == WType::Textarea || t == WType::List || t == WType::Table ||
               t == WType::Chart || t == WType::TabPage || t == WType::Tile || t == WType::MenuPage || t == WType::Spinbox;
    case PT_CURSOR: return t == WType::Textarea || t == WType::Spinbox || t == WType::Chart;
    default: return false;
    }
}

const char* stateKo(int s) { return kStateKo[std::clamp(s, 0, ST_COUNT - 1)]; }

const char* stateLv(int s) { return kStateLv[std::clamp(s, 0, ST_COUNT - 1)]; }

const char* stateKey(int s) { return kStateKey[std::clamp(s, 0, ST_COUNT - 1)]; }

static const EnumOpt kBorderSide[] = {{15, "전체", "LV_BORDER_SIDE_FULL"}, {2, "위", "LV_BORDER_SIDE_TOP"}, {1, "아래", "LV_BORDER_SIDE_BOTTOM"},
                                      {4, "왼쪽", "LV_BORDER_SIDE_LEFT"}, {8, "오른쪽", "LV_BORDER_SIDE_RIGHT"},
                                      {3, "위·아래", "(lv_border_side_t)(LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_BOTTOM)"},
                                      {12, "왼쪽·오른쪽", "(lv_border_side_t)(LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT)"}, {0, "없음", "LV_BORDER_SIDE_NONE"}};
static const EnumOpt kBlend[] = {{0, "NORMAL", "LV_BLEND_MODE_NORMAL"}, {1, "ADDITIVE", "LV_BLEND_MODE_ADDITIVE"},
                                 {2, "SUBTRACTIVE", "LV_BLEND_MODE_SUBTRACTIVE"}, {3, "MULTIPLY", "LV_BLEND_MODE_MULTIPLY"}};
static const EnumOpt kBaseDir[] = {{0, "LTR", "LV_BASE_DIR_LTR"}, {1, "RTL", "LV_BASE_DIR_RTL"}, {2, "AUTO", "LV_BASE_DIR_AUTO"}};

static const StylePropInfo kProps[] = {
    {"bg_color", "배경색", true, 0, 0xFFFFFF, SK_COLOR},
    {"bg_opa", "배경 불투명도", false, 0, 255, SK_PCT},
    {"border_color", "테두리 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"border_width", "테두리 두께", false, 0, 32},
    {"radius", "모서리 반경", false, 0, 999},
    {"text_color", "텍스트 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"text_font", "글꼴 크기", false, 10, 48, SK_FONT},
    {"pad_all", "패딩", false, 0, 128},
    {"shadow_width", "그림자", false, 0, 64},
    {"arc_color", "아크 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"arc_width", "아크 두께", false, 1, 80},
    {"opa", "전체 불투명도", false, 0, 255, SK_PCT},
    {"text_opa", "텍스트 불투명도", false, 0, 255, SK_PCT},
    {"font_face", "글꼴", false, 0, 9999, SK_FACE},
    {"letter_space", "자간", false, -8, 60},
    {"line_space", "행간", false, -20, 80},
    {"text_align", "정렬", false, 0, 3, SK_ALIGN},
    {"text_decor", "밑줄·취소선", false, 0, 3, SK_DECOR},
    {"image_opa", "이미지 불투명도", false, 0, 255, SK_PCT},
    {"image_tint", "리컬러 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"image_tint_opa", "리컬러 강도", false, 0, 255, SK_PCT},
    {"bg_grad_color", "끝 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"bg_grad_dir", "그라데이션", false, 0, 2, SK_GRAD},
    // 패딩·마진
    {"pad_top", "패딩 위", false, -100, 400}, {"pad_bottom", "패딩 아래", false, -100, 400},
    {"pad_left", "패딩 왼쪽", false, -100, 400}, {"pad_right", "패딩 오른쪽", false, -100, 400},
    {"pad_row", "행 간격", false, 0, 400}, {"pad_column", "열 간격", false, 0, 400},
    {"margin_top", "마진 위", false, -100, 400}, {"margin_bottom", "마진 아래", false, -100, 400},
    {"margin_left", "마진 왼쪽", false, -100, 400}, {"margin_right", "마진 오른쪽", false, -100, 400},
    // 배경
    {"bg_main_stop", "시작 위치", false, 0, 255}, {"bg_grad_stop", "끝 위치", false, 0, 255},
    {"bg_main_opa", "시작 불투명도", false, 0, 255, SK_PCT}, {"bg_grad_opa", "끝 불투명도", false, 0, 255, SK_PCT},
    {"bg_image_src", "배경 이미지", false, 0, 0, SK_IMAGE}, {"bg_image_opa", "이미지 불투명도", false, 0, 255, SK_PCT},
    {"bg_image_recolor", "이미지 리컬러", true, 0, 0xFFFFFF, SK_COLOR}, {"bg_image_recolor_opa", "리컬러 불투명도", false, 0, 255, SK_PCT},
    {"bg_image_tiled", "이미지 타일", false, 0, 1, SK_BOOL},
    // 테두리
    {"border_opa", "테두리 불투명도", false, 0, 255, SK_PCT}, {"border_side", "테두리 면", false, 0, 15, SK_ENUM, kBorderSide, 8},
    {"border_post", "자식 위 테두리", false, 0, 1, SK_BOOL},
    // 아웃라인
    {"outline_width", "아웃라인 두께", false, 0, 64}, {"outline_color", "아웃라인 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"outline_opa", "아웃라인 불투명도", false, 0, 255, SK_PCT}, {"outline_pad", "아웃라인 패딩", false, -32, 64},
    // 그림자
    {"shadow_offset_x", "X 오프셋", false, -100, 100}, {"shadow_offset_y", "Y 오프셋", false, -100, 100},
    {"shadow_spread", "스프레드", false, -50, 100}, {"shadow_color", "그림자 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"shadow_opa", "그림자 불투명도", false, 0, 255, SK_PCT},
    // 라인
    {"line_width", "라인 두께", false, 0, 64}, {"line_dash_width", "대시 길이", false, 0, 100}, {"line_dash_gap", "대시 간격", false, 0, 100},
    {"line_rounded", "라인 둥근 끝", false, 0, 1, SK_BOOL}, {"line_color", "라인 색", true, 0, 0xFFFFFF, SK_COLOR},
    {"line_opa", "라인 불투명도", false, 0, 255, SK_PCT},
    // 호
    {"arc_rounded", "아크 둥근 끝", false, 0, 1, SK_BOOL}, {"arc_opa", "아크 불투명도", false, 0, 255, SK_PCT},
    // 변형
    {"transform_width", "변형 폭", false, -400, 400}, {"transform_height", "변형 높이", false, -400, 400},
    {"translate_x", "이동 X", false, -2000, 2000}, {"translate_y", "이동 Y", false, -2000, 2000},
    {"transform_scale_x", "스케일 X", false, 0, 2560, SK_SCALE}, {"transform_scale_y", "스케일 Y", false, 0, 2560, SK_SCALE},
    {"transform_rotation", "회전", false, -3600, 3600, SK_DEG10},
    {"transform_pivot_x", "피벗 X", false, -2000, 2000}, {"transform_pivot_y", "피벗 Y", false, -2000, 2000},
    {"transform_skew_x", "기울이기 X", false, -890, 890, SK_DEG10}, {"transform_skew_y", "기울이기 Y", false, -890, 890, SK_DEG10},
    // 기타
    {"clip_corner", "모서리 자르기", false, 0, 1, SK_BOOL}, {"opa_layered", "레이어 불투명도", false, 0, 255, SK_PCT},
    {"color_filter_opa", "어둡게(컬러 필터)", false, 0, 255, SK_PCT}, {"blend_mode", "블렌드 모드", false, 0, 3, SK_ENUM, kBlend, 4},
    {"base_dir", "텍스트 방향", false, 0, 2, SK_ENUM, kBaseDir, 3}, {"anim_duration", "애니메이션 시간", false, 0, 10000, SK_MS},
    {"transition", "트랜지션", false, 0, 5000, SK_MS},
};
static_assert(sizeof kProps / sizeof kProps[0] == SP_COUNT, "kProps");

const StylePropInfo& stylePropInfo(int p) { return kProps[std::clamp(p, 0, SP_COUNT - 1)]; }

int propFromKey(const std::string& key) {
    for (int i = 0; i < SP_COUNT; i++) if (key == kProps[i].key) return i;
    return -1;
}
const char* enumC(int p, int v) {
    const StylePropInfo& pi = stylePropInfo(p);
    for (int i = 0; i < pi.optCount; i++) if (pi.opts[i].v == v) return pi.opts[i].c;
    return pi.optCount ? pi.opts[0].c : "0";
}
const char* enumKo(int p, int v) {
    const StylePropInfo& pi = stylePropInfo(p);
    for (int i = 0; i < pi.optCount; i++) if (pi.opts[i].v == v) return pi.opts[i].ko;
    return pi.optCount ? pi.opts[0].ko : "";
}

// 파트별로 보여 줄 속성. 메인 파트는 예전 규칙(styleShown)에 새 속성을 더한다
bool stylePartShown(int p, WType t, int part) {
    const bool text = p == SP_TEXT_COLOR || p == SP_TEXT_FONT || p == SP_TEXT_OPA || p == SP_FACE || p == SP_LETTER || p == SP_LINE || p == SP_TALIGN || p == SP_DECOR;
    const bool img = p == SP_IMG_OPA || p == SP_IMG_TINT || p == SP_IMG_TINT_OPA;
    const bool arc = p == SP_ARC_COLOR || p == SP_ARC_WIDTH || p == SP_ARC_ROUNDED || p == SP_ARC_OPA;
    const bool line = p >= SP_LINE_WIDTH && p <= SP_LINE_OPA;
    const bool arcType = t == WType::Arc || t == WType::Spinner;
    const bool lineType = t == WType::Line || t == WType::Scale || t == WType::Chart;
    if (part == PT_MAIN) {
        if (p < SP_FIRST_LV) return styleShown(p, t);
        if (arc) return arcType;
        if (line) return lineType;
        if (t == WType::Line) return p >= SP_TR_WIDTH;   // 라인 모양은 설정의 색·두께로
        return true;
    }
    if (img) return false;
    if (text) return part == PT_ITEMS || part == PT_SELECTED || (part == PT_INDICATOR && (t == WType::Dropdown || t == WType::Scale));
    if (arc) return arcType && (part == PT_INDICATOR || part == PT_KNOB);
    if (line) return (t == WType::Scale && (part == PT_INDICATOR || part == PT_ITEMS)) || (t == WType::Chart && part == PT_ITEMS);
    if (p == SP_FACE) return false;
    return true;
}

bool styleShown(int p, WType t) {
    if (!styleApplies(p, t)) return false;
    switch (p) {
    case SP_TEXT_COLOR: case SP_TEXT_FONT: case SP_TEXT_OPA: case SP_FACE: case SP_LETTER: case SP_LINE: case SP_TALIGN: case SP_DECOR:
        return t == WType::Label || t == WType::Button || t == WType::Checkbox || t == WType::Dropdown || t == WType::Roller || t == WType::Textarea || t == WType::Container ||
               t == WType::Modal || t == WType::Tabview || t == WType::ButtonMatrix || t == WType::Calendar || t == WType::List || t == WType::Menu ||
               t == WType::MenuPage || t == WType::Msgbox || t == WType::Span || t == WType::Spinbox || t == WType::Table || t == WType::Tileview ||
               t == WType::Tile || t == WType::Win;
    case SP_IMG_OPA: case SP_IMG_TINT: case SP_IMG_TINT_OPA: return t == WType::Image || t == WType::AnimImg || t == WType::ImageButton;
    default: return true;
    }
}

#define XF(key, field, a, b) {key, [](Extra& x) -> int& { return x.field; }, a, b}

const ExtraField kExtraFields[] = {
    XF("long", longMode, 0, 4), XF("fx", fx, 0, 3), XF("fx_size", fxSize, 1, 12), XF("fx_dx", fxDx, -20, 20), XF("fx_dy", fxDy, -20, 20), XF("fx_color", fxColor, 0, 0xFFFFFF), XF("fx_opa", fxOpa, 0, 255),
    XF("focus_x", img.focusX, 0, 100), XF("focus_y", img.focusY, 0, 100), XF("blur", img.blur, 0, 40), XF("bright", img.bright, -100, 100), XF("sat", img.sat, -100, 100),
    XF("shade", img.shade, 0, 100), XF("shade_dir", img.shadeDir, 0, 2), XF("crisp", img.crisp, 0, 1), XF("cut", img.cut, 0, 100),
    XF("group", group, 0, 1), XF("flex", flex, 0, 5), XF("flex_rev", flexRev, 0, 1), XF("flex_track", flexTrack, 0, 6), XF("new_track", newTrack, 0, 1),
    XF("grid_col_align", gridColAlign, 0, 5), XF("grid_row_align", gridRowAlign, 0, 5), XF("cell_col", cellCol, 0, 63), XF("cell_row", cellRow, 0, 63),
    XF("cell_col_span", cellColSpan, 1, 64), XF("cell_row_span", cellRowSpan, 1, 64), XF("cell_x", cellX, 0, 3), XF("cell_y", cellY, 0, 3), XF("flex_main", flexMain, 0, 5), XF("flex_cross", flexCross, 0, 2), XF("flex_gap", flexGap, 0, 400), XF("grow", grow, 0, 20),
    XF("tab_pos", tabPos, 0, 4), XF("tab_size", tabSize, 0, 200),
    XF("anim_ms", animMs, 50, 60000), XF("cal_header", calHeader, 0, 2), XF("digits", digits, 1, 10), XF("decimals", decimals, 0, 9), XF("btn_close", btnClose, 0, 1),
    XF("arc_mode", arcMode, 0, 2), XF("arc_bg_start", arcBgStart, 0, 360), XF("arc_bg_end", arcBgEnd, 0, 360), XF("arc_rot", arcRot, 0, 359),
    XF("bar_mode", barMode, 0, 2), XF("start_value", startValue, -100000, 100000), XF("pwd", pwd, 0, 1), XF("max_len", maxLen, 0, 10000),
    XF("dd_dir", ddDir, 0, 3), XF("roll_inf", rollInf, 0, 1), XF("img_rot", imgRot, -360, 360), XF("img_scale", imgScale, 10, 800),
    XF("pivot_x", pivotX, 0, 100), XF("pivot_y", pivotY, 0, 100), XF("scl_mode", sclMode, 0, 5), XF("ticks", ticks, 2, 201), XF("major", major, 1, 100),
    XF("scl_angle", sclAngle, 10, 360), XF("scl_rot", sclRot, 0, 359), XF("scl_labels", sclLabels, 0, 1), XF("div_h", divH, 0, 20), XF("div_v", divV, 0, 20),
    XF("recolor", recolor, 0, 1), XF("span_overflow", spanOverflow, 0, 1), XF("span_lines", spanLines, 0, 50), XF("span_indent", spanIndent, 0, 400),
    XF("tile_cols", tileCols, 0, 20), XF("step", step, 1, 1000000),
    XF("ux", ux, 0, 1), XF("uy", uy, 0, 1), XF("uw", uw, 0, 1), XF("uh", uh, 0, 1),
    XF("pcx", pcx, -1000, 1000), XF("pcy", pcy, -1000, 1000), XF("pcw", pcw, 0, 1000), XF("pch", pch, 0, 1000),
    XF("min_w", minW, 0, 4096), XF("max_w", maxW, 0, 4096), XF("min_h", minH, 0, 4096), XF("max_h", maxH, 0, 4096),
    XF("flags_on", flagsOn, 0, 0x7FFFFF), XF("flags_off", flagsOff, 0, 0x7FFFFF), XF("states", states, 0, 0xFFF),
    XF("sb_mode", sbMode, 0, 4), XF("scr_dir", scrDir, 0, 8), XF("snap_x", snapX, 0, 4), XF("snap_y", snapY, 0, 4)};

#undef XF

const int kExtraFieldCount = (int)(sizeof kExtraFields / sizeof kExtraFields[0]);

// ───────────────────────── 플래그·상태 ─────────────────────────
// 순서가 저장 비트다. 뒤에만 더한다
const LvName kObjFlags[] = {
    {"CLICKABLE", "입력 장치로 누를 수 있음"},
    {"CLICK_FOCUSABLE", "누르면 FOCUSED 상태가 됨"},
    {"CHECKABLE", "누를 때마다 CHECKED 상태가 바뀜"},
    {"SCROLLABLE", "내용이 넘치면 스크롤할 수 있음"},
    {"SCROLL_ELASTIC", "끝을 넘겨 끌면 늘어났다가 돌아옴"},
    {"SCROLL_MOMENTUM", "튕기듯 밀면 관성으로 더 스크롤됨"},
    {"SCROLL_ONE", "스냅되는 자식을 한 번에 하나씩만 넘김"},
    {"SCROLL_CHAIN_HOR", "가로 스크롤이 끝나면 부모가 이어서 스크롤함"},
    {"SCROLL_CHAIN_VER", "세로 스크롤이 끝나면 부모가 이어서 스크롤함"},
    {"SCROLL_ON_FOCUS", "포커스를 받으면 보이도록 부모를 스크롤함"},
    {"SCROLL_WITH_ARROW", "포커스를 받은 채 화살표 키로 스크롤함"},
    {"SNAPPABLE", "부모에 스냅이 있으면 이 위젯에 맞춰 멈춤"},
    {"PRESS_LOCK", "누른 채 밖으로 나가도 눌린 상태를 유지함"},
    {"EVENT_BUBBLE", "이벤트를 부모에게도 보냄"},
    {"GESTURE_BUBBLE", "제스처를 부모에게 보냄"},
    {"ADV_HITTEST", "둥근 모서리 등 실제 모양으로 누름을 판정함"},
    {"IGNORE_LAYOUT", "Flex 배치가 이 위젯의 자리를 정하지 않음"},
    {"FLOATING", "부모가 스크롤해도 움직이지 않고 배치에서도 빠짐"},
    {"OVERFLOW_VISIBLE", "자식이 밖으로 나가도 자르지 않음"},
    {"USER_1", "사용자 플래그(코드에서 확인)"},
    {"USER_2", "사용자 플래그(코드에서 확인)"},
    {"USER_3", "사용자 플래그(코드에서 확인)"},
    {"USER_4", "사용자 플래그(코드에서 확인)"},
};
const int kObjFlagCount = (int)(sizeof kObjFlags / sizeof kObjFlags[0]);

const LvName kObjStates[] = {
    {"CHECKED", "체크된 채로 시작"},
    {"DISABLED", "비활성: 누를 수 없고 DISABLED 스타일로 보임"},
    {"FOCUSED", "포커스를 받은 채로 시작"},
    {"FOCUS_KEY", "키보드·엔코더로 포커스를 받은 상태"},
    {"EDITED", "엔코더로 편집 중인 상태"},
    {"HOVERED", "포인터가 올라간 상태"},
    {"PRESSED", "눌린 상태"},
    {"SCROLLED", "스크롤된 상태"},
    {"USER_1", "사용자 상태(코드에서 확인)"},
    {"USER_2", "사용자 상태(코드에서 확인)"},
    {"USER_3", "사용자 상태(코드에서 확인)"},
    {"USER_4", "사용자 상태(코드에서 확인)"},
};
const int kObjStateCount = (int)(sizeof kObjStates / sizeof kObjStates[0]);

bool checkedIsField(WType t) { return t == WType::Switch || t == WType::Checkbox; }

static const char* kSbKey[SB_COUNT] = {"hidden", "clickable", "checked", "disabled"};
static const char* kSbLv[SB_COUNT] = {"LV_OBJ_FLAG_HIDDEN", "LV_OBJ_FLAG_CLICKABLE", "LV_STATE_CHECKED", "LV_STATE_DISABLED"};
static const char* kSboKey[SBO_COUNT] = {"eq", "ne", "gt", "ge", "lt", "le"};
static const char* kSboSym[SBO_COUNT] = {"==", "!=", ">", ">=", "<", "<="};
const char* sbKey(int what) { return kSbKey[std::clamp(what, 0, SB_COUNT - 1)]; }
const char* sbLv(int what) { return kSbLv[std::clamp(what, 0, SB_COUNT - 1)]; }
bool sbIsState(int what) { return what == SB_CHECKED || what == SB_DISABLED; }
const char* sboKey(int op) { return kSboKey[std::clamp(op, 0, SBO_COUNT - 1)]; }
const char* sboSym(int op) { return kSboSym[std::clamp(op, 0, SBO_COUNT - 1)]; }

// ───────────────────────── 움직임 ─────────────────────────
static const MotionInfo kMotions[MO_COUNT] = {
    {"fade_in", "페이드 인", "HIGENIS_MO_FADE_IN", true, false, false, false, nullptr, 0, 0, 0, 500, ME_OUT},
    {"slide_in", "슬라이드 인", "HIGENIS_MO_SLIDE_IN", true, false, false, true, "거리 px", 1, 800, 40, 600, ME_OUT},
    {"grow", "스케일 인", "HIGENIS_MO_GROW", true, false, false, false, "시작 크기 %", 0, 99, 60, 500, ME_OVERSHOOT},
    {"wipe", "와이프", "HIGENIS_MO_WIPE", true, false, false, true, nullptr, 0, 0, 0, 700, ME_IN_OUT},
    {"type", "타이핑", "HIGENIS_MO_TYPE", true, false, false, false, nullptr, 0, 0, 0, 1200, ME_LINEAR},
    {"fade_out", "페이드 아웃", "HIGENIS_MO_FADE_OUT", false, true, false, false, nullptr, 0, 0, 0, 400, ME_IN_OUT},
    {"slide_out", "슬라이드 아웃", "HIGENIS_MO_SLIDE_OUT", false, true, false, true, "거리 px", 1, 800, 40, 500, ME_IN_OUT},
    {"shrink", "스케일 아웃", "HIGENIS_MO_SHRINK", false, true, false, false, "끝 크기 %", 0, 99, 60, 400, ME_IN_OUT},
    {"pulse", "펄스", "HIGENIS_MO_PULSE", false, false, true, false, "확대 %", 1, 50, 6, 700, ME_IN_OUT},
    {"blink", "깜빡임", "HIGENIS_MO_BLINK", false, false, true, false, nullptr, 0, 0, 0, 1000, ME_LINEAR},
    {"spin", "회전", "HIGENIS_MO_SPIN", false, false, true, false, "각도 °", 1, 3600, 360, 2000, ME_LINEAR},
};

const MotionInfo& motionInfo(int k) { return kMotions[std::clamp(k, 0, MO_COUNT - 1)]; }

static const char* kEaseKo[ME_COUNT] = {"Linear", "Ease out", "Ease in-out", "Overshoot", "Bounce"};

static const char* kEaseKey[ME_COUNT] = {"linear", "out", "in_out", "overshoot", "bounce"};

static const char* kEaseMacro[ME_COUNT] = {"HIGENIS_EASE_LINEAR", "HIGENIS_EASE_OUT", "HIGENIS_EASE_IN_OUT", "HIGENIS_EASE_OVERSHOOT", "HIGENIS_EASE_BOUNCE"};

const char* motionEaseKo(int e) { return kEaseKo[std::clamp(e, 0, ME_COUNT - 1)]; }

const char* motionEaseKey(int e) { return kEaseKey[std::clamp(e, 0, ME_COUNT - 1)]; }

const char* motionEaseMacro(int e) { return kEaseMacro[std::clamp(e, 0, ME_COUNT - 1)]; }

const char* motionDirKo(int kind, int dir) {
    static const char* from[4] = {"왼쪽에서", "오른쪽에서", "위에서", "아래에서"};
    static const char* to[4] = {"왼쪽으로", "오른쪽으로", "위로", "아래로"};
    return (kind == MO_SLIDE_OUT ? to : from)[dir & 3];
}

const char* motionDirMacro(int dir) {
    static const char* m[4] = {"HIGENIS_DIR_LEFT", "HIGENIS_DIR_RIGHT", "HIGENIS_DIR_UP", "HIGENIS_DIR_DOWN"};
    return m[dir & 3];
}

Motion defaultMotion(int kind) {
    Motion m;
    const MotionInfo& mi = motionInfo(kind);
    m.kind = std::clamp(kind, 0, MO_COUNT - 1);
    m.dur = mi.defDur;
    m.ease = mi.defEase;
    m.amount = mi.defAmount;
    m.dir = kind == MO_WIPE ? 0 : 3;
    m.repeat = mi.loop;
    return m;
}

int motionEnd(const Motion& m) { return m.delay + m.dur; }

bool motionApplies(int kind, WType t) { return kind != MO_TYPE || t == WType::Label; }

int sheetMotionEnd(const Screen& s) {
    int e = 0;
    for (auto& w : s.widgets)
        for (auto& m : w.motions) e = std::max(e, motionEnd(m));
    return e;
}

bool radiusOnIndicator(WType t) { return t == WType::Bar || t == WType::Slider; }

bool styleApplies(int p, WType t) {
    if (p == SP_ARC_COLOR || p == SP_ARC_WIDTH) return t == WType::Arc || t == WType::Spinner;
    if (t == WType::Line) return p == SP_OPA;   // 선의 모양은 설정의 색·두께로
    return true;
}

const int kFontSizes[] = {10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48};

const int kFontSizeCount = 12;

const SymbolInfo kSymbols[] = {
    {"LV_SYMBOL_HOME", 0xF015, "집"}, {"LV_SYMBOL_POWER", 0xF011, "전원"}, {"LV_SYMBOL_SETTINGS", 0xF013, "설정"},
    {"LV_SYMBOL_BARS", 0xF0C9, "메뉴"}, {"LV_SYMBOL_LIST", 0xF00B, "목록"}, {"LV_SYMBOL_PLUS", 0xF067, "더하기"},
    {"LV_SYMBOL_MINUS", 0xF068, "빼기"}, {"LV_SYMBOL_OK", 0xF00C, "확인"}, {"LV_SYMBOL_CLOSE", 0xF00D, "닫기"},
    {"LV_SYMBOL_WARNING", 0xF071, "주의"}, {"LV_SYMBOL_UP", 0xF077, "위"}, {"LV_SYMBOL_DOWN", 0xF078, "아래"},
    {"LV_SYMBOL_LEFT", 0xF053, "왼쪽"}, {"LV_SYMBOL_RIGHT", 0xF054, "오른쪽"}, {"LV_SYMBOL_REFRESH", 0xF021, "새로 고침"},
    {"LV_SYMBOL_LOOP", 0xF079, "반복"}, {"LV_SYMBOL_PLAY", 0xF04B, "재생"}, {"LV_SYMBOL_PAUSE", 0xF04C, "일시 정지"},
    {"LV_SYMBOL_STOP", 0xF04D, "정지"}, {"LV_SYMBOL_PREV", 0xF048, "이전"}, {"LV_SYMBOL_NEXT", 0xF051, "다음"},
    {"LV_SYMBOL_EJECT", 0xF052, "꺼내기"}, {"LV_SYMBOL_SHUFFLE", 0xF074, "섞기"}, {"LV_SYMBOL_AUDIO", 0xF001, "음악"},
    {"LV_SYMBOL_VIDEO", 0xF008, "영상"}, {"LV_SYMBOL_IMAGE", 0xF03E, "이미지"}, {"LV_SYMBOL_MUTE", 0xF026, "음소거"},
    {"LV_SYMBOL_VOLUME_MID", 0xF027, "음량 중간"}, {"LV_SYMBOL_VOLUME_MAX", 0xF028, "음량 크게"}, {"LV_SYMBOL_BELL", 0xF0F3, "알림"},
    {"LV_SYMBOL_CALL", 0xF095, "전화"}, {"LV_SYMBOL_ENVELOPE", 0xF0E0, "편지"}, {"LV_SYMBOL_WIFI", 0xF1EB, "와이파이"},
    {"LV_SYMBOL_BLUETOOTH", 0xF293, "블루투스"}, {"LV_SYMBOL_USB", 0xF287, "USB"}, {"LV_SYMBOL_GPS", 0xF124, "위치"},
    {"LV_SYMBOL_CHARGE", 0xF0E7, "전기"}, {"LV_SYMBOL_BATTERY_FULL", 0xF240, "배터리 가득"}, {"LV_SYMBOL_BATTERY_3", 0xF241, "배터리 3"},
    {"LV_SYMBOL_BATTERY_2", 0xF242, "배터리 2"}, {"LV_SYMBOL_BATTERY_1", 0xF243, "배터리 1"}, {"LV_SYMBOL_BATTERY_EMPTY", 0xF244, "배터리 없음"},
    {"LV_SYMBOL_TINT", 0xF043, "물방울"}, {"LV_SYMBOL_EYE_OPEN", 0xF06E, "보기"}, {"LV_SYMBOL_EYE_CLOSE", 0xF070, "숨기기"},
    {"LV_SYMBOL_FILE", 0xF15B, "파일"}, {"LV_SYMBOL_DIRECTORY", 0xF07B, "폴더"}, {"LV_SYMBOL_SAVE", 0xF0C7, "저장"},
    {"LV_SYMBOL_COPY", 0xF0C5, "복사"}, {"LV_SYMBOL_PASTE", 0xF0EA, "붙여넣기"}, {"LV_SYMBOL_CUT", 0xF0C4, "자르기"},
    {"LV_SYMBOL_EDIT", 0xF304, "편집"}, {"LV_SYMBOL_TRASH", 0xF2ED, "휴지통"}, {"LV_SYMBOL_UPLOAD", 0xF093, "올리기"},
    {"LV_SYMBOL_DOWNLOAD", 0xF019, "내리기"}, {"LV_SYMBOL_DRIVE", 0xF01C, "드라이브"}, {"LV_SYMBOL_SD_CARD", 0xF7C2, "SD 카드"},
    {"LV_SYMBOL_KEYBOARD", 0xF11C, "자판"}, {"LV_SYMBOL_BACKSPACE", 0xF55A, "지우기"},
};

const int kSymbolCount = (int)(sizeof kSymbols / sizeof kSymbols[0]);

const SymbolInfo* symbolOf(uint32_t cp) {
    for (int i = 0; i < kSymbolCount; i++) if (kSymbols[i].cp == cp) return &kSymbols[i];
    return nullptr;
}

// 이벤트 표. 순서는 EventCode와 같다
static const EventInfo kEvents[EV_COUNT] = {
    {"CLICKED", "clicked", "LV_EVENT_CLICKED", nullptr, "눌렀다가 뗐을 때 (스크롤하지 않은 경우)", EG_PRESS, 1},
    {"PRESSED", "pressed", "LV_EVENT_PRESSED", nullptr, "누르기 시작했을 때", EG_PRESS, 1},
    {"RELEASED", "released", "LV_EVENT_RELEASED", nullptr, "뗐을 때 (스크롤해도 옴)", EG_PRESS, 1},
    {"LONG_PRESSED", "long_pressed", "LV_EVENT_LONG_PRESSED", nullptr, "길게 눌렀을 때 한 번", EG_PRESS, 1},
    {"VALUE_CHANGED", "value_changed", "LV_EVENT_VALUE_CHANGED", nullptr, "값이 바뀌었을 때 (슬라이더, 스위치 등)", EG_WIDGET, 1},
    {"FOCUSED", "focused", "LV_EVENT_FOCUSED", nullptr, "포커스를 받았을 때", EG_INPUT, 1},
    {"DEFOCUSED", "defocused", "LV_EVENT_DEFOCUSED", nullptr, "포커스를 잃었을 때", EG_INPUT, 1},
    {"PRESSING", "pressing", "LV_EVENT_PRESSING", nullptr, "누르고 있는 동안 계속", EG_PRESS, 1},
    {"PRESS_LOST", "press_lost", "LV_EVENT_PRESS_LOST", nullptr, "누른 채 위젯 밖으로 벗어났을 때", EG_PRESS, 1},
    {"SHORT_CLICKED", "short_clicked", "LV_EVENT_SHORT_CLICKED", nullptr, "짧게 눌렀다 뗐을 때 (길게 누르면 오지 않음)", EG_PRESS, 1},
    {"SINGLE_CLICKED", "single_clicked", "LV_EVENT_SINGLE_CLICKED", nullptr, "연속 클릭의 첫 번째", EG_PRESS, 3},
    {"DOUBLE_CLICKED", "double_clicked", "LV_EVENT_DOUBLE_CLICKED", nullptr, "더블클릭", EG_PRESS, 3},
    {"TRIPLE_CLICKED", "triple_clicked", "LV_EVENT_TRIPLE_CLICKED", nullptr, "트리플 클릭", EG_PRESS, 3},
    {"LONG_PRESSED_REPEAT", "long_pressed_repeat", "LV_EVENT_LONG_PRESSED_REPEAT", nullptr, "길게 누르고 있는 동안 일정 간격으로 반복", EG_PRESS, 1},
    {"SCROLL_BEGIN", "scroll_begin", "LV_EVENT_SCROLL_BEGIN", nullptr, "스크롤이 시작될 때", EG_SCROLL, 1},
    {"SCROLL", "scroll", "LV_EVENT_SCROLL", nullptr, "스크롤하는 동안", EG_SCROLL, 1},
    {"SCROLL_END", "scroll_end", "LV_EVENT_SCROLL_END", nullptr, "스크롤이 끝났을 때", EG_SCROLL, 1},
    {"GESTURE", "gesture", "LV_EVENT_GESTURE", nullptr, "스와이프 제스처 (방향 무관)", EG_GESTURE, 1},
    {"GESTURE_LEFT", "gesture_left", "LV_EVENT_GESTURE", "lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_LEFT", "왼쪽으로 스와이프", EG_GESTURE, 1},
    {"GESTURE_RIGHT", "gesture_right", "LV_EVENT_GESTURE", "lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_RIGHT", "오른쪽으로 스와이프", EG_GESTURE, 1},
    {"GESTURE_UP", "gesture_up", "LV_EVENT_GESTURE", "lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_TOP", "위로 스와이프", EG_GESTURE, 1},
    {"GESTURE_DOWN", "gesture_down", "LV_EVENT_GESTURE", "lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_BOTTOM", "아래로 스와이프", EG_GESTURE, 1},
    {"KEY", "key", "LV_EVENT_KEY", nullptr, "키 입력을 받았을 때 (키패드·엔코더)", EG_INPUT, 1},
    {"ROTARY", "rotary", "LV_EVENT_ROTARY", nullptr, "엔코더나 휠을 돌렸을 때", EG_INPUT, 1},
    {"LEAVE", "leave", "LV_EVENT_LEAVE", nullptr, "포커스는 잃었지만 아직 선택된 상태일 때", EG_INPUT, 1},
    {"HOVER_OVER", "hover_over", "LV_EVENT_HOVER_OVER", nullptr, "포인터가 위로 올라왔을 때", EG_INPUT, 2},
    {"HOVER_LEAVE", "hover_leave", "LV_EVENT_HOVER_LEAVE", nullptr, "포인터가 벗어났을 때", EG_INPUT, 2},
    {"READY", "ready", "LV_EVENT_READY", nullptr, "입력이 끝났을 때 (키보드 확인, 텍스트 영역 Enter)", EG_WIDGET, 1},
    {"CANCEL", "cancel", "LV_EVENT_CANCEL", nullptr, "입력을 취소했을 때 (키보드 닫기)", EG_WIDGET, 1},
    {"INSERT", "insert", "LV_EVENT_INSERT", nullptr, "텍스트 영역에 텍스트가 입력되기 직전", EG_WIDGET, 1},
    {"CHECKED", "checked", "LV_EVENT_VALUE_CHANGED", "lv_obj_has_state(lv_event_get_current_target(e), LV_STATE_CHECKED)", "체크되었을 때", EG_WIDGET, 1},
    {"UNCHECKED", "unchecked", "LV_EVENT_VALUE_CHANGED", "!lv_obj_has_state(lv_event_get_current_target(e), LV_STATE_CHECKED)", "체크가 해제되었을 때", EG_WIDGET, 1},
    {"SIZE_CHANGED", "size_changed", "LV_EVENT_SIZE_CHANGED", nullptr, "위치나 크기가 바뀌었을 때", EG_OBJECT, 1},
    {"STYLE_CHANGED", "style_changed", "LV_EVENT_STYLE_CHANGED", nullptr, "스타일이 바뀌었을 때", EG_OBJECT, 1},
    {"LAYOUT_CHANGED", "layout_changed", "LV_EVENT_LAYOUT_CHANGED", nullptr, "레이아웃이 자식의 위치를 다시 정했을 때", EG_OBJECT, 1},
    {"CHILD_CHANGED", "child_changed", "LV_EVENT_CHILD_CHANGED", nullptr, "자식이 추가·삭제되거나 위치·크기가 바뀌었을 때", EG_OBJECT, 1},
    {"DELETE", "delete", "LV_EVENT_DELETE", nullptr, "삭제될 때", EG_OBJECT, 1},
    {"SCREEN_LOAD_START", "screen_load_start", "LV_EVENT_SCREEN_LOAD_START", nullptr, "이 시트로 전환이 시작될 때", EG_SCREEN, 1},
    {"SCREEN_LOADED", "screen_loaded", "LV_EVENT_SCREEN_LOADED", nullptr, "이 시트로 전환이 끝났을 때", EG_SCREEN, 1},
    {"SCREEN_UNLOAD_START", "screen_unload_start", "LV_EVENT_SCREEN_UNLOAD_START", nullptr, "다른 시트로 전환이 시작될 때", EG_SCREEN, 1},
    {"SCREEN_UNLOADED", "screen_unloaded", "LV_EVENT_SCREEN_UNLOADED", nullptr, "다른 시트로 전환이 끝났을 때", EG_SCREEN, 1},
};
const int kEventOrder[EV_COUNT] = {
    EV_CLICKED, EV_SHORT_CLICKED, EV_SINGLE_CLICKED, EV_DOUBLE_CLICKED, EV_TRIPLE_CLICKED, EV_PRESSED, EV_PRESSING, EV_RELEASED, EV_PRESS_LOST,
    EV_LONG_PRESSED, EV_LONG_PRESSED_REPEAT,
    EV_SCROLL_BEGIN, EV_SCROLL, EV_SCROLL_END,
    EV_GESTURE, EV_GESTURE_LEFT, EV_GESTURE_RIGHT, EV_GESTURE_UP, EV_GESTURE_DOWN,
    EV_FOCUSED, EV_DEFOCUSED, EV_LEAVE, EV_KEY, EV_ROTARY, EV_HOVER_OVER, EV_HOVER_LEAVE,
    EV_VALUE_CHANGED, EV_CHECKED, EV_UNCHECKED, EV_READY, EV_CANCEL, EV_INSERT,
    EV_SIZE_CHANGED, EV_STYLE_CHANGED, EV_LAYOUT_CHANGED, EV_CHILD_CHANGED, EV_DELETE,
    EV_SCREEN_LOAD_START, EV_SCREEN_LOADED, EV_SCREEN_UNLOAD_START, EV_SCREEN_UNLOADED,
};
const EventInfo& eventInfo(int e) { return kEvents[std::clamp(e, 0, EV_COUNT - 1)]; }
bool eventForWidget(int e) { return eventInfo(e).group != EG_SCREEN; }
bool eventForSheet(int e) {
    const int g = eventInfo(e).group;
    return g == EG_SCREEN || g == EG_GESTURE || g == EG_PRESS || g == EG_SCROLL;
}
const char* eventLv(int e) { return eventInfo(e).lv; }


static const char* kTrKo[TR_COUNT] = {"없음", "페이드 인", "슬라이드 ←", "슬라이드 →", "슬라이드 ↑", "슬라이드 ↓", "오버레이 ←", "오버레이 →", "오버레이 ↑", "오버레이 ↓",
                                     "페이드 아웃", "슬라이드 아웃 ←", "슬라이드 아웃 →", "슬라이드 아웃 ↑", "슬라이드 아웃 ↓"};

static const char* kTrKey[TR_COUNT] = {"none", "fade", "move_left", "move_right", "move_top", "move_bottom", "over_left", "over_right", "over_top", "over_bottom",
                                      "fade_out", "out_left", "out_right", "out_top", "out_bottom"};

static const char* kTrLv[TR_COUNT] = {"LV_SCREEN_LOAD_ANIM_NONE", "LV_SCREEN_LOAD_ANIM_FADE_IN", "LV_SCREEN_LOAD_ANIM_MOVE_LEFT", "LV_SCREEN_LOAD_ANIM_MOVE_RIGHT",
                                      "LV_SCREEN_LOAD_ANIM_MOVE_TOP", "LV_SCREEN_LOAD_ANIM_MOVE_BOTTOM", "LV_SCREEN_LOAD_ANIM_OVER_LEFT", "LV_SCREEN_LOAD_ANIM_OVER_RIGHT",
                                      "LV_SCREEN_LOAD_ANIM_OVER_TOP", "LV_SCREEN_LOAD_ANIM_OVER_BOTTOM", "LV_SCREEN_LOAD_ANIM_FADE_OUT", "LV_SCREEN_LOAD_ANIM_OUT_LEFT",
                                      "LV_SCREEN_LOAD_ANIM_OUT_RIGHT", "LV_SCREEN_LOAD_ANIM_OUT_TOP", "LV_SCREEN_LOAD_ANIM_OUT_BOTTOM"};

static const char* kTrWhat[TR_COUNT] = {"바로 바뀜", "새 시트가 서서히 나타남",
                                        "두 시트가 함께 ←로 이동", "두 시트가 함께 →로 이동", "두 시트가 함께 ↑로 이동", "두 시트가 함께 ↓로 이동",
                                        "새 시트가 ←로 들어와 덮음", "새 시트가 →로 들어와 덮음", "새 시트가 ↑로 들어와 덮음", "새 시트가 ↓로 들어와 덮음",
                                        "지금 시트가 서서히 사라짐",
                                        "지금 시트가 ←로 나가며 새 시트가 드러남", "지금 시트가 →로 나가며 새 시트가 드러남",
                                        "지금 시트가 ↑로 나가며 새 시트가 드러남", "지금 시트가 ↓로 나가며 새 시트가 드러남"};

const int kTransOrder[TR_COUNT] = {TR_NONE, TR_FADE, TR_FADE_OUT, TR_MOVE_LEFT, TR_MOVE_RIGHT, TR_MOVE_TOP, TR_MOVE_BOTTOM,
                                   TR_OVER_LEFT, TR_OVER_RIGHT, TR_OVER_TOP, TR_OVER_BOTTOM, TR_OUT_LEFT, TR_OUT_RIGHT, TR_OUT_TOP, TR_OUT_BOTTOM};
const char* const kGoBack = "<back>";

const char* transWhat(int t) { return kTrWhat[std::clamp(t, 0, TR_COUNT - 1)]; }

const char* transKo(int t) { return kTrKo[std::clamp(t, 0, TR_COUNT - 1)]; }

const char* transKey(int t) { return kTrKey[std::clamp(t, 0, TR_COUNT - 1)]; }

const char* transLv(int t) { return kTrLv[std::clamp(t, 0, TR_COUNT - 1)]; }

static const char* kActKo[ACT_COUNT] = {"없음", "표시", "숨기기", "표시/숨기기 토글", "체크", "체크 해제", "체크 토글", "값 설정", "값 증감",
                                        "변수 설정", "변수 증감", "변수 토글 (0↔1)", "스타일 추가", "스타일 제거", "색 테마 변경",
                                        "플래그 추가", "플래그 제거", "상태 추가", "상태 제거", "텍스트 설정", "속성 설정", "속성 애니메이션", "키보드 연결"};

static const char* kActKey[ACT_COUNT] = {"none", "show", "hide", "toggle_show", "check", "uncheck", "toggle_check", "set_value", "add_value",
                                         "var_set", "var_add", "var_toggle", "style_add", "style_remove", "theme",
                                         "flag_add", "flag_remove", "state_add", "state_remove", "set_text", "set_prop", "anim_prop", "kb_textarea"};

static const char* kActWhat[ACT_COUNT] = {"", "숨긴 위젯을 표시", "HIDDEN 플래그 추가", "숨겨져 있으면 표시, 아니면 숨기기",
                                          "CHECKED 상태 추가", "CHECKED 상태 제거", "CHECKED 상태를 반대로",
                                          "슬라이더·아크·바·롤러·드롭다운·스핀박스의 값, 탭 뷰의 탭, 타일 뷰의 타일", "지금 값에 더함",
                                          "변수에 값이나 식의 결과를 넣음", "변수에 더함", "0과 1을 오감",
                                          "공유 스타일 추가", "공유 스타일 제거", "화면을 다른 색 테마로 다시 만듦",
                                          "CLICKABLE 등 LVGL 플래그 켜기", "LVGL 플래그 끄기", "DISABLED 등 LVGL 상태 켜기", "LVGL 상태 끄기",
                                          "라벨·텍스트 영역·QR 코드의 텍스트", "X·Y·너비·높이·불투명도, 이미지의 회전·스케일",
                                          "지금 값에서 목표 값까지 애니메이션", "키보드가 입력할 텍스트 영역 지정"};

const int kActOrder[] = {ACT_NONE, -1,
                         ACT_SHOW, ACT_HIDE, ACT_TOGGLE_SHOW, ACT_CHECK, ACT_UNCHECK, ACT_TOGGLE_CHECK,
                         ACT_FLAG_ADD, ACT_FLAG_REMOVE, ACT_STATE_ADD, ACT_STATE_REMOVE, -1,
                         ACT_SET_VALUE, ACT_ADD_VALUE, ACT_SET_TEXT, ACT_SET_PROP, ACT_ANIM_PROP, ACT_KB_TEXTAREA, -1,
                         ACT_STYLE_ADD, ACT_STYLE_REMOVE, ACT_THEME, -1,
                         ACT_VAR_SET, ACT_VAR_ADD, ACT_VAR_TOGGLE};
const int kActOrderCount = (int)(sizeof kActOrder / sizeof kActOrder[0]);

const char* actWhat(int a) { return kActWhat[std::clamp(a, 0, ACT_COUNT - 1)]; }

static const char* kApKo[AP_COUNT] = {"X", "Y", "너비", "높이", "불투명도", "회전", "스케일"};
static const char* kApKey[AP_COUNT] = {"x", "y", "width", "height", "opa", "rotation", "scale"};
static const char* kApWhat[AP_COUNT] = {"px, 정렬 기준에서의 거리", "px, 정렬 기준에서의 거리", "px", "px", "0~255 (255 = 불투명)", "0.1° 단위 (900 = 90°), 이미지만", "256 = 100%, 이미지만"};
const char* apKo(int p) { return kApKo[std::clamp(p, 0, AP_COUNT - 1)]; }
const char* apKey(int p) { return kApKey[std::clamp(p, 0, AP_COUNT - 1)]; }
const char* apWhat(int p) { return kApWhat[std::clamp(p, 0, AP_COUNT - 1)]; }
bool apFits(int p, WType t) { return p < AP_ROTATION || t == WType::Image || t == WType::AnimImg; }
bool actFitsType(int act, WType t) {
    switch (act) {
    case ACT_CHECK: case ACT_UNCHECK: case ACT_TOGGLE_CHECK: return t == WType::Switch || t == WType::Checkbox;
    case ACT_SET_VALUE: case ACT_ADD_VALUE:
        return t == WType::Slider || t == WType::Bar || t == WType::Arc || t == WType::Roller || t == WType::Dropdown || t == WType::Spinbox ||
               t == WType::Tabview || t == WType::Tileview;
    case ACT_SET_TEXT: return t == WType::Label || t == WType::Textarea || t == WType::Qrcode;
    case ACT_KB_TEXTAREA: return t == WType::Keyboard;
    default: return true;
    }
}

const char* actKo(int a) { return kActKo[std::clamp(a, 0, ACT_COUNT - 1)]; }

const char* actKey(int a) { return kActKey[std::clamp(a, 0, ACT_COUNT - 1)]; }

bool actOnVar(int a) { return a == ACT_VAR_SET || a == ACT_VAR_ADD || a == ACT_VAR_TOGGLE; }

const char* varKindKo(int k) {
    static const char* t[VK_COUNT] = {"정수", "실수", "논리변수", "문자열", "색"};
    return t[std::clamp(k, 0, VK_COUNT - 1)];
}
const char* varKindKey(int k) {
    static const char* t[VK_COUNT] = {"int", "float", "bool", "string", "color"};
    return t[std::clamp(k, 0, VK_COUNT - 1)];
}
bool varNumeric(int kind) { return kind == VK_INT || kind == VK_FLOAT || kind == VK_BOOL; }
std::string unescNl(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { o += '\n'; i++; }
        else o += s[i];
    }
    return o;
}

// 위젯의 값에 바인딩할 수 있는 변수 종류(LVGL 9.4의 *_bind_*와 higenis_widgets의 도우미)
bool bindFits(WType t, int kind) {
    switch (t) {
    case WType::Label: return true;                                         // 정수·실수는 틀에, 문자열은 그대로, 색은 안 됨
    case WType::Slider: case WType::Bar: case WType::Arc: return kind == VK_INT || kind == VK_FLOAT || kind == VK_BOOL;
    case WType::Roller: case WType::Dropdown: case WType::Scale: case WType::Spinbox: return kind == VK_INT || kind == VK_BOOL;
    case WType::Switch: case WType::Checkbox: return kind == VK_INT || kind == VK_BOOL;
    case WType::Textarea: return kind == VK_STRING;
    default: return false;
    }
}
bool rangeBindable(WType t) { return t == WType::Slider || t == WType::Bar || t == WType::Arc || t == WType::Spinbox; }
bool optsBindable(WType t) { return t == WType::Dropdown || t == WType::Roller; }
const char* bindColorKo(int p) {
    static const char* t[] = {"배경색", "텍스트 색", "테두리 색"};
    return t[std::clamp(p, 0, 2)];
}
const char* bindColorLv(int p) {
    static const char* t[] = {"LV_STYLE_BG_COLOR", "LV_STYLE_TEXT_COLOR", "LV_STYLE_BORDER_COLOR"};
    return t[std::clamp(p, 0, 2)];
}

bool actUsesVal(int a) { return a == ACT_SET_VALUE || a == ACT_ADD_VALUE || a == ACT_VAR_SET || a == ACT_VAR_ADD || a == ACT_SET_PROP || a == ACT_ANIM_PROP; }

bool actUsesStyle(int a) { return a == ACT_STYLE_ADD || a == ACT_STYLE_REMOVE; }

bool actUsesExpr(int a) { return actOnVar(a) || a == ACT_SET_PROP || a == ACT_ANIM_PROP; }

const char* eventKey(int e) { return eventInfo(e).key; }

const char* eventKo(int e) { return eventInfo(e).name; }

static const char* kAlignLv[] = {"LV_ALIGN_TOP_LEFT", "LV_ALIGN_TOP_MID", "LV_ALIGN_TOP_RIGHT",
                                 "LV_ALIGN_LEFT_MID", "LV_ALIGN_CENTER", "LV_ALIGN_RIGHT_MID",
                                 "LV_ALIGN_BOTTOM_LEFT", "LV_ALIGN_BOTTOM_MID", "LV_ALIGN_BOTTOM_RIGHT"};

static const char* kAlignKo[] = {"왼쪽 위", "가운데 위", "오른쪽 위", "왼쪽 가운데", "정가운데",
                                 "오른쪽 가운데", "왼쪽 아래", "가운데 아래", "오른쪽 아래"};

const char* alignLv(int a) { return kAlignLv[a]; }

const char* alignKo(int a) { return kAlignKo[a]; }

// ───────────────────────── 로직 플로우 ─────────────────────────
static const char* kLkKo[LK_COUNT] = {"이벤트", "타이머", "조건", "스위치", "지연", "반복", "카운터", "동작", "시트 이동", "함수 호출", "로그", "주석"};
static const char* kLkKey[LK_COUNT] = {"event", "timer", "if", "switch", "delay", "loop", "counter", "action", "goto", "call", "log", "note"};
static const char* kLkWhat[LK_COUNT] = {"위젯이나 시트의 이벤트에서 시작", "정한 주기마다(또는 한 번) 시작", "식이 참이면 참, 아니면 거짓으로",
                                        "갈래마다 조건, 처음 참인 갈래로", "정한 시간이 지난 뒤 다음으로", "횟수만큼 반복한 뒤 끝으로",
                                        "들어올 때마다 세다가 횟수를 넘으면 끝으로", "표시, 변수 설정, 속성 애니메이션 등 동작 하나",
                                        "다른 시트나 이전 시트로", "사용자 C 함수를 호출", "로그에 텍스트 출력",
                                        "설명을 적어 두는 메모(실행하지 않음)"};
const char* lkKo(int k) { return kLkKo[std::clamp(k, 0, LK_COUNT - 1)]; }
const char* lkKey(int k) { return kLkKey[std::clamp(k, 0, LK_COUNT - 1)]; }
const char* lkWhat(int k) { return kLkWhat[std::clamp(k, 0, LK_COUNT - 1)]; }
int lkGroup(int k) { return k <= LK_TIMER ? 0 : k <= LK_SWITCH ? 1 : k <= LK_COUNTER ? 2 : k == LK_NOTE ? 4 : 3; }
bool lkHasInput(int k) { return k != LK_EVENT && k != LK_TIMER && k != LK_NOTE; }
int logicOuts(const LogicNode& n) {
    switch (n.kind) {
    case LK_IF: case LK_LOOP: case LK_COUNTER: return 2;
    case LK_SWITCH: return (int)n.cases.size() + 1;
    case LK_NOTE: return 0;
    default: return 1;
    }
}
std::string logicOutLabel(const LogicNode& n, int out) {
    switch (n.kind) {
    case LK_IF: return out == 0 ? "참" : "거짓";
    case LK_LOOP: return out == 0 ? "반복" : "끝";
    case LK_COUNTER: return out == 0 ? "계속" : "끝";
    case LK_SWITCH: return out < (int)n.cases.size() ? (n.cases[out].empty() ? std::string("(조건)") : n.cases[out]) : std::string("그 외");
    default: return "";
    }
}
