#include "video/video.h"
#include "game/game.h"
#include "game/resource.h"
#include "filesystem/path.h"
#include "configuration/settings.h"

#include "base/nebu_math.h"
#include "video/nebu_console.h"
#include "video/nebu_renderer_gl.h"

#include <assert.h>
#include <string.h>

#include "base/nebu_debug_memory.h"

void getPauseString(char* buf, size_t bufsize, float* color);
static void hud_Draw(double width,
                     double height,
                     int score,
                     const char* ai,
                     double speed_digital,
                     double speed_analog,
                     double booster,
                     int fps,
                     const char* pause_message,
                     const float* pause_color);

void hud_MaskSetup(int maskId, int maskIndex) {
  glEnable(GL_BLEND);
  glEnable(GL_ALPHA_TEST);
  glAlphaFunc(GL_GREATER, 0.1f);

  glEnable(GL_STENCIL_TEST);
  glStencilFunc(GL_ALWAYS, maskIndex, 255);
  glStencilOp(GL_KEEP, GL_REPLACE, GL_REPLACE);

  glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
  nebu_2d_Draw((nebu_2d*)resource_Get(gpTokenHUD[maskId], eRT_2d));
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

  glDisable(GL_ALPHA_TEST);
  glDisable(GL_BLEND);

  // draw gauge where stencil is set
  glStencilFunc(GL_EQUAL, maskIndex, 255);
  glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
}

void hud_MaskFinish(void) { glDisable(GL_STENCIL_TEST); }

int getFPS(void) {
#define FPS_HSIZE 20
  /* draws FPS in upper left corner of Display d */
  static int fps_h[FPS_HSIZE];
  static int pos = -FPS_HSIZE;
  [[maybe_unused]] static int fps_min = 0;
  static int fps_avg = 0;

  int dt = nebu_Time_GetTimeForLastFrame();
  if (dt <= 0) dt = 1;

  if (pos < 0) {
    fps_avg = 1000 / dt;
    fps_min = 1000 / dt;
    fps_h[pos + FPS_HSIZE] = 1000 / dt;
    pos++;
  } else {
    fps_h[pos] = 1000 / dt;
    pos = (pos + 1) % FPS_HSIZE;
    if (pos % 10 == 0) {
      int i;
      int sum = 0;
      int min = 1000;
      for (i = 0; i < FPS_HSIZE; i++) {
        sum += fps_h[i];
        if (fps_h[i] < min) min = fps_h[i];
      }
      fps_min = min;
      fps_avg = sum / FPS_HSIZE;
    }
  }
  return fps_avg;
}

void drawHUD(const Player* p, const PlayerVisual* pV) {
  char pause_message[128];
  float pause_color[3];

  /* The HUD is laid out for a 1024 x 768 screen. It is scaled by whichever
     of the viewport's width and height is relatively smaller, so it keeps
     its proportions and always fits; hud_Draw receives the viewport in
     those scaled units (1024 wide or 768 high, the other dimension larger)
     and anchors each element to an edge. */
  const float hud_scale =
      fminf(pV->display.vp_w / 1024.0f, pV->display.vp_h / 768.0f);
  const float hud_w = pV->display.vp_w / hud_scale;
  const float hud_h = pV->display.vp_h / hud_scale;

  getPauseString(pause_message, sizeof pause_message, pause_color);

  glDisable(GL_DEPTH_TEST);
  glDepthMask(GL_FALSE);
  rasonly(&pV->display);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glScalef(hud_scale, hud_scale, 1.0f);
  hud_Draw(
      hud_w,
      hud_h,
      gSettingsCache.show_scores ? p->data->score : -1,
      gSettingsCache.show_ai_status ? (p->ai->active ? "AI_COMPUTER" : "") : "",
      p->data->speed,
      p->data->speed / (2 * game2->rules.speed),
      p->data->energy / getSettingf("energy"),
      getFPS(),
      pause_message,
      pause_color);

  glDisable(GL_BLEND);
  glDepthMask(GL_TRUE);
  glEnable(GL_DEPTH_TEST);
}

