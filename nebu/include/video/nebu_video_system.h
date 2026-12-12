#ifndef NEBU_VIDEO_SYSTEM_H
#define NEBU_VIDEO_SYSTEM_H

#include <SDL3/SDL.h>

#define SYSTEM_RGB 1
#define SYSTEM_DOUBLE 2
#define SYSTEM_DEPTH 4
#define SYSTEM_FULLSCREEN 8
#define SYSTEM_32_BIT 16
#define SYSTEM_STENCIL 32
#define SYSTEM_ALPHA 64
#define SYSTEM_RGBA (SYSTEM_RGB | SYSTEM_ALPHA)

extern void SystemReshapeFunc(void (*reshape)(int, int));
extern void SystemSetGamma(float r, float g, float b);

void nebu_Video_Init(void);  // test ok

void nebu_Video_SetWindowMode(int x, int y, int w, int h);  // test ok
void nebu_Video_SetDisplayMode(int flags);                  // test ok
void nebu_Video_GetDisplayDepth(int* r, int* g, int* b, int* a);
int nebu_Video_Create(const char* name);       // test ok
void nebu_Video_Destroy(int id);               // test ok
void nebu_Video_GetDimension(int* x, int* y);  // screen units
void nebu_Video_GetPixelDimension(int* w, int* h);

// Window events: the size changed, or fullscreen was entered or left. Calls
// the SystemReshapeFunc callback with the size in pixels.
void nebu_Video_Reshape(void);
int nebu_Video_IsFullscreen(void);
void nebu_Video_SetFullscreen(int fullscreen);
void nebu_Video_ToggleFullscreen(void);

void nebu_Video_WarpPointer(int x, int y);
void nebu_Video_CheckErrors(const char* where);

// Use these instead of SDL_GL_GetCurrentWindow / SDL_GL_GetCurrentContext.
SDL_Window* nebu_Video_GetWindow(void);
SDL_GLContext nebu_Video_GetContext(void);

#endif
