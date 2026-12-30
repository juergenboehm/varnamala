cmake_minimum_required(VERSION 3.16)
project(varnamala LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
find_package(Qt5 5.15 REQUIRED COMPONENTS Core Widgets Multimedia MultimediaWidgets)

add_library(varnamala_mapping
    src/model/Mapping.cpp src/model/MediaTime.h src/model/EntryDraft.cpp
    src/storage/MappingFile.cpp
    src/app/MappingDocument.cpp)
target_include_directories(varnamala_mapping PUBLIC src)
target_link_libraries(varnamala_mapping PUBLIC Qt5::Core)

add_library(varnamala_playback src/player/PlaybackController.cpp)
target_include_directories(varnamala_playback PUBLIC src)
target_link_libraries(varnamala_playback PUBLIC Qt5::Core)

add_library(varnamala_player src/player/VideoSegmentPlayer.cpp)
target_include_directories(varnamala_player PUBLIC src)
target_link_libraries(varnamala_player PUBLIC varnamala_playback Qt5::Widgets Qt5::Multimedia Qt5::MultimediaWidgets)

add_library(varnamala_ui src/ui/PlayerWindow.cpp src/ui/PlaybackPanel.cpp src/ui/AksharaGrid.cpp
    src/ui/TimeEditor.cpp src/ui/Timeline.cpp)
target_link_libraries(varnamala_ui PUBLIC varnamala_player varnamala_mapping)
add_executable(varnamala src/app/main.cpp)
target_link_libraries(varnamala PRIVATE varnamala_ui)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt5 5.15 REQUIRED COMPONENTS Test)
    add_executable(test_mapping tests/test_mapping.cpp)
    target_link_libraries(test_mapping PRIVATE varnamala_mapping Qt5::Test)
    add_test(NAME mapping COMMAND test_mapping)

    add_executable(test_playback tests/test_playback.cpp)
    target_link_libraries(test_playback PRIVATE varnamala_playback Qt5::Test)
    add_test(NAME playback COMMAND test_playback)

    add_executable(test_player tests/test_player.cpp)
    target_link_libraries(test_player PRIVATE varnamala_ui Qt5::Test)
    add_test(NAME player COMMAND test_player)

    add_executable(test_editor tests/test_editor.cpp)
    target_link_libraries(test_editor PRIVATE varnamala_ui Qt5::Test)
    add_test(NAME editor COMMAND test_editor)
    set_tests_properties(player editor PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_GSTREAMER_PLAYBIN_AUDIOSINK=fakesink"
        TIMEOUT 30)

    # Manueller Test mit sichtbarem Bild und Ton, kein Teil von CTest.
    add_executable(media_check tests/media_check.cpp)
    target_link_libraries(media_check PRIVATE varnamala_player Qt5::Test)
    add_executable(acceptance_check tests/acceptance_check.cpp)
    target_link_libraries(acceptance_check PRIVATE varnamala_ui Qt5::Test)
    add_executable(lesson_check tests/lesson_check.cpp)
    target_link_libraries(lesson_check PRIVATE varnamala_ui Qt5::Test)
endif()