void getPauseString(char* buf, size_t bufsize, float* color) {
  char pause[] = "Game is paused";
  char nowinner[] = "No one wins!";
  char starting[] = "Press a key to start";
  static float d = 0;
  static int lt = 0;
  int now;

  now = (int)nebu_Time_GetElapsed();
  d += (now - lt) / 500.0f;
  lt = now;
  /* printf("%.5f\n", delta); */

  if (d > 2 * PI) {
    d -= 2 * PI;
  }

  if ((game->pauseflag & PAUSE_GAME_FINISHED) && game->winner != -1) {
    if (game->winner >= -1) {
      const float* const player_color =
          gPlayerVisuals[game->winner].pColorAlpha;

      /*
         make the 'Player wins' message oscillate between
         white and the winning bike's color
       */
      color[0] =
          ((player_color[0] + ((sinf(d) + 1) / 2) * (1 - player_color[0])));
      color[1] =
          ((player_color[1] + ((sinf(d) + 1) / 2) * (1 - player_color[1])));
      color[2] =
          ((player_color[2] + ((sinf(d) + 1) / 2) * (1 - player_color[2])));

      snprintf(buf, bufsize, "Player %d wins!", game->winner + 1);
    } else {
      color[0] = 1.0f;
      color[1] = (sinf(d) + 1) / 2;
      color[2] = (sinf(d) + 1) / 2;
      snprintf(buf, bufsize, "%s", nowinner);
    }
  } else if (game->pauseflag & PAUSE_GAME_SUSPENDED) {
    color[0] = 1.0f;
    color[1] = (sinf(d) + 1) / 2;
    color[2] = (sinf(d) + 1) / 2;
    snprintf(buf, bufsize, "%s", pause);
  } else if (game->pauseflag & PAUSE_GAME_STARTING) {
    color[0] = 1.0f;
    color[1] = (sinf(d) + 1) / 2;
    color[2] = (sinf(d) + 1) / 2;
    snprintf(buf, bufsize, "%s", starting);
  } else {
    // game is running
    color[0] = 0;
    color[1] = 0;
    color[2] = 0;
    buf[0] = 0;
  }
}

/* new hud stuff starts here */

void drawCircle(float phiStart,
                float phiEnd,
                int nSegments,
                float r1,
                float r2,
                const float* c1,
                const float* c2,
                const float* c3,
                const float* c4);
void drawRect(float width, float height, const float* colors);

void rgb_interpolate(float* color, float t, const float* c1, const float* c2) {
  int i;
  // printf("%.2f\n", t);
  for (i = 0; i < 3; i++) {
    color[i] = c1[i] * (1 - t) + c2[i] * t;
  }
}

