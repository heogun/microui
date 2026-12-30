/*
** Copyright (c) 2024 rxi
**
** This library is free software; you can redistribute it and/or modify it
** under the terms of the MIT license. See `microui.c` for details.
*/

// microui의 공개 자료형과 함수다.
// 응용 프로그램은 매 프레임 필요한 위젯을 호출하고
// 반환된 이벤트를 처리한다. 화면 출력은 쌓인 명령을 읽는 렌더러가 담당한다.

#ifndef MICROUI_H
#define MICROUI_H

#include <stddef.h>

#define MU_VERSION "2.02"

// 명령 목록은 바이트 단위, 나머지 목록과 스택 및 풀은 항목 수 단위다.
// 크기가 mu_Context의 메모리 배치를 정하므로
// 라이브러리와 호출자가 같은 값을 써야 한다.
#define MU_COMMANDLIST_SIZE     (256 * 1024)
#define MU_ROOTLIST_SIZE        32
#define MU_CONTAINERSTACK_SIZE  32
#define MU_CLIPSTACK_SIZE       32
#define MU_IDSTACK_SIZE         32
#define MU_LAYOUTSTACK_SIZE     16
#define MU_CONTAINERPOOL_SIZE   48
#define MU_TREENODEPOOL_SIZE    48
#define MU_MAX_WIDTHS           16
// 숫자 위젯에서 쓰는 실수형과 기본 출력 형식이다.
#define MU_REAL                 float
#define MU_REAL_FMT             "%.3g"
#define MU_SLIDER_FMT           "%.2f"
#define MU_MAX_FMT              127

// 고정 배열의 앞쪽 idx개가 사용 중이다. idx는 다음에 쓸 칸의 인덱스이기도 하다.
#define mu_stack(T, n)          struct { int idx; T items[n]; }
#define mu_min(a, b)            ((a) < (b) ? (a) : (b))
#define mu_max(a, b)            ((a) > (b) ? (a) : (b))
#define mu_clamp(x, a, b)       mu_min(b, mu_max(a, x))

// 클리핑은 0이면 전부 보이고 PART면 일부만 보이며 ALL이면 전부 가려진다.
enum {
  MU_CLIP_PART = 1,
  MU_CLIP_ALL
};

// 명령 종류다. JUMP는 순회 함수가 처리한다. 렌더러는 나머지 네 종류를 처리한다.
enum {
  MU_COMMAND_JUMP = 1,
  MU_COMMAND_CLIP,
  MU_COMMAND_RECT,
  MU_COMMAND_TEXT,
  MU_COMMAND_ICON,
  MU_COMMAND_MAX
};

// 스타일 색상표의 인덱스다. 버튼과 입력 영역은 기본,
// 마우스 올림, 포커스 순서를 유지한다.
enum {
  MU_COLOR_TEXT,
  MU_COLOR_BORDER,
  MU_COLOR_WINDOWBG,
  MU_COLOR_TITLEBG,
  MU_COLOR_TITLETEXT,
  MU_COLOR_PANELBG,
  MU_COLOR_BUTTON,
  MU_COLOR_BUTTONHOVER,
  MU_COLOR_BUTTONFOCUS,
  MU_COLOR_BASE,
  MU_COLOR_BASEHOVER,
  MU_COLOR_BASEFOCUS,
  MU_COLOR_SCROLLBASE,
  MU_COLOR_SCROLLTHUMB,
  MU_COLOR_MAX
};

// 그림 데이터는 렌더러가 제공한다.
// 아이콘 번호 0은 아이콘을 그리지 않는 경우에 쓴다.
enum {
  MU_ICON_CLOSE = 1,
  MU_ICON_CHECK,
  MU_ICON_COLLAPSED,
  MU_ICON_EXPANDED,
  MU_ICON_MAX
};

// 위젯의 반환값은 비트 조합이다. ACTIVE는 내용 표시, SUBMIT은 실행이나 제출,
// CHANGE는 값의 변경을 뜻한다.
// 여러 결과가 동시에 올 수 있어 비트 AND로 검사한다.
enum {
  MU_RES_ACTIVE       = (1 << 0),
  MU_RES_SUBMIT       = (1 << 1),
  MU_RES_CHANGE       = (1 << 2)
};

