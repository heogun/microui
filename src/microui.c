/*
** Copyright (c) 2024 rxi
**
** Permission is hereby granted, free of charge, to any person obtaining a copy
** of this software and associated documentation files (the "Software"), to
** deal in the Software without restriction, including without limitation the
** rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
** sell copies of the Software, and to permit persons to whom the Software is
** furnished to do so, subject to the following conditions:
**
** The above copyright notice and this permission notice shall be included in
** all copies or substantial portions of the Software.
**
** THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
** IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
** FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
** AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
** LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
** FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
** IN THE SOFTWARE.
*/

// microui는 호출할 때마다 위젯의 배치와 입력을 처리하는 즉시 모드 GUI다.
// 한 프레임은 입력 수집 → mu_begin → 위젯 호출 → mu_end →
// 그리기 명령 순회 순서로 진행된다.
// 플랫폼별 창과 그래픽 API는 이 파일 밖에서 다룬다. demo/main.c가 연결 예시다.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "microui.h"

#define unused(x) ((void) (x))

// 스택 한도나 호출 순서처럼 라이브러리 사용자가 지켜야 할 조건을 검사한다.
#define expect(x) do {                                               \
    if (!(x)) {                                                      \
      fprintf(stderr, "Fatal error: %s:%d: assertion '%s' failed\n", \
        __FILE__, __LINE__, #x);                                     \
      abort();                                                       \
    }                                                                \
  } while (0)

// 스택의 한도를 확인하고 다음 빈 칸에 값을 저장한다.
#define push(stk, val) do {                                                 \
    expect((stk).idx < (int) (sizeof((stk).items) / sizeof(*(stk).items))); \
    (stk).items[(stk).idx] = (val);                                         \
    (stk).idx++; /* val을 저장한 뒤에 증가시킨다. */                        \
  } while (0)

// 마지막 항목을 지우는 대신 다음에 쓸 위치만 한 칸 되돌린다.
#define pop(stk) do {      \
    expect((stk).idx > 0); \
    (stk).idx--;           \
  } while (0)


// 그리기 범위 제한을 해제할 때 화면보다 충분히 큰 사각형을 보낸다.
static mu_Rect unclipped_rect = { 0, 0, 0x1000000, 0x1000000 };

// 초기화 때 문맥마다 이 기본 스타일의 사본을 만들어
// 독립적으로 수정할 수 있게 한다.
static mu_Style default_style = {
  // 글꼴, 기본 크기, 안쪽 여백, 항목 간격, 트리 들여쓰기
  NULL, { 68, 10 }, 5, 4, 24,
  // 제목 표시줄 높이, 스크롤바 두께, 손잡이 최소 길이
  24, 12, 8,
  {
    // 색상 순서는 microui.h의 MU_COLOR 열거형과 일치해야 한다.
    { 230, 230, 230, 255 }, /* MU_COLOR_TEXT */
    { 25,  25,  25,  255 }, /* MU_COLOR_BORDER */
    { 50,  50,  50,  255 }, /* MU_COLOR_WINDOWBG */
    { 25,  25,  25,  255 }, /* MU_COLOR_TITLEBG */
    { 240, 240, 240, 255 }, /* MU_COLOR_TITLETEXT */
    { 0,   0,   0,   0   }, /* MU_COLOR_PANELBG */
    { 75,  75,  75,  255 }, /* MU_COLOR_BUTTON */
    { 95,  95,  95,  255 }, /* MU_COLOR_BUTTONHOVER */
    { 115, 115, 115, 255 }, /* MU_COLOR_BUTTONFOCUS */
    { 30,  30,  30,  255 }, /* MU_COLOR_BASE */
    { 35,  35,  35,  255 }, /* MU_COLOR_BASEHOVER */
    { 40,  40,  40,  255 }, /* MU_COLOR_BASEFOCUS */
    { 43,  43,  43,  255 }, /* MU_COLOR_SCROLLBASE */
    { 30,  30,  30,  255 }  /* MU_COLOR_SCROLLTHUMB */
  }
};


// 위치나 이동량을 나타내는 정수 좌표 쌍을 만든다.
mu_Vec2 mu_vec2(int x, int y) {
  mu_Vec2 res;
  res.x = x; res.y = y;
  return res;
}


// 왼쪽 위 좌표와 너비, 높이로 사각형을 만든다.
mu_Rect mu_rect(int x, int y, int w, int h) {
  mu_Rect res;
  res.x = x; res.y = y; res.w = w; res.h = h;
  return res;
}


// 빨강, 초록, 파랑과 불투명도를 한 색상으로 묶는다.
mu_Color mu_color(int r, int g, int b, int a) {
  mu_Color res;
  res.r = r; res.g = g; res.b = b; res.a = a;
  return res;
}


// 각 변을 바깥으로 n만큼 옮긴다. 음수이면 안쪽 여백을 뺀 영역이 된다.
static mu_Rect expand_rect(mu_Rect rect, int n) {
  return mu_rect(rect.x - n, rect.y - n, rect.w + n * 2, rect.h + n * 2);
}


// 두 사각형의 교집합을 구한다. 겹치지 않는 축의 길이는 음수 대신 0으로 둔다.
static mu_Rect intersect_rects(mu_Rect r1, mu_Rect r2) {
  int x1 = mu_max(r1.x, r2.x);
  int y1 = mu_max(r1.y, r2.y);
  int x2 = mu_min(r1.x + r1.w, r2.x + r2.w);
  int y2 = mu_min(r1.y + r1.h, r2.y + r2.h);
  if (x2 < x1) { x2 = x1; }
  if (y2 < y1) { y2 = y1; }
  return mu_rect(x1, y1, x2 - x1, y2 - y1);
}


// 왼쪽과 위쪽 경계만 포함한다.
// 맞닿은 두 위젯이 같은 점을 동시에 차지하지 않게 한다.
static int rect_overlaps_vec2(mu_Rect r, mu_Vec2 p) {
  return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h;
}


// 기본 테두리 그리기 함수다.
// 배경부터 채우되 스크롤바와 제목 표시줄에는 선을 두르지 않는다.
static void draw_frame(mu_Context *ctx, mu_Rect rect, int colorid) {
  mu_draw_rect(ctx, rect, ctx->style->colors[colorid]);
  if (colorid == MU_COLOR_SCROLLBASE  ||
      colorid == MU_COLOR_SCROLLTHUMB ||
      colorid == MU_COLOR_TITLEBG) { return; }
  // 테두리 색이 완전히 투명하면 그리기 명령 자체를 생략한다.
  if (ctx->style->colors[MU_COLOR_BORDER].a) {
    mu_draw_box(ctx, expand_rect(rect, 1), ctx->style->colors[MU_COLOR_BORDER]);
  }
}


// 문맥 전체를 비운 뒤 기본 스타일과 그리기 함수를 연결한다.
// 첫 mu_begin 전에 호출자가 text_width와 text_height를 설정해야 한다.
void mu_init(mu_Context *ctx) {
  memset(ctx, 0, sizeof(*ctx));
  ctx->draw_frame = draw_frame;
  ctx->_style = default_style;
  ctx->style = &ctx->_style;
}


// 새 프레임의 명령 목록을 비우고 이전 프레임에서 찾은
// 최상위 창과 현재 입력을 연결한다.
void mu_begin(mu_Context *ctx) {
  expect(ctx->text_width && ctx->text_height);
  ctx->command_list.idx = 0;
  ctx->text_focus = 0;
  ctx->root_list.idx = 0;
  ctx->scroll_target = NULL;
  // 모든 창을 검사한 뒤에야 마우스 아래의 가장 앞선 창이
  // 확정되므로 한 프레임 뒤에 사용한다.
  ctx->hover_root = ctx->next_hover_root;
  ctx->next_hover_root = NULL;
  ctx->mouse_delta.x = ctx->mouse_pos.x - ctx->last_mouse_pos.x;
  ctx->mouse_delta.y = ctx->mouse_pos.y - ctx->last_mouse_pos.y;
  ctx->frame++;
}


// zindex가 작은 창부터 그려 앞에 있는 창이 나중에 덮어쓰도록 한다.
static int compare_zindex(const void *a, const void *b) {
  return (*(mu_Container**) a)->zindex - (*(mu_Container**) b)->zindex;
}


