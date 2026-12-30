// 데모는 SDL 이벤트를 microui 입력으로 변환하고 세 창을 구성한 뒤
// 명령 목록을 순회하면서 renderer.c의 그리기 함수를 호출한다.

#include <SDL2/SDL.h>
#include <stdio.h>
#include "renderer.h"
#include "microui.h"


static char logbuf[16384];
static int logbuf_updated = 0;
static float bg[3] = { 90, 95, 100 };


// 로그 공간이 부족하면 오래된 항목을 줄 단위로 비운다.
// UTF-8 글자의 중간에서 잘라 다음 줄이 깨지는 일을 피한다.
static void write_log(const char *text) {
  size_t len = strlen(text);
  if (!len || len >= sizeof(logbuf)) { return; }
  while (strlen(logbuf) + len + 2 > sizeof(logbuf)) {
    char *next = strchr(logbuf, '\n');
    if (!next) { logbuf[0] = '\0'; break; }
    memmove(logbuf, next + 1, strlen(next + 1) + 1);
  }
  if (logbuf[0]) { strcat(logbuf, "\n"); }
  strcat(logbuf, text);
  logbuf_updated = 1;
}


// 창 하나에서 버튼, 팝업, 트리, 줄바꿈, 색상 슬라이더를 함께 보여 준다.
static void test_window(mu_Context *ctx) {
  // 창이 열렸을 때만 내용을 만들고 마지막에 mu_end_window를 호출한다.
  if (mu_begin_window(ctx, "위젯 둘러보기", mu_rect(16, 16, 356, 568))) {
    mu_Container *win = mu_get_current_container(ctx);
    win->rect.w = mu_max(win->rect.w, 240);
    win->rect.h = mu_max(win->rect.h, 300);

    // 첫 열은 설명용으로 54픽셀을 쓰고 두 번째 열은 남은 폭을 모두 사용한다.
    if (mu_header(ctx, "창 정보")) {
      mu_Container *win = mu_get_current_container(ctx);
      char buf[64];
      mu_layout_row(ctx, 2, (int[]) { 54, -1 }, 0);
      mu_label(ctx,"위치");
      sprintf(buf, "%d, %d", win->rect.x, win->rect.y); mu_label(ctx, buf);
      mu_label(ctx, "크기");
      sprintf(buf, "%d, %d", win->rect.w, win->rect.h); mu_label(ctx, buf);
    }

    // 같은 행 배치를 반복해 두 줄에 버튼을 놓는다.
    // 반환값을 검사한 자리에서 클릭을 처리한다.
    if (mu_header_ex(ctx, "버튼과 팝업", MU_OPT_EXPANDED)) {
      mu_layout_row(ctx, 3, (int[]) { 96, -112, -1 }, 0);
      mu_label(ctx, "첫째 줄");
      if (mu_button(ctx, "버튼 1")) { write_log("버튼 1을 눌렀습니다."); }
      if (mu_button(ctx, "버튼 2")) { write_log("버튼 2를 눌렀습니다."); }
      mu_label(ctx, "둘째 줄");
      if (mu_button(ctx, "버튼 3")) { write_log("버튼 3을 눌렀습니다."); }
      // 여는 요청은 클릭할 때 한 번만 보낸다.
      // 팝업의 내용은 열려 있는 매 프레임 다시 구성한다.
      if (mu_button(ctx, "팝업 열기")) { mu_open_popup(ctx, "팝업"); }
      if (mu_begin_popup(ctx, "팝업")) {
        mu_button(ctx, "안녕");
        mu_button(ctx, "반가워요");
        mu_end_popup(ctx);
      }
    }

    // 왼쪽 열은 중첩된 트리로, 오른쪽 열은 폭에 맞춰
    // 줄을 바꾸는 문단으로 구성한다.
    if (mu_header_ex(ctx, "트리와 문단", MU_OPT_EXPANDED)) {
      mu_layout_row(ctx, 2, (int[]) { 140, -1 }, 0);
      mu_layout_begin_column(ctx);
      if (mu_begin_treenode(ctx, "하위 항목")) {
        if (mu_begin_treenode(ctx, "인사말")) {
          mu_label(ctx, "안녕");
          mu_label(ctx, "world");
          mu_end_treenode(ctx);
        }
        if (mu_begin_treenode(ctx, "버튼")) {
          if (mu_button(ctx, "버튼 1")) { write_log("버튼 1을 눌렀습니다."); }
          if (mu_button(ctx, "버튼 2")) { write_log("버튼 2를 눌렀습니다."); }
          mu_end_treenode(ctx);
        }
        mu_end_treenode(ctx);
      }
      if (mu_begin_treenode(ctx, "버튼 모음")) {
        mu_layout_row(ctx, 2, (int[]) { 66, 66 }, 0);
        if (mu_button(ctx, "버튼 3")) { write_log("버튼 3을 눌렀습니다."); }
        if (mu_button(ctx, "버튼 4")) { write_log("버튼 4를 눌렀습니다."); }
        if (mu_button(ctx, "버튼 5")) { write_log("버튼 5를 눌렀습니다."); }
        if (mu_button(ctx, "버튼 6")) { write_log("버튼 6을 눌렀습니다."); }
        mu_end_treenode(ctx);
      }
      if (mu_begin_treenode(ctx, "선택 항목")) {
        // 매 프레임 함수가 다시 불려도 체크 상태가 유지되도록
        // 정적 배열에 보관한다.
        static int checks[3] = { 1, 0, 1 };
        mu_checkbox(ctx, "항목 1", &checks[0]);
        mu_checkbox(ctx, "항목 2", &checks[1]);
        mu_checkbox(ctx, "항목 3", &checks[2]);
        mu_end_treenode(ctx);
      }
      mu_layout_end_column(ctx);

      mu_layout_begin_column(ctx);
      mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
      mu_text(ctx, "왼쪽 항목을 펼치면 버튼과 체크 상자가 나타납니다. "
        "창의 너비를 바꾸면 한글 문장도 영역에 맞게 줄이 바뀝니다.");
      mu_layout_end_column(ctx);
    }

    // 배경색을 바꾸는 입력 영역과 현재 색을 보여 줄
    // 미리보기 영역을 나란히 둔다.
    if (mu_header_ex(ctx, "배경색", MU_OPT_EXPANDED)) {
      mu_layout_row(ctx, 2, (int[]) { -90, -1 }, 82);
      // 세 슬라이더가 배경색 배열의 빨강, 초록, 파랑 성분을 각각 직접 갱신한다.
      mu_layout_begin_column(ctx);
      mu_layout_row(ctx, 2, (int[]) { 54, -1 }, 0);
      mu_label(ctx, "빨강");   mu_slider(ctx, &bg[0], 0, 255);
      mu_label(ctx, "초록"); mu_slider(ctx, &bg[1], 0, 255);
      mu_label(ctx, "파랑");  mu_slider(ctx, &bg[2], 0, 255);
      mu_layout_end_column(ctx);
      // 다음 칸을 직접 받아 같은 위치에 색상 사각형과
      // 16진수 표기를 겹쳐 그린다.
      mu_Rect r = mu_layout_next(ctx);
      mu_draw_rect(ctx, r, mu_color(bg[0], bg[1], bg[2], 255));
      char buf[32];
      sprintf(buf, "#%02X%02X%02X", (int) bg[0], (int) bg[1], (int) bg[2]);
      mu_draw_control_text(ctx, buf, r, MU_COLOR_TEXT, MU_OPT_ALIGNCENTER);
    }

    // 한글 한 음절과 영문 두 글자가 같은 폭인지 직접 비교할 수 있다.
    if (mu_header_ex(ctx, "D2Coding 글꼴 견본", MU_OPT_EXPANDED)) {
      mu_layout_row(ctx, 1, (int[]) { -1 }, 0);
      mu_label(ctx, "가나다라마바사아자차카타파하");
      mu_label(ctx, "AABBCCDDEEFFGGHHIIJJKKLLMMNN");
      mu_label(ctx, "0123456789   // 한글 주석");
    }

    mu_end_window(ctx);
  }
}


