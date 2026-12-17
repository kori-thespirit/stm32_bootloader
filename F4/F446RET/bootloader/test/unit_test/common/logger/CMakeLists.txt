add_library(logger STATIC  ${CMAKE_CURRENT_SOURCE_DIR}/logger.c)
target_include_directories(logger PUBLIC ./)
# Without LOGGER, logger_print() (LGE, LGW, ...) compiles to nothing
target_compile_definitions(logger PUBLIC LOGGER)