// 배치, 입력 처리, 창 동작을 바꾸는 옵션이다.
// 필요한 비트를 OR로 결합해 _ex 함수에 넘긴다.
enum {
  MU_OPT_ALIGNCENTER  = (1 << 0),
  MU_OPT_ALIGNRIGHT   = (1 << 1),
  MU_OPT_NOINTERACT   = (1 << 2),
  MU_OPT_NOFRAME      = (1 << 3),
  MU_OPT_NORESIZE     = (1 << 4),
  MU_OPT_NOSCROLL     = (1 << 5),
  MU_OPT_NOCLOSE      = (1 << 6),
  MU_OPT_NOTITLE      = (1 << 7),
  // 버튼을 놓아도 입력 상자 등이 계속 키보드 입력을 받을 수 있게 한다.
  MU_OPT_HOLDFOCUS    = (1 << 8),
  MU_OPT_AUTOSIZE     = (1 << 9),
  MU_OPT_POPUP        = (1 << 10),
  MU_OPT_CLOSED       = (1 << 11),
  MU_OPT_EXPANDED     = (1 << 12)
};

// 여러 버튼을 동시에 누를 수 있도록 각 버튼을 한 비트로 구분한다.
enum {
  MU_MOUSE_LEFT       = (1 << 0),
  MU_MOUSE_RIGHT      = (1 << 1),
  MU_MOUSE_MIDDLE     = (1 << 2)
};

// 일반 문자 입력은 mu_input_text로 전달한다.
// 여기서는 편집과 조합에 쓰는 키만 다룬다.
enum {
  MU_KEY_SHIFT        = (1 << 0),
  MU_KEY_CTRL         = (1 << 1),
  MU_KEY_ALT          = (1 << 2),
  MU_KEY_BACKSPACE    = (1 << 3),
  MU_KEY_RETURN       = (1 << 4)
};


// ID는 프레임을 넘어 같은 위젯을 찾는 값이다.
// 글꼴 핸들의 실제 형식은 렌더러가 정한다.
typedef struct mu_Context mu_Context;
typedef unsigned mu_Id;
typedef MU_REAL mu_Real;
typedef void* mu_Font;

// 사각형은 왼쪽 위 위치와 크기로 나타낸다. 색상은 각 성분이 0~255인 RGBA다.
typedef struct { int x, y; } mu_Vec2;
typedef struct { int x, y, w, h; } mu_Rect;
typedef struct { unsigned char r, g, b, a; } mu_Color;
typedef struct { mu_Id id; int last_update; } mu_PoolItem;

// 모든 그리기 명령은 같은 헤더로 시작한다. size는 다음 명령까지의 바이트 수다.
typedef struct { int type, size; } mu_BaseCommand;
typedef struct { mu_BaseCommand base; void *dst; } mu_JumpCommand;
typedef struct { mu_BaseCommand base; mu_Rect rect; } mu_ClipCommand;
typedef struct { mu_BaseCommand base; mu_Rect rect; mu_Color color; } mu_RectCommand;
// str의 첫 칸 뒤에 문자열 길이만큼 추가 공간을 확보해 끝의 널 문자까지 담는다.
typedef struct { mu_BaseCommand base; mu_Font font; mu_Vec2 pos; mu_Color color; char str[1]; } mu_TextCommand;
typedef struct { mu_BaseCommand base; mu_Rect rect; int id; mu_Color color; } mu_IconCommand;

// 한 위치의 명령을 type에 맞는 구조체로 읽기 위한 공용체다.
typedef union {
  int type;
  mu_BaseCommand base;
  mu_JumpCommand jump;
  mu_ClipCommand clip;
  mu_RectCommand rect;
  mu_TextCommand text;
  mu_IconCommand icon;
} mu_Command;

// 배치 중인 한 영역의 상태다. position은 본문 기준 위치이고
// max는 화면에서의 가장 먼 끝점이다.
typedef struct {
  mu_Rect body;
  mu_Rect next;
  mu_Vec2 position;
  mu_Vec2 size;
  mu_Vec2 max;
  // widths에는 한 행의 각 칸 너비를, item_index에는
  // 다음에 배치할 칸 번호를 둔다.
  int widths[MU_MAX_WIDTHS];
  int items;
  int item_index;
  int next_row;
  int next_type;
  int indent;
} mu_Layout;

