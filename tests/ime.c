// 실제 데모의 이벤트 처리와 렌더러를 사용한다. 운영체제 입력기 대신
// SDL 조합·확정 이벤트를 순서대로 전달해 같은 동작을 재현한다.
#include <assert.h>
#include <SDL2/SDL.h>
#ifdef main
#undef main
#endif
#define main demo_main
#include "../demo/main.c"
#undef main

static mu_Context ctx;

static void frame(void) {
  process_frame(&ctx);
  update_ime(&ctx);
  draw_frame(&ctx);
}

static void send_text(Uint32 type, const char *str) {
  SDL_Event e = { 0 };
  e.type = type;
  if (type == SDL_TEXTEDITING) SDL_strlcpy(e.edit.text, str, sizeof(e.edit.text));
  else SDL_strlcpy(e.text.text, str, sizeof(e.text.text));
  handle_event(&ctx, &e);
}

static void press(SDL_Keycode key) {
  SDL_Event e = { 0 };
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = key;
  handle_event(&ctx, &e);
  e.type = SDL_KEYUP;
  handle_event(&ctx, &e);
}

static int has_text(const char *text) {
  mu_Command *cmd = NULL;
  while (mu_next_command(&ctx, &cmd)) {
    if (cmd->type == MU_COMMAND_TEXT && !strcmp(cmd->text.str, text)) return 1;
  }
  return 0;
}

int main(void) {
  SDL_SetMainReady();
  if (SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
  r_init();
  init_ui(&ctx);
  frame();
  frame();
  assert(ctx.text_focus && SDL_IsTextInputActive());
  int x = ctx.text_cursor.x;
  int width = r_get_text_width("한글", 3);
  assert(width > 0 && width == 2 * r_get_text_width("A", -1));

  send_text(SDL_TEXTEDITING, "ㅎ");
  frame();
  assert(has_text("ㅎ"));
  send_text(SDL_TEXTEDITING, "한");
  frame();
  assert(has_text("한") && !has_text("ㅎ") && ctx.text_cursor.x == x + width);
  send_text(SDL_TEXTINPUT, "한");
  send_text(SDL_TEXTEDITING, "그");
  frame();
  assert(has_text("한") && has_text("그"));
  press(SDLK_BACKSPACE);
  send_text(SDL_TEXTEDITING, "");
  frame();
  assert(has_text("한") && !has_text("그"));
  send_text(SDL_TEXTINPUT, "글");
  frame();
  assert(has_text("한글") && ctx.text_cursor.x == x + 2 * width);
  press(SDLK_BACKSPACE);
  frame();
  assert(has_text("한") && ctx.text_cursor.x == x + width);
  send_text(SDL_TEXTINPUT, "국어");
  press(SDLK_RETURN);
  frame();
  frame();
  assert(has_text("한국어") && ctx.text_cursor.x == x);
  assert(ctx.text_focus && SDL_IsTextInputActive());

  SDL_StopTextInput();
  r_shutdown();
  SDL_Quit();
  puts("SDL composition, D2Coding rendering and submit tests passed.");
  return 0;
}
