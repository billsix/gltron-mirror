#include "filesystem/nebu_filesystem.h"
#include "base/nebu_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <SDL3/SDL.h>

#include "base/nebu_debug_memory.h"

typedef struct {
  const char* prefix;
  nebu_List* tail; /* the empty node that ends the list */
} DirectoryListing;

/* SDL_EnumerateDirectory callback: appends fname to the listing unless it is
   hidden (starts with '.') or does not start with the listing's prefix. */
static SDL_EnumerationResult SDLCALL appendEntry(void* userdata,
                                                 const char* dirname,
                                                 const char* fname) {
  DirectoryListing* const listing = (DirectoryListing*)userdata;
  if (fname[0] != '.' &&
      (listing->prefix == nullptr || strstr(fname, listing->prefix) == fname)) {
    const size_t size = strlen(fname) + 1;
    char* const name = malloc(size);
    memcpy(name, fname, size);
    listing->tail->data = name;
    listing->tail->next = (nebu_List*)malloc(sizeof(nebu_List));
    listing->tail = listing->tail->next;
    listing->tail->next = nullptr;
  }
  return SDL_ENUM_CONTINUE;
}

/* Lists the names in dirname that start with prefix (every name when prefix is
   nullptr), hidden ones skipped, in the order the system returns them. The
   list ends with an empty node; caller frees. A directory that cannot be read
   gives an empty list. */
[[nodiscard]] nebu_List* readDirectoryContents(const char* dirname,
                                               const char* prefix) {
  nebu_List* const l = (nebu_List*)malloc(sizeof(nebu_List));
  l->next = nullptr;
  DirectoryListing listing = {.prefix = prefix, .tail = l};
  if (!SDL_EnumerateDirectory(dirname, appendEntry, &listing)) {
    fprintf(stderr, "warning: cannot open directory '%s'\n", dirname);
  }
  return l;
}

/* Creates the directory, and any missing parents, unless it exists. */
void makeDirectory(const char* name) {
  if (!SDL_CreateDirectory(name)) {
    printf("cannot create dir '%s': %s\n", name, SDL_GetError());
  }
}

/* Changes the working directory to the one holding the executable, where a
   LOCAL_DATA build keeps its data; exits when that fails. */
void goto_installpath(const char* executable) {
  const char* const base = SDL_GetBasePath();
  if (base == nullptr || chdir(base) < 0) {
    fprintf(stderr, "Couldn't change to install directory\n");
    exit(1); /* OK: critical, installation corrupt */
  }
}
