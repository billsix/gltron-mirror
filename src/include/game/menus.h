#ifndef MENUS_H
#define MENUS_H

#include <stddef.h>

/* The menus of the GUI (src/game/menus.c): a tree of submenus and items.
   gui.c draws the current submenu and sends it the keys. */

/* the warning menu, with no background, replaces the main menu when the
   display has no destination alpha (video.c) */
void menu_UseWarningMenu(void);
bool menu_HidesBackground(void);

/* the current submenu */
bool menu_AtRoot(void);
int menu_ItemCount(void);
int menu_ActiveItem(void); /* 0 is the first item */
const char* menu_ItemCaption(int item);
/* the item's value as shown ("" for a submenu or an action) */
void menu_ItemValue(int item, char* buffer, size_t size);

/* the keys */
void menu_Action(void);
void menu_Previous(void);
void menu_Next(void);
void menu_Left(void);
void menu_Right(void);
void menu_GotoParent(void);
/* binds the key the configure prompt received to the action whose
   item started it */
void menu_SetConfiguredKey(int key);

/* the lists the Video menu cycles through, set up from the settings */
void setupArtpacks(void);
void setupLevels(void);

#endif
