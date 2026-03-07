cmake_minimum_required(VERSION 3.16)

project(wiiu-launcher VERSION 1.0.0 LANGUAGES CXX)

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
    gamemanager.cpp
    cemubackend.cpp
)

set(HEADERS
    gamemanager.h
    cemubackend.h
)

# QML resources
qt_add_resources(QML_RESOURCES qml.qrc)

# Create executable
add_executable(wiiu-launcher
    ${SOURCES}
    ${HEADERS}
    ${QML_RESOURCES}
)

# Link Qt libraries
target_link_libraries(wiiu-launcher
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

# Install target
install(TARGETS wiiu-launcher
    RUNTIME DESTINATION /opt/cafeos/bin
)
