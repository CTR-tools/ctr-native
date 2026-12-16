cmake_minimum_required(VERSION 3.20)

# Run from the checkout root. Cached compiler probes contain absolute paths.
set(inputs "checkout=${CMAKE_SOURCE_DIR}\ncmake=${CMAKE_COMMAND}|${CMAKE_VERSION}\n")
foreach(name IN ITEMS ImageOS ImageVersion CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS
        CMAKE_GENERATOR CMAKE_TOOLCHAIN_FILE CMAKE_PREFIX_PATH CMAKE_LIBRARY_PATH
        CMAKE_INCLUDE_PATH PKG_CONFIG_PATH PKG_CONFIG_LIBDIR
        CMAKE_C_COMPILER_LAUNCHER CMAKE_CXX_COMPILER_LAUNCHER)
    string(APPEND inputs "${name}=$ENV{${name}}\n")
endforeach()

function(capture output)
    execute_process(COMMAND ${ARGN} COMMAND_ERROR_IS_FATAL ANY
        OUTPUT_VARIABLE value OUTPUT_STRIP_TRAILING_WHITESPACE)
    set(${output} "${value}" PARENT_SCOPE)
endfunction()

if(CMAKE_HOST_WIN32)
    set(platform windows)
    set(build_script build.bat)
    set(required i686-w64-mingw32-gcc c++ ninja git)
    set(optional pkg-config pkgconf)
    find_program(compiler i686-w64-mingw32-gcc REQUIRED)
    get_filename_component(msys_root "${compiler}/../../.." ABSOLUTE)
    capture(os cmd /c ver)
    capture(packages "${msys_root}/usr/bin/pacman.exe" -Q)
else()
    set(platform linux)
    set(build_script build.sh)
    set(required cc gcc ninja git pkg-config)
    set(optional c++ pkgconf)
    file(READ "/etc/os-release" os)
    capture(packages dpkg-query -W)
endif()
string(APPEND inputs "os=${os}\npackages=${packages}\n")

foreach(tool IN LISTS required optional)
    unset(path CACHE)
    find_program(path "${tool}")
    if(path)
        # Git Bash can expose extensionless scripts that native Windows cannot launch.
        file(SHA256 "${path}" hash)
        string(APPEND inputs "tool=${tool}|${path}|${hash}\n")
    elseif(tool IN_LIST required)
        message(FATAL_ERROR "Required tool not found: ${tool}")
    else()
        string(APPEND inputs "absent=${tool}\n")
    endif()
endforeach()

# SDL's sources affect its feature tests. Ordinary game changes only need a
# fresh build graph, which the build scripts regenerate even on cache hits.
capture(sdl git rev-parse HEAD:externals/SDL)
string(APPEND inputs "sdl=${sdl}\n")
capture(files git ls-files -- "*CMakeLists.txt" "*.cmake" "*.in" CMakePresets.json
    "${build_script}" .github/workflows/ci.yml .github/actions/cache-cmake/action.yml
    .github/actions/cache-compiler/action.yml)
string(REPLACE "\n" ";" files "${files}")
foreach(file IN LISTS files)
    file(SHA256 "${file}" hash)
    string(APPEND inputs "file=${file}|${hash}\n")
endforeach()

string(SHA256 digest "${inputs}")
set(key "cmake-config-${platform}-i686-v2-${digest}")
message(STATUS "CMake ${CMAKE_VERSION} configuration cache: ${key}")
if(DEFINED ENV{GITHUB_OUTPUT})
    file(APPEND "$ENV{GITHUB_OUTPUT}" "key=${key}\ncmake-version=${CMAKE_VERSION}\n")
endif()
