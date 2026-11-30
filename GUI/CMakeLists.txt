cmake_minimum_required(VERSION 3.16)
project(NetworkGUI LANGUAGES CXX)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

add_executable(network_gui
    main.cpp
    ChannelInspector.cpp
    ../RoutePlanner.cpp
    ../MartinsSearch.cpp
    ../FileSplitter.cpp
)
set_target_properties(network_gui PROPERTIES CXX_EXTENSIONS OFF)
target_compile_features(network_gui PRIVATE cxx_std_20)
target_include_directories(network_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(network_gui PRIVATE Qt6::Widgets)
