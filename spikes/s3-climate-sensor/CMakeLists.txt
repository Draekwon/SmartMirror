cmake_minimum_required(VERSION 3.21)
project(s3-climate-sensor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick)

# Must come before add_subdirectory below: it switches on AUTOMOC, and the
# library needs that for CTempController's Q_OBJECT.
qt_standard_project_setup(REQUIRES 6.8)

# The library lives outside this source tree, so add_subdirectory needs an
# explicit binary dir -- CMake can only derive one for a path below
# CMAKE_CURRENT_SOURCE_DIR. Building it from source here, rather than against
# an installed copy, means an edit to the library is picked up on the next
# ./run.sh with nothing else to do.
add_subdirectory(../../libraries/TempHumidSensorCtrlLib
                 ${CMAKE_CURRENT_BINARY_DIR}/TempHumidSensorCtrlLib)

qt_add_executable(s3-climate-sensor
    main.cpp
    ClimateReadout.h
    ClimateReadout.cpp
)

# ClimateReadout's QML_ELEMENT is picked up from the executable's own sources,
# so the C++ type and Main.qml end up in the same SpikeClimate module.
qt_add_qml_module(s3-climate-sensor
    URI SpikeClimate
    VERSION 1.0
    QML_FILES Main.qml
)

target_link_libraries(s3-climate-sensor PRIVATE
    Qt6::Quick
    TempHumidSensorCtrlLib
)

target_compile_options(s3-climate-sensor PRIVATE -Wall -Wextra)
