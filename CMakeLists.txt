cmake_minimum_required(VERSION 3.21)
project(cs361_flashcards)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_AUTOMOC ON)

# Qt Path (Important: Update this for your system)
set(CMAKE_PREFIX_PATH "/opt/homebrew/opt/qt")

find_package(Qt6 COMPONENTS
        Core
        Gui
        Widgets
        REQUIRED)

add_executable(cs361_flashcards
        main.cpp
        collection.cpp
        collection.h
        window.cpp
        window.h)

target_link_libraries(cs361_flashcards
        Qt::Core
        Qt::Gui
        Qt::Widgets)
