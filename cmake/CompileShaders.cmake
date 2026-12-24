# Compile GLSL sources to SPIR-V with glslangValidator.
# Usage:
#   vre_compile_shaders(TARGET shaders_target SHADER_DIR ${CMAKE_SOURCE_DIR}/shaders OUT_DIR ${CMAKE_BINARY_DIR}/shaders)

function(vre_compile_shaders)
  cmake_parse_arguments(ARG "" "TARGET;SHADER_DIR;OUT_DIR" "SOURCES;DEFINES" ${ARGN})
  find_program(GLSLANG_VALIDATOR glslangValidator
    HINTS
      "$ENV{VULKAN_SDK}/Bin"
      "$ENV{VULKAN_SDK}/bin"
      /usr/bin
      /usr/local/bin
  )
  if(NOT GLSLANG_VALIDATOR)
    message(FATAL_ERROR "glslangValidator not found. Install glslang-tools or the Vulkan SDK.")
  endif()

  file(MAKE_DIRECTORY ${ARG_OUT_DIR})
  set(SPV_OUTPUTS "")
  foreach(SRC ${ARG_SOURCES})
    get_filename_component(FNAME ${SRC} NAME)
    set(SPV ${ARG_OUT_DIR}/${FNAME}.spv)
    set(DEF_FLAGS "")
    foreach(D ${ARG_DEFINES})
      list(APPEND DEF_FLAGS "-D${D}")
    endforeach()
    add_custom_command(
      OUTPUT ${SPV}
      COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.3 ${DEF_FLAGS} -I${ARG_SHADER_DIR} -o ${SPV} ${SRC}
      DEPENDS ${SRC}
      COMMENT "SPIR-V ${FNAME}"
      VERBATIM
    )
    list(APPEND SPV_OUTPUTS ${SPV})
  endforeach()
  add_custom_target(${ARG_TARGET} ALL DEPENDS ${SPV_OUTPUTS})
endfunction()
