find_package(Qt6 6.7 REQUIRED COMPONENTS Test)
qt_add_executable(tst_pulse tst_pulse.cpp)
target_link_libraries(tst_pulse PRIVATE pulseui Qt6::Test)
add_test(NAME tst_pulse COMMAND tst_pulse)
