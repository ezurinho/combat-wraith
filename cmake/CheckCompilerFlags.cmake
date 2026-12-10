# Check the per-compiler warning flags with no compiler present.
#
#     cmake -P cmake/CheckCompilerFlags.cmake
#
# wraith_flags_for() is the same function the build calls, so a flag in the wrong
# list fails here on Linux before a Windows build sees it. The script prints the
# three lists and stops with FATAL_ERROR (exit code 1) on the first problem.

cmake_minimum_required(VERSION 3.21)

include("${CMAKE_CURRENT_LIST_DIR}/CompilerFlags.cmake")

set(wraith_problems "")

foreach(compiler_id MSVC GNU Clang)
    wraith_flags_for(${compiler_id} flags)
    message(STATUS "${compiler_id}: ${flags}")

    if(NOT flags)
        list(APPEND wraith_problems "${compiler_id} list is empty")
    endif()

    if(compiler_id STREQUAL "MSVC")
        foreach(flag IN LISTS flags)
            if(NOT flag MATCHES "^/")
                list(APPEND wraith_problems "MSVC list holds a gcc flag: ${flag}")
            endif()
        endforeach()
        if(NOT "/W4" IN_LIST flags)
            list(APPEND wraith_problems "the MSVC list lost /W4")
        endif()
    else()
        foreach(flag IN LISTS flags)
            if(NOT flag MATCHES "^-")
                list(APPEND wraith_problems "${compiler_id} list holds an MSVC flag: ${flag}")
            endif()
        endforeach()
        if(NOT "-Wall" IN_LIST flags)
            list(APPEND wraith_problems "the ${compiler_id} list lost -Wall")
        endif()
        if(NOT "-Wextra" IN_LIST flags)
            list(APPEND wraith_problems "the ${compiler_id} list lost -Wextra")
        endif()
    endif()
endforeach()

if(wraith_problems)
    foreach(problem IN LISTS wraith_problems)
        message(SEND_ERROR "FAIL ${problem}")
    endforeach()
    message(FATAL_ERROR "compiler flags: ${wraith_problems}")
endif()

# A second caller needs the lists as data, not as prose. The workflow check in
# tools/check_workflow_flags.py passes this variable and reads the file, so the
# three lists keep one owner instead of a copy in each tool.
if(WRAITH_FLAGS_OUT)
    set(wraith_export "")
    foreach(compiler_id MSVC GNU Clang)
        wraith_flags_for(${compiler_id} flags)
        string(APPEND wraith_export "${compiler_id}=${flags}\n")
    endforeach()
    file(WRITE "${WRAITH_FLAGS_OUT}" "${wraith_export}")
    message(STATUS "compiler flags: wrote the three lists to ${WRAITH_FLAGS_OUT}")
endif()

message(STATUS "compiler flags: each list holds only flags its compiler reads")
