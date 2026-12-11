# cwonn: engram grid toy simulator (docs/spec.md), a cwoagc application.
#
#   cmake -S . -B build -DCWOAGC=/path/to/cwoagc
#   cmake --build build                  # builds bin/cwonn, lib/libcli.a
#   cmake --build build --target check   # builds and runs the tests
# scripts/build wraps these steps.
cmake_minimum_required(VERSION 3.16)
project(cwonn NONE)
enable_testing()

find_program(_cwoagc cwoagc HINTS $ENV{HOME}/opt/cwoagc/bin)
if(NOT _cwoagc)
    set(_cwoagc cwoagc)
endif()
find_program(_clang clang)
if(NOT _clang)
    set(_clang clang)
endif()
find_program(_ar ar)
if(NOT _ar)
    set(_ar ar)
endif()
set(CWOAGC ${_cwoagc} CACHE FILEPATH "the cwoagc driver")
set(CWO_CC ${_clang} CACHE FILEPATH "C compiler for the vendored CLI library")
set(CWO_AR ${_ar} CACHE FILEPATH "archiver for the vendored CLI library")
set(CWO_LIBDIR "" CACHE PATH
    "directory with libcwort.a and libcwostd.a (empty: installed driver)")

# Each module is src/<name>.cwh (declarations) + src/<name>.cwo (code).
set(APP_MODULES check bytebuf satmath rng net topo sim netfile task learn trace)
set(APP_TESTS satmath rng_file wave topo learn)

add_custom_target(check COMMAND ${CMAKE_CTEST_COMMAND}
    --output-on-failure USES_TERMINAL)

set(_libs "")
if(CWO_LIBDIR)
    set(_libs --lib-dir ${CWO_LIBDIR})
endif()
set(_src ${CMAKE_SOURCE_DIR}/src)
set(_vend ${CMAKE_SOURCE_DIR}/vendor/cli)
set(_objdir ${CMAKE_BINARY_DIR}/obj)
set(_bindir ${CMAKE_SOURCE_DIR}/bin)
set(_libdir ${CMAKE_SOURCE_DIR}/lib)

# Vendored libs/cli parser (C), compiled here because it is not installed.
set(_cli_lib ${_libdir}/libcli.a)
set(_cli_objs "")
foreach(c cli cli_text cwoconfig cli_bind)
    add_custom_command(OUTPUT ${_objdir}/cli_${c}.o
        COMMAND ${CMAKE_COMMAND} -E make_directory ${_objdir}
        COMMAND ${CWO_CC} -O2 -DCLI_LABEL_SIZE=96 -c ${_vend}/${c}.c
            -o ${_objdir}/cli_${c}.o
        DEPENDS ${_vend}/${c}.c)
    list(APPEND _cli_objs ${_objdir}/cli_${c}.o)
endforeach()
add_custom_command(OUTPUT ${_cli_lib}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${_libdir}
    COMMAND ${CWO_AR} rcs ${_cli_lib} ${_cli_objs}
    DEPENDS ${_cli_objs})

set(_headers "")
foreach(m ${APP_MODULES})
    list(APPEND _headers ${_src}/${m}.cwh)
endforeach()

function(cwo_object var source name)
    set(_o ${_objdir}/${name}.o)
    add_custom_command(OUTPUT ${_o}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${_objdir}
        COMMAND ${CWOAGC} ${_libs} -c -I ${_src} -I ${_vend} -o ${_o} ${source}
        DEPENDS ${source} ${_headers} ${_vend}/cli.cwh)
    set(${var} ${_o} PARENT_SCOPE)
endfunction()

set(_mod_objs "")
foreach(m ${APP_MODULES})
    cwo_object(_o ${_src}/${m}.cwo ${m})
    list(APPEND _mod_objs ${_o})
endforeach()
cwo_object(_main_obj ${_src}/main.cwo main)
set(_out ${_bindir}/cwonn)
add_custom_command(OUTPUT ${_out}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${_bindir}
    COMMAND ${CWOAGC} ${_libs} --link-arg ${_cli_lib} -o ${_out}
        ${_main_obj} ${_mod_objs}
    DEPENDS ${_main_obj} ${_mod_objs} ${_cli_lib})
add_custom_target(app ALL DEPENDS ${_out})

# Tests are built only by the check target.
set(_test_exes "")
foreach(t ${APP_TESTS})
    set(_texe ${CMAKE_BINARY_DIR}/run_${t})
    cwo_object(_tobj ${CMAKE_SOURCE_DIR}/tests/run_${t}.cwo test_${t})
    add_custom_command(OUTPUT ${_texe}
        COMMAND ${CWOAGC} ${_libs} -o ${_texe} ${_tobj} ${_mod_objs}
        DEPENDS ${_tobj} ${_mod_objs})
    list(APPEND _test_exes ${_texe})
    add_test(NAME cwonn_${t} COMMAND ${_texe})
endforeach()
add_custom_target(cwonn_tests DEPENDS ${_test_exes})
set_target_properties(cwonn_tests PROPERTIES EXCLUDE_FROM_ALL TRUE)
add_dependencies(check cwonn_tests)
