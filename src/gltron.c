/*
  gltron
  Copyright (C) 1999 by Andreas Umbach <marvin@dataway.ch>
*/
#include "base/nebu_system.h"  // includes main
#include "base/switchCallbacks.h"
#include "game/init.h"
#include "scripting/scripting.h"
#include "filesystem/path.h"
#include "base/nebu_debug_memory.h"

#include <stdio.h>
#include <stdlib.h>

/* The main loop runs one callback set (the menu, the game, the pause
   screen, ...) until it exits with a return code, which picks the next
   set; eSRC_Quit ends the program. With GLTRON_TIMEDEMO set in the
   environment, the game runs the time demo instead and exits when it
   ends. */
int main(int argc, const char* argv[]) {
  nebu_debug_memory_CheckLeaksOnExit();
  initSubsystems(argc, argv);

  if (getenv("GLTRON_TIMEDEMO") != nullptr) {
    setCallback("timedemo");
    nebu_System_MainLoop();
    exit(0);
  }

  const char* callback = "gui";
  bool game_initialized = false;
  bool running = true;
  while (running) {
    setCallback(callback);
    const int status = nebu_System_MainLoop();
    switch (status) {
      case eSRC_Game_Launch:
        game_initialized = true;
        callback = "pause";
        break;
      case eSRC_Game_End:
      case eSRC_Game_Pause:
        callback = "pause";
        break;
      case eSRC_Game_Unpause:
        callback = "game";
        break;
      case eSRC_Credits:
        callback = "credits";
        break;
      case eSRC_Game_Escape:
      case eSRC_GUI_Prompt_Escape:
      case eSRC_Pause_Escape:
        callback = "gui";
        break;
      case eSRC_GUI_Escape:
        callback = game_initialized ? "pause" : "gui";
        break;
      case eSRC_GUI_Prompt:
        callback = "configure";
        break;
      case eSRC_Quit:
        printf("[gltron] clean exit\n");
        running = false;
        break;
      default:
        printf("[gltron] unhandled callback (%d)\n", status);
        running = false;
        break;
    }
  }

  exitSubsystems();
  return 0;
}
