# Builds FFmpeg from source with a full GPL/nonfree codec set, since FFmpeg's own
# build system is autoconf/make and there is no reliable CMake port that supports
# the full `--enable-gpl --enable-nonfree` flag surface. See CLAUDE.md for the
# licensing rationale (this is why the whole project is GPLv3).

include(ExternalProject)

find_program(NASM_EXECUTABLE nasm)
if(NOT NASM_EXECUTABLE)
    message(FATAL_ERROR "nasm not found. Run: brew install nasm")
endif()

find_program(PKG_CONFIG_EXECUTABLE pkg-config)
if(NOT PKG_CONFIG_EXECUTABLE)
    message(FATAL_ERROR "pkg-config not found. Run: brew install pkg-config")
endif()

set(FFMPEG_INSTALL_DIR ${CMAKE_BINARY_DIR}/ffmpeg-install)

if(NOT CMAKE_OSX_ARCHITECTURES)
    set(FFMPEG_ARCH arm64)
else()
    list(GET CMAKE_OSX_ARCHITECTURES 0 FFMPEG_ARCH)
endif()

if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(FFMPEG_DEPLOYMENT_TARGET 13.0)
else()
    set(FFMPEG_DEPLOYMENT_TARGET ${CMAKE_OSX_DEPLOYMENT_TARGET})
endif()

# The include dir must exist at configure time or the later target_include_directories
# call on the INTERFACE target will error, even though the headers aren't installed
# until the ExternalProject actually builds.
file(MAKE_DIRECTORY ${FFMPEG_INSTALL_DIR}/include)

# CMAKE_BUILD_PARALLEL_LEVEL is only set if the caller explicitly passed --parallel N to
# `cmake --build` - left unset (the common case), `make -j${CMAKE_BUILD_PARALLEL_LEVEL}` below
# would silently become `make -j` with NO limit, which oversubscribes constrained machines
# (e.g. CI runners) badly enough to fail the build. Fall back to the actual detected core
# count so it's still parallel, just not unbounded.
if(CMAKE_BUILD_PARALLEL_LEVEL)
    set(FFMPEG_BUILD_PARALLEL_LEVEL ${CMAKE_BUILD_PARALLEL_LEVEL})
else()
    include(ProcessorCount)
    ProcessorCount(FFMPEG_BUILD_PARALLEL_LEVEL)
    if(FFMPEG_BUILD_PARALLEL_LEVEL EQUAL 0)
        set(FFMPEG_BUILD_PARALLEL_LEVEL 1)
    endif()
endif()

ExternalProject_Add(ffmpeg_build
    GIT_REPOSITORY    https://github.com/FFmpeg/FFmpeg.git
    GIT_TAG           n7.1
    GIT_SHALLOW       TRUE
    UPDATE_COMMAND    ""
    BUILD_IN_SOURCE   TRUE
    CONFIGURE_COMMAND
        <SOURCE_DIR>/configure
            --prefix=${FFMPEG_INSTALL_DIR}
            --enable-static
            --disable-shared
            --enable-gpl
            --enable-version3
            --enable-nonfree
            --disable-programs
            --disable-doc
            --disable-avdevice
            --enable-pic
            --arch=${FFMPEG_ARCH}
            --extra-cflags=-mmacosx-version-min=${FFMPEG_DEPLOYMENT_TARGET}
            --extra-ldflags=-mmacosx-version-min=${FFMPEG_DEPLOYMENT_TARGET}
    BUILD_COMMAND     make -j${FFMPEG_BUILD_PARALLEL_LEVEL}
    INSTALL_COMMAND   make install
    BUILD_BYPRODUCTS
        ${FFMPEG_INSTALL_DIR}/lib/libavformat.a
        ${FFMPEG_INSTALL_DIR}/lib/libavcodec.a
        ${FFMPEG_INSTALL_DIR}/lib/libavutil.a
        ${FFMPEG_INSTALL_DIR}/lib/libswscale.a
        ${FFMPEG_INSTALL_DIR}/lib/libswresample.a
    LOG_CONFIGURE     TRUE
    LOG_BUILD         TRUE
    LOG_INSTALL       TRUE
)

add_library(ffmpeg_libs INTERFACE)
add_dependencies(ffmpeg_libs ffmpeg_build)

target_include_directories(ffmpeg_libs INTERFACE ${FFMPEG_INSTALL_DIR}/include)
target_link_directories(ffmpeg_libs INTERFACE ${FFMPEG_INSTALL_DIR}/lib)

target_link_libraries(ffmpeg_libs INTERFACE
    avformat
    avcodec
    avutil
    swscale
    swresample
    "-framework VideoToolbox"
    "-framework AudioToolbox"
    "-framework CoreMedia"
    "-framework CoreVideo"
    "-framework Security"
    z
    bz2
    iconv
)
