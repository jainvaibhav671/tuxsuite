cmake_minimum_required(VERSION 3.16)
project(TuxSuite VERSION 0.1.0 LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(Tesseract REQUIRED)
find_package(SQLite3 REQUIRED)

find_path(X11_INCLUDE_DIR NAMES X11/Xlib.h)
find_library(X11_LIBRARY NAMES X11)

find_path(LEPTONICA_INCLUDE_DIR NAMES leptonica/allheaders.h)
find_library(LEPTONICA_LIBRARY NAMES leptonica)

add_library(powerdb src/common/clipboarddb.cpp)
target_include_directories(powerdb PUBLIC src/common)
target_link_libraries(powerdb PUBLIC SQLite::SQLite3 Qt6::Core)

add_library(screenshot src/common/screenshot.cpp)
target_include_directories(screenshot PUBLIC src/common)
target_link_libraries(screenshot PUBLIC Qt6::Core Qt6::DBus Qt6::Gui)
set_target_properties(screenshot PROPERTIES AUTOMOC ON)

add_executable(power
    src/main.cpp
    src/daemon/daemon.cpp
    src/tray/tray.cpp
    src/ocr/ocr.cpp
    src/picker/picker.cpp
    src/cursorfinder/cursorfinder.cpp
)
target_link_libraries(power PRIVATE
    powerdb
    screenshot
    Tesseract::Tesseract
    Qt6::Widgets
    Qt6::DBus
)
if(LEPTONICA_INCLUDE_DIR)
    target_include_directories(power PRIVATE ${LEPTONICA_INCLUDE_DIR})
endif()
if(LEPTONICA_LIBRARY)
    target_link_libraries(power PRIVATE ${LEPTONICA_LIBRARY})
endif()
if(X11_LIBRARY)
    target_link_libraries(power PRIVATE ${X11_LIBRARY})
endif()
target_link_libraries(power PRIVATE dl)

install(TARGETS power DESTINATION bin)
install(FILES systemd/power-daemon.service systemd/power-tray.service DESTINATION lib/systemd/user)
