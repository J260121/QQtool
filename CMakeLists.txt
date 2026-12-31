cmake_minimum_required(VERSION 3.21)
project(QQShuoshuoManager VERSION 2.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Sql)
qt_add_executable(QQShuoshuoManager
    main.cpp MainWindow.h MainWindow.cpp
)
target_link_libraries(QQShuoshuoManager PRIVATE Qt6::Widgets Qt6::Sql)
