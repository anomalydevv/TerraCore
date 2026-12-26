add_library(relay_game STATIC
    src/game.c
    src/save.c
    src/world/session.c
    src/input/controls.c
    src/player/player.c
    src/camera/view.c
    src/avatar/avatar.c
    src/avatar/pose.c
    src/world/horizon.c
    src/world/voxel.c
    src/world/blocks.c
    src/world/mining.c
    src/world/machines.c
    src/world/steam.c
    src/world/machine_draw.c
    src/world/landscape.c
    src/world/stream.c
    src/world/lighting.c
    src/world/items.c
    src/ui/kit.c
    src/world/craft.c
    src/world/life.c
    src/world/night.c
    src/world/acoustics.c
    src/world/fish.c
    src/ui/inventory.c
    src/ui/motor.c
    src/ui/storage.c
    src/ui/hud.c
    src/ui/chat.c
    src/world/fire.c
    src/world/water.c
    src/world/handcraft.c
)
target_include_directories(relay_game PUBLIC include PRIVATE src)
target_link_libraries(relay_game PRIVATE relay_engine)
