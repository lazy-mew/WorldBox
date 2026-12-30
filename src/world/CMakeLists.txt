cmake_minimum_required(VERSION 3.16)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SFML 2.6 COMPONENTS graphics window system REQUIRED)

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
set(IMGUI_SFML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui-sfml")
set(JSON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(NOISE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_library(imgui_sfml STATIC
  ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_SFML_DIR}/imgui-SFML.cpp)
target_include_directories(imgui_sfml PUBLIC ${IMGUI_DIR} ${IMGUI_SFML_DIR})
target_compile_definitions(imgui_sfml PUBLIC IMGUI_USER_CONFIG="imconfig-SFML.h")
find_package(OpenGL REQUIRED)
target_link_libraries(imgui_sfml PUBLIC sfml-graphics sfml-window sfml-system OpenGL::GL)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../agent" "${CMAKE_CURRENT_BINARY_DIR}/agent")

# ---- wb_core: mô phỏng + công cụ của Chúa + tích hợp agent (không phụ thuộc SFML/ImGui) -> kiểm thử được không cần màn hình.
# OBJECT library: để các biến static đăng ký công cụ (WB_REGISTER_TOOL) không bị linker loại bỏ.
file(GLOB_RECURSE WB_CORE_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/worldbox/core/*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/worldbox/systems/*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/worldbox/god/*.cpp")
list(FILTER WB_CORE_SOURCES EXCLUDE REGEX ".*/Render(Sys|Frontier)[.]cpp$")
add_library(wb_core OBJECT ${WB_CORE_SOURCES})
target_include_directories(wb_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/worldbox"
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${JSON_DIR}"
  "${NOISE_DIR}")
target_link_libraries(wb_core PUBLIC worldbox_agent)

# ---- worldbox: đồ hoạ + giao diện
file(GLOB_RECURSE WB_APP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/worldbox/ui/*.cpp")
add_executable(worldbox
  worldbox/main.cpp
  worldbox/systems/RenderSys.cpp
  worldbox/systems/RenderFrontier.cpp
  ${WB_APP_SOURCES})
set_target_properties(worldbox PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
  set_target_properties(worldbox PROPERTIES
    "RUNTIME_OUTPUT_DIRECTORY_${config}" "${CMAKE_CURRENT_BINARY_DIR}")
endforeach()
target_link_libraries(worldbox PRIVATE wb_core imgui_sfml)
file(GLOB_RECURSE WB_ASSETS
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/../assets/*")
add_custom_target(worldbox_assets ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/../assets"
    "${CMAKE_CURRENT_BINARY_DIR}/assets"
  DEPENDS ${WB_ASSETS})

# ---- kiểm thử không cần đồ hoạ: ctest
if(BUILD_TESTING)
  enable_testing()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/worldbox/tests/LongRunTests.cpp")
    add_executable(worldbox_longrun_tests worldbox/tests/LongRunTests.cpp)
    target_link_libraries(worldbox_longrun_tests PRIVATE wb_core)
    target_compile_definitions(worldbox_longrun_tests PRIVATE WB_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../assets")
    add_test(NAME worldbox_longrun_tests COMMAND worldbox_longrun_tests)
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/worldbox/tests/WorldTests.cpp")
    add_executable(worldbox_world_tests worldbox/tests/WorldTests.cpp)
    target_link_libraries(worldbox_world_tests PRIVATE wb_core)
    add_test(NAME worldbox_world_tests COMMAND worldbox_world_tests)
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/AgentIntegrationTests.cpp")
    add_executable(worldbox_agent_integration_tests tests/AgentIntegrationTests.cpp)
    target_link_libraries(worldbox_agent_integration_tests PRIVATE wb_core)
    add_test(NAME worldbox_agent_integration_tests COMMAND worldbox_agent_integration_tests)
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/worldbox/tests/KnowledgeTests.cpp")
    add_executable(worldbox_knowledge_tests worldbox/tests/KnowledgeTests.cpp)
    target_link_libraries(worldbox_knowledge_tests PRIVATE wb_core)
    target_compile_definitions(worldbox_knowledge_tests PRIVATE
      WB_KNOWLEDGE_CONFIG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../assets/knowledge.json")
    add_test(NAME worldbox_knowledge_tests COMMAND worldbox_knowledge_tests)
  endif()
endif()