void drawCircle(float phiStart,
                float phiEnd,
                int nSegments,
                float r1,
                float r2,
                const float* c1,
                const float* c2,
                const float* c3,
                const float* c4) {
  float* pVertices;
  float* pColors;
  unsigned int* pIndices;

  int i;

  if (nSegments < 1) return;

  pVertices = (float*)malloc((size_t)((nSegments + 1) * 2 * 3) * sizeof(float));
  pColors = (float*)malloc((size_t)((nSegments + 1) * 2 * 3) * sizeof(float));

  for (i = 0; i < nSegments + 1; i++) {
    float t = i / (float)nSegments;
    float rad = (1 - t) * phiStart + t * phiEnd;
    pVertices[3 * (2 * i + 0) + 0] = cosf(rad) * r1;
    pVertices[3 * (2 * i + 0) + 1] = sinf(rad) * r1;
    pVertices[3 * (2 * i + 0) + 2] = 0;

    pVertices[3 * (2 * i + 1) + 0] = cosf(rad) * r2;
    pVertices[3 * (2 * i + 1) + 1] = sinf(rad) * r2;
    pVertices[3 * (2 * i + 1) + 2] = 0;

    rgb_interpolate(pColors + 3 * (2 * i + 0), t, c1, c2);
    rgb_interpolate(pColors + 3 * (2 * i + 1), t, c3, c4);
  }

  pIndices = (unsigned int*)malloc((size_t)((nSegments) * 2 * 3) *
                                   sizeof(unsigned int));

  for (i = 0; i < nSegments; i++) {
    pIndices[3 * (2 * i + 0) + 0] = (unsigned int)((i + 0) * 2 + 0);
    pIndices[3 * (2 * i + 0) + 1] = (unsigned int)((i + 0) * 2 + 1);
    pIndices[3 * (2 * i + 0) + 2] = (unsigned int)((i + 1) * 2 + 0);

    pIndices[3 * (2 * i + 1) + 0] = (unsigned int)((i + 1) * 2 + 0);
    pIndices[3 * (2 * i + 1) + 1] = (unsigned int)((i + 0) * 2 + 1);
    pIndices[3 * (2 * i + 1) + 2] = (unsigned int)((i + 1) * 2 + 1);
  }

  glVertexPointer(3, GL_FLOAT, 0, pVertices);
  glEnableClientState(GL_VERTEX_ARRAY);
  glColorPointer(3, GL_FLOAT, 0, pColors);
  glEnableClientState(GL_COLOR_ARRAY);

  glDrawElements(GL_TRIANGLES, 3 * 2 * nSegments, GL_UNSIGNED_INT, pIndices);

  glDisableClientState(GL_VERTEX_ARRAY);
  glDisableClientState(GL_COLOR_ARRAY);

  free(pVertices);
  free(pColors);
  free(pIndices);
}

void drawRect(float width, float height, const float* colors) {
  float vertices[12] = {0, 0, 0, 0, height, 0, width, height, 0, width, 0, 0};

  unsigned int indices[] = {0, 1, 2, 0, 2, 3};

  glVertexPointer(3, GL_FLOAT, 0, vertices);
  glEnableClientState(GL_VERTEX_ARRAY);
  glColorPointer(3, GL_FLOAT, 0, colors);
  glEnableClientState(GL_COLOR_ARRAY);

  glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, indices);

  glDisableClientState(GL_VERTEX_ARRAY);
  glDisableClientState(GL_COLOR_ARRAY);
}

/* The HUD layout. Numbers are pixel sizes on a 1024x768 screen, where HUD
   elements are rendered unscaled. On any other screen the HUD is scaled so
   that it fits (by the screen's height on a wide screen, by its width on a
   tall one), and the extra width or height goes between the elements: each
   element is anchored to the edge of the screen it sits on (ax: left,
   center or right; ay: bottom, middle or top), and x and y are its
   position on the 1024x768 screen. The parts drawn inside an element
   (hud_rect) are relative to it and carry no anchor. HUD elements can't be
   scaled in width/height (yet). */
typedef enum hud_anchor_x { HUD_LEFT, HUD_CENTER, HUD_RIGHT } hud_anchor_x;
typedef enum hud_anchor_y { HUD_BOTTOM, HUD_MIDDLE, HUD_TOP } hud_anchor_y;

typedef struct hud_element {
  double x, y, w, h;
  hud_anchor_x ax;
  hud_anchor_y ay;
} hud_element;

typedef struct hud_rect {
  double x, y, w, h;
} hud_rect;

typedef struct hud_color {
  double r, g, b;
} hud_color;

/* the speed dial graphic starts here */
static const hud_element hud_speed =
    {.x = 776, .y = 0, .w = 0, .h = 0, .ax = HUD_RIGHT, .ay = HUD_BOTTOM};
/* that's where the digital speed number gets written to */
static const hud_rect hud_speed_text = {.x = 150, .y = 60, .w = 44, .h = 28};
/* the wall_buster status */
static const hud_element hud_buster =
    {.x = 776, .y = 41, .w = 0, .h = 0, .ax = HUD_RIGHT, .ay = HUD_BOTTOM};
/* the 2D map frame */
static const hud_element hud_map_frame =
    {.x = 10, .y = 10, .w = 0, .h = 0, .ax = HUD_LEFT, .ay = HUD_BOTTOM};
