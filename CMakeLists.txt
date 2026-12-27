cmake_minimum_required(VERSION 3.20)
project(s4g C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw)

add_executable(s4g
  renderer/main.c
  renderer/options.c
  renderer/platform.c
  renderer/commands/inspect.c
  renderer/commands/output_path.c
  renderer/commands/render_map.c
  renderer/commands/render_mesh.c
  renderer/commands/render_test.c
  renderer/game_export/game_export.c
  renderer/game_export/navigation.c
  renderer/game_export/spots.c
  renderer/graphics/gl_context.c
  renderer/graphics/image_file.c
  renderer/graphics/map_renderer.c
  renderer/graphics/map_session.c
  renderer/graphics/mesh_renderer.c
  renderer/graphics/texture.c
  renderer/scene/actors.c
  renderer/scene/lighting.c
  renderer/scene/materials.c
  renderer/scene/scene.c
  renderer/scene/world_geometry.c
  renderer/unreal/content.c
  renderer/unreal/object.c
  renderer/unreal/package.c
  renderer/unreal/package_store.c
  renderer/unreal/reader.c
  renderer/unreal/static_mesh.c
  renderer/unreal/world.c
  third_party/glad/src/glad.c
)

target_include_directories(s4g PRIVATE
  renderer
  third_party/glad/include
  third_party/stb
)

target_link_libraries(s4g PRIVATE glfw)

if(WIN32)
  target_link_libraries(s4g PRIVATE opengl32)
else()
  target_link_libraries(s4g PRIVATE m ${CMAKE_DL_LIBS})
endif()

# No compiler DLLs needed next to the program or on the PATH.
if(MINGW)
  target_link_options(s4g PRIVATE -static)
endif()

target_compile_definitions(s4g PRIVATE _CRT_SECURE_NO_WARNINGS)
