set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(GTest REQUIRED CONFIG)

#
# Helper for creating LSP GTest executables.
#
function(add_lsp_gtest_executable target_name)
    add_executable(${target_name} ${ARGN})
    target_include_directories(${target_name}
        PRIVATE
        ${CMAKE_SOURCE_DIR}/../../src
        ../../src
    )
    target_link_libraries(${target_name}
        PRIVATE
        GTest::gtest
        GTest::gtest_main
        slang_warning_flags
        simdjson::simdjson
        PUBLIC
        slang_test_frontend_core
    )
    add_test(NAME "${target_name}" COMMAND ${target_name})
endfunction()

add_lsp_gtest_executable(test_lsp_transport
    test_lsp_transport.cpp
    ../../src/lsp/json_rpc.cpp
    ../../src/lsp/lsp_transport.cpp
)

add_lsp_gtest_executable(test_lsp_json_rpc
    test_json_rpc.cpp
    ../../src/lsp/json_rpc.cpp
)

add_lsp_gtest_executable(test_lsp_document_store
    test_document_store.cpp
    ../../src/lsp/document_store.cpp
    ../../src/lsp/json_rpc.cpp
)

add_lsp_gtest_executable(test_lsp_diagnostics
    test_diagnostics.cpp
    ../../src/lsp/diagnostics.cpp
    ../../src/lsp/document_store.cpp
    ../../src/lsp/json_rpc.cpp
    ../../src/lsp/lsp_transport.cpp
    ../../src/lsp/navigation.cpp
)

add_lsp_gtest_executable(test_lsp_navigation
    test_navigation.cpp
    ../../src/lsp/diagnostics.cpp
    ../../src/lsp/json_rpc.cpp
    ../../src/lsp/lsp_transport.cpp
    ../../src/lsp/navigation.cpp
)

add_lsp_gtest_executable(test_lsp_hover
    test_hover.cpp
    ../../src/lsp/diagnostics.cpp
    ../../src/lsp/hover.cpp
    ../../src/lsp/json_rpc.cpp
    ../../src/lsp/lsp_transport.cpp
    ../../src/lsp/navigation.cpp
)

add_lsp_gtest_executable(test_lsp_completion
    test_completion.cpp
    ../../src/lsp/completion.cpp
    ../../src/lsp/diagnostics.cpp
    ../../src/lsp/json_rpc.cpp
    ../../src/lsp/lsp_transport.cpp
    ../../src/lsp/navigation.cpp
)

add_lsp_gtest_executable(test_lsp_signature_help
    test_signature_help.cpp
    ../../src/lsp/diagnostics.cpp
    ../../src/lsp/json_rpc.cpp
    ../../src/lsp/lsp_transport.cpp
    ../../src/lsp/navigation.cpp
    ../../src/lsp/signature_help.cpp
)
