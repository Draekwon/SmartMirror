find_package(Qt6 6.8 REQUIRED COMPONENTS Quick)

# Lower-case on purpose: the QML module below writes its qmldir and type info
# into a build directory named after the URI. An executable called
# "MirrorUi" -- or a URI matching the executable's name -- would have to share
# that path with a directory.
qt_add_executable(smartmirror
    src/main.cpp
    src/GlobalFunctions.h
    src/GlobalFunctions.cpp
    src/MainController.h
    src/MainController.cpp
    # The app's own data structures: what CMainController writes, what the
    # consumers read (PLAN.md §4). 
    src/Types/MirrorTypes.h
    src/Types/MirrorState.h
    src/Types/MirrorState.cpp
    src/SettingsHandler.h
    src/SettingsHandler.cpp
    src/Types/MirrorTypes.cpp
    src/Types/SettingTypes.h
    src/Types/SettingTypes.cpp
)

# ---------------------------------------------------------------------------
# The QML UI is part of the executable, not a library (PLAN.md §4, "The UI
# inside the app"): the executable is the module's backing target, so there is
# no plugin to link or import.
#
#   src/UI/         CUiController, the UI's entry point
#   src/UI/models/  C++ adapters QML binds to
#   src/UI/qml/     QML and JS
#   src/UI/fonts/   Barlow, compiled in
#
# The files keep their src/UI/... path inside the resource system, which is
# why CUiController loads the root with loadFromModule("MirrorUi", "Main")
# instead of a qrc: URL, and why Theme.qml reaches the fonts as "../fonts/".
#
# Don't "import MirrorUi" in the QML files below. They already see the module
# through the qmldir generated for src/UI/qml/ (policy QTP0004), and with Qt
# 6.8.2 the explicit import on top fails at load: "MirrorUi" is ambiguous.
# ---------------------------------------------------------------------------

# Theme.qml is a QML singleton; this property is how qt_add_qml_module learns
# that, and it must be set before the module is defined.
set_source_files_properties(src/UI/qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(smartmirror
    URI MirrorUi
    VERSION 1.0
    # CMirrorAdapter's model properties are QAbstractItemModel*, a type the
    # QtQml.Models module declares. Without this, qmllint and the QML compiler
    # can't resolve it (it works at runtime either way).
    DEPENDENCIES
        QtQml.Models
    SOURCES
        src/UI/UiController.h
        src/UI/UiController.cpp
        # adapters: MirrorState -> what QML binds to
        src/UI/models/MirrorAdapter.h
        src/UI/models/MirrorAdapter.cpp
        src/UI/models/StopModel.h
        src/UI/models/StopModel.cpp
        src/UI/models/DepartureModel.h
        src/UI/models/DepartureModel.cpp
        src/UI/models/ForecastModel.h
        src/UI/models/ForecastModel.cpp
        src/UI/models/WarningsModel.h
        src/UI/models/WarningsModel.cpp
        src/UI/models/Reachability.h
        src/UI/models/Reachability.cpp
        src/UI/models/ViewHelpers.h
    QML_FILES
        src/UI/qml/Main.qml
        src/UI/qml/Theme.qml
        src/UI/qml/Format.js
        src/UI/qml/WeatherCodes.js
        # building blocks
        src/UI/qml/MirrorText.qml
        src/UI/qml/RollingText.qml
        src/UI/qml/LineIcon.qml
        src/UI/qml/WeatherIcon.qml
        src/UI/qml/LineBadge.qml
        src/UI/qml/ProductPictogram.qml
        src/UI/qml/StaleBadge.qml
        src/UI/qml/Zone.qml
        # the zones of PLAN.md §2, top to bottom
        src/UI/qml/StatusBar.qml
        src/UI/qml/ClockBlock.qml
        src/UI/qml/ClimateStrip.qml
        src/UI/qml/ForecastStrip.qml
        src/UI/qml/NextBestBar.qml
        src/UI/qml/DepartureBoard.qml
        src/UI/qml/StopCard.qml
        src/UI/qml/DepartureRow.qml
        src/UI/qml/WarningList.qml
    # Barlow is compiled in: Raspberry Pi OS Lite ships no fonts beyond what
    # apt installs, and the design depends on Barlow's 500 weight.
    RESOURCES
        src/UI/fonts/barlow-latin-500-normal.woff2
        src/UI/fonts/barlow-latin-600-normal.woff2
        src/UI/fonts/barlow-latin-700-normal.woff2
        src/UI/fonts/barlow-semi-condensed-latin-500-normal.woff2
        src/UI/fonts/OFL-Barlow.txt
)

# src/Types/ and src/UI/models/ so that includes work by bare file name.
# src/UI/models/ is also required by the code qt_add_qml_module generates: it
# includes the headers of QML_ELEMENT classes (CMirrorAdapter) by bare name.
target_include_directories(smartmirror PRIVATE
    src
    src/Types
    src/UI
    src/UI/models
)

# The app sees both sides (PLAN.md §4): the provider libraries it drives, and
# MirrorState, which it owns. The UI code compiled in here may only use
# MirrorState / MirrorTypes -- a convention, see src/UI/UiController.h.
target_link_libraries(smartmirror PRIVATE
    Qt6::Quick
    ClimateSensorLib
    WeatherLib
    TransitLib
)

target_compile_options(smartmirror PRIVATE -Wall -Wextra)

target_compile_definitions(smartmirror PRIVATE SMARTMIRROR_VERSION="${PROJECT_VERSION}")

# For pi-build.sh: "cmake --install <build> --prefix <folder>" puts the binary
# straight into <folder>, no bin/, so settings.json (created next to the
# executable) ends up at the top of the app's folder. QML, fonts and the
# provider libraries are compiled in, so there is nothing else to install.
install(TARGETS smartmirror RUNTIME DESTINATION .)
