# tests/CMakeLists.txt

find_package(Qt6 6.5 REQUIRED COMPONENTS Test)

# astra_add_test(<name> <sources>...): one executable per unit under test.
function(astra_add_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE astra_lib Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 30)
endfunction()

astra_add_test(test_args unit/test_args.cpp)
astra_add_test(test_config unit/test_config.cpp)
