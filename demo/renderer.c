// 단색 사각형과 글자, 아이콘을 모두 텍스처가 입혀진 사각형으로 그린다.
// 클리핑 영역이나 텍스처가 바뀌기 전에 앞서 모은 도형을 먼저 그린다.

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_ttf.h>
#include <assert.h>
#include "renderer.h"
#include "atlas.inl"

#define BUFFER_SIZE 16384

// 사각형 하나는 꼭짓점 네 개다. 점마다 위치 두 값,
// 텍스처 좌표 두 값, RGBA 네 값을 저장한다.
// 삼각형 두 개를 그리기 위한 인덱스 여섯 개도 함께 보관한다.
static GLfloat   tex_buf[BUFFER_SIZE *  8];
static GLfloat  vert_buf[BUFFER_SIZE *  8];
static GLubyte color_buf[BUFFER_SIZE * 16];
static GLuint  index_buf[BUFFER_SIZE *  6];

static int width  = 800;
static int height = 600;
static int buf_idx;

static SDL_Window *window;
static SDL_GLContext gl_context;
static GLuint atlas_id;
static TTF_Font *font;

// 자주 그리는 문구는 흰색으로 한 번만 렌더링한다. 실제 색은 정점에서
// 곱하므로 같은 문구의 색이 바뀌어도 텍스처를 다시 만들 필요가 없다.
typedef struct {
  char *text;
  GLuint texture;
  int w, h;
} TextImage;

enum { TEXT_CACHE_SIZE = 128 };
static TextImage cache[TEXT_CACHE_SIZE];
static int next_image;

static void fail(const char *operation) {
  SDL_Log("%s: %s", operation, SDL_GetError());
  exit(EXIT_FAILURE);
}

// 작업 디렉터리를 바꿔 실행해도 실행 파일 옆의 동봉 글꼴을 찾는다.
static void open_font(void) {
  const char *file = "fonts/D2Coding.ttf";
  char *base = SDL_GetBasePath();
  if (!base) { fail("SDL_GetBasePath"); }
  size_t len = strlen(base) + strlen(file) + 1;
  char *path = SDL_malloc(len);
  if (!path) { fail("SDL_malloc"); }
  SDL_snprintf(path, len, "%s%s", base, file);
  if (TTF_Init() != 0) { fail("TTF_Init"); }
  font = TTF_OpenFont(path, 16);
  if (!font) { fail(path); }
  SDL_free(path);
  SDL_free(base);
}


// SDL 창과 OpenGL 상태를 초기화하고 아이콘과 도형용 텍스처를 준비한다.
void r_init(void) {
  // SDL 창에 OpenGL 렌더링 문맥을 연결한다.
  window = SDL_CreateWindow(
    "microui - 한글 입력 데모", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
    width, height, SDL_WINDOW_OPENGL);
  if (!window) { fail("SDL_CreateWindow"); }
  gl_context = SDL_GL_CreateContext(window);
  if (!gl_context) { fail("SDL_GL_CreateContext"); }
  open_font();

  // 알파 혼합과 사각형 클리핑을 켠다.
  // 겹치는 순서는 명령 제출 순서로 정하므로 깊이 검사는 끈다.
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_CULL_FACE);
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_SCISSOR_TEST);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glEnableClientState(GL_COLOR_ARRAY);

  // 아틀라스에는 불투명도만 저장한다.
  // 실제 색은 각 꼭짓점에서 주고 픽셀은 가장 가까운 값을 읽는다.
  glGenTextures(1, &atlas_id);
  glBindTexture(GL_TEXTURE_2D, atlas_id);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, ATLAS_WIDTH, ATLAS_HEIGHT, 0,
    GL_ALPHA, GL_UNSIGNED_BYTE, atlas_texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  assert(glGetError() == 0);
}

void r_shutdown(void) {
  for (int i = 0; i < TEXT_CACHE_SIZE; i++) {
    SDL_free(cache[i].text);
    glDeleteTextures(1, &cache[i].texture);
  }
  glDeleteTextures(1, &atlas_id);
  TTF_CloseFont(font);
  TTF_Quit();
  SDL_GL_DeleteContext(gl_context);
  SDL_DestroyWindow(window);
}

