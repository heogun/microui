// SDL이나 글꼴이 없어도 UTF-8 입력 경계와 입력 상자의 상태를 확인한다.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "microui.h"

static mu_Context ctx;
static const mu_Id textbox = 42;

// 이 테스트에서는 바이트당 한 칸으로 세어 잘린 문자열을 쉽게 찾는다.
static int width(mu_Font font, const char *text, int len) {
  (void) font;
  return len < 0 ? (int) strlen(text) : len;
}

static int height(mu_Font font) {
  (void) font;
  return 12;
}

static int frame(char *buf, int capacity) {
  mu_begin(&ctx);
  assert(mu_begin_window(&ctx, "test", mu_rect(0, 0, 240, 180)));
  int result = mu_textbox_raw(&ctx, buf, capacity, textbox, mu_rect(10, 40, 80, 18), 0);
  mu_end_window(&ctx);
  mu_end(&ctx);
  return result;
}

static void press(int key) {
  mu_input_keydown(&ctx, key);
  mu_input_keyup(&ctx, key);
}

static void check_input(void) {
  char buf[9] = "";
  mu_set_focus(&ctx, textbox);
  mu_input_text(&ctx, "한");
  mu_input_preedit(&ctx, "ㄱ");
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  assert(!strcmp(buf, "한") && !strcmp(ctx.preedit, "ㄱ"));
  mu_input_preedit(&ctx, "글");
  press(MU_KEY_BACKSPACE);
  press(MU_KEY_RETURN);
  assert(!frame(buf, sizeof(buf)));
  assert(ctx.focus == textbox && !strcmp(buf, "한"));
  mu_input_text(&ctx, "글");
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  assert(!strcmp(buf, "한글") && !ctx.preedit[0]);

  // 빈자리가 두 바이트뿐이면 한글의 앞부분도 복사하지 않는다.
  mu_input_text(&ctx, "가");
  assert(!frame(buf, sizeof(buf)));
  assert(!strcmp(buf, "한글"));
  press(MU_KEY_BACKSPACE);
  mu_input_text(&ctx, "국");
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  assert(!strcmp(buf, "한국"));
  press(MU_KEY_BACKSPACE);
  press(MU_KEY_BACKSPACE);
  mu_input_text(&ctx, "a😀");
  press(MU_KEY_BACKSPACE);
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  assert(!strcmp(buf, "a"));
  mu_input_preedit(&ctx, "취소");
  mu_set_focus(&ctx, 0);
  assert(!frame(buf, sizeof(buf)) && !ctx.preedit[0]);
  assert(!ctx.text_focus);
}

static void check_limits(void) {
  char buf[513] = "";
  mu_set_focus(&ctx, textbox);
  for (int i = 0; i < 200; i++) mu_input_text(&ctx, "한");
  assert(strlen(ctx.input_text) == 510);
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  assert(strlen(buf) == 510 && !strcmp(buf + 507, "한"));
  buf[0] = '\0';
  mu_input_text(&ctx, "\xc0\xaf\xed\xa0\x80\xf4\x90\x80\x80");
  mu_input_text(&ctx, "정상\xea\xb0");
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  assert(!strcmp(buf, "정상"));
  // 같은 '한'을 초성, 중성, 종성으로 분리해 전달해도 한 번에 지운다.
  buf[0] = '\0';
  mu_input_text(&ctx, "A\u1112\u1161\u11ab");
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  press(MU_KEY_BACKSPACE);
  assert(frame(buf, sizeof(buf)) == MU_RES_CHANGE);
  assert(!strcmp(buf, "A"));
  mu_input_preedit(&ctx, "임시");
  mu_input_preedit(&ctx, "");
  press(MU_KEY_RETURN);
  assert(frame(buf, sizeof(buf)) == MU_RES_SUBMIT);
  assert(!ctx.focus && !ctx.text_focus);
}

static void check_wrap(void) {
  // 폭 7인 칸에는 3바이트짜리 한글 두 글자까지만 들어간다.
  const char *expected[] = { "가나", "다라", "마" };
  int count = 0;
  mu_begin(&ctx);
  assert(mu_begin_window(&ctx, "test", mu_rect(0, 0, 240, 180)));
  mu_layout_row(&ctx, 1, (int[]) { 7 }, 0);
  mu_text(&ctx, "가나다라마");
  mu_end_window(&ctx);
  mu_end(&ctx);
  mu_Command *cmd = NULL;
  while (mu_next_command(&ctx, &cmd)) {
    if (cmd->type != MU_COMMAND_TEXT || !strcmp(cmd->text.str, "test")) continue;
    assert(count < 3 && !strcmp(cmd->text.str, expected[count]));
    count++;
  }
  assert(count == 3);
}

int main(void) {
  mu_init(&ctx);
  ctx.text_width = width;
  ctx.text_height = height;
  check_input();
  check_limits();
  check_wrap();
  puts("UTF-8 textbox and wrapping tests passed.");
  return 0;
}
