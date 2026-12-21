add_library(nebu_includes INTERFACE)
target_include_directories(nebu_includes INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/include)
# Public nebu headers transitively pull in third-party headers
# (nebu/include/base/nebu_system.h → <SDL3/SDL.h>), so propagate those
# include paths to every nebu consumer.
target_link_libraries(nebu_includes INTERFACE PkgConfig::SDL3 handmademath)

add_subdirectory(base)
add_subdirectory(filesystem)
add_subdirectory(audio)
add_subdirectory(video)
add_subdirectory(input)
