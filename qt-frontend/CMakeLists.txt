cmake_minimum_required(VERSION 3.20)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Multimedia MultimediaWidgets Test)

add_executable(RallyCut
    src/main.cpp
    src/app/AppController.cpp
    src/ui/MainWindow.cpp
    src/ui/video/VideoLibraryPanel.cpp
    src/ui/clips/ClipListPanel.cpp
    src/ui/preview/PreviewPanel.cpp
    src/ui/preview/TimelineSlider.cpp
    src/ui/actions/ActionBar.cpp
)

target_include_directories(RallyCut
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
        ${CMAKE_CURRENT_SOURCE_DIR}/../libbadminton/include
)

target_link_libraries(RallyCut
    PRIVATE
        badminton
        Qt6::Core
        Qt6::Widgets
        Qt6::Multimedia
        Qt6::MultimediaWidgets
)

add_custom_command(TARGET RallyCut POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:badminton>
        $<TARGET_FILE_DIR:RallyCut>
)

if (MSVC)
    target_compile_options(RallyCut PRIVATE /utf-8)
endif()

if(BUILD_TESTS)
    enable_testing()
    add_executable(test_timeline_slider
        tests/test_timeline_slider.cpp
        src/ui/preview/TimelineSlider.cpp
    )
    target_include_directories(test_timeline_slider
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
    )
    target_link_libraries(test_timeline_slider
        PRIVATE
            Qt6::Core
            Qt6::Widgets
            Qt6::Test
    )
    if (MSVC)
        target_compile_options(test_timeline_slider PRIVATE /utf-8)
    endif()
    add_test(NAME test_timeline_slider COMMAND test_timeline_slider)
endif()
