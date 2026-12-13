add_executable(DeferApp Main.cpp)
target_link_libraries(DeferApp PRIVATE sb::logger)
if(ANTIMONY_BUILD_TOOLS)
    sb_logger_add_dictionary(DeferApp SOURCES ${CMAKE_CURRENT_SOURCE_DIR})
endif()

if(CMAKE_OBJCOPY)
    add_custom_command(
        TARGET DeferApp POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} --remove-section=sb_defmt --remove-section=sb_defmt_str --strip-all $<TARGET_FILE:DeferApp> $<TARGET_FILE_DIR:DeferApp>/DeferApp_stripped
        COMMENT "Generating stripped binary (DeferApp_stripped) without sb_defmt/sb_defmt_str sections"
    )
endif()
