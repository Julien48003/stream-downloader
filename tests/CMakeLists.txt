set(YTD_TESTS
    test_formatting
    test_url
    test_settings
    test_history
    test_task
    test_metadata
    test_manager
    test_http_engine
)

foreach(_test IN LISTS YTD_TESTS)
    add_executable(${_test} "${_test}.cpp")
    target_link_libraries(${_test} PRIVATE ytd_core Qt6::Test)
    target_include_directories(${_test} PRIVATE "${CMAKE_SOURCE_DIR}/include")

    if(MSVC)
        target_compile_options(${_test} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /MP)
    endif()

    add_test(NAME ${_test} COMMAND ${_test})
    set_tests_properties(${_test} PROPERTIES
        TIMEOUT 90
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${YTD_QT_BIN_DIR}"
    )
endforeach()
