# The pet rules and screens, compiled straight from the simulator folder so
# there is exactly one copy of this code. Edit them in ../ui-sim/src/.
set(MOSHI_SRC "${CMAKE_CURRENT_LIST_DIR}/../../../ui-sim/src")

idf_component_register(
    SRCS
        "${MOSHI_SRC}/pet/pet.c"
        "${MOSHI_SRC}/ui/ui.c"
        "${MOSHI_SRC}/ui/parts.c"
        "${MOSHI_SRC}/ui/power.c"
        "${MOSHI_SRC}/ui/battery.c"
        "${MOSHI_SRC}/sync/sync.c"
        "${MOSHI_SRC}/third_party/cjson/cJSON.c"
        "${MOSHI_SRC}/ui/screen_agenda.c"
        "${MOSHI_SRC}/ui/screen_home.c"
        "${MOSHI_SRC}/ui/screen_log.c"
        "${MOSHI_SRC}/ui/screen_mochi.c"
        "${MOSHI_SRC}/ui/mochi.c"
        "${MOSHI_SRC}/ui/gear.c"
        "${MOSHI_SRC}/ui/haptics.c"
        "${MOSHI_SRC}/ui/sprites.c"
        "${MOSHI_SRC}/ui/assets.c"
        "${MOSHI_SRC}/ui/fonts/mico_16.c"
        "${MOSHI_SRC}/ui/fonts/mico_20.c"
        "${MOSHI_SRC}/ui/fonts/mico_40.c"
    INCLUDE_DIRS "${MOSHI_SRC}" "${MOSHI_SRC}/ui"
)
