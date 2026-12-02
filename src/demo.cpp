// 예제 도면과 빈 도면
#include "model.h"


// ───────────────────────── 데모 도면 ─────────────────────────
static Widget& put(Document& d, Screen& s, WType t, const char* name, int parent, int x, int y, int w, int h) {
    int id = addWidget(d, s, t, parent, x, y, w, h);
    Widget* wd = findWidget(s, id);
    wd->name = name;
    return *wd;
}

static void setStyle(Widget& w, int st, int prop, int v) { w.style[st][prop] = {true, v}; }

Document makeDemoDocument() {
    Document d;
    d.project = "온도 조절기";
    d.screens.push_back({});
    Screen& s = d.screens[0];
    s.name = "home";
    {
        Widget& w = put(d, s, WType::Label, "lbl_title", 0, 20, 16, 0, 0);
        w.text = "거실"; w.autoSize = true;
        setStyle(w, ST_DEFAULT, SP_TEXT_FONT, 20);
    }
    {
        Widget& w = put(d, s, WType::Label, "lbl_time", 0, -20, 20, 0, 0);
        w.text = "21:40"; w.autoSize = true; w.align = 2;
        setStyle(w, ST_DEFAULT, SP_TEXT_COLOR, 0x6B7280);
        setStyle(w, ST_DEFAULT, SP_TEXT_FONT, 16);
    }
    {
        Widget& w = put(d, s, WType::Arc, "arc_temp", 0, 20, 64, 150, 150);
        w.minv = 10; w.maxv = 30; w.value = 22;
        w.events.push_back({EV_VALUE_CHANGED, "on_temp_changed"});
    }
    {
        Widget& w = put(d, s, WType::Label, "lbl_temp", 0, -145, 3, 0, 0);
        w.text = "22.5°"; w.autoSize = true; w.align = 4;
        setStyle(w, ST_DEFAULT, SP_TEXT_FONT, 28);
    }
    {
        Widget& w = put(d, s, WType::Label, "lbl_mode", 0, 196, 66, 0, 0);
        w.text = "운전 모드"; w.autoSize = true;
        setStyle(w, ST_DEFAULT, SP_TEXT_COLOR, 0x6B7280);
    }
    {
        Widget& w = put(d, s, WType::Dropdown, "dd_mode", 0, 196, 88, 150, 40);
        w.text2 = "자동\n냉방\n난방";
        w.events.push_back({EV_VALUE_CHANGED, "on_mode_changed"});
    }
    {
        Widget& w = put(d, s, WType::Label, "lbl_eco", 0, 372, 66, 0, 0);
        w.text = "절전"; w.autoSize = true;
        setStyle(w, ST_DEFAULT, SP_TEXT_COLOR, 0x6B7280);
    }
    {
        Widget& w = put(d, s, WType::Switch, "sw_eco", 0, 372, 94, 56, 28);
        w.checked = true;
    }
    {
        Widget& w = put(d, s, WType::Label, "lbl_fan", 0, 196, 146, 0, 0);
        w.text = "바람 세기"; w.autoSize = true;
        setStyle(w, ST_DEFAULT, SP_TEXT_COLOR, 0x6B7280);
    }
    {
        Widget& w = put(d, s, WType::Slider, "sl_fan", 0, 200, 176, 256, 8);
        w.value = 60;
    }
    {
        Widget& w = put(d, s, WType::Button, "btn_schedule", 0, 196, 212, 140, 40);
        w.text = "예약";
        setStyle(w, ST_DEFAULT, SP_BG_COLOR, 0xFFFFFF);
        setStyle(w, ST_DEFAULT, SP_BORDER_COLOR, 0x2196F3);
        setStyle(w, ST_DEFAULT, SP_BORDER_WIDTH, 2);
        setStyle(w, ST_DEFAULT, SP_TEXT_COLOR, 0x2196F3);
        w.events.push_back({EV_CLICKED, "", "settings"});
    }
    {
        Widget& w = put(d, s, WType::Button, "btn_start", 0, 356, 212, 100, 40);
        w.text = "시작";
        setStyle(w, ST_PRESSED, SP_BG_COLOR, 0x0D47A1);
        w.events.push_back({EV_CLICKED, "on_start"});
    }

    d.screens.push_back({});
    Screen& t = d.screens[1];
    t.name = "settings";
    {
        Widget& w = put(d, t, WType::Label, "lbl_title", 0, 20, 16, 0, 0);
        w.text = "설정"; w.autoSize = true;
        setStyle(w, ST_DEFAULT, SP_TEXT_FONT, 20);
    }
    {
        Widget& c = put(d, t, WType::Container, "cont_wifi", 0, 20, 56, 268, 120);
        (void)c;
        int cid = c.id;
        Widget& l = put(d, t, WType::Label, "lbl_wifi", cid, 0, 0, 0, 0);
        l.text = "Wi-Fi 네트워크"; l.autoSize = true;
        Widget& ta = put(d, t, WType::Textarea, "ta_ssid", cid, 0, 28, 228, 40);
        ta.text2 = "네트워크 이름"; ta.checked = true;
    }
    {
        Widget& w = put(d, t, WType::Checkbox, "cb_update", 0, 20, 196, 0, 0);
        w.text = "자동 업데이트"; w.autoSize = true; w.checked = true;
    }
    {
        Widget& w = put(d, t, WType::Roller, "rol_bright", 0, 316, 56, 140, 120);
        w.text2 = "25%\n50%\n75%\n100%"; w.value = 2;
    }
    {
        Widget& w = put(d, t, WType::Bar, "bar_battery", 0, 316, 200, 140, 12);
        w.value = 72;
    }
    {
        Widget& w = put(d, t, WType::Led, "led_link", 0, -24, 24, 14, 14);
        w.align = 2; w.color = 0x4CAF50;
    }
    {
        Widget& w = put(d, t, WType::Button, "btn_back", 0, 316, 222, 140, 36);
        w.text = "돌아가기";
        w.events.push_back({EV_CLICKED, "", "home"});
    }
    return d;
}

Document makeEmptyDocument() {
    Document d;
    d.project = "untitled";
    d.screens.push_back({});
    d.screens[0].name = "main";
    return d;
}
