find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Static, like ClimateSensorLib: linked into the single executable.
qt_add_library(WeatherLib STATIC
    src/WeatherController.h
    src/WeatherController.cpp
)

# PUBLIC so that anything linking this library can #include "WeatherController.h"
# without adding the path itself.
target_include_directories(WeatherLib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# PUBLIC because the header uses both: QObject (Core) and the
# QNetworkAccessManager member (Network).
target_link_libraries(WeatherLib PUBLIC
    Qt6::Core
    Qt6::Network
)

target_compile_options(WeatherLib PRIVATE -Wall -Wextra)
