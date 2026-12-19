cmake_minimum_required(VERSION 3.16)
project(EquipmentManagement LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)

qt_add_executable(EquipmentManagement WIN32
    main.cpp
)

target_link_libraries(EquipmentManagement PRIVATE Qt6::Widgets Qt6::Sql)

