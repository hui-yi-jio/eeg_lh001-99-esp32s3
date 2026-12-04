set(CMAKE_HOST_SYSTEM "Linux-7.3.6-arch1-2")
set(CMAKE_HOST_SYSTEM_NAME "Linux")
set(CMAKE_HOST_SYSTEM_VERSION "7.3.6-arch1-2")
set(CMAKE_HOST_SYSTEM_PROCESSOR "x86_64")

set(_CMAKE_INPUT_TOOLCHAIN_FILE [==[/home/hui/git/esp-idf/tools/cmake/toolchain-esp32s3.cmake]==])
set(_CMAKE_SYSTEM_TOOLCHAIN_FILE "/home/hui/MFwork/eeg/project/esp32s3/eeg/build/bootloader/toolchain/toolchain-esp32s3.cmake")
include("${_CMAKE_SYSTEM_TOOLCHAIN_FILE}")

set(CMAKE_SYSTEM "Generic")
set(CMAKE_SYSTEM_NAME "Generic")
set(CMAKE_SYSTEM_VERSION "")
set(CMAKE_SYSTEM_PROCESSOR "")

set(CMAKE_CROSSCOMPILING "TRUE")

set(CMAKE_SYSTEM_LOADED 1)
