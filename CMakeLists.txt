cmake_minimum_required(VERSION 3.20)
project(cpp_under_the_hood LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")  # the posts measure at -O2

find_package(Threads REQUIRED)
enable_testing()

string(FIND "${CMAKE_CXX_FLAGS}" "-fsanitize" sanitize_pos)
string(FIND "${CMAKE_CXX_FLAGS}" "address" asan_pos)

function(add_program name source)
  add_executable(${name} ${source})
  target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/common)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(${name} PRIVATE Threads::Threads)
  if(sanitize_pos EQUAL -1)
    target_compile_definitions(${name} PRIVATE GLIBC_MALLOC)
  endif()
endfunction()

# Checks its own claims and exits non-zero on failure.
function(add_example name source)
  add_program(${name} ${source})
  add_test(NAME ${name} COMMAND ${name})
endfunction()

# Broken on purpose. With ASan, the test passes when the expected report appears.
function(add_trap name source expected)
  add_program(${name} ${source})
  if(NOT asan_pos EQUAL -1)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${expected}")
  endif()
endfunction()

add_example(stack_heap memory/stack_heap/stack_heap.cpp)
add_program(bench_stack_heap memory/stack_heap/bench_stack_heap.cpp)
add_trap(stack_overflow memory/stack_heap/traps/stack_overflow.cpp "stack-overflow")

if(sanitize_pos EQUAL -1)  # mallinfo2 describes glibc's heap, which sanitizers replace
  add_example(fragmentation memory/fragmentation/fragmentation.cpp)
endif()
add_program(frag_demo memory/fragmentation/frag_demo.cpp)

add_example(custom_allocators memory/custom_allocators/custom_allocators.cpp)
add_program(bench_allocators memory/custom_allocators/bench_allocators.cpp)

add_example(smart_pointers memory/smart_pointers/smart_pointers.cpp)
add_program(bench_shared_ptr memory/smart_pointers/bench_shared_ptr.cpp)
add_trap(double_owner memory/smart_pointers/traps/double_owner.cpp "attempting double-free")

add_program(bench_malloc memory/tcmalloc/bench_malloc.cpp)
add_program(rss_demo memory/tcmalloc/rss_demo.cpp)

add_example(cache_locality performance/cache_locality/cache_locality.cpp)
add_program(bench_cache_locality performance/cache_locality/bench_cache_locality.cpp)

add_example(move_semantics performance/move_semantics/move_semantics.cpp)
add_program(bench_move performance/move_semantics/bench_move.cpp)

add_example(virtual_functions performance/virtual_functions/virtual_functions.cpp)
add_program(bench_virtual performance/virtual_functions/bench_virtual.cpp)
add_trap(non_virtual_destructor performance/virtual_functions/traps/non_virtual_destructor.cpp
         "new-delete-type-mismatch|detected memory leaks")

add_program(bench_measuring performance/measuring/bench_measuring.cpp)

add_example(sales_report performance/profiling/sales_report.cpp)

add_example(at_vs_index performance/profiling/at_vs_index.cpp)
