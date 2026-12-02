# Higenis Studio for LVGL

> A lightweight Windows editor for designing LVGL v9 screens, trying them in a built-in simulator, and exporting C code or a ready-to-build Arduino sketch. The UI is in Korean. [English summary ↓](#english)

LVGL의 용이한 작성을 위해 제작된 간단한 디자인 에디터입니다.

LVGL 화면을 **도면 그리듯** 만들고, 그 자리에서 **눌러 보고**, **C 코드나 아두이노 스케치로 내보낼 수** 있습니다.
캔버스에 보이는 화면은 흉내 낸 그림이 아니라 **실제 LVGL이 그린 화면**이므로 장치에서도 똑같이 보입니다.

![편집 화면](docs/images/editor.png)

## 어떤 기능이 있나요?

- **레퍼런스 템플릿 9장 제공**: 오픈 리소스로 사용 가능한 템플릿이 미리 제공됩니다.
- **시뮬레이터(F5)**: 버튼, 슬라이더, 아크를 장치처럼 눌러 볼 수 있고, 어떤 콜백이 불리는지 바로 확인 가능합니다.
- **C 코드 Export**: LVGL v9용 C 코드가 추출됩니다. 한글은 화면에 쓴 글자만 골라 글꼴로 함께 만들어 줍니다.
- **아두이노 스케치 내보내기**: 사용할 보드, 핀 번호, 드라이버 등을 설정하면 바로 컴파일 가능하도록 내보낼 수 있습니다.
- **움직임, 그림, 글자 데코레이션**: 부팅 화면 같은 짧은 모션도 도면 안에서 만들 수 있습니다.
- **여러 위젯 편집**: 영역으로 고르고 함께 옮기기, 정렬·간격·크기 맞추기, 복사·붙여넣기, 잠금, 자에서 끌어내는 안내선을 지원합니다.
- **코드 없이 동작 만들기**: 변수를 위젯에 묶고, 버튼으로 값을 바꾸거나 위젯을 보이고 숨기며, 시트를 옮길 때 밀기·덮기·나타나기 전환 효과를 줍니다.
- **큰 프로젝트용**: 공유 스타일, 이름 붙인 색 팔레트, 컨테이너 Flex 배치, 다국어 번역 표, 여러 곳에 넣고 한 번에 고치는 컴포넌트.
- **입력과 표시 위젯**: 화면 키보드(입력창에 연결), QR 코드, 바늘 게이지, 선·막대 차트, 모달 창, 탭.
- **배경과 그라데이션**: 시트 배경 그림 견본(새벽, 노을, 바다 등)과 위젯 배경 그라데이션.

## 내려받기

[Releases](https://github.com/dong-higenis/HIGENIS-STUDIO/releases)에서 zip을 받아 압축을 풀고 `HigenisStudio.exe`를 실행하면 됩니다.

- Windows 10/11 64비트에서 동작하며, 별도 설치는 필요 없습니다.
- `HigenisStudio.exe`와 `assets` 폴더는 반드시 같은 위치에 두어야 합니다. 글꼴과 템플릿이 그 안에 있습니다.

## 빠르게 시작하기

**1. 템플릿 고르기** — `Ctrl+Shift+N`으로 템플릿 창을 열고, 원하는 화면을 고른 뒤 `이 도면으로 시작`을 누릅니다.

![템플릿 고르기](docs/images/standards.gif)

**2. 수정하기** — 왼쪽 **위젯** 목록에서 위젯을 끌어다 놓고, 오른쪽 **속성**에서 크기·색·글자를 바꿉니다. 선택한 위젯에는 치수선이 표시되어 크기와 위치를 바로 확인할 수 있습니다.

**3. 시뮬레이터** — `F5`로 시뮬레이터를 시작합니다. 오른쪽 **기록**에 어떤 위젯에서 어떤 이벤트가 발생했고 어떤 콜백이 불렸는지 표시됩니다. `Esc`를 누르면 도면으로 돌아오며, 시뮬레이터 중 바꾼 값은 도면에 남지 않습니다.

![시뮬레이터](docs/images/simulate.gif)

**4. 내보내기** — `Ctrl+E`를 누르고 `C 코드` 또는 `아두이노`를 선택한 뒤 `폴더에 저장…`을 누릅니다.

![내보내기](docs/images/export.png)

## 화면 용어

화면에 나오는 주요 용어입니다.

| 화면에 보이는 말 | 뜻 |
|---|---|
| 템플릿 | 시작할 때 고르는 레퍼런스 화면. 파일 메뉴 또는 `Ctrl+Shift+N` |
| 위젯 | 왼쪽 위젯 목록. 끌어다 놓거나, 누른 뒤 시트에 그립니다 |
| 시트 | 장치에 표시되는 화면 한 장(LVGL screen) |
| 부품표 | 시트에 놓인 위젯들의 트리 |
| 이벤트 | 위젯에서 일어나는 일(클릭, 값 변경 등)과 그때 불릴 콜백 |
| 히스토리 | 실행 취소 기록. 누르면 그 시점으로 돌아갑니다 |
| 검사 | 화면 밖 위젯, 이름 중복, 콜백 누락, 너무 작은 터치 영역, 글꼴에 없는 글자를 찾습니다 |
| 어니언 스킨 | 다른 시트를 파란 밑그림으로 겹쳐 보기 |
| 시뮬레이터 | 실제 LVGL로 동작시켜 눌러 보기 |
| 내보내기 | C 코드, 아두이노 스케치, 한글 글꼴 생성 |

도면 파일은 `.hg` 확장자로 저장됩니다.

## 기능 상세

필요한 항목만 펼쳐서 보시면 됩니다.

<details>
<summary><b>편집</b> — 여러 개 고르기, 정렬, 복사, 잠금, 안내선</summary>

- **여러 개 고르기**: 빈 곳에서 끌면 상자 안에 다 들어온 위젯이 골라지고, `Shift`+클릭으로 하나씩 더하거나 뺍니다. 부품표에서는 `Ctrl`이나 `Shift`를 누르고 클릭합니다. `Ctrl+A`는 시트의 위젯을 모두 고릅니다.
- 고른 것 가운데 하나를 끌면 모두 함께 움직이고, 방향키·숨기기·복제·삭제도 함께 적용됩니다.
- **정렬**: 여러 개를 고르면 오른쪽에 정렬 단추가 나옵니다. 왼쪽·가운데·오른쪽·위·가운데·아래 맞춤, 가로·세로 간격 같게(셋 이상), 같은 너비·높이가 있습니다. 크기 맞추기는 굵은 테두리로 표시된, 마지막에 고른 위젯이 기준입니다. 하나만 골랐을 때는 오른쪽 클릭 메뉴의 `정렬`로 부모 안쪽에 맞춥니다.
- **복사·붙여넣기**: `Ctrl+C`, `Ctrl+X`, `Ctrl+V`. 같은 시트에서는 조금 비켜서, 다른 시트에서는 같은 자리에 붙습니다. 다른 도면으로 가져가면 쓰던 그림도 함께 옮겨집니다.
- **잠금**: `L`이나 부품표의 자물쇠로 잠급니다. 잠긴 위젯은 캔버스에서 끌거나 방향키로 움직이지 않고, 그 위에서 끌면 영역 선택이 됩니다. 내보낸 코드와는 상관없습니다.
- **안내선**: 위 자에서 끌면 가로선, 왼쪽 자에서 끌면 세로선이 생깁니다. 위젯을 옮기거나 크기를 바꿀 때 안내선에 붙고, 선을 다시 자로 끌어 놓으면 지워집니다. 안내선은 도면에 저장됩니다.

</details>

<details>
<summary><b>위젯과 배경</b> — 키보드, QR 코드, 게이지, 차트, 탭, 그라데이션</summary>

- **글자 바로 고치기**: 라벨·버튼·체크박스를 캔버스에서 두 번 누르면 그 자리에서 고칩니다. `Enter` 확정, `Ctrl+Enter` 줄바꿈, `Esc` 취소.
- **키보드**: `입력창`에서 연결할 입력창을 고릅니다. `누른 입력창`이면 시트의 어느 입력창이든 누른 곳에 글자가 들어갑니다. `누를 때만 보이기`를 켜면 입력창을 누를 때 나타나고 확인·취소하면 숨습니다(편집 화면에서는 늘 보임). 모드는 글자·숫자.
- **QR 코드**: 내용과 점 색을 정합니다. 가로·세로 중 짧은 쪽이 QR 크기입니다. 내보낸 프로젝트의 `lv_conf.h`에 `LV_USE_QRCODE 1`이 필요합니다(아두이노 내보내기는 알아서 넣습니다).
- **게이지**: `lv_scale` 둥근 눈금(270°)과 바늘. 내보낸 코드의 `이름_needle`로 `lv_scale_set_line_needle_value()`를 불러 바늘을 움직입니다.
- **차트**: 선 또는 막대. 값은 쉼표로 나눠 적습니다(최대 100개).
- **탭**: 탭 뷰의 목록에서 끌어서 순서를 바꾸고, 탭 페이지에서는 `‹ 이전` `다음 ›`으로 옆 탭으로 넘어갑니다. 탭 바 위치·높이(너비)와 처음 열릴 탭을 정합니다.
- **배경 그림**: 시트 속성의 `배경 그림`에서 견본을 고르면 시트 크기 그림이 맨 뒤에 깔립니다(잠긴 그림 위젯 `img_bg`). 그림처럼 플래시나 SD에 담기고 RGB565로 바꿀 때 띠가 지지 않게 디더링합니다.
- **그라데이션**: 위젯 스타일의 `바탕`에서 `그라데이션`(위→아래, 왼쪽→오른쪽)과 `끝 색`을 정합니다.

</details>

<details>
<summary><b>시뮬레이터</b> — 장치처럼 눌러 보기</summary>

- 버튼, 스위치, 슬라이더, 아크, 드롭다운, 롤러, 스크롤이 장치와 똑같이 동작합니다. 입력창은 누른 뒤 키보드로 입력합니다.
- 오른쪽 **기록**에 위젯 이름, 발생한 이벤트, 불린 콜백, 값이 남습니다.
- **시트 이동**: 이벤트의 `이동`에서 넘어갈 시트를 고르면 시뮬레이터와 내보낸 코드 모두에서 해당 시트로 이동합니다. 콜백 없이 이동만 설정해도 됩니다.
- 콜백 안의 일은 사용자가 작성할 C 코드이므로, 시뮬레이터에서는 콜백이 불렸다는 사실만 기록합니다. 아크를 돌릴 때 온도 글자도 바뀌게 하려면 둘을 같은 **변수**에 묶으면 됩니다(아래 "동작과 변수").
- 내보낼 글꼴에 없는 글자를 입력하면 장치와 마찬가지로 빈 네모로 표시되고, 그 사실을 알려 줍니다.

</details>

<details>
<summary><b>동작과 변수</b> — 코드 없이 화면을 움직이기</summary>

- **변수**: 시트 속성(아무것도 고르지 않은 상태)의 `변수`에서 이름, 처음 값, 최소·최대를 정합니다. 내보낸 코드에서는 `ui_vars.h`의 `lv_subject_t`(LVGL observer)가 됩니다.
- **묶기**: 라벨·슬라이더·바·아크·롤러·드롭다운·스위치·체크박스의 `설정`에서 변수를 고르면 값이 서로 따라 바뀝니다. 라벨은 글자의 `%d` 자리에 값이 들어갑니다(예: `%d°`). `+ 새 변수로 묶기`는 위젯의 지금 값과 범위로 변수를 만듭니다.
- 펌웨어에서는 `lv_subject_set_int(&subj_temp, 25);`처럼 변수만 바꾸면 묶인 위젯이 모두 따라옵니다.
- **동작**: 이벤트마다 `동작`을 고릅니다. 보이기·숨기기(바꾸기), 켜기·끄기(바꾸기), 값 정하기·더하기, 변수 정하기·더하기·0과 1 바꾸기가 있습니다. 콜백 없이 동작만 설정해도 됩니다.
- **전환 효과**: 이벤트의 `이동`이나 시트의 `저절로 넘어가기`에 나타나기, 밀기, 덮기(네 방향)와 시간을 정합니다.
- 시뮬레이터에서 그대로 동작하고, 기록에 바뀐 값이 남습니다. 시뮬레이터에서 바뀐 값은 도면에 남지 않습니다.
- 변수를 쓰면 내보낸 코드에 **LVGL 9.4 이상**이 필요합니다. 그보다 낮으면 컴파일할 때 그렇다고 알려 줍니다. 전환 효과와 위젯 동작은 9.1에서도 됩니다.

</details>

<details>
<summary><b>큰 프로젝트용</b> — 공유 스타일, 색 팔레트, Flex 배치, 다국어, 컴포넌트</summary>

- **공유 스타일**: 위젯의 `스타일` 머리 오른쪽 메뉴에서 `지금 모양으로 새 스타일`을 만들고 다른 위젯에 연결합니다. 한 위젯을 고친 뒤 `고친 것을 스타일에 반영`하면 같은 스타일의 위젯이 함께 바뀝니다. 위젯마다 직접 고친 속성은 그대로 둡니다. 여러 개를 고른 상태에서 한꺼번에 연결할 수도 있습니다.
- **색 팔레트**: 시트 속성의 `색`에서 색에 이름을 붙입니다. 색 고르기 창 맨 위에 팔레트가 나오고, 팔레트에서 색을 바꾸면 그 색을 쓰는 모든 곳이 바뀝니다. 내보낸 코드에서는 `ui_colors.h`의 `UI_COLOR_이름`이 됩니다.
- **Flex 배치**: 컨테이너의 `설정`에서 `배치`를 가로·세로(줄바꿈 포함)로 고르면 안의 위젯이 순서대로 놓입니다. 정렬과 간격을 정하고, 안의 위젯은 `늘리기`로 남는 자리를 나눠 가집니다. 배치 안에서 위젯을 끌면 자리 대신 순서가 바뀝니다.
- **다국어**: 시트 속성의 `언어`에서 언어를 더하고, `번역 표`에서 모든 시트의 글자를 언어별로 적습니다. 언어 옆 동그라미로 미리보기와 시뮬레이터 언어를 고르며, 그 상태에서 고친 글자는 그 언어의 번역이 됩니다. 빈 번역은 검사가 권고로 알려 줍니다. 내보낸 코드에서는 `ui_lang.c`의 `ui_set_language(UI_LANG_EN)`으로 바꾸고, 지금 화면을 그 언어로 다시 만듭니다.
- **컴포넌트**: 위젯(보통 컨테이너)을 오른쪽 클릭해 `컴포넌트로 만들기`를 고르고, 빈 곳을 오른쪽 클릭해 `컴포넌트 넣기`로 여러 곳에 넣습니다. 한 곳을 고친 뒤 위젯 머리 오른쪽 메뉴에서 `고친 것을 컴포넌트에 반영`하면 다른 곳이 따라옵니다. 곳마다 직접 고친 글자나 속성, 놓인 자리는 그대로 둡니다. 내보낸 코드에서는 보통 위젯으로 나옵니다.

</details>

<details>
<summary><b>보기</b> — 매끈하게 / 픽셀 그대로</summary>

- 기본 보기는 확대 비율에 맞춰 **다시 그리기** 때문에 글자와 둥근 모서리가 선명합니다. 위치와 크기는 장치 해상도에서 LVGL이 정한 그대로입니다.
- `P`를 누르거나 하단 막대의 `픽셀`을 켜면 장치에 실제로 찍히는 픽셀을 확대해서 보여 줍니다. 1:1 배율에서는 두 보기가 같습니다.

</details>

<details>
<summary><b>움직임</b> — 부팅 화면 같은 짧은 모션</summary>

- 위젯 속성의 **05 움직임**에서 `+ 움직임 추가`를 누릅니다. 한 위젯에 여러 개를 추가하면 순서대로 동작합니다(나타났다가 머물고 사라지기 등).
- 종류: 들어오기(나타나기·밀려오기·커지기·펼치기·글자 치기), 나가기(사라지기·밀려나기·작아지기), 반복(두근두근·깜빡이기·돌기).
- 시작 시간(ms)은 시트가 표시된 순간부터 계산합니다. 효과는 일정하게, 부드럽게 멈춤, 부드럽게 출발·멈춤, 살짝 넘쳤다 제자리, 통통 튀기 중에서 고릅니다.
- **자동 넘김**: 시트 속성에서 다음 시트와 시간을 정하면 해당 시점에 다음 시트로 넘어갑니다.
- **움직임 표**: 시트 속성에 움직임이 시간 순으로 나열됩니다. 눈금 줄을 끌면 그 순간의 모습이 표시되고, 줄을 누르면 해당 위젯이 선택됩니다.
- 도면에서는 움직이기 전 상태로 표시됩니다. 시뮬레이터(F5)에서 동작하며, `Ctrl+R`로 처음부터 다시 볼 수 있습니다.
- 내보낸 코드에서는 `higenis_fx.c`의 `higenis_motion()`, `higenis_after()`가 같은 움직임을 만듭니다(LVGL 9.1 이상).

</details>

<details>
<summary><b>그림</b> — PNG·JPG·BMP·GIF 넣기</summary>

- 그림 파일을 창에 **끌어다 놓으면** 그 위치에 들어갑니다. 이미지 위젯 위에 놓으면 그림이 교체됩니다. 위젯을 더블클릭해서 선택할 수도 있습니다.
- 그림은 `.hg` 도면 안에 함께 저장되므로 원본 파일이 없어도 됩니다(긴 쪽 2048px까지).
- **맞추기**: 채움(잘라서 꽉 차게), 맞춤(전체가 보이게), 늘림, 원본.
- **액자**: 테두리, 모서리 반경, 배경, 그림자가 그림에도 적용됩니다. 반경을 크게 하면 원형 사진이 됩니다.
- **저장 위치**: 플래시에 둘 그림은 C 배열로, SD 카드에 둘 그림은 LVGL `.bin` 파일로 내보냅니다. 둘 다 위젯 크기에 맞춰 미리 줄이고 RGB565로 변환하므로 장치가 실행 중에 확대·축소하지 않습니다.
- SD 카드에 **이미 있는** `.bin`을 쓰려면 그림은 비워 두고 저장 위치를 `SD 카드`로 바꾼 뒤 경로만 입력하면 됩니다. (JPG·PNG를 카드에서 직접 읽는 방식은 아닙니다.)
- **보정**: 보이는 영역, 흐림, 밝기, 채도, 그늘, 도트 선명하게, 배경 제거(단색·체크무늬). 장치에 넣기 전에 미리 처리하므로 실행 중 부담이 없습니다.
- **투명도·색 입히기**: 스타일의 `그림`에서 불투명도와 색을 정합니다. 눌림 등 상태별로 다르게 설정할 수도 있습니다.

</details>

<details>
<summary><b>글자</b> — 글꼴, 꾸밈, 투명도</summary>

- **글꼴**: 스타일의 `글꼴`에서 내장 글꼴 다섯 가지, PC에 설치된 글꼴, 글꼴 파일 중에서 선택합니다. 컨테이너에 지정하면 안의 글자가 상속받습니다.
- 도면에는 **사용한 글자의 윤곽만** 저장되므로, 해당 글꼴이 없는 PC에서도 똑같이 보입니다. 새로 입력한 글자는 기본 글꼴로 표시되고 검사가 알려 줍니다. 내보낼 때도 사용한 글자와 숫자·기호만 포함합니다.
- PC 글꼴은 **배포 전에 반드시 사용 조건을 확인하세요.** 임베딩이 제한된 글꼴이면 알려 줍니다.
- **투명도**: 글자, 배경, 그림, 전체를 %로 조절합니다.
- **글자 데코레이션**(라벨): 그림자, 외곽선, 번짐. `higenis_fx.c`로 함께 내보내며 LVGL 9.1 이상의 공개 함수만 사용합니다. 번짐은 글자를 49번 그리므로 느린 장치에서는 부담이 될 수 있습니다.
- **밑판**: 어둡게, 밝게, 형광펜을 한 번에 적용합니다. 글자색도 잘 읽히는 쪽으로 맞춰 줍니다.
- 정렬, 자간, 행간, 밑줄·취소선을 지원합니다. 크기를 지정한 라벨은 긴 글을 줄바꿈·말줄임·흐르기·자르기 중 하나로 처리합니다(흐르기는 시뮬레이터에서 동작합니다).
- **검사**: 라벨 아래 그림과 색이 비슷해 글자가 잘 안 보이면 몇 %가 가려지는지 알려 줍니다.

</details>

<details>
<summary><b>한글</b> — 사용한 글자만 담는 글꼴</summary>

- 라벨이나 버튼에 한글을 그대로 입력하면 됩니다. 내보낼 때 **화면에 사용한 글자만** 뽑아서 `ui_font.c`를 함께 생성합니다.
- 기본 글꼴(Montserrat)은 그대로 두고 없는 글자만 이어 붙입니다(LVGL `fallback`). 영문과 숫자 배치는 바뀌지 않습니다.
- 한글은 IBM Plex Sans KR에서 추출합니다. 사용한 글꼴의 OFL 라이선스 전문(`ui_font_OFL.txt`)이 함께 생성되므로 배포 시 같이 포함하세요.
- 실행 중에 바뀌는 글자(예: 서버에서 받은 이름)는 도면에 없으므로 글꼴에도 포함되지 않습니다. 이런 글자는 도면 어딘가에 미리 적어 두면 포함됩니다.
- 이모지와 일부 한자는 포함할 수 없으며, 검사가 오류로 알려 줍니다.

</details>

<details>
<summary><b>아두이노</b> — 바로 업로드 가능한 스케치</summary>

내보내기 창(`Ctrl+E`)에서 `아두이노`를 선택하면 바로 열어서 업로드할 수 있는 스케치 폴더가 생성됩니다.

- 화면 드라이버(TFT_eSPI, Adafruit ILI9341·ST7789, JD9165 MIPI-DSI, 직접 작성), 핀, 방향, 터치(XPT2046, TFT_eSPI, GT911), 그리기 버퍼 크기와 개수, PSRAM, 화면 주기, SD 카드(SPI, SDMMC)를 창에서 설정합니다.
- `보드` 목록에서 지원 보드를 고르면 한 번에 채워집니다: CYD(ESP32-2432S028), **JC1060P470**(ESP32-P4, 7인치 1024 × 600, GT911, TF 카드).
- JC1060P470은 추가 라이브러리 없이 ESP32 보드 패키지 3.1 이상만으로 컴파일됩니다. LVGL은 내부 RAM에 그리고 DMA2D가 화면 버퍼로 옮기며, 두 코어가 나눠서 그립니다. 터치는 멀티터치로 최대 5 point까지 읽고(`higenis_touch_point()`), 밝기는 `higenis_backlight()`로 조절합니다.
- **LVGL 9.1 이상**이 필요합니다. 8.x 라이브러리로는 컴파일되지 않습니다.
- ESP32는 `build_opt.h`가 LVGL 설정을 대신하므로 `lv_conf.h`를 수정할 필요가 없습니다. 다른 보드는 함께 생성되는 `lv_conf.h`를 libraries 폴더에 복사하세요.
- 콜백은 `.ino`에 직접 작성하면 그것이 사용되고, 작성하지 않으면 빈 함수가 사용됩니다. 다시 내보내도 `.ino`는 덮어쓰지 않습니다.
- ESP32, ESP32-S3, ESP32-C3, ESP32-P4(코어 3.3.12), Raspberry Pi Pico(rp2040 코어)에서 컴파일을 확인했습니다. JC1060P470 실기 동작은 아직 확인하지 못했습니다.

</details>

<details>
<summary><b>기호, 게이지, 원형 화면</b></summary>

- **기호**: 라벨·버튼·체크박스의 글자 칸 옆 `기호`에서 LVGL 내장 기호 59개를 선택합니다. 내보내면 `LV_SYMBOL_WIFI` 같은 매크로가 됩니다.
- **게이지**: 아크의 `게이지`를 켜면 손잡이가 사라지고 표시 전용 계기판이 됩니다.
- **원형 화면**: 해상도가 정사각형일 때 켤 수 있습니다. 화면 밖으로 잘리는 모서리를 가려서 보여 주고, 그 영역에 있는 위젯을 검사가 알려 줍니다.
- 글자 크기는 10~28, 36, 48px을 지원합니다.

</details>

## 레퍼런스 템플릿

아홉 장이 들어 있습니다. 새 도면으로 시작하거나, 해상도가 같으면 현재 도면에 시트로 추가할 수 있습니다.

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

화면 배치만 참고했으며 코드, 그림, 글꼴은 가져오지 않았습니다. 색, 글자 크기, 위젯 모양은 새로 디자인했습니다. 출처는 내보낸 `ui.h` 머리말에도 남습니다.

**템플릿 추가하기**: `assets\standards` 폴더에 `.hg` 파일을 넣고 프로그램을 다시 실행하면 됩니다. 파일 이름 순서대로 표시됩니다.
설명과 출처는 파일 첫머리에 `about`, `credit` 줄로 적습니다(이름과 내용 사이는 탭).

## 명령줄 사용

빌드 스크립트에서 창 없이 내보낼 때 사용합니다.

| 명령 | 동작 |
|---|---|
| `HigenisStudio.exe 도면.hg` | 도면 열기 |
| `HigenisStudio.exe 도면.hg --export 폴더` | 창 없이 C 코드 내보내기 |
| `HigenisStudio.exe 도면.hg --arduino 폴더` | 창 없이 아두이노 스케치 생성 |
| `HigenisStudio.exe --script 파일 --log 파일 --size 1520x940` | 입력을 재생하고 화면을 저장(자체 점검용) |
| `HigenisCli 명령…` | 열려 있는 Higenis Studio에 명령 보내기(아래 "에이전트 연결") |

### 에이전트 연결

Higenis Studio가 열려 있으면 로컬 파이프 `\\.\pipe\higenis-studio`로 명령을 받습니다. AI 에이전트나 스크립트가 지금 열린 도면을 고치면 화면에 바로 나타나고, 고친 것은 히스토리에 남아 되돌릴 수 있습니다. 누군가 파이프로 명령을 보내면 위쪽 막대에 `● 에이전트 연결됨`이 나타나고, 마지막 명령 뒤 5초쯤 지나면 흐려지며 사라집니다(`HigenisCli`는 명령마다 붙었다가 바로 끊기 때문입니다).

```powershell
.\build\HigenisCli.exe add label lbl_hello - 20 20 160 30
.\build\HigenisCli.exe set lbl_hello text 안녕하세요
.\build\HigenisCli.exe get text:lbl_hello
.\build\HigenisCli.exe shot C:\temp\now.png
Get-Content 명령.txt | .\build\HigenisCli.exe
```

PowerShell 5.1에서 한글 명령을 파이프(`|`)로 넘길 때는 먼저 `$OutputEncoding = [Text.UTF8Encoding]::new()`를 실행하세요. 낱말로 넘기는 명령은 그대로 됩니다.

- **읽기**: `get 키[:위젯]`, `list`(지금 시트의 위젯), `sheets`, `doc`(도면 전체 글), `help`.
- **고치기**: `add`, `set 위젯 항목 값`, `del`, `setst`(스타일), `addevent`, `bind`, `addmotion`, `delmotion`, `select`, `screen`, `undo`, `redo`, `save` 등 자체 점검 재생과 같은 명령입니다. `help`가 목록을 보여 줍니다.
- **움직임**: `addmotion 위젯 종류 [지연ms 길이ms 가속 방향 정도 되풀이]`. 빈 칸이나 `-`는 속성 패널의 기본값입니다. 예: `addmotion card grow 250 700 overshoot - 92`, `addmotion led_now pulse 2500 900 in_out - 35 1`. `delmotion 위젯 번호`(패널 순서, 1부터)나 `delmotion 위젯 all`로 지웁니다.
- **화면 보기**: `shot 경로.png`는 지금 창을 그림으로 저장한 뒤 답합니다.
- 답은 결과 줄과 `ok`/`error …` 한 줄입니다. `HigenisCli`는 오류면 끝 코드 1, 프로그램이 열려 있지 않으면 2를 돌려줍니다.
- 저장하지 않은 변경이 있으면 도면을 통째로 바꾸는 `load`는 거절합니다. 파이프는 이 PC에서 같은 사용자(와 관리자)만 쓸 수 있고 원격 연결은 거부합니다.
- 창을 둘 이상 열면 두 번째 창부터 이름 뒤에 프로세스 번호가 붙습니다. `도움말 → 에이전트 파이프 이름 복사`로 확인하고 `HigenisCli --pipe 이름 …`으로 보냅니다.

## 알려진 제한 사항

- Windows 전용입니다.
- 한 번에 위젯 하나만 선택할 수 있습니다.
- 선택한 글꼴에는 자간 조정(커닝)이 없습니다. 이모지 같은 컬러 글꼴은 사용할 수 없습니다.
- 글자 데코레이션은 라벨에만 적용됩니다.
- 그림의 움직임(GIF 재생)은 첫 프레임만 사용합니다.
- 템플릿의 날씨 그림은 둥근 상자로 그린 것입니다. 그림 파일을 쓰려면 이미지 위젯으로 바꾸세요.
- 어두운 테마의 템플릿을 밝은 도면에 시트로 추가하면 테마 색을 쓰는 부분(꺼진 스위치 등)이 달라집니다.
- 원형 화면은 미리보기와 검사에서만 다르게 처리됩니다. 내보낸 코드는 정사각형 화면과 같습니다.
- 아두이노 화면 드라이버는 위에 적은 것만 지원합니다. RGB 패널 등 다른 화면은 `직접 작성`으로 연결하세요.
- 멀티 터치는 직접 읽을 수 있지만, LVGL의 핀치·회전 제스처에는 아직 연결되어 있지 않습니다.
- 매끈하게 보기는 화면 표시용입니다. 실제 장치의 글자는 `픽셀` 보기와 같습니다.
- 시뮬레이터 속도는 PC 기준입니다. 장치의 CPU와 화면 전송 속도는 반영하지 않습니다.

## 직접 빌드하기

**필요 환경**: Visual Studio 2022(무료 Build Tools 가능)의 **C++를 사용한 데스크톱 개발** 워크로드. CMake와 Ninja가 함께 포함되어 있습니다.

LVGL과 Dear ImGui는 서브모듈이므로 `--recursive`로 받아야 합니다. `--shallow-submodules`를 붙이면 서브모듈의 이전 기록을 제외하고 받아 더 빠릅니다.

```powershell
git clone --recursive --shallow-submodules https://github.com/dong-higenis/HIGENIS-STUDIO.git
cd HIGENIS-STUDIO
.\build.bat
```

- 빌드가 끝나면 `build\HigenisStudio.exe`와 `build\assets`가 생성됩니다. 이 두 가지만 있으면 다른 PC에서도 실행됩니다. 에이전트용 `build\HigenisCli.exe`는 필요할 때만 함께 두면 됩니다.
- 이미 받았는데 `third_party\lvgl`이 비어 있다면 `git submodule update --init`을 실행하세요.
- 테스트는 `.\tests\run.bat`입니다. 창을 띄우지 않고 마우스·키보드 입력을 재생해 결과가 기대와 같은지 확인합니다.

<details>
<summary>소스 구조</summary>

| 파일 | 역할 |
|---|---|
| `src/main.cpp` | 창, Direct3D 11, 파일 대화상자 |
| `src/model.cpp` | 위젯 트리, 히스토리, 검사, 저장과 불러오기 |
| `src/lvhost.cpp` | 모델을 실제 LVGL 객체로 만들어 그리기, 시뮬레이터 |
| `src/smooth.cpp` | LVGL의 그리기 명령을 화면 배율로 다시 그리기 |
| `src/codegen.cpp` | LVGL v9 C 코드 생성 |
| `src/arduino.cpp` | 아두이노 스케치 생성 |
| `src/fontgen.cpp` | 사용한 글자만 담은 글꼴 생성(미리보기와 내보내기 공용) |
| `src/fontface.cpp` | 글꼴 선택, 도면에 저장하는 윤곽 |
| `src/fonthint.cpp` | 글자 획을 픽셀에 맞추기 |
| `src/higenis_fx.c` | 글자 데코레이션과 움직임(미리보기와 내보낸 코드 공용) |
| `src/image.cpp` | 그림 읽기, 크기 맞추기, LVGL 형식 변환 |
| `src/ui_kit.cpp` | 팔레트, 글꼴, 치수선·개정 구름·도장, 컨트롤 |
| `src/ui_canvas.cpp` | 시트, 자, 안내선, 선택, 스냅, 거리 재기, 표제란 |
| `src/ui_panels.cpp` | 상단, 위젯 목록, 부품표, 속성, 내보내기·검사 창 |
| `src/ui_select.cpp` | 여러 개 선택, 정렬, 복사·붙여넣기, 잠금 |
| `src/comp.cpp` | 컴포넌트: 만들기, 넣기, 반영과 되돌리기 |
| `src/ui_sim.cpp` | 시뮬레이터 화면 |

</details>

## 라이선스

Higenis가 작성한 코드는 [MIT 라이선스](LICENSE)를 따릅니다.
함께 사용한 LVGL 9.6.0, Dear ImGui 1.93.0, stb, 글꼴(IBM Plex Sans KR, Barlow Condensed, Chivo Mono, Montserrat, Font Awesome 기호)은 각자의 라이선스를 따르며, [assets/THIRD_PARTY_NOTICES.txt](assets/THIRD_PARTY_NOTICES.txt)에 정리되어 있습니다. 프로그램 안에서는 왼쪽 위 이름표 또는 파일 → 프로그램 정보에서 확인할 수 있습니다.

프로그램을 재배포할 때는 `assets` 폴더를 통째로 함께 포함하세요.

**내보낸 코드**(ui.c, 시트 파일, 아두이노 스케치)는 도면을 만든 사람의 것이며 자유롭게 사용할 수 있습니다. 단, 아래 두 가지는 각자의 라이선스를 따릅니다.

- `ui_font.c`: 내장 글꼴에서 추출한 글자는 SIL OFL 1.1을 따릅니다. 배포 시 `ui_font_OFL.txt`를 함께 포함하세요. PC 글꼴은 해당 글꼴의 조건을 따릅니다.
- JD9165 화면용 `higenis_port.cpp`: Espressif의 초기화 값 표가 포함되어 Apache License 2.0을 따릅니다. `LICENSE-jd9165.txt`를 함께 포함하세요.

LVGL은 해당 권리자의 상표이며, 이 프로젝트는 LVGL 프로젝트와 관계가 없습니다.

---

<a id="english"></a>
## English

**Higenis Studio for LVGL** is a lightweight Windows editor for LVGL v9 screens. The canvas is rendered by the real LVGL library, so what you see is what the device shows. The UI is in Korean.

- Start from one of nine bundled reference templates (thermostat, light tiles, coffee machine, and more).
- Select several widgets (marquee or Shift+click), align and distribute them, copy and paste between sheets, lock widgets, and drag guides out of the rulers.
- Build behavior without code: bind widgets to variables (exported as LVGL `lv_subject_t`, LVGL 9.4+), let events show/hide widgets or change values, and pick screen transition animations.
- For larger projects: shared styles, a named color palette (`UI_COLOR_*`), flex layout for containers, a translation table with `ui_set_language()`, and reusable components that update every placed copy.
- Press `F5` to try the screen in a built-in simulator. A log shows every event and the callback it fires.
- Press `Ctrl+E` to export LVGL v9 C code, or a ready-to-build Arduino sketch (ESP32, ESP32-S3/C3/P4, Raspberry Pi Pico). Korean text is exported as a font that contains only the glyphs you used.
- Download a build from [Releases](https://github.com/dong-higenis/HIGENIS-STUDIO/releases), or build it with Visual Studio 2022 and `build.bat` (see above).

Code written by Higenis is under the [MIT License](LICENSE). Third-party components keep their own licenses; see [assets/THIRD_PARTY_NOTICES.txt](assets/THIRD_PARTY_NOTICES.txt). Code exported by the program belongs to you, except the font glyphs in `ui_font.c` (SIL OFL 1.1) and the JD9165 panel table (Apache-2.0). LVGL is a trademark of its respective owner; this project is not affiliated with the LVGL project.
