cmake_minimum_required(VERSION 3.16)
project(Publisher LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Sql)
add_library(publisher_catalog STATIC catalog.cpp record.cpp)
add_executable(publisher-qt gui_main.cpp mainwindow.cpp auth.cpp pricing.cpp budget.cpp postgres_catalog.cpp)
target_link_libraries(publisher-qt PRIVATE publisher_catalog Qt6::Widgets Qt6::Network Qt6::Sql)

option(PUBLISHER_BUILD_LEGACY_CONSOLE "Build the legacy console target" OFF)
if(PUBLISHER_BUILD_LEGACY_CONSOLE)
    add_executable(publisher-console main.cpp menu.cpp)
    target_link_libraries(publisher-console PRIVATE publisher_catalog)
endif()

