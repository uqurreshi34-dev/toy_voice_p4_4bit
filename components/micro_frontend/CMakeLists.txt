# TensorFlow v2.18.0's micro audio frontend (Apache 2.0): 40 features of each 30 ms of sound, every 10 ms.
# Its FFT is esp-tflite-micro's own kiss_fft_fixed16.
set(LIB "tensorflow/lite/experimental/microfrontend/lib")
file(GLOB sources RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/${LIB}/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/${LIB}/*.cc")
idf_component_register(SRCS ${sources} INCLUDE_DIRS "." REQUIRES esp-tflite-micro)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wno-error)
