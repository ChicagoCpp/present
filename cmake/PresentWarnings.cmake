# present_enable_warnings(<target>)
# A strict-but-practical warning set for our own code. Third-party and Qt
# headers are SYSTEM includes, so they don't contribute warnings.
function(present_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 /permissive- /utf-8 /Zc:__cplusplus
            $<$<BOOL:${PRESENT_WARNINGS_AS_ERRORS}>:/WX>)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor
            -Woverloaded-virtual -Wcast-align -Wimplicit-fallthrough
            $<$<BOOL:${PRESENT_WARNINGS_AS_ERRORS}>:-Werror>)
    endif()
endfunction()
