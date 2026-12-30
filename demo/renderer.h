// 데모의 렌더러 인터페이스다.
// microui의 명령과 좌표를 받아 SDL과 OpenGL로 표시한다.
#ifndef RENDERER_H
#define RENDERER_H

#include "microui.h"

void r_init(void);
void r_shutdown(void);
// 사각형과 아이콘에는 아틀라스를, 문자열에는 D2Coding을 사용한다.
void r_draw_rect(mu_Rect rect, mu_Color color);
void r_draw_text(const char *text, mu_Vec2 pos, mu_Color color);
void r_draw_icon(int id, mu_Rect rect, mu_Color color);
// 자동 배치가 실제 그림과 일치하도록 렌더러가 글자의 폭과 높이를 제공한다.
int r_get_text_width(const char *text, int len);
int r_get_text_height(void);
// 클리핑 변경, 화면 지우기, 화면 교체 전에는 먼저 모아 둔 도형을 그린다.
void r_set_clip_rect(mu_Rect rect);
void r_clear(mu_Color color);
void r_present(void);

#endif

