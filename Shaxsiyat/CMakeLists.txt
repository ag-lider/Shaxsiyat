cmake_minimum_required(VERSION 3.16)
project(Shaxsiyat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# This automatically finds where Qt is installed on your computer
find_package(Qt6 COMPONENTS Widgets REQUIRED)

add_executable(Shaxsiyat main.cpp)
target_link_libraries(Shaxsiyat PRIVATE Qt6::Widgets)
