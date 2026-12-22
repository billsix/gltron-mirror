# CPack configuration. Linux uses the External generator to invoke
# appimagetool directly on the cpack-staged install tree.
#
# No patchelf-based bundler (linuxdeploy) is used: every library linuxdeploy
# bundled on Fedora crashed in dl_init, the same offset in each, which points
# at its rewriting of the ELF files (tasks/archive/2026/04/27/appimage-target.md).
# Instead the AppImage carries unmodified copies of the SDL3 libraries gltron
# links (SDL3, SDL3_image, SDL3_sound) in usr/lib, and packaging/AppRun puts
# that directory on LD_LIBRARY_PATH. Everything else (libc, OpenGL, GLEW,
# the image and sound decoders SDL3_image and SDL3_sound load) comes from the
# host, so the AppImage needs a host with a glibc at least as new as the build
# image's.

set(CPACK_PACKAGE_NAME "${PROJECT_NAME}"
    CACHE STRING "The resulting package name")

set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "3D lightcycle game (Tron-style), fixed-function OpenGL"
    CACHE STRING "Package description for the package metadata")

set(CPACK_PACKAGE_VENDOR "gltron")
set(CPACK_PACKAGE_CONTACT "billsix@gmail.com")
set(CPACK_VERBATIM_VARIABLES YES)

set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(CPACK_PACKAGE_VERSION
    "${CPACK_PACKAGE_VERSION_MAJOR}.${CPACK_PACKAGE_VERSION_MINOR}.${CPACK_PACKAGE_VERSION_PATCH}")

set(CPACK_OUTPUT_FILE_PREFIX "${PROJECT_BINARY_DIR}/_packages")

set(CPACK_EXTERNAL_ENABLE_STAGING YES)
set(CPACK_EXTERNAL_PACKAGE_SCRIPT "${PROJECT_BINARY_DIR}/appimage-generate.cmake")

# Generated at configure time; runs at `cpack -G External` time. Downloads
# appimagetool on demand (cached under the build dir), stages AppRun /
# desktop / icon at the AppDir root alongside cpack's installed tree, then
# invokes appimagetool to package the directory.
file(GENERATE
  OUTPUT "${PROJECT_BINARY_DIR}/appimage-generate.cmake"
  CONTENT [[
include(CMakePrintHelpers)
cmake_print_variables(CPACK_TEMPORARY_DIRECTORY)
cmake_print_variables(CPACK_PACKAGE_FILE_NAME)

find_program(APPIMAGETOOL_EXECUTABLE
  NAMES appimagetool appimagetool-x86_64.AppImage
  PATHS ${CPACK_PACKAGE_DIRECTORY}/appimagetool)

if(NOT APPIMAGETOOL_EXECUTABLE)
  message(STATUS "Downloading appimagetool")
  set(APPIMAGETOOL_EXECUTABLE ${CPACK_PACKAGE_DIRECTORY}/appimagetool/appimagetool)
  file(DOWNLOAD
      https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
      ${APPIMAGETOOL_EXECUTABLE}
      INACTIVITY_TIMEOUT 30
      LOG ${CPACK_PACKAGE_DIRECTORY}/appimagetool/download.log
      STATUS APPIMAGETOOL_DOWNLOAD)
  list(GET APPIMAGETOOL_DOWNLOAD 0 AI_STATUS_CODE)
  if(NOT AI_STATUS_CODE EQUAL 0)
    message(FATAL_ERROR "appimagetool download failed: ${APPIMAGETOOL_DOWNLOAD}")
  endif()
  execute_process(COMMAND chmod +x ${APPIMAGETOOL_EXECUTABLE} COMMAND_ECHO STDOUT)
endif()

set(APPDIR "${CPACK_TEMPORARY_DIRECTORY}")

# Copy the SDL3 libraries the staged binary links, unmodified, into usr/lib.
# The include pattern matches libSDL3.so.0, libSDL3_image.so.0 and
# libSDL3_sound.so.0 (any library whose name starts with "libSDL3"); the
# exclude pattern ".*" leaves every other library to the host.
file(GET_RUNTIME_DEPENDENCIES
  EXECUTABLES "${APPDIR}/usr/bin/gltron"
  RESOLVED_DEPENDENCIES_VAR SDL3_LIBRARIES
  UNRESOLVED_DEPENDENCIES_VAR UNRESOLVED_LIBRARIES
  PRE_INCLUDE_REGEXES "^libSDL3"
  PRE_EXCLUDE_REGEXES ".*")
if(UNRESOLVED_LIBRARIES)
  message(FATAL_ERROR "unresolved SDL3 libraries: ${UNRESOLVED_LIBRARIES}")
endif()
list(LENGTH SDL3_LIBRARIES SDL3_LIBRARY_COUNT)
if(NOT SDL3_LIBRARY_COUNT EQUAL 3)
  message(FATAL_ERROR "expected SDL3, SDL3_image and SDL3_sound; found: ${SDL3_LIBRARIES}")
endif()
file(MAKE_DIRECTORY "${APPDIR}/usr/lib")
foreach(LIBRARY IN LISTS SDL3_LIBRARIES)
  file(COPY "${LIBRARY}" DESTINATION "${APPDIR}/usr/lib" FOLLOW_SYMLINK_CHAIN)
endforeach()
cmake_print_variables(SDL3_LIBRARIES)

# AppRun at AppDir root.
file(COPY_FILE
  "$<TARGET_PROPERTY:gltron,APPIMAGE_APPRUN>"
  "${APPDIR}/AppRun")
execute_process(COMMAND chmod +x "${APPDIR}/AppRun")

# Desktop file at root and at the standard freedesktop location.
file(COPY_FILE
  "$<TARGET_PROPERTY:gltron,APPIMAGE_DESKTOP_FILE>"
  "${APPDIR}/gltron.desktop")
file(MAKE_DIRECTORY "${APPDIR}/usr/share/applications")
file(COPY_FILE
  "$<TARGET_PROPERTY:gltron,APPIMAGE_DESKTOP_FILE>"
  "${APPDIR}/usr/share/applications/gltron.desktop")

# Icon at root and under hicolor/256x256.
file(COPY_FILE
  "$<TARGET_PROPERTY:gltron,APPIMAGE_ICON_FILE>"
  "${APPDIR}/gltron.png")
file(MAKE_DIRECTORY "${APPDIR}/usr/share/icons/hicolor/256x256/apps")
file(COPY_FILE
  "$<TARGET_PROPERTY:gltron,APPIMAGE_ICON_FILE>"
  "${APPDIR}/usr/share/icons/hicolor/256x256/apps/gltron.png")

execute_process(
  COMMAND
    ${APPIMAGETOOL_EXECUTABLE}
    --appimage-extract-and-run
    --no-appstream
    "${APPDIR}"
    "${CPACK_PACKAGE_FILE_NAME}.appimage"
  RESULT_VARIABLE AI_RESULT)
if(NOT AI_RESULT EQUAL 0)
  message(FATAL_ERROR "appimagetool failed (exit ${AI_RESULT})")
endif()
]])

include(CPack)
