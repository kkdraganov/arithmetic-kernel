# Builds calc.ko with Kbuild. Sources are copied to the build directory so
# Kbuild's output stays out of the source tree. Override with -DKERNEL_DIR=...

execute_process(
    COMMAND uname -r
    OUTPUT_VARIABLE KERNEL_RELEASE
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

set(KERNEL_DIR "/lib/modules/${KERNEL_RELEASE}/build"
    CACHE PATH "Kernel build directory (must contain a configured kernel Makefile)")

if(NOT EXISTS "${KERNEL_DIR}/Makefile")
    message(WARNING
        "Kernel build directory not found: ${KERNEL_DIR}\n"
        "Install the headers (e.g. `sudo apt install linux-headers-${KERNEL_RELEASE}`) "
        "or pass -DKERNEL_DIR=... . Skipping the kernel module.")
    return()
endif()

find_program(KBUILD_MAKE NAMES make gmake)
if(NOT KBUILD_MAKE)
    message(FATAL_ERROR "GNU make is required to build the kernel module")
endif()

set(KMOD_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/kbuild")
set(KMOD_SOURCES calc.c Kbuild)
file(MAKE_DIRECTORY "${KMOD_BUILD_DIR}")

set(KMOD_COPIED_SOURCES)
foreach(src IN LISTS KMOD_SOURCES)
    add_custom_command(
        OUTPUT "${KMOD_BUILD_DIR}/${src}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/${src}" "${KMOD_BUILD_DIR}/${src}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${src}"
        VERBATIM
    )
    list(APPEND KMOD_COPIED_SOURCES "${KMOD_BUILD_DIR}/${src}")
endforeach()

set(KMOD_MAKE_ARGS
    -C "${KERNEL_DIR}"
    "M=${KMOD_BUILD_DIR}"
    "CALC_INCLUDE_DIR=${PROJECT_SOURCE_DIR}/include"
)

add_custom_command(
    OUTPUT "${KMOD_BUILD_DIR}/calc.ko"
    COMMAND ${KBUILD_MAKE} ${KMOD_MAKE_ARGS} modules
    DEPENDS ${KMOD_COPIED_SOURCES} "${PROJECT_SOURCE_DIR}/include/calc_ioctl.h"
    WORKING_DIRECTORY "${KMOD_BUILD_DIR}"
    COMMENT "Building kernel module calc.ko against ${KERNEL_DIR}"
    VERBATIM
)

add_custom_target(calc_module ALL DEPENDS "${KMOD_BUILD_DIR}/calc.ko")

add_custom_target(calc_module_clean
    COMMAND ${KBUILD_MAKE} ${KMOD_MAKE_ARGS} clean
    WORKING_DIRECTORY "${KMOD_BUILD_DIR}"
    COMMENT "Cleaning kernel module build"
    VERBATIM
)