// 이번 프레임의 입력 처리를 마치고 렌더러가 순회할 순서대로 명령을 연결한다.
void mu_end(mu_Context *ctx) {
  int i, n;
  // 위젯을 구성하는 동안 열었던 범위가 전부 닫혔는지 검사한다.
  expect(ctx->container_stack.idx == 0);
  expect(ctx->clip_stack.idx      == 0);
  expect(ctx->id_stack.idx        == 0);
  expect(ctx->layout_stack.idx    == 0);

  // 스크롤 대상은 중첩된 패널까지 처리한 뒤 확정된다.
  // 누적한 이동량을 한 곳에만 반영한다.
  if (ctx->scroll_target) {
    ctx->scroll_target->scroll.x += ctx->scroll_delta.x;
    ctx->scroll_target->scroll.y += ctx->scroll_delta.y;
  }

  // 포커스를 가진 위젯이 이번 프레임에 사라졌다면
  // 키보드 입력도 더 이상 받지 않는다.
  if (!ctx->updated_focus) { ctx->focus = 0; }
  if (!ctx->text_focus || ctx->focus != ctx->text_focus) {
    ctx->text_focus = 0;
    ctx->preedit[0] = '\0';
  }
  ctx->updated_focus = 0;

  // 누른 위치에 겹친 창들 중 가장 앞선 창을 전체 창의 맨 앞으로 올린다.
  if (ctx->mouse_pressed && ctx->next_hover_root &&
      ctx->next_hover_root->zindex < ctx->last_zindex &&
      ctx->next_hover_root->zindex >= 0
  ) {
    mu_bring_to_front(ctx, ctx->next_hover_root);
  }

  // 이번 프레임에만 유효한 입력을 지운다.
  // 누르고 있는 키와 버튼의 상태는 유지한다.
  ctx->key_pressed = 0;
  ctx->input_text[0] = '\0';
  ctx->backspaces = 0;
  ctx->mouse_pressed = 0;
  ctx->scroll_delta = mu_vec2(0, 0);
  ctx->last_mouse_pos = ctx->mouse_pos;

  // 그리기 명령은 옮기지 않고 최상위 컨테이너 포인터만 뒤쪽 창부터 정렬한다.
  n = ctx->root_list.idx;
  qsort(ctx->root_list.items, n, sizeof(mu_Container*), compare_zindex);

  // 점프 명령의 목적지를 정렬 결과에 맞춰 연결한다.
  for (i = 0; i < n; i++) {
    mu_Container *cnt = ctx->root_list.items[i];
    // 첫 점프는 가장 뒤쪽 창의 본문으로 향한다. 그 뒤부터는 앞서 그린 창의
    // 끝에서 다음 창의 본문으로 넘어간다. 각 창의 시작 점프는 건너뛴다.
    if (i == 0) {
      mu_Command *cmd = (mu_Command*) ctx->command_list.items;
      cmd->jump.dst = (char*) cnt->head + cnt->head->base.size;
    } else {
      mu_Container *prev = ctx->root_list.items[i - 1];
      prev->tail->jump.dst = (char*) cnt->head + cnt->head->base.size;
    }
    // 마지막 창을 그린 뒤에는 명령 목록의 끝으로 이동해 순회를 마친다.
    if (i == n - 1) {
      cnt->tail->jump.dst = ctx->command_list.items + ctx->command_list.idx;
    }
  }
}


// 포커스를 지정하고 이 프레임에서 갱신했음을 표시한다.
// ID가 0이면 포커스를 해제한다.
void mu_set_focus(mu_Context *ctx, mu_Id id) {
  if (ctx->focus != id) { ctx->preedit[0] = '\0'; }
  ctx->focus = id;
  ctx->updated_focus = 1;
}


// 위젯의 ID를 구할 때 쓰는 32비트 FNV-1a 해시의 초깃값이다.
#define HASH_INITIAL 2166136261

// 전달받은 값에 입력 바이트를 순서대로 반영한다.
// 부모 ID에서 이어서 계산할 수도 있다.
static void hash(mu_Id *hash, const void *data, int size) {
  const unsigned char *p = data;
  while (size--) {
    *hash = (*hash ^ *p++) * 16777619;
  }
}


// 현재 ID 범위와 이름이나 주소 같은 데이터를 조합한다.
// 같은 이름의 버튼도 서로 다른 창이나 트리 안에 있으면 독립적으로 동작한다.
mu_Id mu_get_id(mu_Context *ctx, const void *data, int size) {
  int idx = ctx->id_stack.idx;
  mu_Id res = (idx > 0) ? ctx->id_stack.items[idx - 1] : HASH_INITIAL;
  hash(&res, data, size);
  ctx->last_id = res;
  return res;
}


// 하위 위젯의 ID를 계산할 때 사용할 기준을 스택에 올린다.
void mu_push_id(mu_Context *ctx, const void *data, int size) {
  push(ctx->id_stack, mu_get_id(ctx, data, size));
}


// 하위 범위를 벗어나면 이전 ID 기준을 복원한다.
void mu_pop_id(mu_Context *ctx) {
  pop(ctx->id_stack);
}


// 자식의 표시 영역은 부모 영역을 넘을 수 없으므로 교집합만 스택에 올린다.
void mu_push_clip_rect(mu_Context *ctx, mu_Rect rect) {
  mu_Rect last = mu_get_clip_rect(ctx);
  push(ctx->clip_stack, intersect_rects(rect, last));
}


// 자식 영역의 제한을 끝내고 부모의 그리기 범위로 돌아간다.
void mu_pop_clip_rect(mu_Context *ctx) {
  pop(ctx->clip_stack);
}


// 가장 안쪽에 적용 중인 클리핑 사각형을 반환한다.
mu_Rect mu_get_clip_rect(mu_Context *ctx) {
  expect(ctx->clip_stack.idx > 0);
  return ctx->clip_stack.items[ctx->clip_stack.idx - 1];
}


// 전체가 보이면 0, 일부만 보이면 PART, 영역 밖이면 ALL을 반환한다.
int mu_check_clip(mu_Context *ctx, mu_Rect r) {
  mu_Rect cr = mu_get_clip_rect(ctx);
  if (r.x > cr.x + cr.w || r.x + r.w < cr.x ||
      r.y > cr.y + cr.h || r.y + r.h < cr.y   ) { return MU_CLIP_ALL; }
  if (r.x >= cr.x && r.x + r.w <= cr.x + cr.w &&
      r.y >= cr.y && r.y + r.h <= cr.y + cr.h ) { return 0; }
  return MU_CLIP_PART;
}


// 스크롤한 거리만큼 본문의 원점을 반대로 옮기고 기본 한 칸짜리 행을 준비한다.
static void push_layout(mu_Context *ctx, mu_Rect body, mu_Vec2 scroll) {
  mu_Layout layout;
  int width = 0;
  memset(&layout, 0, sizeof(layout));
  layout.body = mu_rect(body.x - scroll.x, body.y - scroll.y, body.w, body.h);
  layout.max = mu_vec2(-0x1000000, -0x1000000);
  push(ctx->layout_stack, layout);
  mu_layout_row(ctx, 1, &width, 0);
}


// 창, 패널, 열이 중첩돼 있으면 가장 안쪽의 배치 상태를 사용한다.
static mu_Layout* get_layout(mu_Context *ctx) {
  return &ctx->layout_stack.items[ctx->layout_stack.idx - 1];
}


// 가장 멀리 배치한 항목의 끝점에서 본문 원점을 빼 실제 콘텐츠 크기를 저장한다.
static void pop_container(mu_Context *ctx) {
  mu_Container *cnt = mu_get_current_container(ctx);
  mu_Layout *layout = get_layout(ctx);
  cnt->content_size.x = layout->max.x - layout->body.x;
  cnt->content_size.y = layout->max.y - layout->body.y;
  // 시작할 때 함께 연 컨테이너, 배치, ID 범위를 닫는다.
  pop(ctx->container_stack);
  pop(ctx->layout_stack);
  mu_pop_id(ctx);
}


// 현재 위젯을 담고 있는 가장 안쪽 창이나 패널을 얻는다.
mu_Container* mu_get_current_container(mu_Context *ctx) {
  expect(ctx->container_stack.idx > 0);
  return ctx->container_stack.items[ ctx->container_stack.idx - 1 ];
}


// ID로 창이나 패널을 찾는다. 처음부터 닫힌 상태로 요청한
// 창은 실제로 열 때까지 만들지 않는다.
static mu_Container* get_container(mu_Context *ctx, mu_Id id, int opt) {
  mu_Container *cnt;
  // 기존 항목을 찾으면 이전 프레임의 위치, 크기, 스크롤 상태를 재사용한다.
  int idx = mu_pool_get(ctx, ctx->container_pool, MU_CONTAINERPOOL_SIZE, id);
  if (idx >= 0) {
    if (ctx->containers[idx].open || ~opt & MU_OPT_CLOSED) {
      mu_pool_update(ctx, ctx->container_pool, idx);
    }
    return &ctx->containers[idx];
  }
  if (opt & MU_OPT_CLOSED) { return NULL; }
  // 새 항목은 과거 데이터가 남지 않도록 지운 뒤 열린 상태로 맨 앞에 배치한다.
  idx = mu_pool_init(ctx, ctx->container_pool, MU_CONTAINERPOOL_SIZE, id);
  cnt = &ctx->containers[idx];
  memset(cnt, 0, sizeof(*cnt));
  cnt->open = 1;
  mu_bring_to_front(ctx, cnt);
  return cnt;
}


