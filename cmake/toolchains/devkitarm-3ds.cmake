set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR armv6k)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_EXECUTABLE_SUFFIX ".elf")

set(THREEDS_TARGET_3DS ON CACHE BOOL "Build for Nintendo 3DS homebrew")

if(NOT DEFINED ENV{DEVKITPRO})
    message(FATAL_ERROR "DEVKITPRO is not set. Install devkitPro and open a shell with its environment configured.")
endif()

file(TO_CMAKE_PATH "$ENV{DEVKITPRO}" DEVKITPRO)
set(DEVKITPRO "${DEVKITPRO}" CACHE PATH "devkitPro root")

if(DEFINED ENV{DEVKITARM})
    file(TO_CMAKE_PATH "$ENV{DEVKITARM}" DEVKITARM)
else()
    set(DEVKITARM "${DEVKITPRO}/devkitARM")
endif()
set(DEVKITARM "${DEVKITARM}" CACHE PATH "devkitARM root")

find_program(THREEDS_C_COMPILER arm-none-eabi-gcc PATHS "${DEVKITARM}/bin" NO_DEFAULT_PATH)
find_program(THREEDS_CXX_COMPILER arm-none-eabi-g++ PATHS "${DEVKITARM}/bin" NO_DEFAULT_PATH)
find_program(THREEDS_AR arm-none-eabi-ar PATHS "${DEVKITARM}/bin" NO_DEFAULT_PATH)
find_program(THREEDS_RANLIB arm-none-eabi-ranlib PATHS "${DEVKITARM}/bin" NO_DEFAULT_PATH)

if(NOT THREEDS_C_COMPILER OR NOT THREEDS_CXX_COMPILER OR NOT THREEDS_AR OR NOT THREEDS_RANLIB)
    message(FATAL_ERROR "devkitARM compiler tools were not found in ${DEVKITARM}/bin.")
endif()

set(CMAKE_C_COMPILER "${THREEDS_C_COMPILER}" CACHE FILEPATH "3DS C compiler")
set(CMAKE_CXX_COMPILER "${THREEDS_CXX_COMPILER}" CACHE FILEPATH "3DS C++ compiler")
set(CMAKE_AR "${THREEDS_AR}" CACHE FILEPATH "3DS archiver")
set(CMAKE_RANLIB "${THREEDS_RANLIB}" CACHE FILEPATH "3DS ranlib")

set(CMAKE_FIND_ROOT_PATH
    "${DEVKITARM}"
    "${DEVKITPRO}/libctru"
    "${DEVKITPRO}/portlibs/3ds"
)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

add_compile_options(
    -march=armv6k
    -mtune=mpcore
    -mfloat-abi=hard
    -mtp=soft
    -mword-relocations
    -ffunction-sections
    -fdata-sections
)

add_link_options(
    -specs=3dsx.specs
    -march=armv6k
    -mtune=mpcore
    -mfloat-abi=hard
    -mtp=soft
    -Wl,--gc-sections
)

include_directories(SYSTEM
    "${DEVKITPRO}/libctru/include"
    "${DEVKITPRO}/portlibs/3ds/include"
)

link_directories(
    "${DEVKITPRO}/libctru/lib"
    "${DEVKITPRO}/portlibs/3ds/lib"
)
