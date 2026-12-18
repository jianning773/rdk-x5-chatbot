# The final Linux link uses PLATFORM_CHIP as a prebuilt library directory.
# PLATFORM_BOARD stays RDK_X5 for toolchain selection.
set(X5_DRIVERS "${TOP_SOURCE_DIR}/platform/LINUX/tuyaos_adapter/src")
if(EXISTS "${X5_DRIVERS}/driver/tkl_audio")
    set(X5_DRIVERS "${X5_DRIVERS}/driver")
endif()
if(NOT EXISTS "${X5_DRIVERS}/tkl_audio/libs/X5")
    set(PLATFORM_CHIP Raspberry_Pi)
endif()

# Windows Git can check out the libasound.so symlink as its target name.
# TuyaOpen configures the platform in a second CMake invocation. Prepend
# a private link directory to that invocation only, via the project's
# generated build parameters. No platform files need to be rewritten.
set(X5_ALSA_DIR "${X5_DRIVERS}/tkl_audio/libs/${PLATFORM_CHIP}/alsa")
set(X5_ASOUND "${X5_ALSA_DIR}/libasound.so")
if(EXISTS "${X5_ASOUND}" AND NOT IS_SYMLINK "${X5_ASOUND}")
    file(SIZE "${X5_ASOUND}" X5_ASOUND_SIZE)
    if(X5_ASOUND_SIZE LESS 128)
        file(READ "${X5_ASOUND}" X5_ASOUND_TARGET)
        string(STRIP "${X5_ASOUND_TARGET}" X5_ASOUND_TARGET)
        if(NOT X5_ASOUND_TARGET MATCHES "^libasound[.]so[.][0-9.]+$")
            message(FATAL_ERROR "Unexpected ALSA link target in ${X5_ASOUND}")
        endif()
        file(MAKE_DIRECTORY "${TOP_BINARY_DIR}/x5-libs")
        configure_file("${X5_ALSA_DIR}/${X5_ASOUND_TARGET}" "${TOP_BINARY_DIR}/x5-libs/libasound.so" COPYONLY)
        function(x5_prepend_link_directory)
            set(params "${TOP_BINARY_DIR}/build/build_param.cmake")
            if(NOT EXISTS "${params}")
                message(FATAL_ERROR "TuyaOpen did not generate ${params}")
            endif()
            file(APPEND "${params}" "\nlink_directories(BEFORE [==[${TOP_BINARY_DIR}/x5-libs]==])\n")
        endfunction()
        cmake_language(DEFER CALL x5_prepend_link_directory)
    endif()
endif()