// 현재 ID 범위에서 이름으로 컨테이너를 찾고 없으면 만든다.
mu_Container* mu_get_container(mu_Context *ctx, const char *name) {
  mu_Id id = mu_get_id(ctx, name, strlen(name));
  return get_container(ctx, id, 0);
}


// 지금까지 사용한 가장 큰 zindex보다 큰 값을 배정해 앞으로 가져온다.
void mu_bring_to_front(mu_Context *ctx, mu_Container *cnt) {
  cnt->zindex = ++ctx->last_zindex;
}


// 프레임 사이에 남길 상태를 보관하는 고정 크기 풀

// 이번 프레임에 쓰지 않은 항목 중 마지막 사용 시점이
// 가장 오래된 칸을 재활용한다.
// 모든 칸을 이번 프레임에 사용했다면 풀의 용량이 부족한 것이다.
int mu_pool_init(mu_Context *ctx, mu_PoolItem *items, int len, mu_Id id) {
  int i, n = -1, f = ctx->frame;
  for (i = 0; i < len; i++) {
    if (items[i].last_update < f) {
      f = items[i].last_update;
      n = i;
    }
  }
  expect(n > -1);
  items[n].id = id;
  mu_pool_update(ctx, items, n);
  return n;
}


// ID가 일치하는 칸의 인덱스를 찾는다. 일치하는 항목이 없으면 -1을 반환한다.
int mu_pool_get(mu_Context *ctx, mu_PoolItem *items, int len, mu_Id id) {
  int i;
  unused(ctx);
  for (i = 0; i < len; i++) {
    if (items[i].id == id) { return i; }
  }
  return -1;
}


// 이 칸이 같은 프레임에 다른 항목으로 교체되지 않도록
// 마지막 사용 시점을 갱신한다.
void mu_pool_update(mu_Context *ctx, mu_PoolItem *items, int idx) {
  items[idx].last_update = ctx->frame;
}


// 플랫폼에서 받은 입력을 모은다. 위젯이 이 상태를 읽은 뒤
// mu_end가 일회성 입력을 지운다.

// 가장 최근에 받은 마우스 위치를 기록한다.
// 프레임 간 이동량은 mu_begin에서 계산한다.
void mu_input_mousemove(mu_Context *ctx, int x, int y) {
  ctx->mouse_pos = mu_vec2(x, y);
}


// 버튼을 누른 좌표와 함께 현재 눌림 상태와 이번 프레임의
// 누름 이벤트를 모두 기록한다.
void mu_input_mousedown(mu_Context *ctx, int x, int y, int btn) {
  mu_input_mousemove(ctx, x, y);
  ctx->mouse_down |= btn;
  ctx->mouse_pressed |= btn;
}


// 버튼을 놓아도 이번 프레임에 눌렀다는 기록은 남겨
// 빠른 클릭을 감지할 수 있게 한다.
void mu_input_mouseup(mu_Context *ctx, int x, int y, int btn) {
  mu_input_mousemove(ctx, x, y);
  ctx->mouse_down &= ~btn;
}


// 한 프레임 동안 여러 번 들어온 스크롤 이동량을 합산한다.
void mu_input_scroll(mu_Context *ctx, int x, int y) {
  ctx->scroll_delta.x += x;
  ctx->scroll_delta.y += y;
}


// 널 문자로 끝나는 문자열의 첫 UTF-8 코드 포인트 길이다.
// 잘린 입력, 과잉 인코딩, 서로게이트 및 유니코드 범위 밖의 값은 거른다.
static int utf8_size(const char *text) {
  const unsigned char *s = (const unsigned char*) text;
  int i, n;
  if (s[0] < 0x80) { return s[0] ? 1 : 0; }
  if (s[0] < 0xc2 || s[0] > 0xf4) { return 0; }
  n = s[0] < 0xe0 ? 2 : s[0] < 0xf0 ? 3 : 4;
  for (i = 1; i < n; i++) {
    if ((s[i] & 0xc0) != 0x80) { return 0; }
  }
  if ((s[0] == 0xe0 && s[1] < 0xa0) || (s[0] == 0xed && s[1] >= 0xa0) ||
      (s[0] == 0xf0 && s[1] < 0x90) || (s[0] == 0xf4 && s[1] >= 0x90)) {
    return 0;
  }
  return n;
}

// 마지막 널 문자까지 들어가는 완전한 글자만 이어 붙인다.
static int append_utf8(char *buf, int capacity, const char *text) {
  int len = strlen(buf), added = 0;
  while (*text) {
    int n = utf8_size(text);
    if (!n) { text++; continue; }
    if (n >= capacity - len - added) { break; }
    memcpy(buf + len + added, text, n);
    added += n;
    text += n;
  }
  if (added) { buf[len + added] = '\0'; }
  return added;
}

// 마지막 코드 포인트의 첫 바이트를 찾는다.
static int previous_utf8(const char *buf, int end) {
  if (!end) { return 0; }
  do { end--; } while (end && (buf[end] & 0xc0) == 0x80);
  return end;
}

// 현대 한글 자모(U+1100~U+11FF)는 모두 3바이트다.
// 자모로 분해된 문자열도 음절 하나씩 지우기 위해 끝부분을 확인한다.
static int jamo_at(const char *buf, int start, int end) {
  const unsigned char *s = (const unsigned char*) buf + start;
  if (end - start != 3 || s[0] != 0xe1 || (s[1] & 0xfc) != 0x84) { return 0; }
  return 0x1100 + ((s[1] & 3) << 6) + (s[2] & 0x3f);
}

static void pop_utf8(char *buf) {
  int len = strlen(buf);
  int start = previous_utf8(buf, len);
  int last = jamo_at(buf, start, len);
  int vowel = start;
  if (last >= 0x11a8 && last <= 0x11c2) {
    vowel = previous_utf8(buf, start);
    last = jamo_at(buf, vowel, start);
  }
  if (last >= 0x1161 && last <= 0x1175) {
    int lead = previous_utf8(buf, vowel);
    int first = jamo_at(buf, lead, vowel);
    if (first >= 0x1100 && first <= 0x1112) { start = lead; }
  }
  buf[start] = '\0';
}

// key_down은 누르고 있는 동안, key_pressed는 입력이 들어온 프레임에만 유지된다.
void mu_input_keydown(mu_Context *ctx, int key) {
  // 조합 중의 삭제와 확정은 입력기가 처리한다. 기존 본문을 동시에 지우거나
  // Enter 한 번으로 조합 확정과 폼 제출이 모두 일어나지 않게 한다.
  if (ctx->preedit[0]) { key &= ~(MU_KEY_BACKSPACE | MU_KEY_RETURN); }
  if (key & MU_KEY_BACKSPACE) {
    // 같은 프레임에서 먼저 받은 글자를 지운 뒤 남은 삭제 횟수만 본문에 적용한다.
    if (ctx->input_text[0]) { pop_utf8(ctx->input_text); }
    else { ctx->backspaces++; }
  }
  ctx->key_pressed |= key;
  ctx->key_down |= key;
}


// 놓은 키에 해당하는 비트만 지워 다른 키와의 조합을 유지한다.
void mu_input_keyup(mu_Context *ctx, int key) {
  ctx->key_down &= ~key;
}


// 입력기가 확정한 문자열만 본문에 보낸다.
void mu_input_text(mu_Context *ctx, const char *text) {
  ctx->preedit[0] = '\0';
  append_utf8(ctx->input_text, sizeof(ctx->input_text), text);
}

void mu_input_preedit(mu_Context *ctx, const char *text) {
  ctx->preedit[0] = '\0';
  append_utf8(ctx->preedit, sizeof(ctx->preedit), text);
}


// 그리기 명령은 길이가 서로 다르므로 구조체 배열 대신
// 연속된 바이트 버퍼에 저장한다.

// 목록 끝에 size바이트를 예약하고 모든 명령에 공통인 종류와 크기를 먼저 쓴다.
mu_Command* mu_push_command(mu_Context *ctx, int type, int size) {
  mu_Command *cmd = (mu_Command*) (ctx->command_list.items + ctx->command_list.idx);
  // 길이가 제각각인 UTF-8 문자열 뒤의 명령도 포인터 경계에 맞춘다.
  int align = sizeof(void*);
  expect(size > 0 && size <= MU_COMMANDLIST_SIZE);
  size = (size + align - 1) / align * align;
  expect(ctx->command_list.idx + size < MU_COMMANDLIST_SIZE);
  cmd->base.type = type;
  cmd->base.size = size;
  ctx->command_list.idx += size;
  return cmd;
}