// 창과 패널이 프레임 사이에 유지하는 상태다.
// 최상위 창에서만 head와 tail로 그리기 순서를 연결한다.
typedef struct {
  mu_Command *head, *tail;
  // rect는 전체 영역, body는 제목과 스크롤바를 제외한 표시 영역이다.
  mu_Rect rect;
  mu_Rect body;
  // 실제 콘텐츠 크기와 현재 스크롤 이동량을 따로 보관한다.
  mu_Vec2 content_size;
  mu_Vec2 scroll;
  int zindex;
  int open;
} mu_Container;

// 기본 크기와 여백, 색상을 묶는다. padding은 항목 안쪽 여백이고
// spacing은 이웃 항목 사이의 간격이다.
typedef struct {
  mu_Font font;
  mu_Vec2 size;
  int padding;
  int spacing;
  int indent;
  int title_height;
  int scrollbar_size;
  int thumb_size;
  mu_Color colors[MU_COLOR_MAX];
} mu_Style;

// 독립적인 UI 하나에 필요한 상태를 모은다. 매 프레임 같은 문맥을 다시 사용한다.
struct mu_Context {
  // 응용 프로그램이 제공하는 글꼴 측정 함수와 교체 가능한 위젯 배경 그리기 함수
  int (*text_width)(mu_Font font, const char *str, int len);
  int (*text_height)(mu_Font font);
  void (*draw_frame)(mu_Context *ctx, mu_Rect rect, int colorid);
  // 프레임 번호와 위젯 선택 상태.
  // style은 초기화 직후 이 문맥의 _style을 가리킨다.
  mu_Style _style;
  mu_Style *style;
  // hover는 마우스를 올린 위젯, focus는 현재 입력을 받는 위젯의 ID다.
  mu_Id hover;
  mu_Id focus;
  mu_Id last_id;
  mu_Rect last_rect;
  int last_zindex;
  int updated_focus;
  int frame;
  // hover_root는 이미 결정된 대상이고 next_hover_root는
  // 이번 순회에서 찾는 다음 후보 창이다.
  mu_Container *hover_root;
  mu_Container *next_hover_root;
  mu_Container *scroll_target;
  char number_edit_buf[MU_MAX_FMT];
  mu_Id number_edit;
  // 지금 만드는 프레임의 명령, 최상위 창 목록,
  // 중첩된 영역의 상태를 저장하는 스택
  // 명령에는 포인터가 들어간다. 64비트에서도 첫 명령이 워드 경계에서
  // 시작하도록 앞의 바이트 인덱스에 size_t를 쓴다.
  struct { size_t idx; char items[MU_COMMANDLIST_SIZE]; } command_list;
  mu_stack(mu_Container*, MU_ROOTLIST_SIZE) root_list;
  mu_stack(mu_Container*, MU_CONTAINERSTACK_SIZE) container_stack;
  mu_stack(mu_Rect, MU_CLIPSTACK_SIZE) clip_stack;
  mu_stack(mu_Id, MU_IDSTACK_SIZE) id_stack;
  mu_stack(mu_Layout, MU_LAYOUTSTACK_SIZE) layout_stack;
  // ID로 프레임 사이의 상태를 찾는 풀.
  // 컨테이너의 실제 데이터는 같은 번호의 containers 칸에 있다.
  mu_PoolItem container_pool[MU_CONTAINERPOOL_SIZE];
  mu_Container containers[MU_CONTAINERPOOL_SIZE];
  mu_PoolItem treenode_pool[MU_TREENODEPOOL_SIZE];
  // down은 현재 상태, pressed는 이번 프레임에 누른 기록이다.
  // 입력 텍스트는 별도로 모은다.
  mu_Vec2 mouse_pos;
  mu_Vec2 last_mouse_pos;
  mu_Vec2 mouse_delta;
  mu_Vec2 scroll_delta;
  int mouse_down;
  int mouse_pressed;
  int key_down;
  int key_pressed;
  // 확정된 입력은 한 프레임 동안만 모은다. 입력기(IME)의 조합 문자열은
  // 다음 조합 이벤트가 올 때까지 유지하며 편집 버퍼에는 넣지 않는다.
  char input_text[512];
  char preedit[128];
  int backspaces;
  mu_Id text_focus;
  mu_Rect text_cursor;  // 입력기 후보 창을 배치할 화면 좌표
};


