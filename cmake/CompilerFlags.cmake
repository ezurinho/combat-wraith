# Warning flags per compiler, in one place.
#
# cl.exe reads /W4 and rejects -Wextra. g++ and clang read -Wall and reject /W4.
# The lists used to sit inside if(MSVC) in CMakeLists.txt, where only a Windows
# build could catch a mistake. tools/test_compiler_flags.py reads this file on
# Linux and checks that no flag crossed over.

set(WRAITH_FLAGS_MSVC /W4 /permissive- /utf-8 /EHsc)
set(WRAITH_FLAGS_GNU -Wall -Wextra)
set(WRAITH_FLAGS_CLANG -Wall -Wextra)

function(wraith_apply_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE ${WRAITH_FLAGS_MSVC})
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE ${WRAITH_FLAGS_CLANG})
    else()
        target_compile_options(${target} PRIVATE ${WRAITH_FLAGS_GNU})
    endif()
endfunction()