// 첫 호출에는 *cmd를 NULL로 전달한다. 이후에는 직전 명령의 크기만큼 전진한다.
// 점프는 내부에서 따라가므로 렌더러에는 실제로 처리할 명령만 전달된다.
int mu_next_command(mu_Context *ctx, mu_Command **cmd) {
  if (*cmd) {
    *cmd = (mu_Command*) (((char*) *cmd) + (*cmd)->base.size);
  } else {
    *cmd = (mu_Command*) ctx->command_list.items;
  }
  while ((char*) *cmd != ctx->command_list.items + ctx->command_list.idx) {
    if ((*cmd)->type != MU_COMMAND_JUMP) { return 1; }
    *cmd = (*cmd)->jump.dst;
  }
  return 0;
}


// 명령을 물리적으로 옮기지 않고도 다음에 읽을 위치를 바꾸는 점프를 기록한다.
static mu_Command* push_jump(mu_Context *ctx, mu_Command *dst) {
  mu_Command *cmd;
  cmd = mu_push_command(ctx, MU_COMMAND_JUMP, sizeof(mu_JumpCommand));
  cmd->jump.dst = dst;
  return cmd;
}


// 렌더러가 이후 그리기에 적용할 클리핑 영역을 명령 목록에 추가한다.
void mu_set_clip(mu_Context *ctx, mu_Rect rect) {
  mu_Command *cmd;
  cmd = mu_push_command(ctx, MU_COMMAND_CLIP, sizeof(mu_ClipCommand));
  cmd->clip.rect = rect;
}


// 단색 사각형은 보이는 부분만 잘라서 기록할 수 있다.
// 면적이 0이면 그리지 않는다.
void mu_draw_rect(mu_Context *ctx, mu_Rect rect, mu_Color color) {
  mu_Command *cmd;
  rect = intersect_rects(rect, mu_get_clip_rect(ctx));
  if (rect.w > 0 && rect.h > 0) {
    cmd = mu_push_command(ctx, MU_COMMAND_RECT, sizeof(mu_RectCommand));
    cmd->rect.rect = rect;
    cmd->rect.color = color;
  }
}


// 두께가 한 픽셀인 사각형 네 개로 테두리를 만든다.
// 모서리가 중복되지 않도록 가로선을 줄인다.
void mu_draw_box(mu_Context *ctx, mu_Rect rect, mu_Color color) {
  mu_draw_rect(ctx, mu_rect(rect.x + 1, rect.y, rect.w - 2, 1), color);
  mu_draw_rect(ctx, mu_rect(rect.x + 1, rect.y + rect.h - 1, rect.w - 2, 1), color);
  mu_draw_rect(ctx, mu_rect(rect.x, rect.y, 1, rect.h), color);
  mu_draw_rect(ctx, mu_rect(rect.x + rect.w - 1, rect.y, 1, rect.h), color);
}


// 글자의 실제 크기로 가시성을 판단한다.
// 일부만 보이면 렌더러가 글자 모양을 잘라야 한다.
void mu_draw_text(mu_Context *ctx, mu_Font font, const char *str, int len,
  mu_Vec2 pos, mu_Color color)
{
  mu_Command *cmd;
  mu_Rect rect = mu_rect(
    pos.x, pos.y, ctx->text_width(font, str, len), ctx->text_height(font));
  int clipped = mu_check_clip(ctx, rect);
  if (clipped == MU_CLIP_ALL ) { return; }
  if (clipped == MU_CLIP_PART) { mu_set_clip(ctx, mu_get_clip_rect(ctx)); }
  // 문자열을 명령 뒤에 복사한다.
  // 호출자가 넘긴 임시 버퍼가 사라져도 그릴 수 있다.
  if (len < 0) { len = strlen(str); }
  cmd = mu_push_command(ctx, MU_COMMAND_TEXT, sizeof(mu_TextCommand) + len);
  memcpy(cmd->text.str, str, len);
  cmd->text.str[len] = '\0';
  cmd->text.pos = pos;
  cmd->text.color = color;
  cmd->text.font = font;
  // 이 문자열에만 적용한 제한을 해제해 다음 명령에 영향을 주지 않게 한다.
  if (clipped) { mu_set_clip(ctx, unclipped_rect); }
}


// 아이콘 이미지는 렌더러가 관리하므로 식별자와 배치 영역, 색만 전달한다.
void mu_draw_icon(mu_Context *ctx, int id, mu_Rect rect, mu_Color color) {
  mu_Command *cmd;
  // 전부 가려지면 생략하고 일부만 가려지면 렌더러의 클리핑을 켠다.
  int clipped = mu_check_clip(ctx, rect);
  if (clipped == MU_CLIP_ALL ) { return; }
  if (clipped == MU_CLIP_PART) { mu_set_clip(ctx, mu_get_clip_rect(ctx)); }
  // 선택한 아이콘을 그리는 명령을 추가한다.
  cmd = mu_push_command(ctx, MU_COMMAND_ICON, sizeof(mu_IconCommand));
  cmd->icon.id = id;
  cmd->icon.rect = rect;
  cmd->icon.color = color;
  // 다음 명령을 위해 임시 클리핑을 해제한다.
  if (clipped) { mu_set_clip(ctx, unclipped_rect); }
}


// 행과 열을 이용한 자동 배치

enum { RELATIVE = 1, ABSOLUTE = 2 };


// 부모의 다음 칸을 독립된 배치 영역으로 삼아 그 안에서 새 행과 열을 시작한다.
void mu_layout_begin_column(mu_Context *ctx) {
  push_layout(ctx, mu_layout_next(ctx), mu_vec2(0, 0));
}


// 현재 열을 마치고 자식의 배치 결과를 부모에 합친다.
void mu_layout_end_column(mu_Context *ctx) {
  mu_Layout *a, *b;
  b = get_layout(ctx);
  pop(ctx->layout_stack);
  // 자식의 위치를 부모 기준으로 바꾸고 각 방향에서
  // 더 멀리 진행한 값을 유지한다.
  a = get_layout(ctx);
  a->position.x = mu_max(a->position.x, b->position.x + b->body.x - a->body.x);
  a->next_row = mu_max(a->next_row, b->next_row + b->body.y - a->body.y);
  a->max.x = mu_max(a->max.x, b->max.x);
  a->max.y = mu_max(a->max.y, b->max.y);
}


// 행의 칸 수와 너비, 높이를 정한다.
// widths가 NULL이면 이전 너비 배열을 재사용한다.
void mu_layout_row(mu_Context *ctx, int items, const int *widths, int height) {
  mu_Layout *layout = get_layout(ctx);
  if (widths) {
    expect(items <= MU_MAX_WIDTHS);
    memcpy(layout->widths, widths, items * sizeof(widths[0]));
  }
  layout->items = items;
  layout->position = mu_vec2(layout->indent, layout->next_row);
  layout->size.y = height;
  layout->item_index = 0;
}


// 칸마다 너비를 지정하지 않는 배치에서 사용할 너비를 정한다.
void mu_layout_width(mu_Context *ctx, int width) {
  get_layout(ctx)->size.x = width;
}


// 이어서 배치할 항목의 높이를 바꾼다.
void mu_layout_height(mu_Context *ctx, int height) {
  get_layout(ctx)->size.y = height;
}


// 다음 항목 하나에만 쓸 사각형을 예약한다. 좌표 기준은 본문 또는 화면이다.
void mu_layout_set_next(mu_Context *ctx, mu_Rect r, int relative) {
  mu_Layout *layout = get_layout(ctx);
  layout->next = r;
  layout->next_type = relative ? RELATIVE : ABSOLUTE;
}