// 위치, 사각형, 색상 값을 만들어 반환한다.
mu_Vec2 mu_vec2(int x, int y);
mu_Rect mu_rect(int x, int y, int w, int h);
mu_Color mu_color(int r, int g, int b, int a);

// mu_init은 한 번만 호출한다.
// 프레임마다 위젯 호출을 mu_begin과 mu_end로 감싼다.
void mu_init(mu_Context *ctx);
void mu_begin(mu_Context *ctx);
void mu_end(mu_Context *ctx);
void mu_set_focus(mu_Context *ctx, mu_Id id);
// 같은 이름을 반복할 때는 항목마다 ID 범위를 따로
// 열어 입력 대상이 겹치지 않게 한다.
mu_Id mu_get_id(mu_Context *ctx, const void *data, int size);
void mu_push_id(mu_Context *ctx, const void *data, int size);
void mu_pop_id(mu_Context *ctx);
// 클리핑 범위를 중첩하면 두 사각형의 교집합 안에서만 표시하고 입력을 받는다.
void mu_push_clip_rect(mu_Context *ctx, mu_Rect rect);
void mu_pop_clip_rect(mu_Context *ctx);
mu_Rect mu_get_clip_rect(mu_Context *ctx);
int mu_check_clip(mu_Context *ctx, mu_Rect r);
// 현재 또는 이름으로 찾은 컨테이너의 위치, 스크롤, 그리기 순서를 조작한다.
mu_Container* mu_get_current_container(mu_Context *ctx);
mu_Container* mu_get_container(mu_Context *ctx, const char *name);
void mu_bring_to_front(mu_Context *ctx, mu_Container *cnt);

// 고정 크기 풀에서 항목을 배정하고 ID로 조회하거나 최근 사용 시점을 갱신한다.
int mu_pool_init(mu_Context *ctx, mu_PoolItem *items, int len, mu_Id id);
int mu_pool_get(mu_Context *ctx, mu_PoolItem *items, int len, mu_Id id);
void mu_pool_update(mu_Context *ctx, mu_PoolItem *items, int idx);

// 플랫폼의 이벤트를 이 함수들로 변환해 프레임을 구성하기 전에 전달한다.
void mu_input_mousemove(mu_Context *ctx, int x, int y);
void mu_input_mousedown(mu_Context *ctx, int x, int y, int btn);
void mu_input_mouseup(mu_Context *ctx, int x, int y, int btn);
void mu_input_scroll(mu_Context *ctx, int x, int y);
void mu_input_keydown(mu_Context *ctx, int key);
void mu_input_keyup(mu_Context *ctx, int key);
// 확정된 UTF-8 텍스트를 추가하거나 조합 중인 문자열을 교체한다.
// 조합을 취소할 때는 mu_input_preedit에 빈 문자열을 전달한다.
void mu_input_text(mu_Context *ctx, const char *text);
void mu_input_preedit(mu_Context *ctx, const char *text);

// 위젯은 그리기 명령을 기록한다.
// mu_end 뒤에 NULL로 시작해 mu_next_command로 순회한다.
// 다음 mu_begin에서 명령 버퍼가 재사용되므로 그 전에 그리기를 마쳐야 한다.
mu_Command* mu_push_command(mu_Context *ctx, int type, int size);
int mu_next_command(mu_Context *ctx, mu_Command **cmd);
void mu_set_clip(mu_Context *ctx, mu_Rect rect);
void mu_draw_rect(mu_Context *ctx, mu_Rect rect, mu_Color color);
void mu_draw_box(mu_Context *ctx, mu_Rect rect, mu_Color color);
void mu_draw_text(mu_Context *ctx, mu_Font font, const char *str, int len, mu_Vec2 pos, mu_Color color);
void mu_draw_icon(mu_Context *ctx, int id, mu_Rect rect, mu_Color color);

