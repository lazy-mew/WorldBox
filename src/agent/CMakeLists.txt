cmake_minimum_required(VERSION 3.16)
project(WorldBoxAgentRuntime LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(worldbox_agent
    AgentSystem.cpp
    brain/DQNBrain.cpp
)
target_include_directories(worldbox_agent PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(worldbox_agent PUBLIC cxx_std_17)

include(CTest)
if(BUILD_TESTING)
    add_executable(worldbox_agent_tests tests/AgentSystemTests.cpp)
    target_link_libraries(worldbox_agent_tests PRIVATE worldbox_agent)
    add_test(NAME worldbox_agent_tests COMMAND worldbox_agent_tests)
endif()