// 다음 위젯의 위치와 크기를 계산하고 그 뒤에 놓일 위젯의 시작 위치도 갱신한다.
mu_Rect mu_layout_next(mu_Context *ctx) {
  mu_Layout *layout = get_layout(ctx);
  mu_Style *style = ctx->style;
  mu_Rect res;

  if (layout->next_type) {
    // 예약한 위치는 한 번만 사용한다.
    // 절대 좌표일 때는 자동 배치 진행 상태를 바꾸지 않는다.
    int type = layout->next_type;
    layout->next_type = 0;
    res = layout->next;
    if (type == ABSOLUTE) { return (ctx->last_rect = res); }

  } else {
    // 한 행의 칸을 다 썼으면 같은 너비와 높이로 다음 행을 시작한다.
    if (layout->item_index == layout->items) {
      mu_layout_row(ctx, layout->items, NULL, layout->size.y);
    }

    // 현재 위치는 스크롤을 반영한 본문 원점에 대한 상대 좌표다.
    res.x = layout->position.x;
    res.y = layout->position.y;

    // 양수는 고정 크기, 0은 스타일의 기본 크기에 양쪽 여백을 더한 값이다.
    res.w = layout->items > 0 ? layout->widths[layout->item_index] : layout->size.x;
    res.h = layout->size.y;
    if (res.w == 0) { res.w = style->size.x + style->padding * 2; }
    if (res.h == 0) { res.h = style->size.y + style->padding * 2; }
    // 음수는 남은 공간을 기준으로 한다.
    // -1이면 끝까지 채우고 -11이면 10픽셀을 남긴다.
    if (res.w <  0) { res.w += layout->body.w - res.x + 1; }
    if (res.h <  0) { res.h += layout->body.h - res.y + 1; }

    layout->item_index++;
  }

  // 같은 행의 다음 칸은 오른쪽에 놓는다.
  // 다음 행은 가장 높은 칸보다 아래에서 시작한다.
  layout->position.x += res.w + style->spacing;
  layout->next_row = mu_max(layout->next_row, res.y + res.h + style->spacing);

  // 본문 원점을 더해 화면 좌표로 바꾼다.
  res.x += layout->body.x;
  res.y += layout->body.y;

  // 오른쪽과 아래쪽 끝의 최댓값이 나중에 스크롤 범위를 정한다.
  layout->max.x = mu_max(layout->max.x, res.x + res.w);
  layout->max.y = mu_max(layout->max.y, res.y + res.h);

  return (ctx->last_rect = res);
}


// 위젯의 입력 처리와 그리기

// 중첩된 패널을 거슬러 올라가 현재 창이 마우스 입력을 받을 창인지 확인한다.
static int in_hover_root(mu_Context *ctx) {
  int i = ctx->container_stack.idx;
  while (i--) {
    if (ctx->container_stack.items[i] == ctx->hover_root) { return 1; }
    // head가 있는 첫 컨테이너가 이 위젯의 최상위 창이다.
    // 다른 창까지 검색하지 않는다.
    if (ctx->container_stack.items[i]->head) { break; }
  }
  return 0;
}


// 기본색 다음에 마우스를 올린 색과 포커스 색이 연달아 있다.
// 포커스 색을 우선한다.
void mu_draw_control_frame(mu_Context *ctx, mu_Id id, mu_Rect rect,
  int colorid, int opt)
{
  if (opt & MU_OPT_NOFRAME) { return; }
  colorid += (ctx->focus == id) ? 2 : (ctx->hover == id) ? 1 : 0;
  ctx->draw_frame(ctx, rect, colorid);
}


// 글자를 세로로 가운데 맞춘 뒤 가로 정렬 옵션을 적용한다.
// 위젯 밖으로 넘치는 부분은 잘라 낸다.
void mu_draw_control_text(mu_Context *ctx, const char *str, mu_Rect rect,
  int colorid, int opt)
{
  mu_Vec2 pos;
  mu_Font font = ctx->style->font;
  int tw = ctx->text_width(font, str, -1);
  mu_push_clip_rect(ctx, rect);
  pos.y = rect.y + (rect.h - ctx->text_height(font)) / 2;
  if (opt & MU_OPT_ALIGNCENTER) {
    pos.x = rect.x + (rect.w - tw) / 2;
  } else if (opt & MU_OPT_ALIGNRIGHT) {
    pos.x = rect.x + rect.w - tw - ctx->style->padding;
  } else {
    pos.x = rect.x + ctx->style->padding;
  }
  mu_draw_text(ctx, font, str, -1, pos, ctx->style->colors[colorid]);
  mu_pop_clip_rect(ctx);
}


// 위젯과 현재 클리핑 영역 양쪽에 마우스가 있어야 한다.
// 다른 창에 가려진 경우도 제외한다.
int mu_mouse_over(mu_Context *ctx, mu_Rect rect) {
  return rect_overlaps_vec2(rect, ctx->mouse_pos) &&
    rect_overlaps_vec2(mu_get_clip_rect(ctx), ctx->mouse_pos) &&
    in_hover_root(ctx);
}


// hover는 마우스가 놓인 위젯, focus는 클릭 후 입력을 받는 위젯이다.
// 버튼을 누른 채 다른 곳으로 끌어도 드래그를 시작한 위젯이 포커스를 유지한다.
void mu_update_control(mu_Context *ctx, mu_Id id, mu_Rect rect, int opt) {
  int mouseover = mu_mouse_over(ctx, rect);

  if (ctx->focus == id) { ctx->updated_focus = 1; }
  if (opt & MU_OPT_NOINTERACT) { return; }
  if (mouseover && !ctx->mouse_down) { ctx->hover = id; }

  // 바깥을 누르면 포커스를 없앤다.
  // 입력 상자처럼 HOLDFOCUS를 쓰면 버튼을 놓아도 유지한다.
  if (ctx->focus == id) {
    if (ctx->mouse_pressed && !mouseover) { mu_set_focus(ctx, 0); }
    if (!ctx->mouse_down && ~opt & MU_OPT_HOLDFOCUS) { mu_set_focus(ctx, 0); }
  }

  // 직전까지 마우스가 놓였던 위젯에서 누름 이벤트를 포커스 획득으로 바꾼다.
  if (ctx->hover == id) {
    if (ctx->mouse_pressed) {
      mu_set_focus(ctx, id);
    } else if (!mouseover) {
      ctx->hover = 0;
    }
  }
}


// 주어진 폭에 들어가는 단어를 한 줄씩 모은다.
// 공백에서는 줄을 나눌 수 있고 줄바꿈에서는 반드시 나눈다.
void mu_text(mu_Context *ctx, const char *text) {
  const char *start, *end, *p = text;
  int width = -1;
  mu_Font font = ctx->style->font;
  mu_Color color = ctx->style->colors[MU_COLOR_TEXT];
  mu_layout_begin_column(ctx);
  mu_layout_row(ctx, 1, &width, ctx->text_height(font));
  do {
    mu_Rect r = mu_layout_next(ctx);
    int w = 0, split = 0;
    start = end = p;
    do {
      const char* word = p;
      while (*p && *p != ' ' && *p != '\n') { p++; }
      w += ctx->text_width(font, word, p - word);
      if (w > r.w && end != start) { break; }
      // 띄어쓰기 없는 긴 한글도 글자 사이에서 줄을 바꾼다.
      // 한 글자보다 좁은 칸에서도 적어도 한 글자는 소비한다.
      if (w > r.w && word < p) {
        const char *q = word;
        int used = 0;
        while (q < p) {
          int n = utf8_size(q);
          int advance;
          if (!n) { n = 1; }
          advance = ctx->text_width(font, q, n);
          if (q > word && used + advance > r.w) { break; }
          used += advance;
          q += n;
        }
        if (q < p) { end = q; split = 1; break; }
      }
      w += ctx->text_width(font, p, 1);
      end = p++;
    } while (*end && *end != '\n');
    mu_draw_text(ctx, font, start, end - start, mu_vec2(r.x, r.y), color);
    p = split ? end : end + 1;
  } while (*end);
  mu_layout_end_column(ctx);
}


// 다음 칸에 한 줄짜리 설명을 배치한다. 긴 텍스트는 칸 경계에서 잘린다.
void mu_label(mu_Context *ctx, const char *text) {
  mu_draw_control_text(ctx, text, mu_layout_next(ctx), MU_COLOR_TEXT, 0);
}


// 문구가 있으면 문구로, 아이콘만 있으면 아이콘 번호로 버튼의 ID를 만든다.
int mu_button_ex(mu_Context *ctx, const char *label, int icon, int opt) {
  int res = 0;
  mu_Id id = label ? mu_get_id(ctx, label, strlen(label))
                   : mu_get_id(ctx, &icon, sizeof(icon));
  mu_Rect r = mu_layout_next(ctx);
  mu_update_control(ctx, id, r, opt);
  // 왼쪽 버튼을 누른 프레임에 포커스가 이 버튼으로 왔다면 실행을 요청한다.
  if (ctx->mouse_pressed == MU_MOUSE_LEFT && ctx->focus == id) {
    res |= MU_RES_SUBMIT;
  }
  // 바탕을 채운 뒤 문구와 아이콘을 그 위에 그린다.
  mu_draw_control_frame(ctx, id, r, MU_COLOR_BUTTON, opt);
  if (label) { mu_draw_control_text(ctx, label, r, MU_COLOR_TEXT, opt); }
  if (icon) { mu_draw_icon(ctx, icon, r, ctx->style->colors[MU_COLOR_TEXT]); }
  return res;
}


