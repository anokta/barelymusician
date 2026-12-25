set(CMAKE_FOLDER src)

include_directories(.)

function(add_barelymusician_target target_name)
  add_library(${target_name} STATIC
    barelymusician.cpp
    ${PROJECT_SOURCE_DIR}/include/barelymusician.h
  )
  target_include_directories(
    ${target_name} PUBLIC
    ${PROJECT_SOURCE_DIR}/include
  )
  target_compile_definitions(
    ${target_name} PUBLIC
    BARELY_EXPORT
  )
  if(MSVC)
    target_compile_options(
      ${target_name} PRIVATE
      /fp:fast
      $<$<CONFIG:RELEASE>: /O2>
    )
  else()
    target_compile_options(
      ${target_name} PRIVATE
      -ffast-math
      -fno-finite-math-only
      $<$<CONFIG:RELEASE>: -O3 -fomit-frame-pointer>
    )
  endif()
  set_target_properties(
    ${target_name} PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
  )
  if("${target_name}" MATCHES "_mt$")
    set_target_properties(
      ${target_name} PROPERTIES
      MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
  endif()
endfunction()
add_barelymusician_target(barelymusician)
add_barelymusician_target(barelymusician_mt)

if(ENABLE_BENCHMARKS)
  add_executable(
    barelymusician_benchmark
    barelymusician_benchmark.cpp
  )
  target_link_libraries(
    barelymusician_benchmark
    barelymusician
    benchmark_main
  )
endif()

if(ENABLE_TESTS)
  add_executable(
    barelymusician_test
    barelymusician_test.cpp
  )
  target_link_libraries(
    barelymusician_test
    barelymusician
    gmock
    gtest_main
  )
  gtest_discover_tests(barelymusician_test)
endif()

function(barelymusician_target_sources)
  target_sources(barelymusician PRIVATE ${ARGN})
  target_sources(barelymusician_mt PRIVATE ${ARGN})
endfunction()

add_subdirectory(core)
add_subdirectory(dsp)
add_subdirectory(engine)

