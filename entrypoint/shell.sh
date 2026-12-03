cd /gltron/ || exit 1

# clangd reads bld/compile_commands.json (named by the repo's .clangd).
# CMake records absolute paths, so a build dir configured outside this
# container (another mount path) gives clangd paths that do not exist here.
# Configure one for this mount when it is missing, was set up elsewhere, or
# has no database; configuring writes compile_commands.json without compiling.
build_source=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' \
    bld/CMakeCache.txt 2>/dev/null || true)
if [ "$build_source" != "/gltron" ] ||
    [ ! -f bld/compile_commands.json ]; then
    if [ -n "$build_source" ] && [ "$build_source" != "/gltron" ]; then
        echo "shell.sh: bld was configured for $build_source;" \
            "reconfiguring it for /gltron" >&2
        rm -rf bld
    fi
    cmake -S . -B bld -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_INSTALL_PREFIX=/gltron/bld/install -DCMAKE_EXPORT_COMPILE_COMMANDS=ON >/dev/null ||
        echo "shell.sh: configuring bld failed; clangd has no compile database" >&2
fi
exec bash "$@"
