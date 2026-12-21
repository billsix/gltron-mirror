/* xkey: press and release X keys by keysym name in the display named by
   $DISPLAY, through the XTEST extension, after moving the pointer to (x, y)
   so the window under it has the input focus (no window manager runs under
   Xvfb). Usage: xkey X Y KEYSYM... (e.g. xkey 400 300 Down Return Escape).
   Each key is held for 50 ms, with 400 ms between keys.
   `xkey shot FILE` writes the root window to FILE as a binary PPM (the
   image has no xwd).

   The image ships libXtst but not its header, so the one XTEST function
   used is declared here. Build:
     cc -o xkey xkey.c -lX11 /usr/lib64/libXtst.so.6 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

extern int XTestFakeKeyEvent(Display* display,
                             unsigned int keycode,
                             Bool is_press,
                             unsigned long delay);
extern int XTestFakeMotionEvent(Display* display,
                                int screen,
                                int x,
                                int y,
                                unsigned long delay);

static void sleep_ms(long ms) {
  const struct timespec t = {ms / 1000, (ms % 1000) * 1000000L};
  nanosleep(&t, nullptr);
}

static int shot(Display* display, const char* path) {
  const Window root = DefaultRootWindow(display);
  XWindowAttributes attributes;
  XGetWindowAttributes(display, root, &attributes);
  XImage* const image = XGetImage(display,
                                  root,
                                  0,
                                  0,
                                  (unsigned int)attributes.width,
                                  (unsigned int)attributes.height,
                                  AllPlanes,
                                  ZPixmap);
  FILE* const file = fopen(path, "wb");
  if (image == nullptr || file == nullptr) return 1;
  fprintf(file, "P6\n%d %d\n255\n", attributes.width, attributes.height);
  for (int y = 0; y < attributes.height; y++) {
    for (int x = 0; x < attributes.width; x++) {
      const unsigned long pixel = XGetPixel(image, x, y);
      fputc((int)((pixel & image->red_mask) >> 16), file);
      fputc((int)((pixel & image->green_mask) >> 8), file);
      fputc((int)(pixel & image->blue_mask), file);
    }
  }
  fclose(file);
  XDestroyImage(image);
  return 0;
}

int main(int argc, char* argv[]) {
  if (argc == 3 && argv[1][0] == 's' && argv[1][1] == 'h') {
    Display* const display = XOpenDisplay(nullptr);
    if (display == nullptr) return 1;
    const int result = shot(display, argv[2]);
    XCloseDisplay(display);
    return result;
  }
  if (argc < 3) {
    fprintf(stderr, "usage: xkey X Y KEYSYM...\n");
    return 2;
  }
  Display* const display = XOpenDisplay(nullptr);
  if (display == nullptr) {
    fprintf(stderr, "xkey: cannot open display\n");
    return 1;
  }
  XTestFakeMotionEvent(display, 0, atoi(argv[1]), atoi(argv[2]), 0);
  XFlush(display);
  sleep_ms(100);
  for (int i = 3; i < argc; i++) {
    const KeySym keysym = XStringToKeysym(argv[i]);
    if (keysym == NoSymbol) {
      fprintf(stderr, "xkey: unknown keysym '%s'\n", argv[i]);
      return 1;
    }
    const unsigned int keycode = XKeysymToKeycode(display, keysym);
    XTestFakeKeyEvent(display, keycode, True, 0);
    XFlush(display);
    sleep_ms(50);
    XTestFakeKeyEvent(display, keycode, False, 0);
    XFlush(display);
    sleep_ms(400);
  }
  XCloseDisplay(display);
  return 0;
}
