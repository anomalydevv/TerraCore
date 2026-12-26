add_library(relay_engine STATIC
    src/runtime.c
    src/animation.c
    src/skinned_model.c
)
target_include_directories(relay_engine PUBLIC include)
target_link_libraries(relay_engine PUBLIC raylib)
target_compile_features(relay_engine PUBLIC c_std_11)
