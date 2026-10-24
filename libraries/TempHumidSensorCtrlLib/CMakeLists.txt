find_package(Qt6 6.8 REQUIRED COMPONENTS Core)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Static: the library is linked into a single executable, so a shared object
# would only add a runtime dependency to deploy on the Pi.
qt_add_library(TempHumidSensorCtrlLib STATIC
    src/TempController.h
    src/TempController.cpp
)

# PUBLIC so that anything linking this library can #include "TempController.h"
# without adding the path itself.
target_include_directories(TempHumidSensorCtrlLib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# PUBLIC because CTempController derives from QObject in its header, so every
# consumer needs QtCore's headers and library too.
target_link_libraries(TempHumidSensorCtrlLib PUBLIC
    Qt6::Core
)

target_compile_options(TempHumidSensorCtrlLib PRIVATE -Wall -Wextra)