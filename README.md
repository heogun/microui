# ![microui](https://user-images.githubusercontent.com/3920290/75171571-be83c500-5723-11ea-8a50-504cc2ae1109.png)

microui는 ANSI C로 작성한 작고 이식성 높은 **즉시 모드 UI 라이브러리**다. 프로그램은 매 프레임 필요한 위젯을 함수로 호출하고, 그 자리에서 클릭이나 입력 결과를 확인한다. microui가 만든 그리기 명령을 화면에 표시하는 일은 프로그램의 렌더러가 맡는다.

[원본 저장소](https://github.com/rxi/microui) · [원본 브라우저 데모](https://floooh.github.io/sokol-html5/sgl-microui-sapp.html) · [사용 안내서 원문](doc/usage.md)

![D2Coding으로 표시한 microui 데모. 오른쪽 위 입력 상자에서 마지막 음절을 조합 중이다.](doc/demo-ko.png)

## 주요 기능

- 원본 기준 약 1,100줄의 ANSI C로 구현했다.
- 호출자가 준비한 고정 크기 `mu_Context` 안에 상태와 명령을 보관한다. 라이브러리가 별도로 메모리를 할당할 필요가 없다.
- 창, 스크롤 가능한 패널, 버튼, 슬라이더, 텍스트 상자, 레이블, 체크 상자, 자동 줄바꿈 텍스트를 제공한다.
- 행과 열로 위젯을 배치하고 직접 만든 위젯을 추가할 수 있다.
- 사각형과 글자를 그릴 수 있는 다양한 렌더러에 연결할 수 있다.

## 빌드와 실행

이 저장소의 `ko-comments` 브랜치에는 라이브러리와 데모에 한글 주석이 달려 있다. 아래 명령은 Ubuntu 기준이다. 데모 창을 띄우려면 그래픽 환경이 필요하다. Windows에서는 GUI 앱을 지원하는 WSL 환경에서 실행할 수 있다.

```sh
sudo apt update
sudo apt install git build-essential pkg-config libsdl2-dev libsdl2-ttf-dev libgl-dev
git clone -b ko-comments https://github.com/heogun/microui.git
cd microui
```

### 데모 실행하기

저장소 최상위에서 두 명령을 실행한다. [빌드 스크립트](demo/build.sh)는 `demo` 디렉터리에 실행 파일을 만든다.

```sh
bash demo/build.sh
./demo/a.out
```

[네이버 D2Coding 1.4.0](https://github.com/naver/d2-coding-font/releases/tag/VER1.4.0) 일반 글꼴을 [demo/fonts](demo/fonts)에 동봉했다. 글꼴을 따로 설치할 필요가 없다. 실행 파일을 다른 곳에 복사한다면 `fonts` 폴더도 실행 파일 옆에 둔다.

### 한글 입력해 보기

1. 운영체제에서 한글 입력기를 켠다. 데모를 열면 오른쪽 위 **한글 입력과 기록** 창의 입력 칸에 커서가 놓인다. 다른 위젯을 눌렀다면 입력 칸을 다시 클릭한다.
2. `한글 연습`을 입력한다. 조합 중인 음절에는 밑줄이 표시된다. 조합 중의 **Backspace**는 입력기가 처리한다. 확정된 글자는 **Backspace**를 한 번 누르면 맨 뒤부터 한 음절씩 지워진다.
3. 조합을 끝낸 뒤 **Enter**를 누르거나 **보내기**를 클릭한다. 위쪽 기록에 입력한 문장이 추가된다. 긴 문장은 글자 경계에서 줄을 바꾼다.
4. 왼쪽 **D2Coding 글꼴 견본**에서 한글과 영문의 폭을 비교한다. **배경색** 슬라이더와 오른쪽 **스타일 편집기**로 화면 색을 바꿀 수 있다. 데모를 끝내려면 운영체제의 창 닫기 버튼으로 바깥쪽 창을 닫는다.

한글이 보이는데 입력되지 않는다면 같은 그래픽 환경에서 다른 앱에도 한글을 입력할 수 있는지 확인한다. 글꼴은 글자의 모양을 제공하고, 자모를 한 음절로 조합하는 작업은 운영체제의 입력기(IME)가 맡는다.

### 라이브러리만 사용하기

SDL2, SDL2_ttf와 OpenGL은 데모에만 필요하다. 다른 프로젝트에서는 [src/microui.c](src/microui.c)를 함께 컴파일하고 [src/microui.h](src/microui.h)를 포함한다. 다음 명령은 저장소 최상위에서 라이브러리만 목적 파일로 만든다. 화면이 없는 환경에서도 실행할 수 있다.

```sh
gcc -std=c11 -Wall -Isrc -c src/microui.c -o microui.o
```

`microui.o`를 애플리케이션과 함께 링크한다. 프로그램을 시작할 때 `mu_init`으로 문맥을 한 번 초기화하고 글자 너비와 높이를 구하는 `text_width`, `text_height` 콜백을 등록한다. 매 프레임의 순서는 다음과 같다.

1. `mu_input_*` 함수에 마우스와 키보드 입력을 전달한다.
2. `mu_begin(ctx)`을 호출하고 창과 위젯을 구성한 뒤 `mu_end(ctx)`로 마친다.
3. `mu_Command *cmd = NULL`로 시작해 `mu_next_command(ctx, &cmd)`가 돌려주는 명령을 차례로 그린다.

### 다른 앱에서 한글 입력 연결하기

- 입력기의 조합 문자열은 `mu_input_preedit(ctx, text)`로 매번 교체하고 취소할 때는 빈 문자열을 전달한다. 확정된 문자열만 `mu_input_text(ctx, text)`로 전달한다. 조합과 확정 이벤트를 구분하는 예는 [`handle_event`](demo/main.c#L283)에 있다.
- `mu_end` 뒤에 `ctx->text_focus`와 `ctx->text_cursor`를 읽어 입력기 활성화와 후보 창 위치를 갱신한다. 데모의 [`update_ime`](demo/main.c#L328)가 이 일을 한다.
- [`mu_textbox_raw`](src/microui.c#L981)는 입력을 문자열 끝에 추가한다. 버퍼 용량은 널 문자를 포함한 바이트 수다. 데모의 입력 칸은 512바이트이며, 남은 공간에 글자 전체가 들어가지 않으면 그 글자부터 생략한다.
- 화면에 그릴 때와 너비를 잴 때 같은 글꼴을 사용한다. `text_width`의 길이 인자는 UTF-8 바이트 수이며 `-1`은 문자열 전체를 뜻한다. `mu_Context`에 입력기 상태가 추가됐으므로 기존 앱은 새 헤더와 함께 다시 빌드한다.

### 테스트

저장소 최상위에서 `bash demo/build.sh test`를 실행한다. [UTF-8 검사](tests/utf8.c)는 입력 버퍼 경계, 삭제와 줄바꿈을 확인한다. [데모 검사](tests/ime.c)는 SDL의 조합·확정 이벤트를 재현해 한글 너비, 커서 이동과 제출 결과를 확인한다.

그래픽 환경이 없는 Linux에서는 SDL과 OpenGL이 오프스크린 렌더링을 지원한다면 아래 명령을 쓸 수 있다.

```sh
SDL_VIDEODRIVER=offscreen bash demo/build.sh test
```

## 예제

아래 코드를 `mu_begin`과 `mu_end` 사이에 넣으면 두 줄짜리 창을 만든다. 첫 버튼은 메시지를 출력하고 두 번째 버튼은 팝업을 연다. 첫 열의 너비는 60픽셀이고 `-1`은 남은 너비를 모두 쓰라는 뜻이다.

![두 행에 버튼을 배치한 예제 창](https://user-images.githubusercontent.com/3920290/75187058-2b598800-5741-11ea-9358-38caf59f8791.png)
```c
if (mu_begin_window(ctx, "My Window", mu_rect(10, 10, 140, 86))) {
  mu_layout_row(ctx, 2, (int[]) { 60, -1 }, 0);

  mu_label(ctx, "First:");
  if (mu_button(ctx, "Button1")) {
    printf("Button1 pressed\n");
  }

  mu_label(ctx, "Second:");
  if (mu_button(ctx, "Button2")) {
    mu_open_popup(ctx, "My Popup");
  }

  if (mu_begin_popup(ctx, "My Popup")) {
    mu_label(ctx, "Hello world!");
    mu_end_popup(ctx);
  }

  mu_end_window(ctx);
}
```

`mu_begin_window`가 참일 때만 위젯을 배치하고 `mu_end_window`를 호출한다. 팝업도 같은 규칙을 따른다. `mu_open_popup`은 버튼을 눌렀을 때 한 번 호출하고, 열린 팝업의 내용은 매 프레임 `mu_begin_popup` 안에서 구성한다.

## 소스 코드 읽는 순서

**버튼 1을 클릭한 뒤 로그에 한 줄이 보이기까지**를 따라가면 입력과 화면 출력의 경계를 이해하기 쉽다.

1. **입력 수집** — [데모의 `main`](demo/main.c#L371)에서 `SDL_PollEvent`가 돌려준 마우스 이벤트를 `handle_event`가 [`mu_input_mousedown`](src/microui.c#L451)에 넘기는 부분을 찾는다. 입력 상태가 보관되는 곳은 [`mu_Context`](src/microui.h#L215)다.
2. **한 프레임 구성** — [`process_frame`](demo/main.c#L237)이 `mu_begin`과 `mu_end` 사이에서 세 창을 만드는 순서를 확인한다. [`test_window`](demo/main.c#L32) 안의 `버튼 1`을 찾는다.
3. **버튼 판정** — [`mu_button` 매크로](src/microui.h#L345)를 따라 [`mu_button_ex`](src/microui.c#L937)로 간다. [`mu_layout_next`](src/microui.c#L749)가 버튼 영역을 정하고 [`mu_update_control`](src/microui.c#L861)이 마우스 위치와 포커스를 처리한다. 버튼을 누르면 `MU_RES_SUBMIT`이 반환된다.
4. **로그 갱신** — [`write_log`](demo/main.c#L17)가 메시지를 버퍼에 붙인다. 이 데모는 [`log_window`](demo/main.c#L147)를 `test_window`보다 먼저 호출하므로 버튼에서 추가한 메시지는 **다음 프레임**에 그려진다.
5. **화면 출력** — [`mu_end`](src/microui.c#L186)가 창의 앞뒤 순서에 맞춰 명령을 연결한다. [`draw_frame`](demo/main.c#L345)이 [`mu_next_command`](src/microui.c#L591)로 명령을 꺼내면 [`r_draw_text`](demo/renderer.c#L227)가 D2Coding으로 만든 문자열 텍스처를 그린다. 이어서 [`r_present`](demo/renderer.c#L291)가 화면에 표시한다.

## 기여와 라이선스

원본 프로젝트는 사용자가 위젯과 UI 요소를 직접 추가할 수 있도록 핵심을 작게 유지한다. 기능을 추가하는 풀 리퀘스트는 병합되지 않을 가능성이 크며 버그 보고는 환영한다.

microui는 자유 소프트웨어다. [MIT 라이선스](LICENSE) 조건에 따라 수정하고 재배포할 수 있다.

데모에 동봉한 [D2Coding.ttf](demo/fonts/D2Coding.ttf)는 네이버의 원본 글꼴이다. 글꼴에는 별도의 [SIL Open Font License 1.1](demo/fonts/OFL.txt)이 적용된다. 글꼴을 재배포할 때는 저작권 고지와 라이선스도 함께 포함한다.
