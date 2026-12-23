#include "game/game.h"
#include "video/video.h"
#include "input/input.h"
#include "configuration/settings.h"

#include "base/nebu_math.h"
#include "video/nebu_renderer_gl.h"

/* globals */
Game* game = nullptr;
Game2* game2 = nullptr;
Visual* gScreen = nullptr;
video_level* gWorld = nullptr;
int gViewportType;
PlayerVisual* gPlayerVisuals = nullptr;
Input gInput;

SettingsCache gSettingsCache;

int viewport_content[4]; /* max. 4 individual viewports on the screen */

// nebu_Font *gameFtx = nullptr;
int gTokenGameFont = 0;
int gpTokenHUD[eHUDElementCount] = {};
int gTokenRecognizer = 0;
int gTokenRecognizerQuad = 0;
int gpTokenLightcycles[LC_LOD];

float rec_outline_color[] = {0.8f, 0.0, 0.0};
float rec_spec_color[] = {0.05f, 0.14f, 0.05f, 0.50f};

const char* const lc_lod_names[] = {"lightcycle-high.obj",
                                    "lightcycle-med.obj",
                                    "lightcycle-low.obj"};
static_assert(sizeof lc_lod_names / sizeof lc_lod_names[0] == LC_LOD,
              "one model file per lightcycle level of detail");

float camAngle = 0;
float cam_phi = 0;
float cam_chi = PI / 6.0f;
float cam_r_mouse = CAM_CIRCLE_DIST;
float cam_r_follow = CAM_FOLLOW_DIST;
float cam_r_circle = CAM_CIRCLE_DIST;

unsigned char* debugtex = nullptr;
int ogl_debugtex;
int colwidth;

int dirsX[] = {0, -1, 0, 1};
int dirsY[] = {-1, 0, 1, 0};
float camAngles[] = {PI / 2, 0, 3 * PI / 2, PI, 2 * PI};

/* int lasttime;
   double dt; */
/* milliseconds since last frame */

int isRenderingReflection = 0;

unsigned char debugcolors[6][4] = {{0, 0, 0, 0},
                                   {255, 0, 0, 255},
                                   {0, 255, 255, 255},
                                   {0, 255, 0, 255},
                                   {0, 0, 255, 255},
                                   {255, 255, 255, 255}};

int vps = 4;
int vp_max[] = {1, 2, 4, 1}; /* windows in this display setting */

/* currently, the screen is partitioned into 32 units horizontally,
   and 24 units vertically */

/* these arrays have four members, for the four different visuals:
   single, split, quad, unused */

/* the offset of the view, in virtual units */
float vp_x[4][4] = {{0}, {1, 1}, {1, 16, 1, 16}, {10}};
float vp_y[4][4] = {{0}, {0.5f, 12.5f}, {1, 1, 12.5f, 12.5f}, {4.5}};

/* the width/height of the view, in virtual units */
float vp_w[4][4] = {{32}, {30, 30}, {14, 14, 14, 14}, {20}};
float vp_h[4][4] = {{24}, {11.5f, 11.5f}, {10.5f, 10.5f, 10.5f, 10.5f}, {15}};

#ifdef DEPTH_SORT
int quadBufSize = 100;
Quad* quadBuf;
int* quadBufIndex;
#endif

TextureInfo textures[TEX_COUNT] = {
    {.count = 1,
     .name = "gltron_trail.png",
     .type = GL_RGBA,
     .wrap_s = GL_CLAMP_TO_EDGE,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_TRAIL,
     .anisotropy = 1},
    {.count = 1,
     .name = "gltron_traildecal.png",
     .type = GL_RGBA,
     .wrap_s = GL_REPEAT,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_DECAL,
     .anisotropy = 1},
    {.count = 1,
     .name = "skybox0.png",
     .type = GL_RGB,
     .wrap_s = GL_CLAMP_TO_EDGE,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_SKYBOX0,
     .anisotropy = 1},
    {.count = 1,
     .name = "skybox1.png",
     .type = GL_RGB,
     .wrap_s = GL_CLAMP_TO_EDGE,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_SKYBOX1,
     .anisotropy = 1},
    {.count = 1,
     .name = "skybox2.png",
     .type = GL_RGB,
     .wrap_s = GL_CLAMP_TO_EDGE,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_SKYBOX2,
     .anisotropy = 1},
    {.count = 1,
     .name = "skybox3.png",
     .type = GL_RGB,
     .wrap_s = GL_CLAMP_TO_EDGE,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_SKYBOX3,
     .anisotropy = 1},
    {.count = 1,
     .name = "skybox4.png",
     .type = GL_RGB,
     .wrap_s = GL_CLAMP_TO_EDGE,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_SKYBOX4,
     .anisotropy = 1},
    {.count = 1,
     .name = "skybox5.png",
     .type = GL_RGB,
     .wrap_s = GL_CLAMP_TO_EDGE,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_SKYBOX5,
     .anisotropy = 1},
    {.count = 1,
     .name = "gltron_impact.png",
     .type = GL_RGBA,
     .wrap_s = GL_REPEAT,
     .wrap_t = GL_CLAMP_TO_EDGE,
     .id = TEX_IMPACT,
     .anisotropy = 1},
};

float gShadowColor[] = {0, 0, 0, .8f};
float gCurrentShadowColor[] = {0, 0, 0, .8f};

#define LX 2.0f
#define LY 2.0f
float shadow_matrix[] =
    {LX * LY, 0, 0, 0, 0, LX * LY, 0, 0, -LY, -LX, 0, 0, 0, 0, 0, LX * LY};
#undef LX
#undef LY
