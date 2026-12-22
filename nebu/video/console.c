#include "video/nebu_console.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define CONSOLE_WIDTH 60
#define BUFSIZE 100

/* The console is a ring buffer of the last CONSOLE_LINES messages; the HUD
   draws the newest few (console_GetLine). */
#define CONSOLE_LINES 10

static char console_lines[CONSOLE_LINES][BUFSIZE];
static bool console_line_set[CONSOLE_LINES];
static int console_cur = 0;  /* where the next line goes */
static int console_fill = 0; /* lines added since the last clear */

void consoleAddLine(const char* text) {
  if (strlen(text) > BUFSIZE - 20) return;

  snprintf(console_lines[console_cur], BUFSIZE, "%s", text);
  console_line_set[console_cur] = true;
  console_cur++;
  console_fill++;
  // wrap around the buffer to throw the oldest line away
  if (console_cur == CONSOLE_LINES) console_cur = 0;
}

void console_Clear(void) {
  console_cur = 0;
  console_fill = 0;
}

const char* console_GetLine(int offset) {
  if (offset > console_fill - 1) return "";
  int index = console_cur - 1 - offset;
  if (index < 0) index += CONSOLE_LINES;
  return console_line_set[index] ? console_lines[index] : "<invalid>";
}

void console_Seek(int range) {
  // TODO: implement scrolling through the console
}

/*
  displayMessage

  post a message to the console and/or stdout/stderr.

  NOTE: Don't put newlines at the end of the format string,
        the function will handle adding them when appropriate.
 */
void displayMessage(outloc_e where, const char* fmt_str, ...) {
  va_list ap;
  va_start(ap, fmt_str);

  /* Formatting consumes a va_list, so each destination formats from its own
     copy of the arguments. */
  if (where & TO_CONSOLE) {
    va_list console_ap;
    va_copy(console_ap, ap);
    char message[CONSOLE_WIDTH];
    vsnprintf(message, sizeof message, fmt_str, console_ap);
    va_end(console_ap);
    consoleAddLine(message);
  }

  if (where & TO_STDOUT) {
    va_list stdout_ap;
    va_copy(stdout_ap, ap);
    vfprintf(stdout, fmt_str, stdout_ap);
    va_end(stdout_ap);
    fputc('\n', stdout);
  }

  if (where & TO_STDERR) {
    va_list stderr_ap;
    va_copy(stderr_ap, ap);
    vfprintf(stderr, fmt_str, stderr_ap);
    va_end(stderr_ap);
    fputc('\n', stderr);
  }

  va_end(ap);
}
