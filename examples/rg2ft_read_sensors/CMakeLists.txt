cmake_minimum_required(VERSION 3.21)
project(rg2ft_read_sensors LANGUAGES CXX)

find_package(onrobot_tool_api 1.3 REQUIRED CONFIG)
add_executable(rg2ft_read_sensors main.cpp)
target_compile_features(rg2ft_read_sensors PRIVATE cxx_std_17)
target_link_libraries(rg2ft_read_sensors PRIVATE onrobot::tool_api)