// 체크 여부는 호출자가 보관한다.
// 값이 바뀌어도 같은 위젯을 찾을 수 있도록 저장 위치를 ID로 쓴다.
int mu_checkbox(mu_Context *ctx, const char *label, int *state) {
  int res = 0;
  mu_Id id = mu_get_id(ctx, &state, sizeof(state));
  mu_Rect r = mu_layout_next(ctx);
  mu_Rect box = mu_rect(r.x, r.y, r.h, r.h);
  mu_update_control(ctx, id, r, 0);
  // 상자나 옆의 글자를 누르면 상태를 반전하고 변경 사실을 알린다.
  if (ctx->mouse_pressed == MU_MOUSE_LEFT && ctx->focus == id) {
    res |= MU_RES_CHANGE;
    *state = !*state;
  }
  // 왼쪽 정사각형에 체크 표시를 그리고 나머지 영역에 설명을 배치한다.
  mu_draw_control_frame(ctx, id, box, MU_COLOR_BASE, 0);
  if (*state) {
    mu_draw_icon(ctx, MU_ICON_CHECK, box, ctx->style->colors[MU_COLOR_TEXT]);
  }
  r = mu_rect(r.x + box.w, r.y, r.w - box.w, r.h);
  mu_draw_control_text(ctx, label, r, MU_COLOR_TEXT, 0);
  return res;
}


// 지정한 ID와 사각형에 입력 상자를 만든다.
// 일반 문자열 입력과 숫자 직접 입력에서 함께 쓴다.
int mu_textbox_raw(mu_Context *ctx, char *buf, int bufsz, mu_Id id, mu_Rect r,
  int opt)
{
  int res = 0;
  mu_update_control(ctx, id, r, opt | MU_OPT_HOLDFOCUS);

  if (ctx->focus == id) {
    int i;
    // 제출 후 호출자가 같은 상자에 바로 포커스를 돌려주면 입력기를 유지한다.
    ctx->text_focus = id;
    for (i = 0; i < ctx->backspaces && buf[0]; i++) {
      pop_utf8(buf);
      res |= MU_RES_CHANGE;
    }
    if (append_utf8(buf, bufsz, ctx->input_text)) {
      res |= MU_RES_CHANGE;
    }
    // Enter를 누르면 편집을 마치고 포커스를 해제한 뒤 제출을 알린다.
    if (ctx->key_pressed & MU_KEY_RETURN) {
      mu_set_focus(ctx, 0);
      res |= MU_RES_SUBMIT;
    }
  }

  // 편집 중에는 문자열 맨 끝에 커서를 그린다.
  // 포커스가 없으면 일반 문구처럼 그린다.
  mu_draw_control_frame(ctx, id, r, MU_COLOR_BASE, opt);
  if (ctx->focus == id) {
    mu_Color color = ctx->style->colors[MU_COLOR_TEXT];
    mu_Font font = ctx->style->font;
    int textw = ctx->text_width(font, buf, -1);
    int editw = ctx->text_width(font, ctx->preedit, -1);
    int texth = ctx->text_height(font);
    // 글자가 칸보다 길어지면 시작점을 왼쪽으로 밀어 끝의
    // 커서 한 픽셀이 계속 보이게 한다.
    int ofx = r.w - ctx->style->padding - textw - editw - 1;
    int textx = r.x + mu_min(ofx, ctx->style->padding);
    int texty = r.y + (r.h - texth) / 2;
    mu_push_clip_rect(ctx, r);
    mu_draw_text(ctx, font, buf, -1, mu_vec2(textx, texty), color);
    // 조합 중인 음절은 본문과 분리해 밑줄로 표시한다.
    if (ctx->preedit[0]) {
      mu_draw_text(ctx, font, ctx->preedit, -1, mu_vec2(textx + textw, texty), color);
      mu_draw_rect(ctx, mu_rect(textx + textw, texty + texth - 1, editw, 1), color);
    }
    ctx->text_cursor = mu_rect(textx + textw + editw, texty, 1, texth);
    mu_draw_rect(ctx, ctx->text_cursor, color);
    mu_pop_clip_rect(ctx);
  } else {
    mu_draw_control_text(ctx, buf, r, MU_COLOR_TEXT, opt);
  }

  return res;
}


// Shift를 누른 채 클릭하면 숫자를 문자열로 편집한다.
// 아직 입력 중이면 1을 반환해
// 원래의 슬라이더나 숫자 위젯이 같은 자리에 다시 그려지지 않게 한다.
static int number_textbox(mu_Context *ctx, mu_Real *value, mu_Rect r, mu_Id id) {
  if (ctx->mouse_pressed == MU_MOUSE_LEFT && ctx->key_down & MU_KEY_SHIFT &&
      ctx->hover == id
  ) {
    ctx->number_edit = id;
    sprintf(ctx->number_edit_buf, MU_REAL_FMT, *value);
  }
  if (ctx->number_edit == id) {
    int res = mu_textbox_raw(
      ctx, ctx->number_edit_buf, sizeof(ctx->number_edit_buf), id, r, 0);
    // Enter로 제출하거나 다른 곳을 클릭하면 입력 문자열을 숫자로 바꿔 확정한다.
    if (res & MU_RES_SUBMIT || ctx->focus != id) {
      *value = strtod(ctx->number_edit_buf, NULL);
      ctx->number_edit = 0;
    } else {
      return 1;
    }
  }
  return 0;
}


// 버퍼 주소에서 고유 ID를 구하고 자동 배치가 준 다음 칸에서 편집한다.
int mu_textbox_ex(mu_Context *ctx, char *buf, int bufsz, int opt) {
  mu_Id id = mu_get_id(ctx, &buf, sizeof(buf));
  mu_Rect r = mu_layout_next(ctx);
  return mu_textbox_raw(ctx, buf, bufsz, id, r, opt);
}


// 가로 위치를 low부터 high까지의 값으로 변환한다.
// 드래그하거나 숫자를 직접 입력할 수 있다.
int mu_slider_ex(mu_Context *ctx, mu_Real *value, mu_Real low, mu_Real high,
  mu_Real step, const char *fmt, int opt)
{
  char buf[MU_MAX_FMT + 1];
  mu_Rect thumb;
  int x, w, res = 0;
  mu_Real last = *value, v = last;
  mu_Id id = mu_get_id(ctx, &value, sizeof(value));
  mu_Rect base = mu_layout_next(ctx);

  // 직접 입력이 끝나기 전에는 임시 값 v를 호출자에게 반영하지 않는다.
  if (number_textbox(ctx, &v, base, id)) { return res; }

  // 일반 모드에서 마우스와 포커스 상태를 갱신한다.
  mu_update_control(ctx, id, base, opt);

  // 트랙에서 마우스의 상대 위치를 값으로 바꾼다.
  // step이 주어지면 그 간격에 맞춘다.
  if (ctx->focus == id &&
      (ctx->mouse_down | ctx->mouse_pressed) == MU_MOUSE_LEFT)
  {
    v = low + (ctx->mouse_pos.x - base.x) * (high - low) / base.w;
    if (step) { v = ((long long)((v + step / 2) / step)) * step; }
  }
  // 허용 범위 안으로 제한한 뒤 실제 값이 달라진 경우에만 변경을 알린다.
  *value = v = mu_clamp(v, low, high);
  if (last != v) { res |= MU_RES_CHANGE; }

  // 슬라이더의 바탕을 그린다.
  mu_draw_control_frame(ctx, id, base, MU_COLOR_BASE, opt);
  // 손잡이 전체가 트랙 안에 남도록 이동 거리에서 손잡이 너비를 뺀다.
  w = ctx->style->thumb_size;
  x = (v - low) * (base.w - w) / (high - low);
  thumb = mu_rect(base.x + x, base.y, w, base.h);
  mu_draw_control_frame(ctx, id, thumb, MU_COLOR_BUTTON, opt);
  // 지정한 숫자 형식으로 현재 값을 겹쳐 그린다.
  sprintf(buf, fmt, v);
  mu_draw_control_text(ctx, buf, base, MU_COLOR_TEXT, opt);

  return res;
}


