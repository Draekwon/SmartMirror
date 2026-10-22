cmake_minimum_required(VERSION 3.21)
project(SmartMirror LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


# Each subdirectory adds its own components to this list via find_package,
# but Qt6 itself has to be found once here so qt_standard_project_setup()
# is available before any target is defined.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core)

# Turns on AUTOMOC/AUTOUIC/AUTORCC and GNUInstallDirs for every target below.
# AUTOMOC is what makes Q_OBJECT work without listing moc files by hand.
qt_standard_project_setup(REQUIRES 6.8)

add_subdirectory(libraries/TempHumidSensorCtrlLib)

# The spikes under spikes/ are standalone projects with their own project()
# call and are deliberately not added here.
