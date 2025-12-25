cmake_minimum_required(VERSION 3.16)

project(FfmpegPlayer VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(FFMPEG_ROOT "${CMAKE_SOURCE_DIR}/thirdparty/ffmpeg/")
set(FFMPEG_INCLUDE_DIR "${FFMPEG_ROOT}/include/")
set(FFMPEG_LIB_DIR "${FFMPEG_ROOT}/lib/")

include_directories(${FFMPEG_INCLUDE_DIR})
link_directories(${FFMPEG_LIB_DIR})

set(SONIC_ROOT "${CMAKE_SOURCE_DIR}/thirdparty/sonic/")
set(SONIC_INCLUDE_DIR "${SONIC_ROOT}/include/")
set(SONIC_LIB_DIR "${SONIC_ROOT}/lib/")
include_directories(${SONIC_INCLUDE_DIR})
link_directories(${SONIC_LIB_DIR})

find_package(Qt6 REQUIRED COMPONENTS Quick Multimedia Svg)
qt_standard_project_setup(REQUIRES 6.8)


qt_add_resources(PROJECT_RESOURCES "resources.qrc")
qt_add_executable(appFfmpegPlayer
    main.cpp
    ${PROJECT_RESOURCES}
    ${SONIC_SOURCES}
)

qt_add_qml_module(appFfmpegPlayer
    URI FfmpegPlayer
    VERSION 1.0
    QML_FILES
        Main.qml
        SOURCES src/playercontroller.h src/playercontroller.cpp
        SOURCES src/core/playerengine.h src/core/playerengine.cpp
        SOURCES src/core/demuxer.h src/core/demuxer.cpp
        SOURCES src/core/videodecoder.h src/core/videodecoder.cpp
        SOURCES src/core/audiodecoder.h src/core/audiodecoder.cpp
        SOURCES src/core/videorenderer.h src/core/videorenderer.cpp
        SOURCES src/core/audiooutput.h src/core/audiooutput.cpp
        SOURCES src/core/synchronizer.h src/core/synchronizer.cpp
        SOURCES src/core/packetqueue.h src/core/packetqueue.cpp
        SOURCES src/core/mediainfo.h src/core/mediainfo.cpp
        SOURCES src/core/videoframe.h src/core/videoframe.cpp
        SOURCES src/core/audioframe.h src/core/audioframe.cpp
        SOURCES
        SOURCES src/core/audioconfig.h src/core/audioconfig.cpp
        SOURCES src/core/framequeue.h src/core/framequeue.cpp
        QML_FILES BasicButton.qml
        QML_FILES MessagePopup.qml

)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appFfmpegPlayer PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appFfmpegPlayer
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appFfmpegPlayer
    PRIVATE
    Qt6::Quick
    Qt6::Multimedia
    avcodec
    avformat
    avutil
    swscale
    swresample
    sonic
)

include(GNUInstallDirs)
install(TARGETS appFfmpegPlayer
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
