cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(WorldBoxAgentRuntime LANGUAGES CXX)
endif()
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(worldbox_agent
    AgentSystem.cpp
    brain/DQNBrain.cpp
)
target_include_directories(worldbox_agent PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
set_target_properties(worldbox_agent PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

include(CTest)
if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/AgentSystemTests.cpp")
    add_executable(worldbox_agent_tests tests/AgentSystemTests.cpp)
    target_link_libraries(worldbox_agent_tests PRIVATE worldbox_agent)
    add_test(NAME worldbox_agent_tests COMMAND worldbox_agent_tests)
endif()
