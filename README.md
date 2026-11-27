# Higenis Studio for LVGL

> A lightweight Windows editor for designing LVGL v9 screens, trying them in a built-in simulator, and exporting C code or a ready-to-build Arduino sketch. The UI is in Korean. [English summary ↓](#english)

LVGL 화면을 **도면 그리듯** 만들고, 그 자리에서 **눌러 보고**, **C 코드나 아두이노 스케치로 내보내는** 가벼운 Windows 편집기예요.
캔버스에 보이는 화면은 흉내 낸 그림이 아니라 **실제 LVGL이 그린 화면**이에요. 장치에서도 똑같이 보여요.

![편집 화면](docs/images/editor.png)

## 이런 걸 할 수 있어요

- **표준도 9장으로 바로 시작**: 온도 조절기, 조명 타일, 커피 머신 같은 완성된 화면을 골라 고치면 돼요.
- **시운전(F5)**: 버튼, 슬라이더, 아크를 장치처럼 눌러 보고, 어떤 콜백이 불리는지 바로 확인해요.
- **C 코드 내보내기**: LVGL v9 코드가 시트별 파일로 나와요. 한글은 화면에 쓴 글자만 골라 글꼴로 만들어 줘요.
- **아두이노 스케치 내보내기**: 보드와 화면 드라이버를 고르면 바로 열어서 업로드할 수 있는 폴더가 나와요.
- **움직임, 그림, 글자 꾸밈**: 부팅 화면 같은 짧은 모션도 도면 안에서 만들 수 있어요.

## 내려받기

[Releases](https://github.com/dong-higenis/HIGENIS-STUDIO/releases)에서 zip을 받아 풀고, `HigenisStudio.exe`를 실행하세요.

- Windows 10/11 64비트에서 돌아가요. 따로 설치할 것은 없어요.
- `HigenisStudio.exe`와 `assets` 폴더는 꼭 같은 곳에 두세요. 글꼴과 표준도가 그 안에 있어요.

## 5분 만에 따라 하기

**1. 표준도 고르기** — `Ctrl+Shift+N`으로 표준도 창을 열고, 마음에 드는 화면을 골라 `이 도면으로 시작`을 눌러요.

![표준도 고르기](docs/images/standards.gif)

**2. 고치기** — 왼쪽 **템플릿**에서 부품을 끌어다 놓고, 오른쪽 **속성**에서 크기·색·글자를 바꿔요. 고른 부품에는 치수선이 붙어서 크기와 자리를 바로 볼 수 있어요.

**3. 눌러 보기** — `F5`로 시운전을 시작해요. 오른쪽 **기록**에 어떤 부품에서 무슨 일이 일어났고 어떤 콜백이 불렸는지 쌓여요. `Esc`를 누르면 도면으로 돌아와요. 시운전 중에 바꾼 값은 도면에 남지 않아요.

![시운전](docs/images/simulate.gif)

**4. 내보내기** — `Ctrl+E`를 누르고 `C 코드`나 `아두이노`를 고른 뒤 `폴더에 저장…`을 눌러요.

![내보내기](docs/images/export.png)

## 화면에서 쓰는 말

이 편집기는 설계 도면에서 쓰는 말을 빌려 왔어요. 처음 보면 낯설 수 있어서 정리해 두었어요.

| 화면에 보이는 말 | 뜻 |
|---|---|
| 표준도 | 시작할 때 고르는 완성된 예제 화면. 파일 메뉴나 `Ctrl+Shift+N` |
| 템플릿 | 부품 목록. 끌어다 놓거나, 누른 뒤 시트에 그려요 |
| 시트 | 화면 한 장 |
| 부품표 | 화면에 놓인 부품들의 나무 구조 |
| 주기 | 이벤트와 콜백 |
| 개정 이력 | 실행 취소 기록. 누르면 그때로 돌아가요 |
| 검도 | 오류 검사. 화면 밖으로 나간 부품, 겹치는 이름, 빠진 콜백, 너무 작은 터치 영역, 글꼴에 없는 글자를 찾아요 |
| 비침 | 다른 시트를 파란 밑그림으로 겹쳐 보기 |
| 시운전 | 실제 LVGL로 돌려서 눌러 보기(시뮬레이터) |
| 내보내기 | C 코드, 아두이노 스케치, 한글 글꼴 만들기 |

도면 파일은 `.hg` 확장자로 저장돼요.

## 기능 자세히 보기

필요한 부분만 펼쳐 보세요.

<details>
<summary><b>시운전</b> — 장치처럼 눌러 보기</summary>

- 버튼, 스위치, 슬라이더, 아크, 드롭다운, 롤러, 스크롤이 장치에서처럼 움직여요. 입력창은 누른 뒤 키보드로 적으면 돼요.
- 오른쪽 **기록**에 부품 이름, 일어난 일, 불린 콜백, 값이 남아요.
- **시트 이동**: 주기(이벤트)의 `이동`에서 넘어갈 시트를 고르면, 시운전에서도 내보낸 코드에서도 그 시트로 가요. 콜백 없이 이동만 걸어도 돼요.
- 콜백 안에서 하는 일은 여러분이 쓸 C 코드라서, 시운전에서는 "불렸다"는 사실만 기록해요. 그래서 아크를 돌려도 온도 글자는 그대로예요.
- 내보낼 글꼴에 없는 글자를 입력하면 장치에서처럼 빈 네모로 보이고, 그 사실을 알려 줘요.

</details>

<details>
<summary><b>보기</b> — 매끈하게 / 픽셀 그대로</summary>

- 평소에는 확대 비율에 맞춰 **다시 그려서** 글자와 둥근 모서리가 또렷해요. 자리와 크기는 장치 해상도에서 LVGL이 정한 그대로예요.
- `P`를 누르거나 아래 막대의 `픽셀`을 켜면, 장치에 실제로 찍힐 픽셀을 키워서 보여 줘요. 1:1에서는 둘이 같아요.

</details>

<details>
<summary><b>움직임</b> — 부팅 화면 같은 짧은 모션</summary>

- 부품 속성의 **05 움직임**에서 `+ 움직임 추가`를 눌러요. 한 부품에 여러 개를 걸면 차례대로 움직여요(나타났다가 머물다 사라지기 등).
- 종류: 들어오기(나타나기·밀려오기·커지기·펼치기·글자 치기), 나가기(사라지기·밀려나기·작아지기), 되풀이(두근두근·깜빡이기·돌기).
- 시작 시간(ms)은 시트가 뜬 순간부터 세요. 느낌은 일정하게, 부드럽게 멈춤, 부드럽게 출발·멈춤, 살짝 넘쳤다 제자리, 통통 튀기 중에서 골라요.
- **저절로 넘어가기**: 시트 속성에서 다음 시트와 시간을 정하면 그때 넘어가요.
- **움직임 표**: 시트 속성에 움직임이 시간 순서로 늘어서요. 눈금 줄을 끌면 그 순간의 모습이 보이고, 줄을 누르면 그 부품이 골라져요.
- 도면에서는 움직이기 전 모습으로 보여요. 시운전(F5)에서 움직이고, `Ctrl+R`로 처음부터 다시 볼 수 있어요.
- 내보낸 코드에서는 `higenis_fx.c`의 `higenis_motion()`, `higenis_after()`가 같은 움직임을 만들어요(LVGL 9.1 이상).

</details>

<details>
<summary><b>그림</b> — PNG·JPG·BMP·GIF 넣기</summary>

- 그림 파일을 창에 **끌어다 놓으면** 그 자리에 들어가요. 이미지 부품 위에 놓으면 그 그림이 바뀌어요. 부품을 두 번 눌러 골라도 돼요.
- 그림은 `.hg` 도면 안에 함께 저장돼서 원본 파일이 없어도 괜찮아요(긴 쪽 2048px까지).
- **맞추기**: 채움(잘라서 꽉 차게), 맞춤(전체가 보이게), 늘림, 원본.
- **액자**: 테두리, 모서리 반경, 배경, 그림자가 그림에도 적용돼요. 반경을 크게 하면 동그란 사진이 돼요.
- **보관 위치**: 플래시에 둘 그림은 C 배열로, SD 카드에 둘 그림은 LVGL `.bin` 파일로 나가요. 둘 다 부품 크기에 맞춰 미리 줄이고 RGB565로 바꿔 두기 때문에 장치가 실행 중에 확대·축소하지 않아요.
- SD 카드에 **이미 있는** `.bin`을 쓰려면 그림은 비워 두고, 보관을 `SD 카드`로 바꾼 뒤 경로만 적으면 돼요. (JPG·PNG를 카드에서 바로 읽는 방식은 아니에요.)
- **손보기**: 보이는 자리, 흐리게, 밝기, 채도, 그늘, 도트 또렷하게, 배경 지우기(단색·체크무늬). 장치에 넣기 전에 미리 처리하니 실행 중 부담이 없어요.
- **투명하게·물들이기**: 스타일의 `그림`에서 불투명도와 색을 정해요. 눌림 같은 상태마다 다르게 할 수도 있어요.

</details>

<details>
<summary><b>글자</b> — 글꼴, 꾸밈, 투명도</summary>

- **글꼴**: 스타일의 `글꼴`에서 함께 든 다섯 가지, PC에 설치된 글꼴, 글꼴 파일 중에서 골라요. 컨테이너에 정하면 안에 든 글자가 물려받아요.
- 도면에는 **쓴 글자의 윤곽만** 담겨서, 그 글꼴이 없는 PC에서도 똑같이 보여요. 새로 쓴 글자는 기본 글꼴로 나오고 검도가 알려 줘요. 내보낼 때도 쓴 글자와 숫자·부호만 담아요.
- PC 글꼴은 **배포하기 전에 사용 조건을 꼭 확인하세요.** 넣기(내장)를 막아 둔 글꼴이면 알려 줘요.
- **투명도**: 글자, 배경, 그림, 전체를 %로 조절해요.
- **글자 꾸밈**(라벨): 그림자, 외곽선, 번짐. `higenis_fx.c`로 함께 나가고 LVGL 9.1 이상의 공개 함수만 써요. 번짐은 글자를 49번 그려서 느린 장치에서는 무거워요.
- **밑판**: 어둡게, 밝게, 형광펜을 한 번에. 글자색도 잘 읽히는 쪽으로 맞춰 줘요.
- 정렬, 글자 사이, 줄 사이, 밑줄·취소선도 돼요. 크기를 정한 라벨은 긴 글을 줄바꿈·점줄임·흐르기·자르기 중 하나로 처리해요(흐르기는 시운전에서 움직여요).
- **검도**: 라벨 아래 그림과 색이 비슷해서 글자가 안 읽히면 몇 %가 안 보이는지 알려 줘요.

</details>

<details>
<summary><b>한글</b> — 쓴 글자만 담는 글꼴</summary>

- 라벨이나 버튼에 한글을 그대로 쓰면 돼요. 내보낼 때 **화면에 쓴 글자만** 뽑아서 `ui_font.c`를 함께 만들어요.
- 기본 글꼴(Montserrat)은 그대로 두고 없는 글자만 이어 붙여요(LVGL `fallback`). 영문과 숫자 배치는 달라지지 않아요.
- 한글은 IBM Plex Sans KR에서 뽑아요. 쓴 글꼴의 OFL 라이선스 전문(`ui_font_OFL.txt`)이 함께 나가니, 배포할 때 같이 넣어 주세요.
- 실행 중에 바뀌는 글자(예: 서버에서 받은 이름)는 도면에 없어서 글꼴에도 없어요. 그런 글자는 도면 어딘가에 미리 적어 두면 담겨요.
- 이모지와 일부 한자는 담을 수 없어서 검도가 오류로 알려 줘요.

</details>

<details>
<summary><b>아두이노</b> — 바로 업로드할 수 있는 스케치</summary>

내보내기 창(`Ctrl+E`)에서 `아두이노`를 고르면, 바로 열어서 업로드할 수 있는 스케치 폴더가 나와요.

- 화면 드라이버(TFT_eSPI, Adafruit ILI9341·ST7789, JD9165 MIPI-DSI, 직접 작성), 핀, 방향, 터치(XPT2046, TFT_eSPI, GT911), 그리기 버퍼 크기와 장수, PSRAM, 화면 주기, SD 카드(SPI, SDMMC)를 창에서 정해요.
- `보드` 목록에서 알려진 보드를 고르면 한 번에 채워져요: CYD(ESP32-2432S028), **JC1060P470**(ESP32-P4, 7인치 1024 × 600, GT911, TF 카드).
- JC1060P470은 추가 라이브러리 없이 ESP32 보드 패키지 3.1 이상만으로 컴파일돼요. LVGL은 내부 RAM에 그리고 DMA2D가 화면 버퍼로 옮기며, 두 코어가 나눠 그려요. 터치는 다섯 손가락까지 읽어요(`higenis_touch_point()`). 밝기는 `higenis_backlight()`로 바꿔요.
- **LVGL 9.1 이상**이 필요해요. 8.x 라이브러리로는 컴파일되지 않아요.
- ESP32는 `build_opt.h`가 LVGL 설정을 대신해서 `lv_conf.h`를 만질 필요가 없어요. 다른 보드는 함께 나오는 `lv_conf.h`를 libraries 폴더에 복사하세요.
- 콜백은 `.ino`에 직접 만들면 그것이 쓰이고, 안 만들면 빈 함수가 쓰여요. 다시 내보내도 `.ino`는 덮어쓰지 않아요.
- ESP32, ESP32-S3, ESP32-C3, ESP32-P4(코어 3.3.12), Raspberry Pi Pico(rp2040 코어)에서 실제로 컴파일해 봤어요. JC1060P470 실기 동작은 아직 확인하지 못했어요.

</details>

<details>
<summary><b>기호, 게이지, 원형 화면</b></summary>

- **기호**: 라벨·버튼·체크박스의 글자 칸 옆 `기호`에서 LVGL 내장 기호 59개를 골라요. 내보내면 `LV_SYMBOL_WIFI` 같은 매크로가 돼요.
- **게이지**: 아크의 `게이지`를 켜면 손잡이가 사라지고 보여 주기만 하는 계기판이 돼요.
- **원형 화면**: 해상도가 정사각형일 때 켤 수 있어요. 화면 밖으로 잘리는 귀퉁이를 덮어 보여 주고, 그 자리에 있는 부품을 검도가 알려 줘요.
- 글자 크기는 10~28, 36, 48px이에요.

</details>

## 표준도

아홉 장이 들어 있어요. 새 도면으로 시작하거나, 해상도가 같으면 지금 도면에 시트로 더할 수 있어요.

| 번호 | 이름 | 해상도 | 배치를 참고한 곳 |
|---|---|---|---|
| 01 | 온도 조절기 | 480 × 272 | Boisti13/esp32-s3-thermostat (MIT) |
| 02 | 조명 타일 | 320 × 240 | timsouth94/cyd-ha-dashboard (MIT) |
| 03 | 방 제어 | 480 × 480 | firsttris/esphome-room-panel (MIT) |
| 04 | 가공기 상태판 | 800 × 480 | jeyeager65/FluidTouch (MIT), 색 원칙은 ISA-101 |
| 05 | 사흘 예보 | 320 × 240 | nicholaswilde/cyd-weather-station (Apache-2.0) |
| 06 | PC 상태 | 480 × 480 | jboucly/desk-monitor (MIT) |
| 07 | 둥근 커피 머신 | 360 × 360 원형 | kaspizzo/lamarzocco (Apache-2.0) |
| 08 | 전자종이 리모컨 | 540 × 960 | Boisti13/papers3-dashboard (MIT) |
| 09 | 네 칸 메뉴와 대기열 | 800 × 480 | Slint 프린터 데모 (MIT) |

화면 배치만 참고했어요. 코드, 그림, 글꼴은 가져오지 않았고 색, 글자 크기, 부품 모양은 새로 정했어요. 출처는 내보낸 `ui.h` 머리말에도 남아요.

**내 표준도 더하기**: `assets\standards` 폴더에 `.hg` 파일을 넣고 프로그램을 다시 켜면 돼요. 파일 이름 순서대로 놓여요.
설명과 출처는 파일 첫머리에 `about`, `credit` 줄로 적어요(이름과 내용 사이는 탭).

## 명령줄로 쓰기

빌드 스크립트에서 창 없이 내보낼 때 편해요.

| 명령 | 하는 일 |
|---|---|
| `HigenisStudio.exe 도면.hg` | 도면 열기 |
| `HigenisStudio.exe 도면.hg --export 폴더` | 창 없이 C 코드 내보내기 |
| `HigenisStudio.exe 도면.hg --arduino 폴더` | 창 없이 아두이노 스케치 만들기 |
| `HigenisStudio.exe --script 파일 --log 파일 --size 1520x940` | 입력을 재생하고 화면을 저장(자체 점검용) |

## 알아 두면 좋은 한계

- Windows 전용이에요.
- 한 번에 부품 하나만 고를 수 있어요.
- 고른 글꼴에는 자간 조정(커닝)이 없어요. 이모지 같은 컬러 글꼴은 쓸 수 없어요.
- 글자 꾸밈은 라벨에만 돼요.
- 그림의 움직임(GIF 재생)은 첫 장만 써요.
- 표준도의 날씨 그림은 둥근 상자로 그린 거예요. 그림 파일을 쓰려면 이미지 부품으로 바꾸세요.
- 어두운 테마의 표준도를 밝은 도면에 시트로 더하면, 테마 색을 쓰는 부분(꺼진 스위치 등)이 달라져요.
- 원형 화면은 미리보기와 검도에서만 달라요. 내보낸 코드는 정사각형 화면과 같아요.
- 아두이노 화면 드라이버는 위에 적은 것들뿐이에요. RGB 패널 같은 다른 화면은 `직접 작성`으로 이어 주세요.
- 여러 손가락 터치는 직접 읽을 수 있지만, LVGL의 핀치·회전 제스처에는 아직 연결하지 않았어요.
- 매끈하게 보기는 화면용이에요. 실제 장치의 글자는 `픽셀` 보기와 같아요.
- 시운전 속도는 PC 기준이에요. 장치의 CPU와 화면 전송 속도는 흉내 내지 않아요.

## 직접 빌드하기

**필요한 것**: Visual Studio 2022(무료 Build Tools도 돼요)의 **C++를 사용한 데스크톱 개발** 워크로드. CMake와 Ninja가 이 안에 함께 들어 있어요.

LVGL과 Dear ImGui는 서브모듈이라 `--recursive`로 받아야 해요. `--shallow-submodules`를 붙이면 서브모듈의 지난 기록은 빼고 받아서 더 빨라요.

```powershell
git clone --recursive --shallow-submodules https://github.com/dong-higenis/HIGENIS-STUDIO.git
cd HIGENIS-STUDIO
.\build.bat
```

- 다 되면 `build\HigenisStudio.exe`와 `build\assets`가 생겨요. 이 둘만 있으면 다른 PC에서도 돌아가요.
- 이미 받았는데 `third_party\lvgl`이 비어 있으면 `git submodule update --init`을 실행하세요.
- 시험은 `.\tests\run.bat`이에요. 창을 띄우지 않고 마우스·키보드 입력을 재생해서, 결과가 기대와 같은지 하나씩 확인해요.

<details>
<summary>소스 구조</summary>

| 파일 | 역할 |
|---|---|
| `src/main.cpp` | 창, Direct3D 11, 파일 대화상자 |
| `src/model.cpp` | 부품 트리, 개정 이력, 검도, 저장과 불러오기 |
| `src/lvhost.cpp` | 모델을 실제 LVGL 객체로 만들어 그리기, 시운전 |
| `src/smooth.cpp` | LVGL의 그리기 명령을 화면 배율로 다시 그리기 |
| `src/codegen.cpp` | LVGL v9 C 코드 만들기 |
| `src/arduino.cpp` | 아두이노 스케치 만들기 |
| `src/fontgen.cpp` | 쓴 글자만 담은 글꼴 만들기(미리보기와 내보내기가 함께 써요) |
| `src/fontface.cpp` | 글꼴 고르기, 도면에 담는 윤곽 |
| `src/fonthint.cpp` | 글자 획을 픽셀에 맞추기 |
| `src/higenis_fx.c` | 글자 꾸밈과 움직임(미리보기와 내보낸 코드가 함께 써요) |
| `src/image.cpp` | 그림 읽기, 크기 맞추기, LVGL 형식으로 바꾸기 |
| `src/ui_kit.cpp` | 팔레트, 글꼴, 치수선·개정 구름·도장, 컨트롤 |
| `src/ui_canvas.cpp` | 시트, 자, 선택, 스냅, 거리 재기, 표제란 |
| `src/ui_panels.cpp` | 상단, 템플릿, 부품표, 속성, 내보내기·검도 창 |
| `src/ui_sim.cpp` | 시운전 화면 |

</details>

## 라이선스

Higenis가 쓴 코드는 [MIT 라이선스](LICENSE)예요.
함께 쓴 LVGL 9.6.0, Dear ImGui 1.93.0, stb, 글꼴(IBM Plex Sans KR, Barlow Condensed, Chivo Mono, Montserrat, Font Awesome 기호)은 각자의 라이선스를 따르며, [assets/THIRD_PARTY_NOTICES.txt](assets/THIRD_PARTY_NOTICES.txt)에 모아 두었어요. 프로그램 안에서는 왼쪽 위 이름표나 파일 → 프로그램 정보에서 볼 수 있어요.

프로그램을 다시 배포할 때는 `assets` 폴더를 통째로 함께 넣어 주세요.

**내보낸 코드**(ui.c, 시트 파일, 아두이노 스케치)는 도면을 만든 분의 것이고, 마음대로 쓰셔도 돼요. 다만 아래 두 가지는 각자의 라이선스를 따라요.

- `ui_font.c`: 함께 든 글꼴에서 뽑은 글자는 SIL OFL 1.1이에요. 배포할 때 `ui_font_OFL.txt`를 함께 넣어 주세요. PC 글꼴은 그 글꼴의 조건을 따라요.
- JD9165 화면용 `higenis_port.cpp`: Espressif의 초기화 값 표가 들어 있어 Apache License 2.0을 따라요. `LICENSE-jd9165.txt`를 함께 넣어 주세요.

LVGL은 해당 권리자의 상표이며, 이 프로젝트는 LVGL 프로젝트와 관계가 없어요.

---

<a id="english"></a>
## English

**Higenis Studio for LVGL** is a lightweight Windows editor for LVGL v9 screens. The canvas is rendered by the real LVGL library, so what you see is what the device shows. The UI is in Korean.

- Start from one of nine bundled template screens (thermostat, light tiles, coffee machine, and more).
- Press `F5` to try the screen in a built-in simulator. A log shows every event and the callback it fires.
- Press `Ctrl+E` to export LVGL v9 C code, or a ready-to-build Arduino sketch (ESP32, ESP32-S3/C3/P4, Raspberry Pi Pico). Korean text is exported as a font that contains only the glyphs you used.
- Download a build from [Releases](https://github.com/dong-higenis/HIGENIS-STUDIO/releases), or build it with Visual Studio 2022 and `build.bat` (see above).

Code written by Higenis is under the [MIT License](LICENSE). Third-party components keep their own licenses; see [assets/THIRD_PARTY_NOTICES.txt](assets/THIRD_PARTY_NOTICES.txt). Code exported by the program belongs to you, except the font glyphs in `ui_font.c` (SIL OFL 1.1) and the JD9165 panel table (Apache-2.0). LVGL is a trademark of its respective owner; this project is not affiliated with the LVGL project.