// 숫자 위젯은 마우스가 한 픽셀 움직일 때마다 step만큼 값을 바꾼다.
int mu_number_ex(mu_Context *ctx, mu_Real *value, mu_Real step,
  const char *fmt, int opt)
{
  char buf[MU_MAX_FMT + 1];
  int res = 0;
  mu_Id id = mu_get_id(ctx, &value, sizeof(value));
  mu_Rect base = mu_layout_next(ctx);
  mu_Real last = *value;

  // Shift 클릭으로 숫자를 입력 중이면 드래그 처리를 생략한다.
  if (number_textbox(ctx, value, base, id)) { return res; }

  // 일반 모드에서 입력 대상을 갱신한다.
  mu_update_control(ctx, id, base, opt);

  // 드래그를 시작한 위젯에 이번 프레임의 가로 이동량만 반영한다.
  if (ctx->focus == id && ctx->mouse_down == MU_MOUSE_LEFT) {
    *value += ctx->mouse_delta.x * step;
  }
  // 직접 입력과 드래그 양쪽 모두 이전 값과 비교해 변경 여부를 알린다.
  if (*value != last) { res |= MU_RES_CHANGE; }

  // 숫자가 들어갈 바탕을 그린다.
  mu_draw_control_frame(ctx, id, base, MU_COLOR_BASE, opt);
  // 표시 형식에 맞춘 숫자를 위젯 안에 배치한다.
  sprintf(buf, fmt, *value);
  mu_draw_control_text(ctx, buf, base, MU_COLOR_TEXT, opt);

  return res;
}


// 접이식 머리글과 트리 노드가 공유하는 상태 처리다. 풀에 항목이 있다는 것은
// 초기 상태와 반대로 바뀌었다는 뜻이다.
// 기본으로 펼치는 옵션에서는 해석이 뒤집힌다.
static int header(mu_Context *ctx, const char *label, int istreenode, int opt) {
  mu_Rect r;
  int active, expanded;
  mu_Id id = mu_get_id(ctx, label, strlen(label));
  int idx = mu_pool_get(ctx, ctx->treenode_pool, MU_TREENODEPOOL_SIZE, id);
  int width = -1;
  mu_layout_row(ctx, 1, &width, 0);

  active = (idx >= 0);
  expanded = (opt & MU_OPT_EXPANDED) ? !active : active;
  r = mu_layout_next(ctx);
  mu_update_control(ctx, id, r, 0);

  // 클릭 전에 계산한 expanded로 이번 프레임을 그린다.
  // 바뀐 상태는 다음 프레임에 보인다.
  active ^= (ctx->mouse_pressed == MU_MOUSE_LEFT && ctx->focus == id);

  // 초기 상태로 돌아오면 칸을 비운다.
  // 달라진 상태만 풀에 저장해 다음 프레임으로 넘긴다.
  if (idx >= 0) {
    if (active) { mu_pool_update(ctx, ctx->treenode_pool, idx); }
           else { memset(&ctx->treenode_pool[idx], 0, sizeof(mu_PoolItem)); }
  } else if (active) {
    mu_pool_init(ctx, ctx->treenode_pool, MU_TREENODEPOOL_SIZE, id);
  }

  // 트리 노드는 마우스를 올릴 때만 배경을 칠한다.
  // 왼쪽 아이콘은 펼침 여부를 보여 준다.
  if (istreenode) {
    if (ctx->hover == id) { ctx->draw_frame(ctx, r, MU_COLOR_BUTTONHOVER); }
  } else {
    mu_draw_control_frame(ctx, id, r, MU_COLOR_BUTTON, 0);
  }
  mu_draw_icon(
    ctx, expanded ? MU_ICON_EXPANDED : MU_ICON_COLLAPSED,
    mu_rect(r.x, r.y, r.h, r.h), ctx->style->colors[MU_COLOR_TEXT]);
  r.x += r.h - ctx->style->padding;
  r.w -= r.h - ctx->style->padding;
  mu_draw_control_text(ctx, label, r, MU_COLOR_TEXT, 0);

  return expanded ? MU_RES_ACTIVE : 0;
}


// 접이식 머리글이 열려 있으면 호출자가 내용을 배치할 수 있도록
// ACTIVE를 반환한다.
int mu_header_ex(mu_Context *ctx, const char *label, int opt) {
  return header(ctx, label, 0, opt);
}


// 열린 노드에서만 들여쓰기와 ID 범위를 한 단계 늘린다.
// 이 경우에만 mu_end_treenode와 짝을 이룬다.
int mu_begin_treenode_ex(mu_Context *ctx, const char *label, int opt) {
  int res = header(ctx, label, 1, opt);
  if (res & MU_RES_ACTIVE) {
    get_layout(ctx)->indent += ctx->style->indent;
    push(ctx->id_stack, ctx->last_id);
  }
  return res;
}


// 하위 항목 배치를 끝내고 부모의 들여쓰기와 ID 범위로 돌아간다.
void mu_end_treenode(mu_Context *ctx) {
  get_layout(ctx)->indent -= ctx->style->indent;
  mu_pop_id(ctx);
}


