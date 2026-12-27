cmake_minimum_required(VERSION 3.21)

project(SmartMirror VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# compile_commands.json for clangd / the VS Code C++ extension. Set once here
# so it covers every target below.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Each subdirectory adds its own components to this list via find_package,
# but Qt6 itself has to be found once here so qt_standard_project_setup()
# is available before any target is defined.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core)

# Turns on AUTOMOC/AUTOUIC/AUTORCC and GNUInstallDirs for every target below.
# AUTOMOC is what makes Q_OBJECT work without listing moc files by hand.
# REQUIRES 6.8 also switches on the QML policies up to 6.8, e.g. the
# /qt/qml/ resource prefix that loadFromModule() relies on.
qt_standard_project_setup(REQUIRES 6.8)

# Libraries first: the app links them, so their targets must exist when
# Application/CMakeLists.txt is processed.
add_subdirectory(libraries/ClimateSensorLib)
add_subdirectory(libraries/WeatherLib)
add_subdirectory(libraries/TransitLib)

add_subdirectory(Application)

# The spikes under spikes/ are standalone projects with their own project()
# call and are deliberately not added here.
