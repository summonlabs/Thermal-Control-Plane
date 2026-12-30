# One program for each subject of the README. Every case makes its files in a folder nobody else
# uses (scratch.hpp). No case has a time limit.
foreach(subject IN ITEMS quantity limits evidence headroom policy isolation recovery interlocks
                         authority directives coordination audit bounds store faults concurrency
                         model tool examples report)
    set(contract_target test_contract_${subject})
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${contract_target}.cpp")
        continue()
    endif()
    if((subject STREQUAL "tool" AND NOT TARGET tcp_cli) OR
       (subject STREQUAL "examples" AND NOT TARGET tcplane_example_durable_session) OR
       (subject STREQUAL "report" AND NOT TARGET tcplane_bench))
        continue()
    endif()
    add_executable(${contract_target} ${contract_target}.cpp end_children.cpp)
    target_link_libraries(${contract_target} PRIVATE tcplane_test_support)
    target_link_libraries(${contract_target} PRIVATE $<BUILD_INTERFACE:tcplane_warnings>)
    tcplane_link_asan_runtime(${contract_target})
    foreach(program IN ITEMS tcp_cli tcplane_bench tcplane_example_assess_facility
                             tcplane_example_derating_and_recovery
                             tcplane_example_stale_evidence_refusal
                             tcplane_example_durable_session)
        if(TARGET ${program})
            string(TOUPPER "PROGRAM_${program}" program_name)
            target_compile_definitions(${contract_target} PRIVATE
                "${program_name}=\"$<TARGET_FILE:${program}>\"")
            add_dependencies(${contract_target} ${program})
        endif()
    endforeach()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/run/${subject}")
    add_test(NAME ${contract_target} COMMAND ${contract_target}
             WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/run/${subject}")
    set_tests_properties(${contract_target} PROPERTIES TIMEOUT 0)
endforeach()
