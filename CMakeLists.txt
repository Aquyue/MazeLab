cmake_minimum_required(VERSION 3.20)
project(MazeLab LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
option(MAZELAB_ENABLE_QT "Enable Qt Core adapters and Qt Test runners when Qt 6 is installed" ON)
if(MAZELAB_ENABLE_QT)
    find_package(Qt6 QUIET COMPONENTS Core Gui Widgets Test)
endif()
add_library(MazeCore
    src/common/Maze.cpp src/common/MazeIO.cpp
    src/generation/UnionFind.cpp src/generation/KruskalGenerator.cpp
    src/generation/PrimGenerator.cpp src/generation/GenerationService.cpp
    src/generation/SpecialLayout.cpp
    src/search/StateTransition.cpp src/search/PathUtils.cpp
    src/search/BfsSolver.cpp src/search/DfsSolver.cpp src/search/AStarSolver.cpp src/search/SearchService.cpp )
target_include_directories(MazeCore PUBLIC src)
if(TARGET Qt6::Core)
    target_compile_definitions(MazeCore PUBLIC MAZELAB_WITH_QT)
    target_link_libraries(MazeCore PUBLIC Qt6::Core)
endif()
if(MSVC)
    target_compile_options(MazeCore PUBLIC /utf-8 PRIVATE /W4 /permissive-)
else()
    target_compile_options(MazeCore PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_library(MazeLabServices src/lab/BenchmarkRunner.cpp src/app/MazeWorkflow.cpp )
target_link_libraries(MazeLabServices PUBLIC MazeCore)
if(MSVC)
    target_compile_options(MazeLabServices PRIVATE /W4 /permissive-)
else()
    target_compile_options(MazeLabServices PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_compile_definitions(MazeLabServices PRIVATE MAZELAB_BUILD_TYPE="$<CONFIG>" MAZELAB_HOST_SYSTEM="${CMAKE_HOST_SYSTEM_NAME} ${CMAKE_HOST_SYSTEM_VERSION}")
if(TARGET Qt6::Core)
    target_compile_definitions(MazeLabServices PUBLIC MAZELAB_WITH_QT)
    target_link_libraries(MazeLabServices PUBLIC Qt6::Core)
else()
    message(STATUS "Qt 6 Core/Test not found: building standalone A/B core and CTest suites")
endif()

add_library(MazeReplay src/gui/ReplayState.cpp src/gui/MechanismFeedback.cpp src/gui/GenerationReplayState.cpp)
target_link_libraries(MazeReplay PUBLIC MazeCore)

if(TARGET Qt6::Widgets)
    add_executable(MazeLab
        src/gui/main.cpp
        src/gui/MainWindow.cpp
        src/gui/MainWindow.h
        src/gui/MazeSetup.cpp
        src/gui/MazeSetup.h
        src/gui/ExplorerBridge.cpp
        src/gui/ExplorerBridge.h
        src/gui/GenerationStructureView.cpp
        src/gui/GenerationStructureView.h
        src/gui/GenerationFlowLayout.cpp
        src/gui/GenerationFlowLayout.h
        src/gui/GenerationPreviewWidget.cpp
        src/gui/GenerationPreviewWidget.h
        src/gui/NewMazeDialog.cpp
        src/gui/NewMazeDialog.h
        src/gui/GameTheme.cpp
        src/gui/GameTheme.h
        src/gui/MazeView.cpp
        src/gui/MazeView.h
        src/gui/PlaybackController.cpp
        src/gui/PlaybackController.h
        src/app/GameController.cpp
        src/app/GameController.h
        src/gui/mainwindow.ui
        assets/fonts/fonts.qrc
        src/gui/GenerationComparePanel.cpp
        src/gui/GenerationComparePanel.h
        src/gui/GenerationComparePanel.ui
        src/gui/AlgorithmComparePanel.cpp
        src/gui/AlgorithmComparePanel.h
     )

    qt6_add_resources(MazeLab "pixel_dungeon" PREFIX "/pixel_dungeon"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/pixel_dungeon"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/pixel_dungeon/walls_floor.png")

    qt6_add_resources(MazeLab "maze_data" PREFIX "/maze_data"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/data"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/data/demo_perfect.maze.json"
              "${CMAKE_CURRENT_SOURCE_DIR}/data/demo_mechanics.maze.json")

    set_target_properties(MazeLab PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
    AUTORCC ON
    AUTOUIC_SEARCH_PATHS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/gui"
)

    target_include_directories(MazeLab PRIVATE src)
    target_link_libraries(MazeLab PRIVATE MazeLabServices MazeReplay Qt6::Gui Qt6::Widgets)
    target_compile_definitions(MazeLab PRIVATE MAZELAB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    if(MSVC)
        target_compile_options(MazeLab PRIVATE /utf-8 /W4 /permissive-)
    else()
        target_compile_options(MazeLab PRIVATE -Wall -Wextra -Wpedantic)
    endif()
else()
    message(STATUS "Qt 6 Widgets not found: MazeLab GUI target is unavailable")
endif()

if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(FIXTURE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/Fixtures.h")
    add_custom_command(OUTPUT "${FIXTURE_HEADER}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/generate_fixture_header.py"
            "${FIXTURE_HEADER}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/search_cases.maze.json"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mechanics_cases.maze.json"
        DEPENDS tests/generate_fixture_header.py tests/fixtures/search_cases.maze.json tests/fixtures/mechanics_cases.maze.json
        VERBATIM)
    add_custom_target(MazeLabFixtures DEPENDS "${FIXTURE_HEADER}")
    foreach(suite IN ITEMS search mechanics benchmark union_find min_heap generation integration replay layout feedback generation_replay)
        add_executable(test_${suite} tests/test_${suite}.cpp tests/TestSupport.h )
        add_dependencies(test_${suite} MazeLabFixtures)
        target_include_directories(test_${suite} PRIVATE tests "${CMAKE_CURRENT_BINARY_DIR}/generated")
        target_link_libraries(test_${suite} PRIVATE MazeLabServices MazeReplay)
        target_compile_definitions(test_${suite} PRIVATE MAZELAB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        if(TARGET Qt6::Test)
            set_target_properties(test_${suite} PROPERTIES AUTOMOC ON)
            target_compile_definitions(test_${suite} PRIVATE MAZELAB_WITH_QT_TEST)
            target_link_libraries(test_${suite} PRIVATE Qt6::Test)
        endif()
        add_test(NAME test_${suite} COMMAND test_${suite})
    endforeach()
    target_compile_definitions(test_layout PRIVATE MAZELAB_LAYOUT_CAPTURE_DIR="${CMAKE_CURRENT_BINARY_DIR}/layout-checks")
    add_executable(mazelab_benchmark tools/run_benchmark.cpp )
    add_dependencies(mazelab_benchmark MazeLabFixtures)
    target_include_directories(mazelab_benchmark PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_link_libraries(mazelab_benchmark PRIVATE MazeLabServices)
    target_compile_definitions(mazelab_benchmark PRIVATE MAZELAB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# Exercise the same production widgets and controllers with real solver traces.
if(BUILD_TESTING AND TARGET Qt6::Widgets AND TARGET Qt6::Test)
    get_target_property(MAZELAB_WIDGET_SOURCES MazeLab SOURCES)
    list(REMOVE_ITEM MAZELAB_WIDGET_SOURCES src/gui/main.cpp)
    # qt6_add_resources generated sources are shared by both executables.
    add_executable(test_gui tests/test_gui.cpp ${MAZELAB_WIDGET_SOURCES})
    set_target_properties(test_gui PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON
        AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/gui")
    target_include_directories(test_gui PRIVATE src)
    target_link_libraries(test_gui PRIVATE MazeLabServices MazeReplay Qt6::Widgets Qt6::Test)
    target_compile_definitions(test_gui PRIVATE MAZELAB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        MAZELAB_CAPTURE_DIR="${CMAKE_CURRENT_BINARY_DIR}/gui-checks")
    add_executable(test_explorer tests/test_explorer.cpp src/gui/ExplorerBridge.cpp)
    target_include_directories(test_explorer PRIVATE src tests)
    target_link_libraries(test_explorer PRIVATE MazeLabServices Qt6::Gui)
    target_compile_definitions(test_explorer PRIVATE MAZELAB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME test_explorer COMMAND test_explorer)
    add_test(NAME test_gui COMMAND test_gui -platform offscreen)
    set_tests_properties(test_gui PROPERTIES TIMEOUT 90
        ENVIRONMENT "QT_PLUGIN_PATH=${Qt6_DIR}/../../../plugins")
endif()
