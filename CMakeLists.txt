# Builds the board on Windows, with Visual Studio 2022 (see README.md).  On
# Linux use the Makefile.
#
# It downloads the libraries the first time.

cmake_minimum_required(VERSION 3.24)

# Every part has to use the same C library: built in, so there's nothing to
# install first
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)       # the set()s below reach the libraries
get_property(MULTI GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT MULTI AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release..." FORCE)    # in the cache, so it reaches the libraries
endif()

project(OpenSoundBoard LANGUAGES C CXX)
if(NOT MSVC)
    message(FATAL_ERROR "This is for Visual Studio on Windows.  Elsewhere, see README.md.")
endif()

# ---- Libraries ----

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
set(BUILD_SHARED_LIBS OFF)
set(BUILD_TESTING OFF)

set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST OFF)
set(SDL2_DISABLE_SDL2MAIN ON)
FetchContent_Declare(SDL2
    URL https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
    URL_HASH SHA256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
    EXCLUDE_FROM_ALL)

set(FT_DISABLE_ZLIB ON)
set(FT_DISABLE_BZIP2 ON)
set(FT_DISABLE_PNG ON)
set(FT_DISABLE_HARFBUZZ ON)
set(FT_DISABLE_BROTLI ON)
FetchContent_Declare(freetype
    URL https://download.savannah.gnu.org/releases/freetype/freetype-2.14.3.tar.xz
        https://downloads.sourceforge.net/project/freetype/freetype2/2.14.3/freetype-2.14.3.tar.xz
    URL_HASH SHA256=36bc4f1cc413335368ee656c42afca65c5a3987e8768cc28cf11ba775e785a5f
    EXCLUDE_FROM_ALL)

FetchContent_Declare(glm
    URL https://github.com/g-truc/glm/releases/download/1.0.3/glm-1.0.3.zip
    URL_HASH SHA256=1c0a0fced9b0d87c7b7bc94e40be490cff6d4c83c25db8488d8f33754e7fdeb2
    EXCLUDE_FROM_ALL)

FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    EXCLUDE_FROM_ALL)

set(LIBSAMPLERATE_EXAMPLES OFF)
set(LIBSAMPLERATE_INSTALL OFF)
FetchContent_Declare(samplerate
    URL https://github.com/libsndfile/libsamplerate/releases/download/0.2.2/libsamplerate-0.2.2.tar.xz
    URL_HASH SHA256=3258da280511d24b49d6b08615bbe824d0cacc9842b0e4caf11c52cf2b043893
    EXCLUDE_FROM_ALL)

# Already built, because it needs six more libraries for mp3, ogg and flac.
# They're inside sndfile.dll, which goes next to the program.
FetchContent_Declare(sndfile
    URL https://github.com/libsndfile/libsndfile/releases/download/1.2.2/libsndfile-1.2.2-win64.zip
    URL_HASH SHA256=2173935c0c1ed13cf627951d34483f9d405ead2eb473190461c42ba220643a3f)

FetchContent_MakeAvailable(SDL2 freetype glm json samplerate sndfile)

# ---- The board ----

add_executable(OpenSoundBoard WIN32
    src/glad.c sb.cpp button.cpp opt_window.cpp opt_field.cpp layout.cpp themes.cpp triggers.cpp trigger_box.cpp
    text_box.cpp color_box.cpp panel.cpp viewport.cpp audio.cpp master_strip.cpp mouse_light.cpp settings.cpp
    settings_box.cpp background.cpp limiter.cpp mic_box.cpp voice.cpp voice_changer.cpp echo_reverb.cpp effects_box.cpp
    audio_windows.cpp file_dialog_windows.cpp packaging/windows/start.cpp packaging/windows/opensoundboard.manifest)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sound_file.cpp)
    target_sources(OpenSoundBoard PRIVATE sound_file.cpp)
endif()

target_compile_features(OpenSoundBoard PRIVATE cxx_std_20)
# 4244, 4267 and 4305 are about numbers losing digits, which g++ -Wall does not mention
target_compile_options(OpenSoundBoard PRIVATE /utf-8 /W3 /wd4244 /wd4267 /wd4305 /MP)
target_compile_definitions(OpenSoundBoard PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS
    SDL_MAIN_HANDLED)       # main() is the program's own: see packaging/windows/start.cpp
target_include_directories(OpenSoundBoard PRIVATE include include/learnopengl
    ${sdl2_BINARY_DIR}/include ${sndfile_SOURCE_DIR}/include)
target_link_libraries(OpenSoundBoard PRIVATE SDL2::SDL2-static freetype glm::glm nlohmann_json::nlohmann_json samplerate
    ${sndfile_SOURCE_DIR}/lib/sndfile.lib opengl32 avrt winmm ole32 shell32 uuid)
# A window and no console, but main() all the same
target_link_options(OpenSoundBoard PRIVATE /ENTRY:mainCRTStartup)

# The board finds these next to the program
foreach(FOLDER backgrounds fonts samples shaders themes)
    add_custom_command(TARGET OpenSoundBoard POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/${FOLDER} $<TARGET_FILE_DIR:OpenSoundBoard>/${FOLDER})
endforeach()
add_custom_command(TARGET OpenSoundBoard POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${sndfile_SOURCE_DIR}/bin/sndfile.dll $<TARGET_FILE_DIR:OpenSoundBoard>)
