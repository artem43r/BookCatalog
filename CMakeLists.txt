cmake_minimum_required(VERSION 3.21)
project(BookCatalog VERSION 1.0 LANGUAGES CXX)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Concurrent Sql Network)
qt_standard_project_setup()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

qt_add_executable(BookCatalog WIN32
    src/main.cpp
    src/windows/mainwindow.cpp src/windows/mainwindow.h
    src/windows/catalogsync.cpp src/windows/catalogsync.h
    src/windows/catalogweather.cpp src/windows/catalogweather.h
    src/windows/cataloglog.cpp src/windows/cataloglog.h
    src/windows/catalogplatform.cpp src/windows/catalogplatform.h)
target_include_directories(BookCatalog PRIVATE src/windows)
target_compile_definitions(BookCatalog PRIVATE QT_MESSAGELOGCONTEXT)
target_link_libraries(BookCatalog PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Sql Qt6::Network)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    target_link_libraries(BookCatalog PRIVATE Qt6::DBus)
endif()

qt_add_resources(BookCatalog catalog PREFIX "/" BASE resources
    FILES resources/book.png resources/dark.qss)
install(TARGETS BookCatalog RUNTIME DESTINATION bin)
if(WIN32)
    qt_generate_deploy_app_script(TARGET BookCatalog OUTPUT_SCRIPT deploy_script)
    install(SCRIPT ${deploy_script})
endif()
