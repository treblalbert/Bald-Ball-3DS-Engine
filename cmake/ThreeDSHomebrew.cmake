function(threeds_require_tool out_var tool_name)
    find_program(${out_var} ${tool_name})
    if(NOT ${out_var})
        message(FATAL_ERROR "Required 3DS tool '${tool_name}' was not found. Check your devkitPro installation.")
    endif()
    set(${out_var} "${${out_var}}" PARENT_SCOPE)
endfunction()

function(threeds_add_3dsx target)
    set(options)
    set(one_value_args NAME DESCRIPTION AUTHOR ICON ROMFS)
    set(multi_value_args)
    cmake_parse_arguments(TDSE_3DSX "${options}" "${one_value_args}" "${multi_value_args}" ${ARGN})

    if(NOT TARGET ${target})
        message(FATAL_ERROR "threeds_add_3dsx target '${target}' does not exist")
    endif()

    if(NOT TDSE_3DSX_NAME)
        set(TDSE_3DSX_NAME "${target}")
    endif()
    if(NOT TDSE_3DSX_DESCRIPTION)
        set(TDSE_3DSX_DESCRIPTION "${target}")
    endif()
    if(NOT TDSE_3DSX_AUTHOR)
        set(TDSE_3DSX_AUTHOR "ThreeDSEngine")
    endif()

    threeds_require_tool(THREEDS_SMDHTOOL smdhtool)
    threeds_require_tool(THREEDS_3DSXTOOL 3dsxtool)

    if(NOT TDSE_3DSX_ICON)
        if(DEFINED DEVKITPRO)
            set(TDSE_3DSX_ICON "${DEVKITPRO}/libctru/default_icon.png")
        elseif(DEFINED ENV{DEVKITPRO})
            file(TO_CMAKE_PATH "$ENV{DEVKITPRO}" TDSE_3DSX_DEVKITPRO)
            set(TDSE_3DSX_ICON "${TDSE_3DSX_DEVKITPRO}/libctru/default_icon.png")
        endif()
    endif()

    if(NOT EXISTS "${TDSE_3DSX_ICON}")
        message(FATAL_ERROR "No SMDH icon was found. Pass ICON to threeds_add_3dsx or install libctru's default icon.")
    endif()

    set(smdh_file "${CMAKE_CURRENT_BINARY_DIR}/${target}.smdh")
    set(three_dsx_file "${CMAKE_CURRENT_BINARY_DIR}/${target}.3dsx")

    add_custom_command(
        OUTPUT "${smdh_file}"
        COMMAND "${THREEDS_SMDHTOOL}" --create "${TDSE_3DSX_NAME}" "${TDSE_3DSX_DESCRIPTION}" "${TDSE_3DSX_AUTHOR}" "${TDSE_3DSX_ICON}" "${smdh_file}"
        DEPENDS "${TDSE_3DSX_ICON}"
        VERBATIM
    )

    set(three_dsx_flags "--smdh=${smdh_file}")
    if(TDSE_3DSX_ROMFS)
        list(APPEND three_dsx_flags "--romfs=${TDSE_3DSX_ROMFS}")
    endif()

    add_custom_command(
        OUTPUT "${three_dsx_file}"
        COMMAND "${THREEDS_3DSXTOOL}" "$<TARGET_FILE:${target}>" "${three_dsx_file}" ${three_dsx_flags}
        DEPENDS ${target} "${smdh_file}"
        VERBATIM
    )

    add_custom_target(${target}_3dsx ALL DEPENDS "${three_dsx_file}")
endfunction()

function(threeds_compile_pica_shader target shader_source symbol_name)
    if(NOT TARGET ${target})
        message(FATAL_ERROR "threeds_compile_pica_shader target '${target}' does not exist")
    endif()

    threeds_require_tool(THREEDS_PICASSO picasso)
    threeds_require_tool(THREEDS_BIN2S bin2s)

    find_program(THREEDS_AS arm-none-eabi-as PATHS "${DEVKITARM}/bin" NO_DEFAULT_PATH)
    if(NOT THREEDS_AS)
        message(FATAL_ERROR "Required 3DS assembler 'arm-none-eabi-as' was not found in ${DEVKITARM}/bin.")
    endif()

    get_filename_component(shader_abs "${shader_source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    set(shader_bin "${CMAKE_CURRENT_BINARY_DIR}/${symbol_name}.shbin")
    set(shader_asm "${CMAKE_CURRENT_BINARY_DIR}/${symbol_name}.shbin.s")
    set(shader_obj "${CMAKE_CURRENT_BINARY_DIR}/${symbol_name}.shbin.o")
    set(shader_header "${CMAKE_CURRENT_BINARY_DIR}/${symbol_name}_shbin.h")

    add_custom_command(
        OUTPUT "${shader_bin}"
        COMMAND "${THREEDS_PICASSO}" -o "${shader_bin}" "${shader_abs}"
        DEPENDS "${shader_abs}"
        VERBATIM
    )

    add_custom_command(
        OUTPUT "${shader_asm}"
        COMMAND "${CMAKE_COMMAND}"
            "-DBIN2S_EXECUTABLE=${THREEDS_BIN2S}"
            "-DINPUT_FILE=${shader_bin}"
            "-DOUTPUT_FILE=${shader_asm}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Bin2S.cmake"
        DEPENDS "${shader_bin}"
        VERBATIM
    )

    add_custom_command(
        OUTPUT "${shader_obj}"
        COMMAND "${THREEDS_AS}" -o "${shader_obj}" "${shader_asm}"
        DEPENDS "${shader_asm}"
        VERBATIM
    )

    file(WRITE "${shader_header}"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "extern const uint8_t ${symbol_name}_shbin[];\n"
        "extern const uint32_t ${symbol_name}_shbin_size;\n"
    )

    set_source_files_properties("${shader_obj}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    target_sources(${target} PRIVATE "${shader_obj}")
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endfunction()