// 같은 계산으로 두 축을 처리하기 위해 좌표와 크기의
// 필드 이름을 매크로 인자로 받는다.
// 아래에서는 y가 스크롤 방향이고 h가 그 방향의 길이다.
// 가로 막대에서는 두 축을 바꿔 넣는다.
#define scrollbar(ctx, cnt, b, cs, x, y, w, h)                              \
  do {                                                                      \
    /* 콘텐츠가 본문보다 클 때만 스크롤바를 만든다. */                      \
    int maxscroll = cs.y - b->h;                                            \
                                                                            \
    if (maxscroll > 0 && b->h > 0) {                                        \
      mu_Rect base, thumb;                                                  \
      mu_Id id = mu_get_id(ctx, "!scrollbar" #y, 11);                       \
                                                                            \
      /* 본문 가장자리에 막대가 차지할 영역을 잡는다. */                    \
      base = *b;                                                            \
      base.x = b->x + b->w;                                                 \
      base.w = ctx->style->scrollbar_size;                                  \
                                                                            \
      /* 손잡이의 이동을 콘텐츠 크기에 비례해 환산한다. */                  \
      mu_update_control(ctx, id, base, 0);                                  \
      if (ctx->focus == id && ctx->mouse_down == MU_MOUSE_LEFT) {           \
        cnt->scroll.y += ctx->mouse_delta.y * cs.y / base.h;                \
      }                                                                     \
      /* 스크롤 위치를 유효 범위 안으로 제한한다. */                        \
      cnt->scroll.y = mu_clamp(cnt->scroll.y, 0, maxscroll);                \
                                                                            \
      /* 보이는 비율로 손잡이의 길이와 위치를 정한다. */                    \
      ctx->draw_frame(ctx, base, MU_COLOR_SCROLLBASE);                      \
      thumb = base;                                                         \
      thumb.h = mu_max(ctx->style->thumb_size, base.h * b->h / cs.y);       \
      thumb.y += cnt->scroll.y * (base.h - thumb.h) / maxscroll;            \
      ctx->draw_frame(ctx, thumb, MU_COLOR_SCROLLTHUMB);                    \
                                                                            \
      /* 마우스가 본문 위에 있으면 이 컨테이너를 */                         \
      /* 휠 이동량을 받을 대상으로 지정한다. */                             \
      if (mu_mouse_over(ctx, *b)) { ctx->scroll_target = cnt; }             \
    } else {                                                                \
      cnt->scroll.y = 0;                                                    \
    }                                                                       \
  } while (0)


// 지난 프레임에 측정한 콘텐츠 크기에 안쪽 여백까지
// 더해 필요한 스크롤바를 정한다.
static void scrollbars(mu_Context *ctx, mu_Container *cnt, mu_Rect *body) {
  int sz = ctx->style->scrollbar_size;
  mu_Vec2 cs = cnt->content_size;
  cs.x += ctx->style->padding * 2;
  cs.y += ctx->style->padding * 2;
  mu_push_clip_rect(ctx, *body);
  // 세로 막대는 본문 너비를, 가로 막대는 본문 높이를 차지한다.
  if (cs.y > cnt->body.h) { body->w -= sz; }
  if (cs.x > cnt->body.w) { body->h -= sz; }
  // 첫 호출은 세로 스크롤바다.
  // 두 번째는 x와 y, w와 h를 서로 바꿔 가로 막대를 만든다.
  scrollbar(ctx, cnt, body, cs, x, y, w, h);
  scrollbar(ctx, cnt, body, cs, y, x, h, w);
  mu_pop_clip_rect(ctx);
}


// 스크롤바와 여백을 뺀 본문에 배치를 시작한다.
// 클리핑에는 여백을 포함한 본문을 쓴다.
static void push_container_body(
  mu_Context *ctx, mu_Container *cnt, mu_Rect body, int opt
) {
  if (~opt & MU_OPT_NOSCROLL) { scrollbars(ctx, cnt, &body); }
  push_layout(ctx, expand_rect(body, -ctx->style->padding), cnt->scroll);
  cnt->body = body;
}


// 다른 창과 독립된 그리기 순서와 표시 영역을 가진 최상위 컨테이너를 시작한다.
static void begin_root_container(mu_Context *ctx, mu_Container *cnt) {
  push(ctx->container_stack, cnt);
  // 프레임 끝에 그리기 순서를 정할 수 있도록 창 목록과 시작 점프를 기록한다.
  push(ctx->root_list, cnt);
  cnt->head = push_jump(ctx, NULL);
  // 마우스가 겹치는 창 중 zindex가 가장 큰 창을 다음
  // 프레임의 입력 대상으로 고른다.
  if (rect_overlaps_vec2(cnt->rect, ctx->mouse_pos) &&
      (!ctx->next_hover_root || cnt->zindex > ctx->next_hover_root->zindex)
  ) {
    ctx->next_hover_root = cnt;
  }
  // 팝업은 다른 창을 그리는 도중에도 열릴 수 있다.
  // 바깥 창의 경계에 잘리지 않도록
  // 교집합을 구하지 않고 제한 없는 사각형부터 새로 시작한다.
  push(ctx->clip_stack, unclipped_rect);
}


// 현재 최상위 창의 명령 범위를 닫고 이 창을 열기 전의 문맥을 복원한다.
static void end_root_container(mu_Context *ctx) {
  // 처음에는 시작 점프가 창 전체를 건너뛰도록 한다.
  // 중첩된 팝업을 두 번 그리지 않기 위해서다.
  // mu_end가 정렬한 순서대로 각 창의 끝 점프를 다음 창의 본문에 연결한다.
  mu_Container *cnt = mu_get_current_container(ctx);
  cnt->tail = push_jump(ctx, NULL);
  cnt->head->jump.dst = ctx->command_list.items + ctx->command_list.idx;
  // 창에만 적용한 클리핑과 배치, ID 범위를 닫는다.
  mu_pop_clip_rect(ctx);
  pop_container(ctx);
}


// 제목을 ID로 사용해 이전 프레임의 창을 찾는다.
// 열려 있을 때만 본문을 만들고 ACTIVE를 반환한다.
int mu_begin_window_ex(mu_Context *ctx, const char *title, mu_Rect rect, int opt) {
  mu_Rect body;
  mu_Id id = mu_get_id(ctx, title, strlen(title));
  mu_Container *cnt = get_container(ctx, id, opt);
  if (!cnt || !cnt->open) { return 0; }
  push(ctx->id_stack, id);

  // 처음 만든 창만 인자의 위치와 크기를 사용한다.
  // 그 뒤에는 사용자가 옮기고 조절한 상태가 우선이다.
  if (cnt->rect.w == 0) { cnt->rect = rect; }
  begin_root_container(ctx, cnt);
  rect = body = cnt->rect;

  // 창 전체의 배경부터 그린다.
  if (~opt & MU_OPT_NOFRAME) {
    ctx->draw_frame(ctx, rect, MU_COLOR_WINDOWBG);
  }

  // 제목 표시줄이 있으면 그 높이만큼 본문을 아래로 내린다.
  if (~opt & MU_OPT_NOTITLE) {
    mu_Rect tr = rect;
    tr.h = ctx->style->title_height;
    ctx->draw_frame(ctx, tr, MU_COLOR_TITLEBG);

    // 제목 영역에 고유 ID를 부여해 이곳에서 시작한 드래그로 창을 옮긴다.
    if (~opt & MU_OPT_NOTITLE) {
      mu_Id id = mu_get_id(ctx, "!title", 6);
      mu_update_control(ctx, id, tr, opt);
      mu_draw_control_text(ctx, title, tr, MU_COLOR_TITLETEXT, opt);
      if (id == ctx->focus && ctx->mouse_down == MU_MOUSE_LEFT) {
        cnt->rect.x += ctx->mouse_delta.x;
        cnt->rect.y += ctx->mouse_delta.y;
      }
      body.y += tr.h;
      body.h -= tr.h;
    }

    // 제목 표시줄 오른쪽의 정사각형을 닫기 버튼으로 사용한다.
    if (~opt & MU_OPT_NOCLOSE) {
      mu_Id id = mu_get_id(ctx, "!close", 6);
      mu_Rect r = mu_rect(tr.x + tr.w - tr.h, tr.y, tr.h, tr.h);
      tr.w -= r.w;
      mu_draw_icon(ctx, MU_ICON_CLOSE, r, ctx->style->colors[MU_COLOR_TITLETEXT]);
      mu_update_control(ctx, id, r, opt);
      if (ctx->mouse_pressed == MU_MOUSE_LEFT && id == ctx->focus) {
        cnt->open = 0;
      }
    }
  }

  push_container_body(ctx, cnt, body, opt);

  // 오른쪽 아래 모서리를 끌어 크기를 바꾼다. 최소 크기는 96 × 64다.
  if (~opt & MU_OPT_NORESIZE) {
    int sz = ctx->style->title_height;
    mu_Id id = mu_get_id(ctx, "!resize", 7);
    mu_Rect r = mu_rect(rect.x + rect.w - sz, rect.y + rect.h - sz, sz, sz);
    mu_update_control(ctx, id, r, opt);
    if (id == ctx->focus && ctx->mouse_down == MU_MOUSE_LEFT) {
      cnt->rect.w = mu_max(96, cnt->rect.w + ctx->mouse_delta.x);
      cnt->rect.h = mu_max(64, cnt->rect.h + ctx->mouse_delta.y);
    }
  }

  // 자동 크기 조절은 콘텐츠 크기에 제목 표시줄과
  // 여백이 차지한 부분을 다시 더한다.
  if (opt & MU_OPT_AUTOSIZE) {
    mu_Rect r = get_layout(ctx)->body;
    cnt->rect.w = cnt->content_size.x + (cnt->rect.w - r.w);
    cnt->rect.h = cnt->content_size.y + (cnt->rect.h - r.h);
  }

  // 팝업 밖에서 클릭하면 열린 상태를 해제한다.
  if (opt & MU_OPT_POPUP && ctx->mouse_pressed && ctx->hover_root != cnt) {
    cnt->open = 0;
  }

  // 이 시점부터 호출자가 추가하는 위젯은 본문 바깥으로 그려지지 않는다.
  mu_push_clip_rect(ctx, cnt->body);
  return MU_RES_ACTIVE;
}


// mu_begin_window가 성공했을 때만 호출한다.
// 본문과 창의 클리핑 범위를 차례로 닫는다.
void mu_end_window(mu_Context *ctx) {
  mu_pop_clip_rect(ctx);
  end_root_container(ctx);
}


// 마우스 위치에 팝업을 열어 다른 창보다 앞에 놓는다.
void mu_open_popup(mu_Context *ctx, const char *name) {
  mu_Container *cnt = mu_get_container(ctx, name);
  // 팝업을 연 클릭이 즉시 바깥 클릭으로 처리되지 않도록
  // 이번 프레임의 입력 대상도 바꾼다.
  ctx->hover_root = ctx->next_hover_root = cnt;
  // 초기 크기는 작게 두고 실제 크기는 콘텐츠를 배치한 뒤 자동으로 맞춘다.
  cnt->rect = mu_rect(ctx->mouse_pos.x, ctx->mouse_pos.y, 1, 1);
  cnt->open = 1;
  mu_bring_to_front(ctx, cnt);
}


// 기본적으로 닫힌 창에 팝업용 옵션을 조합한다.
// mu_open_popup으로 연 경우에만 내용이 표시된다.
int mu_begin_popup(mu_Context *ctx, const char *name) {
  int opt = MU_OPT_POPUP | MU_OPT_AUTOSIZE | MU_OPT_NORESIZE |
            MU_OPT_NOSCROLL | MU_OPT_NOTITLE | MU_OPT_CLOSED;
  return mu_begin_window_ex(ctx, name, mu_rect(0, 0, 0, 0), opt);
}


// 팝업도 독립된 창이므로 창과 같은 순서로 마무리한다.
void mu_end_popup(mu_Context *ctx) {
  mu_end_window(ctx);
}


// 패널은 부모 배치의 다음 칸 안에 자체 스크롤과 배치를 가진 영역을 만든다.
// 창과 달리 별도의 그리기 순서를 갖지 않으며 부모의 클리핑 영역을 이어받는다.
void mu_begin_panel_ex(mu_Context *ctx, const char *name, int opt) {
  mu_Container *cnt;
  mu_push_id(ctx, name, strlen(name));
  cnt = get_container(ctx, ctx->last_id, opt);
  cnt->rect = mu_layout_next(ctx);
  if (~opt & MU_OPT_NOFRAME) {
    ctx->draw_frame(ctx, cnt->rect, MU_COLOR_PANELBG);
  }
  push(ctx->container_stack, cnt);
  push_container_body(ctx, cnt, cnt->rect, opt);
  mu_push_clip_rect(ctx, cnt->body);
}


// 패널 크기를 기록하고 부모의 표시 영역과 배치로 돌아간다.
void mu_end_panel(mu_Context *ctx) {
  mu_pop_clip_rect(ctx);
  pop_container(ctx);
}