/* the 2D map itself, relative to the frame */
static const hud_rect hud_map = {.x = 14.5, .y = 14, .w = 187, .h = 187};
/* the frame for the score */
static const hud_element hud_score_frame =
    {.x = 220, .y = 10, .w = 0, .h = 0, .ax = HUD_LEFT, .ay = HUD_BOTTOM};
/* the player's score number */
static const hud_rect hud_score = {.x = 10, .y = 4, .w = 30, .h = 24};
/* the 'AI' text when in splitscreen, using computer opponents */
static const hud_element hud_ai_status =
    {.x = 400, .y = 728, .w = 228, .h = 30, .ax = HUD_CENTER, .ay = HUD_TOP};
/* the console (with win & crash messages, etc.) */
static const hud_element hud_console =
    {.x = 10, .y = 645, .w = 0, .h = 0, .ax = HUD_LEFT, .ay = HUD_TOP};
enum { HUD_CONSOLE_LINES = 4 };
/* the console text relative to the frame, line size & spacing */
static const hud_rect hud_console_text = {.x = 20, .y = 5, .w = 200, .h = 25};
static const double hud_console_text_space = 2;
/* the FPS frame */
static const hud_element hud_fps =
    {.x = 850, .y = 692, .w = 0, .h = 0, .ax = HUD_RIGHT, .ay = HUD_TOP};
/* the actual FPS number */
static const hud_rect hud_fps_text = {.x = 30, .y = 0, .w = 80, .h = 60};
/* the pause message */
static const hud_element hud_pause =
    {.x = 12, .y = 600, .w = 1000, .h = 40, .ax = HUD_CENTER, .ay = HUD_TOP};

/* the text colors of the speed, the score and the AI message; the FPS
   number is drawn in the color last set */
static const float hud_text_color[4] = {1, 1, 1, 1};

/* converts an angle from [0..360] clockwise from 'north' to radians
   counterclockwise from 'east' */
#define HUD_CLOCK360(angle) \
  (3.14159265358979323846 / 2 - (angle) * 2 * 3.14159265358979323846 / 360)

/* The analog speed dial is several arc segments, each with a color at its
   start and end (a gradient, e.g. fading from green to yellow) and the
   range of the speed (1 is the default speed) it shows. */
typedef struct hud_arc_end {
  double angle;
  hud_color color;
  double speed;
} hud_arc_end;

typedef struct hud_arc {
  hud_arc_end start, end;
} hud_arc;

static const struct {
  double center_x, center_y;
  double inner_radius;
  double radius;
} hud_speed_dial = {.center_x = 174,
                    .center_y = 75,
                    .inner_radius = 23,
                    .radius = 66};

static const hud_arc hud_speed_arcs[] = {
    /* green area */
    {.start = {.angle = HUD_CLOCK360(0),
               .color = {.r = 0, .g = .6, .b = 0},
               .speed = 0},
     .end = {.angle = HUD_CLOCK360(160),
             .color = {.r = 0, .g = 1, .b = 0},
             .speed = 0.5}},
    /* green to yellow fade */
    {.start = {.angle = HUD_CLOCK360(160),
               .color = {.r = 0, .g = 1, .b = 0},
               .speed = 0.5},
     .end = {.angle = HUD_CLOCK360(190),
             .color = {.r = 0, .g = 1, .b = 0},
             .speed = 0.7}},
    /* yellow area */
    {.start = {.angle = HUD_CLOCK360(190), .color = {.7, .7, 0}, .speed = 0.7},
     .end = {.angle = HUD_CLOCK360(270),
             .color = {.r = 1, .g = 1, .b = 0},
             .speed = 0.8}},
    /* yellow to red fade */
    {.start = {.angle = HUD_CLOCK360(270),
               .color = {.r = 1, .g = 1, .b = 0},
               .speed = 0.8},
     .end = {.angle = HUD_CLOCK360(313),
             .color = {.r = 1, .g = 1, .b = 0},
             .speed = 0.9}},
    /* red area */
    {.start = {.angle = HUD_CLOCK360(313), .color = {.6, .1, 0}, .speed = 0.9},
     .end = {.angle = HUD_CLOCK360(359),
             .color = {.r = 1, .g = .1, .b = 0},
             .speed = 1.0}},
};

