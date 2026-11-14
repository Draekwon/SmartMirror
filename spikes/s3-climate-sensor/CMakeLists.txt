cmake_minimum_required(VERSION 3.21)
project(s3-climate-sensor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick)

# Must come before add_subdirectory below: it switches on AUTOMOC, and the
# library needs that for CClimateController's Q_OBJECT.
qt_standard_project_setup(REQUIRES 6.8)

# The library lives outside this source tree, so add_subdirectory needs an
# explicit binary dir -- CMake can only derive one for a path below
# CMAKE_CURRENT_SOURCE_DIR. Building it from source here, rather than against
# an installed copy, means an edit to the library is picked up on the next
# ./run.sh with nothing else to do.
add_subdirectory(../../libraries/ClimateSensorLib
                 ${CMAKE_CURRENT_BINARY_DIR}/ClimateSensorLib)

qt_add_executable(s3-climate-sensor
    main.cpp
    ClimateReadout.h
    ClimateReadout.cpp
)

# Theme.qml is a QML singleton; this property is how qt_add_qml_module learns
# that, and it must be set before the module is defined.
set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# ClimateReadout's QML_ELEMENT is picked up from the executable's own sources,
# so the C++ type and the QML files end up in the same SpikeClimate module.
# The fonts are compiled in as resources: the Pi has no Barlow installed.
qt_add_qml_module(s3-climate-sensor
    URI SpikeClimate
    VERSION 1.0
    QML_FILES
        Main.qml
        Theme.qml
        MirrorText.qml
        StatusPill.qml
        ThermometerIcon.qml
        DropletIcon.qml
        WarningIcon.qml
        HumidityGauge.qml
        Sparkline.qml
    RESOURCES
        fonts/barlow-latin-500-normal.woff2
        fonts/barlow-latin-600-normal.woff2
        fonts/OFL-Barlow.txt
)

target_link_libraries(s3-climate-sensor PRIVATE
    Qt6::Quick
    ClimateSensorLib
)

target_compile_options(s3-climate-sensor PRIVATE -Wall -Wextra)
