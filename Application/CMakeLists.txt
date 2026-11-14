find_package(Qt6 6.8 REQUIRED COMPONENTS Quick)

# Lower-case on purpose: the QML module below writes its qmldir and type info
# into a build directory named after the URI. An executable called
# "MirrorUi" -- or a URI matching the executable's name -- would have to share
# that path with a directory.
qt_add_executable(smartmirror
    src/main.cpp
    src/MainController.h
    src/MainController.cpp
)

# ---------------------------------------------------------------------------
# The QML UI is part of the executable, not a library (PLAN.md §4, "The UI
# inside the app"): the executable is the module's backing target, so there is
# no plugin to link or import.
#
# Everything under src/UI/ belongs to this module. The files keep their
# src/UI/ path inside the resource system, which is why UiController loads the
# root with loadFromModule("MirrorUi", "Main") instead of a qrc: URL.
# ---------------------------------------------------------------------------

# Theme.qml is a QML singleton; this property is how qt_add_qml_module learns
# that, and it must be set before the module is defined.
set_source_files_properties(src/UI/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(smartmirror
    URI MirrorUi
    VERSION 1.0
    SOURCES
        src/UI/UiController.h
        src/UI/UiController.cpp
    QML_FILES
        src/UI/Main.qml
        src/UI/PreviewData.qml
        src/UI/Theme.qml
        src/UI/Format.js
        src/UI/WeatherCodes.js
        # building blocks
        src/UI/MirrorText.qml
        src/UI/RollingText.qml
        src/UI/LineIcon.qml
        src/UI/WeatherIcon.qml
        src/UI/LineBadge.qml
        src/UI/ProductPictogram.qml
        src/UI/StaleBadge.qml
        src/UI/Zone.qml
        # the zones of PLAN.md §2, top to bottom
        src/UI/StatusBar.qml
        src/UI/ClockBlock.qml
        src/UI/ClimateStrip.qml
        src/UI/ForecastStrip.qml
        src/UI/NextBestBar.qml
        src/UI/DepartureBoard.qml
        src/UI/StopCard.qml
        src/UI/DepartureRow.qml
        src/UI/WarningList.qml
    # Barlow is compiled in: Raspberry Pi OS Lite ships no fonts beyond what
    # apt installs, and the design depends on Barlow's 500 weight.
    RESOURCES
        src/UI/fonts/barlow-latin-500-normal.woff2
        src/UI/fonts/barlow-latin-600-normal.woff2
        src/UI/fonts/barlow-latin-700-normal.woff2
        src/UI/fonts/barlow-semi-condensed-latin-500-normal.woff2
        src/UI/fonts/OFL-Barlow.txt
)

# src/ for main.cpp's includes. src/UI/ because the code qt_add_qml_module
# generates includes the headers of QML_ELEMENT classes by bare file name,
# and every adapter class added to src/UI/ later will be one.
target_include_directories(smartmirror PRIVATE
    src
    src/UI
)

target_link_libraries(smartmirror PRIVATE
    Qt6::Quick
    ClimateSensorLib
)

target_compile_options(smartmirror PRIVATE -Wall -Wextra)