// 모아 둔 사각형들을 한 번의 그리기 호출로 제출한 뒤 버퍼를 처음부터 다시 쓴다.
static void flush(void) {
  if (buf_idx == 0) { return; }

  glViewport(0, 0, width, height);
  glMatrixMode(GL_PROJECTION);
  glPushMatrix();
  glLoadIdentity();
  // 화면 왼쪽 위가 원점이고 아래로 갈수록 y가 커지도록 직교 투영을 설정한다.
  glOrtho(0.0f, width, height, 0.0f, -1.0f, +1.0f);
  glMatrixMode(GL_MODELVIEW);
  glPushMatrix();
  glLoadIdentity();

  glTexCoordPointer(2, GL_FLOAT, 0, tex_buf);
  glVertexPointer(2, GL_FLOAT, 0, vert_buf);
  glColorPointer(4, GL_UNSIGNED_BYTE, 0, color_buf);
  glDrawElements(GL_TRIANGLES, buf_idx * 6, GL_UNSIGNED_INT, index_buf);

  // 그리기 전의 행렬을 복원해 다음 작업에 이번 좌표 변환이 남지 않게 한다.
  glMatrixMode(GL_MODELVIEW);
  glPopMatrix();
  glMatrixMode(GL_PROJECTION);
  glPopMatrix();

  buf_idx = 0;
}


// 아틀라스에서 src 영역을 잘라 화면의 dst 영역에 표시할 사각형을 하나 추가한다.
static void push_quad(mu_Rect dst, mu_Rect src, mu_Color color) {
  if (buf_idx == BUFFER_SIZE) { flush(); }

  // buf_idx는 사각형 수다.
  // 각 배열이 한 도형에 쓰는 원소 수에 따라 시작 위치가 다르다.
  int texvert_idx = buf_idx *  8;
  int   color_idx = buf_idx * 16;
  int element_idx = buf_idx *  4;
  int   index_idx = buf_idx *  6;
  buf_idx++;

  // 아틀라스 안의 픽셀 좌표를 텍스처의 0~1 범위로 바꾼다.
  float x = src.x / (float) ATLAS_WIDTH;
  float y = src.y / (float) ATLAS_HEIGHT;
  float w = src.w / (float) ATLAS_WIDTH;
  float h = src.h / (float) ATLAS_HEIGHT;
  tex_buf[texvert_idx + 0] = x;
  tex_buf[texvert_idx + 1] = y;
  tex_buf[texvert_idx + 2] = x + w;
  tex_buf[texvert_idx + 3] = y;
  tex_buf[texvert_idx + 4] = x;
  tex_buf[texvert_idx + 5] = y + h;
  tex_buf[texvert_idx + 6] = x + w;
  tex_buf[texvert_idx + 7] = y + h;

  // 화면 좌표도 텍스처와 같은 순서로 왼쪽 위, 오른쪽 위,
  // 왼쪽 아래, 오른쪽 아래를 기록한다.
  vert_buf[texvert_idx + 0] = dst.x;
  vert_buf[texvert_idx + 1] = dst.y;
  vert_buf[texvert_idx + 2] = dst.x + dst.w;
  vert_buf[texvert_idx + 3] = dst.y;
  vert_buf[texvert_idx + 4] = dst.x;
  vert_buf[texvert_idx + 5] = dst.y + dst.h;
  vert_buf[texvert_idx + 6] = dst.x + dst.w;
  vert_buf[texvert_idx + 7] = dst.y + dst.h;

  // 네 꼭짓점에 같은 RGBA 값을 넣어 사각형 전체에 균일한 색을 입힌다.
  memcpy(color_buf + color_idx +  0, &color, 4);
  memcpy(color_buf + color_idx +  4, &color, 4);
  memcpy(color_buf + color_idx +  8, &color, 4);
  memcpy(color_buf + color_idx + 12, &color, 4);

  // 1번과 2번 꼭짓점을 두 삼각형이 공유한다. 꼭짓점 데이터는 네 개면 충분하다.
  index_buf[index_idx + 0] = element_idx + 0;
  index_buf[index_idx + 1] = element_idx + 1;
  index_buf[index_idx + 2] = element_idx + 2;
  index_buf[index_idx + 3] = element_idx + 2;
  index_buf[index_idx + 4] = element_idx + 3;
  index_buf[index_idx + 5] = element_idx + 1;
}


// 불투명한 흰색 영역을 늘려 칠하면 전달한 색의 단색 사각형이 된다.
void r_draw_rect(mu_Rect rect, mu_Color color) {
  push_quad(rect, atlas[ATLAS_WHITE], color);
}


