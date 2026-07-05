# ============================================================
# ftdude - CMake-Build (Windows / Linux / Raspberry Pi aarch64)
#
# FTDI-SDKs wie im ft4222-Projekt DANEBEN ablegen:
#   Windows (MSVC):
#     ft4222/libft4222.h + ft4222/windows/dll/{amd64,x86}/...
#     ftd2xx/ftd2xx.h    + ftd2xx/win/{AMD64,x86}/...
#     cmake -S . -B build -A x64  &&  cmake --build build --config Debug
#   Linux / Pi: FTDI D2XX + LibFT4222 installieren (Header nach /usr/local/include,
#     .so nach /usr/local/lib). Dann:  cmake -S . -B build  &&  cmake --build build
#     Liegt FTDI woanders: -DFT4222_ROOT=/pfad setzen.
#
# Reiner Syntax-Check ohne SDK:  gcc -Isrc -Icheck -fsyntax-only src/**/*.c
# ============================================================
cmake_minimum_required(VERSION 3.15)
project(ftdude C)
set(CMAKE_C_STANDARD 11)

file(GLOB SRC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/prog/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/spi/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ftdi/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/swd/*.c)

add_executable(ftdude ${SRC})
target_include_directories(ftdude PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(WIN32)
    target_include_directories(ftdude PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/ft4222"
        "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx")
    target_compile_definitions(ftdude PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(FT4222_LIB "${CMAKE_CURRENT_SOURCE_DIR}/ft4222/windows/dll/amd64/LibFT4222.lib")
        set(FT4222_DLL "${CMAKE_CURRENT_SOURCE_DIR}/ft4222/windows/dll/amd64/LibFT4222-64.dll")
        set(FTD2XX_LIB "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx/win/AMD64/ftd2xx.lib")
        set(FTD2XX_DLL "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx/win/AMD64/ftd2xx.dll")
    else()
        set(FT4222_LIB "${CMAKE_CURRENT_SOURCE_DIR}/ft4222/windows/dll/x86/LibFT4222.lib")
        set(FT4222_DLL "${CMAKE_CURRENT_SOURCE_DIR}/ft4222/windows/dll/x86/LibFT4222.dll")
        set(FTD2XX_LIB "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx/win/x86/ftd2xx.lib")
        set(FTD2XX_DLL "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx/win/x86/ftd2xx.dll")
    endif()
    target_link_libraries(ftdude PRIVATE "${FT4222_LIB}" "${FTD2XX_LIB}")
    add_custom_command(TARGET ftdude POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FT4222_DLL}" "$<TARGET_FILE_DIR:ftdude>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FTD2XX_DLL}" "$<TARGET_FILE_DIR:ftdude>"
        COMMENT "Kopiere LibFT4222/ftd2xx DLLs neben die EXE")
else()
    # Linux / Raspberry Pi (aarch64)
    find_package(Threads REQUIRED)
    target_compile_definitions(ftdude PRIVATE _DEFAULT_SOURCE)   # nanosleep in util.h
    target_include_directories(ftdude PRIVATE /usr/local/include "${FT4222_ROOT}/include" "${FT4222_ROOT}")
    find_library(FT4222_LIB NAMES ft4222 PATHS /usr/local/lib "${FT4222_ROOT}" "${FT4222_ROOT}/build")
    find_library(FTD2XX_LIB NAMES ftd2xx PATHS /usr/local/lib "${FT4222_ROOT}" "${FT4222_ROOT}/build")
    if(NOT FT4222_LIB OR NOT FTD2XX_LIB)
        message(FATAL_ERROR "libft4222/libftd2xx nicht gefunden. FTDI-Release installieren oder -DFT4222_ROOT=... setzen.")
    endif()
    target_link_libraries(ftdude PRIVATE "${FT4222_LIB}" "${FTD2XX_LIB}" Threads::Threads ${CMAKE_DL_LIBS})
endif()

# ------------------------------------------------------------
# Unit tests (CTest). Baut ohne FTDI-SDK -- nur cli.c.
#   cmake --build build           # baut ftdude + cli_test
#   ctest --test-dir build        # fuehrt die Unit-Tests aus
# ------------------------------------------------------------
enable_testing()
add_executable(cli_test test/cli_test.c src/common/cli.c)
target_include_directories(cli_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(WIN32)
    target_compile_definitions(cli_test PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME cli_parse_memspec COMMAND cli_test)
