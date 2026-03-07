cmake_minimum_required(VERSION 3.16)

project(cafeos-shell VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Find Qt6 packages
find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)

# Source files
set(SOURCES
    main.cpp
    shellcontroller.cpp
)

set(HEADERS
    shellcontroller.h
)

# QML resources
qt_add_resources(QML_RESOURCES qml.qrc)

# Create executable
add_executable(cafeos-shell
    ${SOURCES}
    ${HEADERS}
    ${QML_RESOURCES}
)

# Link Qt libraries
target_link_libraries(cafeos-shell
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

# Install target
install(TARGETS cafeos-shell
    RUNTIME DESTINATION /opt/cafeos
)
