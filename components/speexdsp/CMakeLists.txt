# The acoustic echo canceller of SpeexDSP (https://github.com/xiph/speexdsp, BSD, see COPYING), and nothing else of it.
idf_component_register(SRCS "src/mdf.c" "src/fftwrap.c" "src/kiss_fft.c" "src/kiss_fftr.c" INCLUDE_DIRS "include" PRIV_INCLUDE_DIRS "src" PRIV_REQUIRES heap)
target_compile_definitions(${COMPONENT_LIB} PRIVATE HAVE_CONFIG_H)
target_compile_options(${COMPONENT_LIB} PRIVATE -w -O3 -fno-math-errno -fsingle-precision-constant)