// 스크롤되는 출력 패널과 고정된 입력 줄을 한 창에서 분리한다.
static void log_window(mu_Context *ctx) {
  if (mu_begin_window(ctx, "한글 입력과 기록", mu_rect(386, 16, 398, 240))) {
    // 음수 높이로 아래쪽 입력 줄의 공간을 남긴다.
    mu_layout_row(ctx, 1, (int[]) { -1 }, -30);
    mu_begin_panel(ctx, "Log Output");
    mu_Container *panel = mu_get_current_container(ctx);
    mu_layout_row(ctx, 1, (int[]) { -1 }, -1);
    mu_text(ctx, logbuf);
    mu_end_panel(ctx);
    // 패널 배치가 끝나야 새 콘텐츠 높이를 알 수 있다.
    // 새 메시지가 있을 때만 아래로 이동한다.
    if (logbuf_updated) {
      panel->scroll.y = panel->content_size.y;
      logbuf_updated = 0;
    }

    // Enter와 제출 버튼을 같은 경로로 처리한다.
    // Enter를 누른 뒤에는 입력 상자에 포커스를 돌려준다.
    static char buf[512];
    int submitted = 0;
    mu_layout_row(ctx, 2, (int[]) { -70, -1 }, 0);
    mu_Id input = mu_get_id(ctx, "Log Input", sizeof("Log Input") - 1);
    if (ctx->frame == 1) { mu_set_focus(ctx, input); }
    if (mu_textbox_raw(ctx, buf, sizeof(buf), input, mu_layout_next(ctx), 0) & MU_RES_SUBMIT) {
      mu_set_focus(ctx, input);
      submitted = 1;
    }
    if (mu_button(ctx, "보내기")) { submitted = 1; }
    if (submitted) {
      write_log(buf);
      buf[0] = '\0';
    }

    mu_end_window(ctx);
  }
}