/* The turbo booster bar: ranges of the charge (between 0 and 1), each
   with a color and a width (a fraction of the bar) at its start and end. */
typedef struct hud_bar_end {
  hud_color color;
  double charge;
  double width;
} hud_bar_end;

typedef struct hud_bar_range {
  hud_bar_end start, end;
} hud_bar_range;

static const struct {
  double top, left, right, bottom;
} hud_turbo = {.top = 5, .left = 5, .right = 130, .bottom = 45};

static const hud_bar_range hud_turbo_ranges[] = {
    /* red area */
    {.start = {.color = {.3, 0, 0}, .charge = 0.0, .width = 0.0},
     .end = {.color = {.3, 0, 0}, .charge = 0.3, .width = 0.3}},
    /* red fade */
    {.start = {.color = {.3, 0, .0}, .charge = 0.3, .width = 0.3},
     .end = {.color = {.r = 1, .g = 0, .b = .0}, .charge = 1, .width = 1}},
};

static double hud_AnchorX(const hud_element* element, double width) {
  switch (element->ax) {
    case HUD_RIGHT:
      return element->x + width - 1024;
    case HUD_CENTER:
      return element->x + (width - 1024) / 2;
    case HUD_LEFT:
      return element->x;
    default:
      assert(0);
      return element->x;
  }
}

static double hud_AnchorY(const hud_element* element, double height) {
  switch (element->ay) {
    case HUD_TOP:
      return element->y + height - 768;
    case HUD_MIDDLE:
      return element->y + (height - 768) / 2;
    case HUD_BOTTOM:
      return element->y;
    default:
      assert(0);
      return element->y;
  }
}

static void hud_Translate(double x, double y) {
  glTranslatef((float)x, (float)y, 0);
}

static void hud_TranslateTo(const hud_element* element,
                            double width,
                            double height) {
  hud_Translate(hud_AnchorX(element, width), hud_AnchorY(element, height));
}

static void hud_DrawSurface(int surface) {
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  nebu_2d_Draw((nebu_2d*)resource_Get(gpTokenHUD[surface], eRT_2d));
  glDisable(GL_BLEND);
}

static void hud_Text(const char* text, double width, double height, int flags) {
  box2 box;
  box.vMin.X = 0;
  box.vMin.Y = 0;
  box.vMax.X = (float)width;
  box.vMax.Y = (float)height;
  nebu_Font_RenderToBox((nebu_Font*)resource_Get(gTokenGameFont, eRT_Font),
                        text,
                        (int)strlen(text),
                        &box,
                        flags);
}

static void hud_ColorInterpolate(float* color,
                                 double t,
                                 const hud_color* c1,
                                 const hud_color* c2) {
  color[0] = (float)((1 - t) * c1->r + t * c2->r);
  color[1] = (float)((1 - t) * c1->g + t * c2->g);
  color[2] = (float)((1 - t) * c1->b + t * c2->b);
}

static void hud_ColorOf(float* color, const hud_color* c) {
  color[0] = (float)c->r;
  color[1] = (float)c->g;
  color[2] = (float)c->b;
}

static void hud_DrawCircleSegment(double start_angle,
                                  const float* start_color,
                                  double end_angle,
                                  const float* end_color) {
  glPushMatrix();
  hud_Translate(hud_speed_dial.center_x, hud_speed_dial.center_y);
  drawCircle((float)start_angle,
             (float)end_angle,
             20,
             (float)hud_speed_dial.inner_radius,
             (float)hud_speed_dial.radius,
             start_color,
             end_color,
             start_color,
             end_color);
  glPopMatrix();
}

