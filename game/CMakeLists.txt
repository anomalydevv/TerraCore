add_library(relay_game STATIC
    src/game.c

    src/input/controls.c

    src/player/player.c

    src/camera/view.c

    src/avatar/avatar.c
    src/avatar/pose.c

    src/world/blocks.c
    src/world/home.c
    src/world/weather.c
    src/world/stream.c
    src/world/voxel.c
    src/world/water.c

    src/render/horizon.c
    src/render/landscape.c
    src/render/lighting.c

    src/interaction/fire.c
    src/interaction/mining.c

    src/inventory/craft.c
    src/inventory/handcraft.c
    src/inventory/items.c

    src/workshop/conveyors.c
    src/workshop/electric.c
    src/workshop/forestry.c
    src/workshop/funnel.c
    src/workshop/machine_draw.c
    src/workshop/machine_models.c
    src/workshop/machines.c
    src/workshop/plumbing.c
    src/workshop/press.c
    src/workshop/steam.c

    src/ecology/fish.c
    src/ecology/life.c
    src/ecology/night.c

    src/audio/acoustics.c

    src/persistence/population.c
    src/persistence/save.c
    src/persistence/session.c

    src/ui/chat.c
    src/ui/hud.c
    src/ui/inventory.c
    src/ui/kit.c
    src/ui/motor.c
    src/ui/storage.c
)
target_include_directories(relay_game PUBLIC include PRIVATE src)
target_link_libraries(relay_game PRIVATE relay_engine)
