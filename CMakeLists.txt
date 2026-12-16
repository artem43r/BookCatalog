cmake_minimum_required(VERSION 3.21)
project(BookCatalog VERSION 1.0 LANGUAGES CXX)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Concurrent Sql Network)
qt_standard_project_setup()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(catalog_sources
    src/windows/mainwindow.cpp src/windows/mainwindow.h
    src/windows/catalogsync.cpp src/windows/catalogsync.h
    src/windows/catalogbooklookup.cpp src/windows/catalogbooklookup.h
    src/windows/catalogbooklookupui.cpp src/windows/catalogbooklookupui.h
    src/windows/cataloglog.cpp src/windows/cataloglog.h
    src/windows/catalogplatform.cpp src/windows/catalogplatform.h)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Qt6 REQUIRED COMPONENTS DBus)
endif()

function(configure_catalog_target target)
    target_include_directories(${target} PRIVATE src/windows)
    target_compile_definitions(${target} PRIVATE QT_MESSAGELOGCONTEXT)
    target_link_libraries(${target} PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Sql Qt6::Network)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_libraries(${target} PRIVATE Qt6::DBus)
    endif()
    qt_add_resources(${target} "${target}_catalog" PREFIX "/" BASE resources
        FILES resources/book.png resources/dark.qss)
endfunction()

qt_add_executable(BookCatalog WIN32 src/main.cpp ${catalog_sources})
configure_catalog_target(BookCatalog)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(BookCatalogTests tests/tst_bookcatalog.cpp ${catalog_sources})
    configure_catalog_target(BookCatalogTests)
    target_link_libraries(BookCatalogTests PRIVATE Qt6::Test)
    add_test(NAME BookCatalogTests COMMAND BookCatalogTests)
    set_tests_properties(BookCatalogTests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60)

    qt_add_executable(BookLookupTests tests/tst_booklookup.cpp
        src/windows/catalogbooklookup.cpp src/windows/catalogbooklookup.h)
    target_include_directories(BookLookupTests PRIVATE src/windows)
    target_link_libraries(BookLookupTests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME BookLookupTests COMMAND BookLookupTests)
    set_tests_properties(BookLookupTests PROPERTIES TIMEOUT 30)

    qt_add_executable(BookLookupUiTests tests/tst_booklookupui.cpp
        src/windows/catalogbooklookup.cpp src/windows/catalogbooklookup.h
        src/windows/catalogbooklookupui.cpp src/windows/catalogbooklookupui.h)
    target_include_directories(BookLookupUiTests PRIVATE src/windows)
    target_link_libraries(BookLookupUiTests PRIVATE Qt6::Widgets Qt6::Network Qt6::Test)
    add_test(NAME BookLookupUiTests COMMAND BookLookupUiTests)
    set_tests_properties(BookLookupUiTests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 30)
endif()

install(TARGETS BookCatalog RUNTIME DESTINATION bin)
if(WIN32)
    qt_generate_deploy_app_script(TARGET BookCatalog OUTPUT_SCRIPT deploy_script)
    install(SCRIPT ${deploy_script})
endif()
