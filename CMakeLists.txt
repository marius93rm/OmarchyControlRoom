cmake_minimum_required(VERSION 3.21)
project(omarchy-control-room LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Sql Qml Quick QuickControls2 WebEngineQuick WebChannel Multimedia Test)

file(GLOB control_room_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM control_room_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(control_room_core STATIC ${control_room_sources})
target_include_directories(control_room_core PUBLIC src)
target_link_libraries(control_room_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Sql Qt6::Qml Qt6::Quick Qt6::QuickControls2
  Qt6::WebEngineQuick Qt6::WebChannel Qt6::Multimedia)
target_compile_options(control_room_core PUBLIC -Wall -Wextra)

add_executable(omarchy-control-room src/main.cpp src/resources.qrc)
target_link_libraries(omarchy-control-room PRIVATE control_room_core)

enable_testing()
add_executable(omarchy-control-room_tests tests/omarchy-control-room_tests.cpp src/resources.qrc)
target_link_libraries(omarchy-control-room_tests PRIVATE control_room_core Qt6::Test)
add_test(NAME omarchy-control-room_tests COMMAND omarchy-control-room_tests)
set_tests_properties(omarchy-control-room_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;OMARCHY_CONTROL_ROOM_DISABLE_NETWORK=1")

include(GNUInstallDirs)
install(TARGETS omarchy-control-room RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/omarchy-control-room.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/omarchy-control-room.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omarchy-control-room)
