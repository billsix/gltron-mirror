add_library(nebu_filesystem STATIC
  filesystem.c file_io.c directory.c)
target_link_libraries(nebu_filesystem
  PUBLIC nebu_includes
  PRIVATE PkgConfig::SDL3 gltron_paths gltron_warnings)