/* speed: between 0 and 1 */
static void hud_DrawSpeedAnalog(double speed) {
  for (size_t i = 0; i < sizeof hud_speed_arcs / sizeof hud_speed_arcs[0];
       i++) {
    const hud_arc* const arc = &hud_speed_arcs[i];
    float start_color[3], end_color[3];
    if (speed <= arc->start.speed) continue;
    hud_ColorOf(start_color, &arc->start.color);
    if (speed > arc->end.speed) {
      hud_ColorOf(end_color, &arc->end.color);
      hud_DrawCircleSegment(arc->start.angle,
                            start_color,
                            arc->end.angle,
                            end_color);
    } else {
      const double t =
          (speed - arc->start.speed) / (arc->end.speed - arc->start.speed);
      hud_ColorInterpolate(end_color, t, &arc->start.color, &arc->end.color);
      hud_DrawCircleSegment(arc->start.angle,
                            start_color,
                            (1 - t) * arc->start.angle + t * arc->end.angle,
                            end_color);
    }
  }
}

static void hud_DrawBarRectangle(double start_width,
                                 const float* start_color,
                                 double end_width,
                                 const float* end_color) {
  float colors[12];
  // convert the range to pixels
  const double left =
      hud_turbo.right + end_width * (hud_turbo.left - hud_turbo.right);
  const double right =
      hud_turbo.right + start_width * (hud_turbo.left - hud_turbo.right);

  memcpy(colors + 0, end_color, 3 * sizeof(float));
  memcpy(colors + 3, end_color, 3 * sizeof(float));
  memcpy(colors + 6, start_color, 3 * sizeof(float));
  memcpy(colors + 9, start_color, 3 * sizeof(float));

  glPushMatrix();
  hud_Translate(left, hud_turbo.top);
  drawRect((float)(right - left),
           (float)(hud_turbo.bottom - hud_turbo.top),
           colors);
  glPopMatrix();
}

/* charge: between 0 and 1 */
static void hud_DrawBar(double charge) {
  for (size_t i = 0; i < sizeof hud_turbo_ranges / sizeof hud_turbo_ranges[0];
       i++) {
    const hud_bar_range* const range = &hud_turbo_ranges[i];
    float start_color[3], end_color[3];
    if (charge <= range->start.charge) continue;
    hud_ColorOf(start_color, &range->start.color);
    if (charge > range->end.charge) {
      hud_ColorOf(end_color, &range->end.color);
      hud_DrawBarRectangle(range->start.width,
                           start_color,
                           range->end.width,
                           end_color);
    } else {
      const double t = (charge - range->start.charge) /
                       (range->end.charge - range->start.charge);
      hud_ColorInterpolate(end_color,
                           t,
                           &range->start.color,
                           &range->end.color);
      hud_DrawBarRectangle(range->start.width,
                           start_color,
                           (1 - t) * range->start.width + t * range->end.width,
                           end_color);
    }
  }
}

/* speed: the absolute speed */
static void hud_DrawSpeedDigital(double speed) {
  glPushMatrix();
  hud_Translate(hud_speed_text.x, hud_speed_text.y);
  if (speed > 0) {
    char text[32];
    glColor4fv(hud_text_color);
    snprintf(text, sizeof text, "%.0f", speed * 10);
    hud_Text(text,
             hud_speed_text.w,
             hud_speed_text.h,
             eFontFormatScaleFitHorizontally | eFontFormatScaleFitVertically);
  }
  glPopMatrix();
}

static bool hud_SettingIs(const char* name, float value) {
  return getSettingf(name) == value;
}

/* Draws the HUD of one viewport, width x height in HUD units (see
   drawHUD): the speed dial with the turbo bar, the wall buster, the 2D
   map, the score (score), the AI status (ai), the console, the frame rate
   (fps) and the pause message, each as its setting says. speed_analog is
   1 at the default speed, booster between 0 and 1. */
