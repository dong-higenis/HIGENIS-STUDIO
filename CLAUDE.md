# Higenis Studio for LVGL

Windows용 LVGL v9 화면 편집기입니다. C++17, Win32 + Direct3D 11 + Dear ImGui, 실제 LVGL을 링크해서 미리보기를 그립니다. 기능과 사용법은 [README.md](README.md)에 있습니다.

## 화면을 건드리기 전에

화면(패널, 창, 메뉴, 글귀, 아이콘)을 고치거나 새 기능의 화면을 만들 때는 먼저 [docs/ui-guide.md](docs/ui-guide.md)를 읽으세요. 사용자와 테스터가 실제로 지적한 것들을 규칙으로 적어 둔 문서입니다. 특히 다음은 여러 번 지적받았습니다.

- 늘 보이는 글자를 늘리지 않습니다. 설명은 풍선 도움말에.
- 상자를 늘리거나 쪼개지 않습니다.
- 지어낸 말을 쓰지 않습니다. 문서의 용어표를 따릅니다.
- 새 섹션이나 패널을 만들기 전에 사용자에게 묻습니다.
- 화면을 찍어 보지 않고 끝났다고 하지 않습니다.

## 빌드와 테스트

- 빌드: `build.bat` (Visual Studio 2022 C++ 도구, CMake, Ninja). 결과는 `build\HigenisStudio.exe`.
- 테스트: `tests\run.bat`. 창을 띄우지 않고 `tests\*.txt`의 입력을 재생해 기대값과 비교합니다.
- 스크립트 하나: `HigenisStudio.exe --script x.txt --log y.log --size 1520x940`. 스크립트 안의 `shot 파일.png`가 창을 그림으로 저장합니다.
- 로그 끝의 `RESULT n checks, m fails`에서 검사 수가 0이 아닌지 확인하세요. 스크립트 경로가 틀리면 0건으로 끝나면서 통과처럼 보입니다.
- 사용자가 `build\HigenisStudio.exe`를 열어 두면 링크가 실패합니다(LNK1104). 프로그램을 끄지 말고 다른 폴더에 빌드해서 확인하세요.

## 코드에서 지킬 것

- 도면을 바꾸는 동작은 `commit("무엇을 했는지")`로 끝냅니다(히스토리, 실행 취소).
- 미리보기(`src/lvhost_*.cpp`)와 내보내는 코드(`src/codegen*.cpp`)는 같은 결과를 내야 합니다. 한쪽만 고치지 않습니다.
- 장치에서도 쓰는 도우미는 `src/higenis_fx.c`, `src/higenis_widgets.c`, `src/higenis_logic.c`(로직 플로우 실행)에 둡니다. 미리보기와 내보낸 코드가 같은 파일을 씁니다.
- 새 외부 코드나 글꼴을 넣으면 `assets/THIRD_PARTY_NOTICES.txt`와 정보 창 목록에도 넣습니다.
- 화면과 내보낸 코드에 보이는 이름은 Higenis / `higenis_`입니다.
- 사용자에게 보이는 기능을 더하거나 바꾸면 README도 맞춥니다.
