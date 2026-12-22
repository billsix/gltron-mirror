#ifndef NEBU_FILE_SYSTEM_H
#define NEBU_FILE_SYSTEM_H

#include "base/nebu_util.h"
#include "filesystem/nebu_file_io.h"

typedef struct {
  int tag;
  int nDirs;
  const char** directories;
} nebu_FS_PathConfig;

void nebu_FS_ClearAllPaths(void);
void nebu_FS_SetupPath(int tag, int nDirs, const char** directories);
[[nodiscard]] char* nebu_FS_GetPath(int tag, const char* filename);
bool nebu_FS_Test(const char* path);

[[nodiscard]] extern nebu_List* readDirectoryContents(const char* dirname,
                                                      const char* prefix);

/* directory.c, over SDL3's filesystem calls */
extern void goto_installpath(const char* executable);

extern void makeDirectory(const char* name);

#endif