// 한 행의 너비 규칙은 양수이면 픽셀 수, 0이면 기본값, -1이면 남은 폭 전체다.
void mu_layout_row(mu_Context *ctx, int items, const int *widths, int height);
void mu_layout_width(mu_Context *ctx, int width);
void mu_layout_height(mu_Context *ctx, int height);
void mu_layout_begin_column(mu_Context *ctx);
void mu_layout_end_column(mu_Context *ctx);
void mu_layout_set_next(mu_Context *ctx, mu_Rect r, int relative);
mu_Rect mu_layout_next(mu_Context *ctx);

// 사용자 정의 위젯에서도 기본 위젯과 같은 입력 판정과 그리기 방식을 쓸 수 있다.
void mu_draw_control_frame(mu_Context *ctx, mu_Id id, mu_Rect rect, int colorid, int opt);
void mu_draw_control_text(mu_Context *ctx, const char *str, mu_Rect rect, int colorid, int opt);
int mu_mouse_over(mu_Context *ctx, mu_Rect rect);
void mu_update_control(mu_Context *ctx, mu_Id id, mu_Rect rect, int opt);

// 자주 쓰는 옵션을 미리 채운 호출 형식이다.
// 다른 정렬이나 동작이 필요하면 _ex 함수를 쓴다.
#define mu_button(ctx, label)             mu_button_ex(ctx, label, 0, MU_OPT_ALIGNCENTER)
#define mu_textbox(ctx, buf, bufsz)       mu_textbox_ex(ctx, buf, bufsz, 0)
#define mu_slider(ctx, value, lo, hi)     mu_slider_ex(ctx, value, lo, hi, 0, MU_SLIDER_FMT, MU_OPT_ALIGNCENTER)
#define mu_number(ctx, value, step)       mu_number_ex(ctx, value, step, MU_SLIDER_FMT, MU_OPT_ALIGNCENTER)
#define mu_header(ctx, label)             mu_header_ex(ctx, label, 0)
#define mu_begin_treenode(ctx, label)     mu_begin_treenode_ex(ctx, label, 0)
#define mu_begin_window(ctx, title, rect) mu_begin_window_ex(ctx, title, rect, 0)
#define mu_begin_panel(ctx, name)         mu_begin_panel_ex(ctx, name, 0)

// mu_text는 폭에 맞춰 여러 줄을 만들고 mu_label은 한 칸에 한 줄을 표시한다.
void mu_text(mu_Context *ctx, const char *text);
void mu_label(mu_Context *ctx, const char *text);
int mu_button_ex(mu_Context *ctx, const char *label, int icon, int opt);
// 체크 여부, 입력 문자열, 숫자는 호출자가 저장한다.
// 위젯은 전달받은 값을 직접 갱신한다.
int mu_checkbox(mu_Context *ctx, const char *label, int *state);
int mu_textbox_raw(mu_Context *ctx, char *buf, int bufsz, mu_Id id, mu_Rect r, int opt);
int mu_textbox_ex(mu_Context *ctx, char *buf, int bufsz, int opt);
int mu_slider_ex(mu_Context *ctx, mu_Real *value, mu_Real low, mu_Real high, mu_Real step, const char *fmt, int opt);
int mu_number_ex(mu_Context *ctx, mu_Real *value, mu_Real step, const char *fmt, int opt);
// 트리, 창, 팝업은 begin이 참일 때만 대응하는 end를 호출한다.
// 패널은 begin이 값을 반환하지 않으므로 항상 end와 짝을 맞춘다.
int mu_header_ex(mu_Context *ctx, const char *label, int opt);
int mu_begin_treenode_ex(mu_Context *ctx, const char *label, int opt);
void mu_end_treenode(mu_Context *ctx);
int mu_begin_window_ex(mu_Context *ctx, const char *title, mu_Rect rect, int opt);
void mu_end_window(mu_Context *ctx);
void mu_open_popup(mu_Context *ctx, const char *name);
int mu_begin_popup(mu_Context *ctx, const char *name);
void mu_end_popup(mu_Context *ctx);
void mu_begin_panel_ex(mu_Context *ctx, const char *name, int opt);
void mu_end_panel(mu_Context *ctx);

#endif
