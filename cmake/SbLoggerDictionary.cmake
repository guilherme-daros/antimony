# sb_logger_add_dictionary(<target> SOURCES <dir>...)
#
# After <target> links, writes <target>.sbdict beside it: what `decoder --dict` needs to read that build's binary logs.
# SOURCES are the folders holding the files that log. When cross-compiling, or without ANTIMONY_BUILD_TOOLS, set
# SB_LOGGER_DECODER to a decoder built for this machine.
function(sb_logger_add_dictionary target)
  cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
  if(NOT ARG_SOURCES)
    message(FATAL_ERROR "sb_logger_add_dictionary(${target}): SOURCES is required")
  endif()

  if(SB_LOGGER_DECODER)
    set(decoder "${SB_LOGGER_DECODER}")
  elseif(TARGET decoder AND NOT CMAKE_CROSSCOMPILING)
    set(decoder "$<TARGET_FILE:decoder>")
    add_dependencies(${target} decoder)
  else()
    message(FATAL_ERROR "sb_logger_add_dictionary(${target}): set SB_LOGGER_DECODER to a decoder for the host")
  endif()

  set(sources "")
  foreach(dir IN LISTS ARG_SOURCES)
    get_filename_component(absolute "${dir}" ABSOLUTE)
    list(APPEND sources --src "${absolute}")
  endforeach()

  add_custom_command(
    TARGET ${target} POST_BUILD
    COMMAND "${decoder}" --elf "$<TARGET_FILE:${target}>" ${sources} --write-dict "$<TARGET_FILE:${target}>.sbdict"
    COMMENT "Writing the log dictionary for ${target}"
    VERBATIM
  )
endfunction()
