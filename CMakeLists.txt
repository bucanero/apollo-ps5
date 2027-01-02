cmake_minimum_required(VERSION 3.18)
project(apollo-ps5 C CXX)

if(NOT PROSPERO)
  message(FATAL_ERROR "Use the LibreSCE SDK: prospero-cmake -S . -B build")
endif()

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(APOLLO_TITLE_ID   APOL50004)
set(APOLLO_CONTENT_ID IV0000-${APOLLO_TITLE_ID}_00-APOLLO0000000PS5)
set(APOLLO_VERSION    00.100.000)

option(DEBUGLOG "Show the FPS and skip the animations" OFF)

#
# Libraries of the SDK (LibreSCE packages-sdk)
#
find_package(SDL2 CONFIG REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDK_LIBS REQUIRED IMPORTED_TARGET libcurl sqlite3 libzip freetype2 zlib)
pkg_check_modules(EGL REQUIRED IMPORTED_TARGET egl)

#
# Other libraries, built from source. Only their files are used, not their build systems.
#
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

function(fetch name url commit)
  # there's no CMakeLists.txt in that folder, so nothing is added to the build
  FetchContent_Declare(${name} GIT_REPOSITORY ${url} GIT_TAG ${commit} SOURCE_SUBDIR _none)
  FetchContent_MakeAvailable(${name})
  set(${name}_SOURCE_DIR ${${name}_SOURCE_DIR} PARENT_SCOPE)
endfunction()