// 실수형 슬라이더로 8비트 색상 성분을 편집한다.
// 임시 변수 tmp의 주소는 모두 같으므로
// 실제 성분의 주소를 ID 범위에 넣어 각 슬라이더를 구별한다.
static int uint8_slider(mu_Context *ctx, unsigned char *value, int low, int high) {
  static float tmp;
  mu_push_id(ctx, &value, sizeof(value));
  tmp = *value;
  int res = mu_slider_ex(ctx, &tmp, low, high, 0, "%.0f", MU_OPT_ALIGNCENTER);
  *value = tmp;
  mu_pop_id(ctx);
  return res;
}


// 현재 문맥의 스타일 색상을 직접 바꿔 위젯의 색이 어떻게 달라지는지 보여 준다.
static void style_window(mu_Context *ctx) {
  static struct { const char *label; int idx; } colors[] = {
    { "글자",          MU_COLOR_TEXT        },
    { "테두리",        MU_COLOR_BORDER      },
    { "창 배경",       MU_COLOR_WINDOWBG    },
    { "제목 배경",     MU_COLOR_TITLEBG     },
    { "제목 글자",     MU_COLOR_TITLETEXT   },
    { "패널 배경",     MU_COLOR_PANELBG     },
    { "버튼",          MU_COLOR_BUTTON      },
    { "버튼 위",       MU_COLOR_BUTTONHOVER },
    { "버튼 선택",     MU_COLOR_BUTTONFOCUS },
    { "입력 칸",       MU_COLOR_BASE        },
    { "입력 칸 위",    MU_COLOR_BASEHOVER   },
    { "입력 선택",     MU_COLOR_BASEFOCUS   },
    { "스크롤바",      MU_COLOR_SCROLLBASE  },
    { "손잡이",        MU_COLOR_SCROLLTHUMB },
    { NULL }
  };

  if (mu_begin_window(ctx, "스타일 편집기", mu_rect(386, 270, 398, 314))) {
    int sw = mu_get_current_container(ctx)->body.w * 0.14;
    // 한 행은 이름, RGBA 슬라이더 네 개, 색 미리보기로 구성한다.
    mu_layout_row(ctx, 6, (int[]) { 94, sw, sw, sw, sw, -1 }, 0);
    for (int i = 0; colors[i].label; i++) {
      mu_label(ctx, colors[i].label);
      uint8_slider(ctx, &ctx->style->colors[i].r, 0, 255);
      uint8_slider(ctx, &ctx->style->colors[i].g, 0, 255);
      uint8_slider(ctx, &ctx->style->colors[i].b, 0, 255);
      uint8_slider(ctx, &ctx->style->colors[i].a, 0, 255);
      mu_draw_rect(ctx, mu_layout_next(ctx), ctx->style->colors[i]);
    }
    mu_end_window(ctx);
  }
}


