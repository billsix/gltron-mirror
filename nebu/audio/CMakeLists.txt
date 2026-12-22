add_library(nebu_audio STATIC audio_system.c)
target_link_libraries(nebu_audio
  PUBLIC nebu_includes PkgConfig::SDL3
  PRIVATE gltron_warnings)
