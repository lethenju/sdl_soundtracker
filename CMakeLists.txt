cmake_minimum_required(VERSION 3.20)
project(Platformer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL2 REQUIRED)

# --- Engine library ---
add_library(engine STATIC
    engine/Engine.cpp
    engine/Input.cpp
    engine/Renderer.cpp
    engine/Physics.cpp
    engine/Entity.cpp
    engine/Audio.cpp
)
target_include_directories(engine PUBLIC ${CMAKE_SOURCE_DIR} ${SDL2_INCLUDE_DIRS})
target_link_libraries(engine PUBLIC ${SDL2_LIBRARIES})

# --- Game executable ---
add_executable(platformer
    game/main.cpp
    game/Player.cpp
    game/Level.cpp
    game/Game.cpp
    game/Characters.cpp
    game/Dialogue.cpp
    game/NPC.cpp
    game/Scenario.cpp
)
target_include_directories(platformer PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(platformer PRIVATE engine)