// 문자열 전체를 SDL_ttf에 전달한다. 캐시가 차면 가장 먼저 넣은 칸의
// 텍스처를 재사용해 입력과 로그가 계속 바뀌어도 개수가 늘지 않게 한다.
static TextImage *text_image(const char *text) {
  for (int i = 0; i < TEXT_CACHE_SIZE; i++) {
    if (cache[i].text && !strcmp(cache[i].text, text)) { return &cache[i]; }
  }
  SDL_Color white = { 255, 255, 255, 255 };
  SDL_Surface *source = TTF_RenderUTF8_Blended(font, text, white);
  if (!source) { fail("TTF_RenderUTF8_Blended"); }
  SDL_Surface *rgba = SDL_ConvertSurfaceFormat(source, SDL_PIXELFORMAT_RGBA32, 0);
  SDL_FreeSurface(source);
  if (!rgba) { fail("SDL_ConvertSurfaceFormat"); }
  TextImage *img = &cache[next_image];
  next_image = (next_image + 1) % TEXT_CACHE_SIZE;
  SDL_free(img->text);
  img->text = SDL_strdup(text);
  if (!img->text) { fail("SDL_strdup"); }
  img->w = rgba->w;
  img->h = rgba->h;
  if (!img->texture) { glGenTextures(1, &img->texture); }
  glBindTexture(GL_TEXTURE_2D, img->texture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img->w, img->h, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, rgba->pixels);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  SDL_FreeSurface(rgba);
  return img;
}

void r_draw_text(const char *text, mu_Vec2 pos, mu_Color color) {
  if (!*text) { return; }
  flush();
  TextImage *img = text_image(text);
  glBindTexture(GL_TEXTURE_2D, img->texture);
  // push_quad는 아틀라스의 전체 크기를 텍스처 좌표 0~1로 변환한다.
  push_quad(mu_rect(pos.x, pos.y, img->w, img->h),
            mu_rect(0, 0, ATLAS_WIDTH, ATLAS_HEIGHT), color);
  flush();
  glBindTexture(GL_TEXTURE_2D, atlas_id);
}


// 아이콘은 원래 크기를 유지하고 남는 폭과 높이를 반씩 나누어 가운데 둔다.
void r_draw_icon(int id, mu_Rect rect, mu_Color color) {
  mu_Rect src = atlas[id];
  int x = rect.x + (rect.w - src.w) / 2;
  int y = rect.y + (rect.h - src.h) / 2;
  push_quad(mu_rect(x, y, src.w, src.h), src, color);
}


// len은 글자 수가 아닌 바이트 수다. 문단 중간을 잴 때만 널 문자를 붙여
// SDL_ttf가 지정한 범위 바깥의 글자까지 측정하지 않게 한다.
int r_get_text_width(const char *text, int len) {
  char local[256], *copy = NULL;
  int w, h;
  if (!len || !*text) { return 0; }
  if (len > 0) {
    copy = len < (int) sizeof(local) ? local : SDL_malloc((size_t) len + 1);
    if (!copy) { fail("SDL_malloc"); }
    memcpy(copy, text, len);
    copy[len] = '\0';
    text = copy;
  }
  if (TTF_SizeUTF8(font, text, &w, &h)) { fail("TTF_SizeUTF8"); }
  if (copy && copy != local) { SDL_free(copy); }
  return w;
}


// 데모에서 사용하는 한 줄의 고정 높이를 픽셀 단위로 반환한다.
int r_get_text_height(void) {
  return TTF_FontHeight(font);
}


// 앞선 도형은 기존 영역에서 먼저 그린다. glScissor는 왼쪽 아래가 원점이므로
// 사각형의 아래쪽 좌표를 창 높이에서 빼 y를 변환한다.
void r_set_clip_rect(mu_Rect rect) {
  flush();
  glScissor(rect.x, height - (rect.y + rect.h), rect.w, rect.h);
}


// 남은 명령을 처리하고 0~255의 색상 성분을 0~1로 변환해 화면을 지운다.
void r_clear(mu_Color clr) {
  flush();
  glClearColor(clr.r / 255., clr.g / 255., clr.b / 255., clr.a / 255.);
  glClear(GL_COLOR_BUFFER_BIT);
}


// 마지막 도형까지 그린 뒤 앞뒤 버퍼를 교환해 완성한 프레임을 보여 준다.
void r_present(void) {
  flush();
  SDL_GL_SwapWindow(window);
}
