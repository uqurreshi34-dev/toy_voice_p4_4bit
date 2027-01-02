# What the toy knows lies outside the program, in the flash's packs partition (see partitions.csv, packs.c).
set(KNOWS "${CMAKE_CURRENT_SOURCE_DIR}/../knowledge")
set(EAR_TABLES "${KNOWS}/ear_weights.bin")
set(BRAIN_PACK "${KNOWS}/jenny.brain")
set(VOICE_TABLES "${KNOWS}/voice.bin")
set(ESPEAK_DATA "${KNOWS}/espeak.img")

# The body is ear_body.c, for any length; its tables are ear_weights.bin (tools/make_body_weights.py).
# The front runs its sped-up copy (<part>_fast.c, made by tools/make_fast.py): the same outputs as
# femtoml.com's <part>/model.c, which is kept for reference.
set(SHARED "two_cores.c" "ear_int8.c" "ear_depthwise.c" "ear_folds.c" "fast_conv.c" "fast_matmul.c")
set(KERNELS "kernels/esp32_p4_conv1d_ncl_simd.c" "kernels/esp32_p4_pie_common.c")
set(GENERATED "")
set(PARTS front)
foreach(part ${PARTS})
    file(GLOB ${part}_weights RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/${part}/weights_*.c")
    set(${part}_sources "${part}_fast.c" "${part}_api.c" "${part}/activations.c" ${${part}_weights})
    list(APPEND GENERATED ${${part}_sources})
endforeach()

# Her voice: main/voice, brought from her own project by tools/bring_voice.py. Its tables are knowledge/voice.bin.
set(VOICE_A "voice/graph_a_api.c" "voice/graph_a_fast.c" "voice/graph_a/activations.c")
set(VOICE_B "voice/graph_b_api.c" "voice/model_fast.c" "voice/model/activations.c")
set(VOICE ${VOICE_A} ${VOICE_B} "voice/voice.c" "voice/head_start.c" "voice/tables.S" "voice/jenny_voice.c" "voice/jenny_player.c" "voice/jenny_rng.c"
    "voice/comb_notch.c" "voice/jenny_text.c" "voice/jenny_phonemize.c" "voice/say_as.c" "voice/fast_int8.c")

idf_component_register(
    SRCS "live_main.c" "ear_memory.c" "sound.c" "room.c" "hearing.cc" "hearing_models.c" "turn.c" "near.c" "button.c" "wake_cut.c" "begin.c" "ear_listen.c" "ear_features.c" "ear_body.c" "ear_tables.c" "packs.c" "shelf.c" "topic.c" "update_mode.c" "echo.c" "overhear.c" "fingerprint.c" "brain.c" "thinking.c" ${SHARED} ${KERNELS} ${GENERATED} ${VOICE}
    INCLUDE_DIRS "." "kernels" "voice"
    PRIV_REQUIRES app_update speexdsp esp_driver_uart fatfs vfs mbedtls espeak-ng esp_timer esp_hw_support esp_rom heap esp_driver_i2s esp_driver_i2c esp_driver_gpio esp_partition esp-tflite-micro micro_frontend
    EMBED_FILES "selftest.raw"
    EMBED_TXTFILES "check.txt" "${KNOWS}/say_as.txt")

# Generated code (FEMTO-ML) and the kernel library are used as delivered: their warnings stay warnings.
# -fno-math-errno: nothing reads errno, and rounding then takes one instruction instead of a call.
set(QUIET "-Wno-error;-Wno-unused-variable;-Wno-unused-but-set-variable;-Wno-unused-parameter;-Wno-misleading-indentation;-Wno-unused-function;-Wno-unused-const-variable;-fno-math-errno")
set_source_files_properties(${KERNELS} PROPERTIES COMPILE_OPTIONS "${QUIET}")
foreach(part ${PARTS})
    # Each part sees only its own headers, and its global names get a prefix (<part>_names.h).
    set(prefix "-include;${CMAKE_CURRENT_SOURCE_DIR}/${part}_names.h")
    set_source_files_properties(${${part}_sources} PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/${part}" COMPILE_OPTIONS "${prefix};${QUIET}")
    # Only numbers: ESP-IDF's extra checks take many minutes on them and mean nothing for data.
    set_source_files_properties(${${part}_weights} PROPERTIES COMPILE_OPTIONS "${prefix};-w;-g0")
endforeach()

# The front works in the shared room (room.h), and so do both halves of the voice.
set_property(SOURCE "front/activations.c" APPEND PROPERTY COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/room_front.h")
set_source_files_properties(${VOICE_A} PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/voice/graph_a"
    COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/voice/graph_a_names.h;${QUIET}")
set_source_files_properties(${VOICE_B} PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/voice/model" COMPILE_OPTIONS "${QUIET}")
set_property(SOURCE "voice/graph_a/activations.c" APPEND PROPERTY COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/voice/room_graph_a.h")
set_property(SOURCE "voice/model/activations.c" APPEND PROPERTY COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/voice/room_graph_b.h")
# These sums are done in the PC's order, a multiplication and an addition at a time: the same answers.
set_source_files_properties("voice/jenny_voice.c" "voice/comb_notch.c" "voice/jenny_text.c" PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")

file(SIZE "${EAR_TABLES}" ear_tables_size)
target_compile_definitions(${COMPONENT_LIB} PRIVATE EAR_TABLES_SIZE=${ear_tables_size})
# Numbers are cut to fit their boxes on purpose.
set_property(SOURCE "brain.c" APPEND PROPERTY COMPILE_OPTIONS "-fno-math-errno;-Wno-format-truncation")

# The packs partition: made from the files in knowledge/, and written together with the program by idf.py flash.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    idf_build_get_property(python PYTHON)
    idf_build_get_property(build_dir BUILD_DIR)
    set(PACKS_BIN "${build_dir}/packs.bin")
    set(MAKE_PACKS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_packs.py")
    partition_table_get_partition_info(packs_room "--partition-name packs" "size")
    add_custom_command(OUTPUT "${PACKS_BIN}"
        COMMAND ${python} "${MAKE_PACKS}" "${PACKS_BIN}" "ear=${EAR_TABLES}" "brain=${BRAIN_PACK}" "voice=${VOICE_TABLES}" "espeak=${ESPEAK_DATA}" --room "${packs_room}"
        DEPENDS "${EAR_TABLES}" "${BRAIN_PACK}" "${VOICE_TABLES}" "${ESPEAK_DATA}" "${MAKE_PACKS}" "${CMAKE_CURRENT_SOURCE_DIR}/../partitions.csv" VERBATIM)
    add_custom_target(packs ALL DEPENDS "${PACKS_BIN}")
    esptool_py_flash_to_partition(flash "packs" "${PACKS_BIN}")
    add_dependencies(flash packs)

    # The update mode is a program of its own (update/): built and written to the board together with the toy.
    idf_build_get_property(idf IDF_PATH)
    set(UPDATE "${CMAKE_CURRENT_SOURCE_DIR}/../update")
    set(UPDATE_BIN "${UPDATE}/build/update_mode.bin")
    file(GLOB UPDATE_FILES CONFIGURE_DEPENDS "${UPDATE}/main/*" "${UPDATE}/CMakeLists.txt" "${UPDATE}/sdkconfig.defaults")
    list(APPEND UPDATE_FILES "${KNOWS}/update_key.bin" "${CMAKE_CURRENT_SOURCE_DIR}/../partitions.csv")
    list(APPEND UPDATE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/news.h")
    foreach(shared shelf packs topic)
        list(APPEND UPDATE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/${shared}.c" "${CMAKE_CURRENT_SOURCE_DIR}/${shared}.h")
    endforeach()
    add_custom_command(OUTPUT "${UPDATE_BIN}"
        COMMAND ${python} "${idf}/tools/idf.py" -C "${UPDATE}" build
        COMMAND ${CMAKE_COMMAND} -E touch "${UPDATE_BIN}"
        DEPENDS ${UPDATE_FILES} USES_TERMINAL VERBATIM)
    add_custom_target(update_mode ALL DEPENDS "${UPDATE_BIN}")
    esptool_py_flash_to_partition(flash "update" "${UPDATE_BIN}")
    add_dependencies(flash update_mode)
endif()
# Nothing reads errno, and rounding then takes one instruction instead of a call.
set_property(SOURCE "ear_body.c" "ear_folds.c" "ear_int8.c" "ear_features.c" APPEND PROPERTY COMPILE_OPTIONS "-fno-math-errno")

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/selftest.txt" says)
string(STRIP "${says}" says)
set_property(SOURCE "live_main.c" APPEND PROPERTY COMPILE_DEFINITIONS "SELFTEST_SAYS=\"${says}\"")
