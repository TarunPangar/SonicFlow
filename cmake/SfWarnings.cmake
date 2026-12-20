# Strict warnings for engine code (production C).
function(sf_strict_warnings target)
  target_compile_options(${target} PRIVATE
    -Wall -Wextra -Wpedantic -Werror
    -Wshadow -Wconversion -Wsign-conversion -Wdouble-promotion
    -Wstrict-prototypes -Wmissing-prototypes -Wcast-qual
    -Wpointer-arith -Wundef -Wvla)
endfunction()

# Warnings for tests and tools: still -Werror, less noisy about float math.
function(sf_basic_warnings target)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wshadow -Wvla)
endfunction()
