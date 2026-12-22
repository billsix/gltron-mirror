#ifndef NEBU_CONSOLE_H
#define NEBU_CONSOLE_H

typedef enum { TO_CONSOLE = 0x01, TO_STDOUT = 0x02, TO_STDERR = 0x04 } outloc_e;

void consoleAddLine(const char* text);
void console_Clear(void);
/* the line offset lines before the newest one (0 is the newest), "" when
   there are not that many */
const char* console_GetLine(int offset);
void console_Seek(int range);
[[gnu::format(printf, 2, 3)]]
void displayMessage(outloc_e where, const char* fmt_str, ...);

#endif /* CONSOLE_H */
