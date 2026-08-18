function(cuereel_set_warnings target)
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wshadow
        -Wno-unused-parameter
    )
endfunction()
