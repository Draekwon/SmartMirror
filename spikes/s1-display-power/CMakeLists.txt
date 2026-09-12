cmake_minimum_required(VERSION 3.21)
project(s1-display-power LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Gui)

qt_standard_project_setup(REQUIRES 6.5)

# ---------------------------------------------------------------------------
# Private Qt headers.
#
# The EGLFS blanking route needs <qpa/qplatformscreen.h>, which is a *private*
# header. Forum posts tell you to hand-add an include path like
# ${QT_INCLUDE}/QtGui/6.8.2/QtGui -- don't. Qt ships a proper CMake target for
# this, Qt6::GuiPrivate, which sets the include paths for you and therefore
# doesn't break when the Qt patch version changes.
#
# On Raspberry Pi OS this target comes from the qt6-base-private-dev package.
# ---------------------------------------------------------------------------
if(NOT TARGET Qt6::GuiPrivate)
    message(FATAL_ERROR
        "Qt6::GuiPrivate not found -- private Qt headers are missing.\n"
        "  Raspberry Pi OS / Debian:  sudo apt install qt6-base-private-dev\n"
        "  Qt online installer:       private headers are included already\n"
        "Configure with -DSPIKE_NO_QT_PRIVATE=ON to build without the EGLFS "
        "backend (the wlopm backend will still work).")
endif()

qt_add_executable(s1-display-power
    main.cpp
    DisplayPower.h
    DisplayPower.cpp
    Keyboard.h
    Keyboard.cpp
)

qt_add_qml_module(s1-display-power
    URI SpikeDisplayPower
    VERSION 1.0
    QML_FILES Main.qml
    SOURCES
        Diagnostics.h
        Diagnostics.cpp
)

target_link_libraries(s1-display-power PRIVATE
    Qt6::Quick
    Qt6::Gui
    Qt6::GuiPrivate
)
