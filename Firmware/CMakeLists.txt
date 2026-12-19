
# ====================================================================================
# Generated Cmake Pico project file


cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
string(APPEND CMAKE_EXE_LINKER_FLAGS "-Wl,--print-memory-usage")

# Add venv and protoc to PATH so they can be found by nanopb and cmake
# Convert paths to use backslashes for Windows
file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.venv/Scripts" VENV_SCRIPTS)
file(TO_NATIVE_PATH "$ENV{USERPROFILE}/.local/bin/bin" PROTOC_BIN)
set(ENV{PATH} "${VENV_SCRIPTS};${PROTOC_BIN};$ENV{PATH}")

set(CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/nanopb/extra)

set(PROTOBUF_PROTOC_EXECUTABLE "${CMAKE_CURRENT_SOURCE_DIR}/nanopb/generator-bin/protoc.exe" CACHE FILEPATH "The Google Protocol Buffers Compiler" FORCE)

find_package(Nanopb REQUIRED)
include_directories(${NANOPB_INCLUDE_DIRS})
nanopb_generate_cpp(PROTO_SRCS PROTO_HDRS
        VoiceDataInternal.proto
        ParamLockPoolInternal.proto
        SongDataInternal.proto
        GlobalData.proto
)

# The nanopb protoc-gen-nanopb.bat calls system Python which may lack google.protobuf.
# Instead, use the self-contained pre-built protoc-gen-nanopb.exe from generator-bin.
# We write a wrapper bat at configure time, then install it after the nanopb copy_directory
# step runs at build time (which would otherwise overwrite it). The APPEND form of
# add_custom_command injects this as an ordering dependency on the proto generation steps.
set(_nanopb_plugin_exe "${CMAKE_CURRENT_SOURCE_DIR}/nanopb/generator-bin/protoc-gen-nanopb.exe")
set(_nanopb_gen_dir "${CMAKE_CURRENT_BINARY_DIR}/nanopb/generator")
set(_nanopb_plugin_stamp "${CMAKE_CURRENT_BINARY_DIR}/protoc-gen-nanopb-wrapper.stamp")

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/nanopb-plugin-wrapper.bat"
    "@echo off\n\"${_nanopb_plugin_exe}\" %*\n")

add_custom_command(
    OUTPUT "${_nanopb_plugin_stamp}"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_CURRENT_BINARY_DIR}/nanopb-plugin-wrapper.bat"
        "${_nanopb_gen_dir}/protoc-gen-nanopb.bat"
    COMMAND ${CMAKE_COMMAND} -E touch "${_nanopb_plugin_stamp}"
    DEPENDS "${_nanopb_gen_dir}/nanopb_generator.py"
    COMMENT "Installing pre-built protoc-gen-nanopb wrapper"
    VERBATIM
)

foreach(_proto_src
        "${CMAKE_CURRENT_BINARY_DIR}/VoiceDataInternal.pb.c"
        "${CMAKE_CURRENT_BINARY_DIR}/ParamLockPoolInternal.pb.c"
        "${CMAKE_CURRENT_BINARY_DIR}/SongDataInternal.pb.c"
        "${CMAKE_CURRENT_BINARY_DIR}/GlobalData.pb.c")
    add_custom_command(OUTPUT "${_proto_src}" APPEND DEPENDS "${_nanopb_plugin_stamp}")
endforeach()

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()

# initalize pico_sdk from installed location
# (note this can come from environment, CMake cache etc)
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR})
set(PICO_BOARD "audcalc_board")

# set(CMAKE_BUILD_TYPE "Debug")
# set(CMAKE_C_FLAGS_DEBUG "-g -O0")
# set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")
# For debugging with breakpoints use RelWithDebInfo instead of Release
# set(CMAKE_BUILD_TYPE "Release")
set(CMAKE_BUILD_TYPE "RelWithDebInfo")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)
# include(pico_extras_import.cmake)

project(audcalc C CXX ASM)

# Firmware version lives in the VERSION file next to this CMakeLists; bump it there.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" FIRMWARE_VERSION LIMIT_COUNT 1)
string(STRIP "${FIRMWARE_VERSION}" FIRMWARE_VERSION)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1
add_executable(audcalc
        main.cc
        multicore_support.c
        # usb_audio.c
        usb_descriptors.c
        diagnostics.cc
        GrooveBox.cc
        GrooveBoxTestUtils.cc
        voice_data.cc
        SongData.cc
        ParamLockPool.cpp
        Instrument.cc
        Midi.cc
        MidiVoice.cc
        MidiNoteInputCommon.cc
        MidiNoteInput.cc
        SequencedVoice.cc
        MidiParamMapper.cc
        tlv320driver.c
        ssd1306.c
        ws2812.c
        hardware.c
        Serializer.cc
        # USBSerialDevice.cc
        filesystem.c
        audio/macro_oscillator.cc
        i2c_dma.c
        audio/analog_oscillator.cc
        audio/digital_oscillator.cc
        audio/resources.cc
        audio/random.cc 
        AudioSampleSecondbloop.cpp
        m6x118pt7b.cc
        ${PROTO_SRCS} ${PROTO_HDRS}
)
pico_generate_pio_header(audcalc ${CMAKE_CURRENT_LIST_DIR}/input_output_copy_i2s.pio)
pico_generate_pio_header(audcalc ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)

pico_set_program_name(audcalc "audcalc")
pico_set_program_version(audcalc "${FIRMWARE_VERSION}")

pico_enable_stdio_usb(audcalc 0)
pico_enable_stdio_uart(audcalc 1)


target_include_directories(audcalc PRIVATE ${CMAKE_CURRENT_LIST_DIR})

# Add any user requested libraries
target_link_libraries(audcalc
        pico_stdlib
        pico_multicore
        pico_unique_id
        # hardware_sleep
        hardware_i2c
        hardware_pio
        hardware_adc
        hardware_dma
        hardware_flash
        pico_rand
        # pico_audio_i2s
        #pico_sleep
        tinyusb_device tinyusb_board
        )
target_compile_definitions(audcalc PRIVATE
# PICO_AUDIO_I2S_MONO_INPUT=1
# #define for our example code
# USE_AUDIO_I2S=1
PICO_XOSC_STARTUP_DELAY_MULTIPLIER=32
FIRMWARE_VERSION="${FIRMWARE_VERSION}"
)

pico_add_extra_outputs(audcalc)
 