// 세 창의 위젯을 호출한 뒤 mu_end에서 실제로 그릴 순서를 확정한다.
static void process_frame(mu_Context *ctx) {
  mu_begin(ctx);
  style_window(ctx);
  log_window(ctx);
  test_window(ctx);
  mu_end(ctx);
}



// SDL의 마우스 번호와 키 코드를 microui의 비트 값으로 변환한다.
// 매핑되지 않은 칸은 0이다.
static const char button_map[256] = {
  [ SDL_BUTTON_LEFT   & 0xff ] =  MU_MOUSE_LEFT,
  [ SDL_BUTTON_RIGHT  & 0xff ] =  MU_MOUSE_RIGHT,
  [ SDL_BUTTON_MIDDLE & 0xff ] =  MU_MOUSE_MIDDLE,
};

// 왼쪽과 오른쪽의 보조 키는 같은 동작으로 취급한다.
static const char key_map[256] = {
  [ SDLK_LSHIFT       & 0xff ] = MU_KEY_SHIFT,
  [ SDLK_RSHIFT       & 0xff ] = MU_KEY_SHIFT,
  [ SDLK_LCTRL        & 0xff ] = MU_KEY_CTRL,
  [ SDLK_RCTRL        & 0xff ] = MU_KEY_CTRL,
  [ SDLK_LALT         & 0xff ] = MU_KEY_ALT,
  [ SDLK_RALT         & 0xff ] = MU_KEY_ALT,
  [ SDLK_RETURN       & 0xff ] = MU_KEY_RETURN,
  [ SDLK_BACKSPACE    & 0xff ] = MU_KEY_BACKSPACE,
};


// 길이 -1은 문자열 전체를 뜻한다. 양수일 때는 지정한 바이트 범위만 측정한다.
static int text_width(mu_Font font, const char *text, int len) {
  (void) font;
  return r_get_text_width(text, len);
}

// 이 데모는 단일 글꼴을 사용하므로 어느 위젯에서나 같은 높이를 반환한다.
static int text_height(mu_Font font) {
  (void) font;
  return r_get_text_height();
}


