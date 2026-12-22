#ifndef PATH_H
#define PATH_H

typedef enum ePathLocation {
  PATH_PREFERENCES = 0,
  PATH_SNAPSHOTS, /* demos, screenshots */
  PATH_DATA,
  PATH_MUSIC,
  PATH_ART
} ePathLocation;

const char* getDirectory(ePathLocation eLocation);
[[nodiscard]] char* getPath(ePathLocation eLocation, const char* filename);
[[nodiscard]] char* getPossiblePath(ePathLocation eLocation,
                                    const char* filename);
void initDirectories(void);

#endif