fetch(apollolib https://github.com/bucanero/apollo-lib.git   a4c7f273dced7d776f93fd96c8c07a22e22e8a07)
fetch(dbglogger https://github.com/bucanero/dbglogger.git    0b81271cd958c26e226c6e510bf1f9211ca527ab)
fetch(mxml      https://github.com/bucanero/mxml.git         f2d6c728b85333a9734bd7eebd4131c65ad11da2)
fetch(mini18n   https://github.com/bucanero/mini18n.git      0717bb70ad453f0678b80325077ebc764481b927)
fetch(unrar     https://github.com/bucanero/libunrar-ps3.git 43ded7b024b75ad08c5e3f56d41942fc950e0b95)
fetch(un7zip    https://github.com/bucanero/libun7zip.git    e2a195d2767d64c9c52ab0bd147ebb52124066ef)
fetch(s3mplay   https://github.com/bucanero/s3mplay.git      9f369b18af2cc1e8e143e9f48ab314be3e086f51)
fetch(mbedtls   https://github.com/Mbed-TLS/mbedtls.git      cf4667126010c665341f9e50ef691b7ef8294188) # 2.16.12

# Static library from the sources of another project. They know the PS4 but not
# the PS5, and both have the same POSIX functions.
function(add_dep name)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;INCLUDES;DEFINES;OPTIONS;LIBS")
  add_library(${name} STATIC ${ARG_SOURCES})
  target_include_directories(${name} BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/include/compat)
  target_include_directories(${name} PUBLIC ${ARG_INCLUDES})
  target_compile_definitions(${name} PRIVATE __PS4__ ${ARG_DEFINES})
  target_compile_options(${name} PRIVATE -w ${ARG_OPTIONS})
  target_link_libraries(${name} PUBLIC ${ARG_LIBS})
endfunction()

file(GLOB SRC_MBEDTLS   ${mbedtls_SOURCE_DIR}/library/*.c)
file(GLOB SRC_DBGLOGGER ${dbglogger_SOURCE_DIR}/source/*.c)
file(GLOB SRC_APOLLO    ${apollolib_SOURCE_DIR}/source/*.c)
file(GLOB SRC_MXML      ${mxml_SOURCE_DIR}/mxml-*.c)
file(GLOB SRC_MINI18N   ${mini18n_SOURCE_DIR}/src/*.c)
file(GLOB SRC_UN7ZIP    ${un7zip_SOURCE_DIR}/source/*.c)
file(GLOB SRC_S3M       ${s3mplay_SOURCE_DIR}/src/libs3m/*.c)
list(FILTER SRC_MINI18N EXCLUDE REGEX windows)

# as in its makefiles: the other files are included by these
set(SRC_UNRAR rar strlist strfn pathfn smallfn global file filefn filcreat
  archive arcread unicode system isnt crypt crc rawread encname resource
  match timefn rdwrfn consio options errhnd rarvm secpassword rijndael
  getbits sha1 sha256 blake2s hash extinfo extract volume list find unpack
  headers threadpool rs16 cmddata ui filestr scantree dll qopen)
list(TRANSFORM SRC_UNRAR PREPEND ${unrar_SOURCE_DIR}/source/)
list(TRANSFORM SRC_UNRAR APPEND .cpp)

add_dep(dep_mbedtls SOURCES ${SRC_MBEDTLS} INCLUDES ${mbedtls_SOURCE_DIR}/include)
add_dep(dep_dbglogger SOURCES ${SRC_DBGLOGGER} INCLUDES ${dbglogger_SOURCE_DIR}/include
  OPTIONS "SHELL:-include sys/socket.h")
add_dep(dep_apollo SOURCES ${SRC_APOLLO} DEFINES _USE_MBEDTLS LIBS dep_mbedtls dep_dbglogger)
target_include_directories(dep_apollo PRIVATE ${apollolib_SOURCE_DIR}/include)
add_dep(dep_mxml SOURCES ${SRC_MXML} INCLUDES ${mxml_SOURCE_DIR}/ps4 ${mxml_SOURCE_DIR} DEFINES MZ_PLATFORM=PS4)
add_dep(dep_mini18n SOURCES ${SRC_MINI18N} INCLUDES ${mini18n_SOURCE_DIR}/src DEFINES HAVE_WCSDUP)
add_dep(dep_unrar SOURCES ${SRC_UNRAR} INCLUDES ${unrar_SOURCE_DIR}/include
  DEFINES LITTLE_ENDIAN _FILE_OFFSET_BITS=64 _LARGEFILE_SOURCE RARDLL)
add_dep(dep_un7zip SOURCES ${SRC_UN7ZIP} INCLUDES ${un7zip_SOURCE_DIR}/include)
add_dep(dep_s3m SOURCES ${SRC_S3M} INCLUDES ${s3mplay_SOURCE_DIR}/src/libs3m)

#
# Apollo
#
file(GLOB SRC_APP CONFIGURE_DEPENDS source/*.c)
add_executable(apollo ${SRC_APP})

# apollo-lib's folder has headers with the same names as Apollo's (types.h), so
# only its public one is used
configure_file(${apollolib_SOURCE_DIR}/include/apollo.h ${CMAKE_BINARY_DIR}/include/apollo.h COPYONLY)
# named as their makefiles install them
configure_file(${unrar_SOURCE_DIR}/include/dll.hpp ${CMAKE_BINARY_DIR}/include/unrar.h COPYONLY)
configure_file(${un7zip_SOURCE_DIR}/include/7zExtractor.h ${CMAKE_BINARY_DIR}/include/un7zip.h COPYONLY)

target_include_directories(apollo BEFORE PRIVATE include ${CMAKE_BINARY_DIR}/include)
target_compile_definitions(apollo PRIVATE $<$<BOOL:${DEBUGLOG}>:APOLLO_ENABLE_LOGGING>)
target_compile_options(apollo PRIVATE -Wall)
set_target_properties(apollo PROPERTIES LINKER_LANGUAGE CXX) # for libunrar

target_link_libraries(apollo PRIVATE
  dep_apollo dep_dbglogger dep_mxml dep_mini18n dep_unrar dep_un7zip dep_s3m dep_mbedtls
  SDL2::SDL2main SDL2::SDL2 PkgConfig::SDK_LIBS PkgConfig::EGL
  SceAudioOut SceUserService ScePad SceSystemService SceCommonDialog SceImeDialog SceNetCtl)

# Logs the system libraries loaded before main(), see source/ps5_modules.c
foreach(func sceKernelLoadStartModule
    sceImeDialogInit sceImeDialogGetStatus sceImeDialogGetResult sceImeDialogTerm
    sceKeyboardInit sceKeyboardOpen sceKeyboardClose sceKeyboardReadState)
  target_link_options(apollo PRIVATE -Wl,--wrap=${func})
endforeach()

#
# Package, with Mesa's libraries (see its README in packages-sdk)
#
set(MODULES libEGL.so.1 libGL.so.1 libgallium-${EGL_VERSION}.so libvulkan.so.1)

# Empty libraries, with different parameters and signatures. They are only loaded when one of the
# above is refused, to find out what the PS5 accepts (see tools/sign.py)
foreach(id RANGE 5)
  add_library(probe_${id} SHARED tools/probe.c)
  set_target_properties(probe_${id} PROPERTIES PREFIX "")
  list(APPEND MODULES ${CMAKE_BINARY_DIR}/probe_${id}.so)
endforeach()

# prospero_add_pkg signs the app and its libraries with this
set(ELF2SELF ${CMAKE_SOURCE_DIR}/tools/sign.py)

prospero_add_pkg(apollo
  TITLE "Apollo Save Tool"
  TITLE_ID ${APOLLO_TITLE_ID}
  CONTENT_ID ${APOLLO_CONTENT_ID}
  VERSION ${APOLLO_VERSION}
  DOWNLOAD_DATA_SIZE 256
  ASSETS assets sce_sys
  MODULES ${MODULES})

# Sign again when the script changes
foreach(module ${MODULES})
  get_filename_component(name ${module} NAME)
  add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/apollo_app0/sce_module/${name}
    DEPENDS ${ELF2SELF} APPEND)
endforeach()
