# Google Test Framework for YARS

# Download and configure Google Test
include(FetchContent)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.14.0
)

# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Add test executable
add_executable(
  yars_tests
  test_main.cpp
  types/test_p3d.cpp
  types/test_pose.cpp
  regression/test_braitenberg.cpp
  unit/test_circular_buffer.cpp
  unit/test_configuration_check.cpp
  unit/test_data_binding.cpp
  unit/test_reset.cpp
  unit/test_solver_iterations.cpp
  unit/test_gaussian_noise.cpp
  unit/test_constraint_solver.cpp
  ${CMAKE_SOURCE_DIR}/src/yars/physics/bullet/ConstraintSolver.cpp
  unit/test_pid.cpp
  unit/test_keyboard_shortcuts.cpp
  unit/test_view_copy.cpp
  unit/test_mesh_copy.cpp
  integration/test_simulation.cpp
)

# Link Google Test and minimal YARS libraries. On Linux a library must come
# before the ones that it needs.
target_link_libraries(
  yars_tests
  gtest
  gtest_main
  YarsConfiguration
  YarsUtil
  YarsDataTypes
  ${BULLET_LIBRARIES}
)

# Include YARS headers
target_include_directories(yars_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/src/yars
)
target_include_directories(yars_tests PRIVATE ${BULLET_INCLUDE_DIRS})

# Bake source root into integration tests so they resolve project paths
# without walking up from cwd (build/xml is a symlink to xml/, which makes
# heuristic walks return the build dir as "project root").
target_compile_definitions(yars_tests PRIVATE
  YARS_PROJECT_ROOT="${CMAKE_SOURCE_DIR}"
)

# Add test discovery
include(GoogleTest)
gtest_discover_tests(yars_tests)

# Plays the videos that the built-in recording has written.
if(YARS_USE_CAPTURE_VIDEO)
  add_executable(yars_video_tests
    unit/test_video_capture.cpp
    ${CMAKE_SOURCE_DIR}/src/yars/view/gui/VideoCapture.cpp)
  target_include_directories(yars_video_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
  target_link_libraries(yars_video_tests gtest gtest_main PkgConfig::FFMPEG)
  gtest_discover_tests(yars_video_tests)
endif()

# Parse-all test driver — black-box: invokes the yars binary on every config
# enumerated in tests/json_corpus.txt and asserts exit code 0 (parse + 1 iter).
# Built only if the yars binary is in the build.
add_executable(yars_json_parse_all json_parse_all.cpp)
target_link_libraries(yars_json_parse_all gtest gtest_main)
add_dependencies(yars_json_parse_all yars)
add_custom_target(test_json_parse
  COMMAND ${CMAKE_COMMAND} -E env
    YARS_REPO_ROOT=${CMAKE_SOURCE_DIR}
    YARS_BIN=$<TARGET_FILE:yars>
    $<TARGET_FILE:yars_json_parse_all>
  DEPENDS yars_json_parse_all yars
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  USES_TERMINAL)

# Talks to a running yars over TCP and over the named pipe.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
  add_custom_target(test_communication
    COMMAND ${CMAKE_COMMAND} -E env
      YARS_BIN=$<TARGET_FILE:yars>
      ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/integration/test_communication.py
    DEPENDS yars YarsControllerTCPIP YarsControllerNamedPipe
    USES_TERMINAL)

  # Opens windows and looks at their pictures.
  if(YARS_USE_VISUALISATION)
    add_library(window_probe SHARED EXCLUDE_FROM_ALL integration/window_probe.cpp)
    set_target_properties(window_probe PROPERTIES
      PREFIX ""
      LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(window_probe SDL2::SDL2 ${CMAKE_DL_LIBS})
    add_custom_target(test_pictures
      COMMAND ${CMAKE_COMMAND} -E env
        YARS_BIN=$<TARGET_FILE:yars>
        YARS_PROBE=$<TARGET_FILE:window_probe>
        ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/integration/test_pictures.py
      DEPENDS yars window_probe
      USES_TERMINAL)
  endif()
endif()

# Enable testing
enable_testing()
# The C++ clients for test_communication.py
if(YARS_BUILD_CPP_CLIENT)
  add_executable(cpp_client_tcp integration/cpp_client.cpp)
  target_link_libraries(cpp_client_tcp YarsClientCom YarsRobotController YarsConfiguration YarsUtil pthread)
  add_executable(cpp_client_pipe integration/cpp_client.cpp)
  target_compile_definitions(cpp_client_pipe PRIVATE USE_PIPE)
  target_link_libraries(cpp_client_pipe YarsNamedPipeCom YarsRobotController YarsConfiguration YarsUtil)
  if(TARGET test_communication)
    add_dependencies(test_communication cpp_client_tcp cpp_client_pipe)
  endif()
endif()
