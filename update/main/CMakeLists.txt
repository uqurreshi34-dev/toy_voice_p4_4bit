set(TOY "${CMAKE_CURRENT_SOURCE_DIR}/../../main")
set(KEY "${CMAKE_CURRENT_SOURCE_DIR}/../../knowledge/update_key.bin")
if(NOT EXISTS "${KEY}")
    message(FATAL_ERROR "There is no key to check updates with. Make one: python tools/make_key.py")
endif()
# Both programs are started by the toy's starter, so they must agree on the memory it sets aside for the cache.
file(STRINGS "${TOY}/../sdkconfig" toy_cache REGEX "^CONFIG_CACHE_L2_CACHE_SIZE=")
if(NOT CMAKE_BUILD_EARLY_EXPANSION AND NOT toy_cache STREQUAL "CONFIG_CACHE_L2_CACHE_SIZE=${CONFIG_CACHE_L2_CACHE_SIZE}")
    message(FATAL_ERROR "The toy has ${toy_cache}, the update mode ${CONFIG_CACHE_L2_CACHE_SIZE}: delete update/sdkconfig and look at update/sdkconfig.defaults")
endif()
idf_component_register(
    SRCS "update_main.c" "hotspot.c" "receive.c" "dns_reply.c" "label.c" "${TOY}/words.c" "${TOY}/packs.c" "${TOY}/brain.c"
    INCLUDE_DIRS "." PRIV_INCLUDE_DIRS "${TOY}"
    EMBED_FILES "${KEY}" EMBED_TXTFILES "page.html")
set_property(SOURCE "${TOY}/brain.c" APPEND PROPERTY COMPILE_OPTIONS "-Wno-format-truncation")
