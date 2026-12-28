# espeak-ng 1.52.0 (https://github.com/espeak-ng/espeak-ng, tag 1.52.0), GPL v3: see COPYING.
# The library's own sources, unchanged, minus the audio back ends; Jenny uses it for text to phonemes.
file(GLOB ESPEAK_SRCS "src/*.c" "ucd/*.c")
idf_component_register(
    SRCS ${ESPEAK_SRCS}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "config" "src" "include/espeak-ng"
                       LDFRAGMENTS "linker.lf")
target_compile_definitions(${COMPONENT_LIB} PUBLIC LIBESPEAK_NG_EXPORT=1
                           PRIVATE "PATH_ESPEAK_DATA=\"/espeak/espeak-ng-data\"")
# Third-party code built as it is: its warnings stay warnings.
target_compile_options(${COMPONENT_LIB} PRIVATE -w -fwrapv)