// SDL의 물리 키와 입력기가 만들어 낸 문자열은 별개다.
// 조합 도중에는 미리보기만 교체하고 확정 이벤트에서 본문에 한 번만 추가한다.
static void handle_event(mu_Context *ctx, const SDL_Event *e) {
  switch (e->type) {
    case SDL_MOUSEMOTION:
      mu_input_mousemove(ctx, e->motion.x, e->motion.y);
      break;
    case SDL_MOUSEWHEEL:
      mu_input_scroll(ctx, 0, e->wheel.y * -30);
      break;
    case SDL_TEXTEDITING:
      mu_input_preedit(ctx, e->edit.text);
      break;
#if SDL_VERSION_ATLEAST(2, 0, 22)
    case SDL_TEXTEDITING_EXT:
      mu_input_preedit(ctx, e->editExt.text);
      SDL_free(e->editExt.text);
      break;
#endif
    case SDL_TEXTINPUT:
      mu_input_text(ctx, e->text.text);
      break;
    case SDL_WINDOWEVENT:
      if (e->window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        mu_input_preedit(ctx, "");
      }
      break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP: {
      int b = button_map[e->button.button];
      if (b && e->type == SDL_MOUSEBUTTONDOWN) { mu_input_mousedown(ctx, e->button.x, e->button.y, b); }
      if (b && e->type == SDL_MOUSEBUTTONUP) { mu_input_mouseup(ctx, e->button.x, e->button.y, b); }
      break;
    }
    case SDL_KEYDOWN:
    case SDL_KEYUP: {
      int key = key_map[e->key.keysym.sym & 0xff];
      if (key && e->type == SDL_KEYDOWN) { mu_input_keydown(ctx, key); }
      if (key && e->type == SDL_KEYUP) { mu_input_keyup(ctx, key); }
      break;
    }
  }
}


// 글을 받는 위젯이 있을 때만 시스템 입력기를 활성화한다.
// 후보 창이 본문을 가리지 않도록 커서를 따라 입력 영역을 옮긴다.
static void update_ime(mu_Context *ctx) {
  static SDL_Rect previous;
  if (!ctx->text_focus) {
    if (SDL_IsTextInputActive()) { SDL_StopTextInput(); }
    return;
  }
  mu_Rect r = ctx->text_cursor;
  SDL_Rect cursor = { r.x, r.y, r.w, r.h };
  if (!SDL_IsTextInputActive() || !SDL_RectEquals(&previous, &cursor)) {
    SDL_SetTextInputRect(&cursor);
    previous = cursor;
  }
  if (!SDL_IsTextInputActive()) { SDL_StartTextInput(); }
}


// 내부 점프는 mu_next_command가 처리한다. 렌더러는 실제 그리기 명령만 받는다.
static void draw_frame(mu_Context *ctx) {
  r_clear(mu_color(bg[0], bg[1], bg[2], 255));
  mu_Command *cmd = NULL;
  while (mu_next_command(ctx, &cmd)) {
    switch (cmd->type) {
      case MU_COMMAND_TEXT: r_draw_text(cmd->text.str, cmd->text.pos, cmd->text.color); break;
      case MU_COMMAND_RECT: r_draw_rect(cmd->rect.rect, cmd->rect.color); break;
      case MU_COMMAND_ICON: r_draw_icon(cmd->icon.id, cmd->icon.rect, cmd->icon.color); break;
      case MU_COMMAND_CLIP: r_set_clip_rect(cmd->clip.rect); break;
    }
  }
  r_present();
}


static void init_ui(mu_Context *ctx) {
  mu_init(ctx);
  ctx->text_width = text_width;
  ctx->text_height = text_height;
  ctx->style->size.y = 14;
  ctx->style->title_height = 28;
  write_log("안녕하세요! D2Coding 한글 데모입니다.");
  write_log("아래에 글을 쓰고 Enter를 눌러 보세요.");
}


int main(int argc, char **argv) {
  (void) argc;
  (void) argv;
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    SDL_Log("SDL_Init: %s", SDL_GetError());
    return EXIT_FAILURE;
  }
  r_init();
  SDL_StopTextInput();
  static mu_Context ctx;
  init_ui(&ctx);

  // 한 프레임의 입력을 모은 뒤 위젯과 화면을 차례로 갱신한다.
  int running = 1;
  while (running) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) { running = 0; break; }
      handle_event(&ctx, &e);
    }
    process_frame(&ctx);
    update_ime(&ctx);
    draw_frame(&ctx);
  }
  SDL_StopTextInput();
  r_shutdown();
  SDL_Quit();
  return 0;
}
