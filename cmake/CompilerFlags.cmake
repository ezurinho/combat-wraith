# Warning flags per compiler, in one place.
#
# cl.exe reads /W4 and rejects -Wextra. g++ and clang read -Wall and reject /W4.
# The lists used to sit inside if(MSVC) in CMakeLists.txt, where only a Windows
# build could catch a mistake.
#
# wraith_flags_for() is the only place that picks a list. The build calls it
# through wraith_apply_warnings(), and cmake/CheckCompilerFlags.cmake calls it
# from `cmake -P` with no compiler present.

set(WRAITH_FLAGS_MSVC /W4 /permissive- /utf-8 /EHsc)
set(WRAITH_FLAGS_GNU -Wall -Wextra)
set(WRAITH_FLAGS_CLANG -Wall -Wextra)

# Select the warning flags for one compiler id.
#   wraith_flags_for(MSVC flags)   -> flags = /W4 /permissive- /utf-8 /EHsc
function(wraith_flags_for compiler_id out_var)
    if(compiler_id STREQUAL "MSVC")
        set(${out_var} ${WRAITH_FLAGS_MSVC} PARENT_SCOPE)
    elseif(compiler_id MATCHES "Clang")
        set(${out_var} ${WRAITH_FLAGS_CLANG} PARENT_SCOPE)
    elseif(compiler_id STREQUAL "GNU")
        set(${out_var} ${WRAITH_FLAGS_GNU} PARENT_SCOPE)
    else()
        message(FATAL_ERROR "wraith_flags_for: unknown compiler id '${compiler_id}'")
    endif()
endfunction()

function(wraith_apply_warnings target)
    if(MSVC)
        set(compiler_id MSVC)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set(compiler_id Clang)
    else()
        set(compiler_id GNU)
    endif()
    # The CI job declares the list it expects. The build reads the declaration
    # here, so a wrong line fails at configure time instead of drifting from the
    # flags the compiler really gets.
    if(DEFINED ENV{WRAITH_FLAGS} AND NOT "$ENV{WRAITH_FLAGS}" STREQUAL "")
        if(NOT "$ENV{WRAITH_FLAGS}" STREQUAL "${compiler_id}")
            message(FATAL_ERROR
                "WRAITH_FLAGS is \"$ENV{WRAITH_FLAGS}\" but this build uses "
                "${compiler_id}. Fix the workflow line or the compiler.")
        endif()
    endif()
    wraith_flags_for(${compiler_id} flags)
    target_compile_options(${target} PRIVATE ${flags})
endfunction()