static void hud_Draw(double width,
                     double height,
                     int score,
                     const char* ai,
                     double speed_digital,
                     double speed_analog,
                     double booster,
                     int fps,
                     const char* pause_message,
                     const float* pause_color) {
  char text[32];

  /* the speedometer, with the turbo bar */
  if (hud_SettingIs("show_speed", 1)) {
    glPushMatrix();
    hud_TranslateTo(&hud_speed, width, height);
    hud_DrawSurface(eHUDSpeed);
    hud_DrawSpeedDigital(speed_digital);
    hud_MaskSetup(eHUDMaskSpeed, 17);
    hud_DrawSpeedAnalog(speed_analog);
    hud_MaskSetup(eHUDMaskTurbo, 18);
    hud_DrawBar(booster);
    hud_MaskFinish();
    glPopMatrix();
  }

  /* the wall buster */
  if (hud_SettingIs("show_wall_buster", 1) &&
      hud_SettingIs("wall_buster_on", 1)) {
    glPushMatrix();
    hud_TranslateTo(&hud_buster, width, height);
    hud_DrawSurface(eHUDBuster);
    hud_MaskSetup(eHUDMaskBuster, 19);
    hud_MaskFinish();
    glPopMatrix();
  }

  /* the 2D map */
  if (hud_SettingIs("show_2d", 1)) {
    const float map_scale = getSettingf("map_scale");
    nebu_Rect rect = {.width = (int)hud_map.w, .height = (int)hud_map.h};

    glPushMatrix();
    hud_TranslateTo(&hud_map_frame, width, height);
    glScalef(map_scale, map_scale, map_scale);
    hud_DrawSurface(eHUDMap);
    glPopMatrix();

    glPushMatrix();
    hud_TranslateTo(&hud_map_frame, width, height);
    glScalef(map_scale, map_scale, map_scale);
    hud_Translate(hud_map.x, hud_map.y);
    draw2D(&rect);
    glPopMatrix();
  }

  /* the score, moved right as far as the scaled map grows */
  if (hud_SettingIs("show_scores", 1)) {
    const double x_offset =
        (getSettingf("map_scale") - 1) * (hud_score_frame.x - hud_map_frame.x);

    glPushMatrix();
    hud_Translate(hud_AnchorX(&hud_score_frame, width) + x_offset,
                  hud_AnchorY(&hud_score_frame, height));
    hud_DrawSurface(eHUDScores);
    hud_Translate(hud_score.x + x_offset, hud_score.y);
    glColor4fv(hud_text_color);
    snprintf(text, sizeof text, "%d", score);
    hud_Text(text, hud_score.w, hud_score.h, eFontFormatScaleFitVertically);
    glPopMatrix();
  }

  /* the AI status */
  if (hud_SettingIs("show_ai_status", 1)) {
    glPushMatrix();
    hud_TranslateTo(&hud_ai_status, width, height);
    glColor4fv(hud_text_color);
    hud_Text(ai,
             hud_ai_status.w,
             hud_ai_status.h,
             eFontFormatScaleFitHorizontally | eFontFormatScaleFitVertically);
    glPopMatrix();
  }

  /* the console, its frame being hud-ai.png */
  if (hud_SettingIs("show_console", 1)) {
    glPushMatrix();
    hud_TranslateTo(&hud_console, width, height);
    hud_DrawSurface(eHUDAIStatus);
    hud_Translate(hud_console_text.x, hud_console_text.y);
    for (int i = 0; i < HUD_CONSOLE_LINES; i++) {
      hud_Text(console_GetLine(i),
               hud_console_text.w,
               hud_console_text.h,
               eFontFormatScaleFitVertically);
      hud_Translate(0, hud_console_text.h + hud_console_text_space);
    }
    glPopMatrix();
  }

  /* the frame rate */
  if (hud_SettingIs("show_fps", 1)) {
    glPushMatrix();
    hud_TranslateTo(&hud_fps, width, height);
    hud_DrawSurface(eHUDFPS);
    hud_Translate(hud_fps_text.x, hud_fps_text.y);
    snprintf(text, sizeof text, "%d", fps);
    hud_Text(text,
             hud_fps_text.w,
             hud_fps_text.h,
             eFontFormatScaleFitVertically);
    glPopMatrix();
  }

  /* the pause message, "" while the game runs */
  glPushMatrix();
  hud_TranslateTo(&hud_pause, width, height);
  glColor4f(pause_color[0], pause_color[1], pause_color[2], 1);
  hud_Text(pause_message,
           hud_pause.w,
           hud_pause.h,
           eFontFormatScaleFitVertically | eFontFormatAlignCenter);
  glPopMatrix();
}
