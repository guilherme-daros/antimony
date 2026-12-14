include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

if(ANTIMONY_BUILD_TESTS)
  add_executable(sb-types-tests types/TestTypes.cpp)
  target_link_libraries(sb-types-tests PRIVATE sb::types gtest_main)
  gtest_discover_tests(sb-types-tests)

  add_executable(sb-thread-pool-empty-tests types/TestThreadPoolEmpty.cpp)
  target_link_libraries(sb-thread-pool-empty-tests PRIVATE sb::types gtest_main)
  gtest_discover_tests(sb-thread-pool-empty-tests)

  add_executable(sb-meta-tests meta/TestMeta.cpp)
  target_link_libraries(sb-meta-tests PRIVATE sb::meta gtest_main)
  gtest_discover_tests(sb-meta-tests)

  add_executable(sb-container-tests container/TestContainer.cpp)
  target_link_libraries(sb-container-tests PRIVATE sb::container gtest_main)
  gtest_discover_tests(sb-container-tests)

  add_executable(sb-logger-tests
    logger/TestLevel.cpp
    logger/TestOutput.cpp
    logger/TestBuffer.cpp
    logger/TestTiming.cpp
    logger/TestDisable.cpp
    logger/TestSink.cpp
    logger/TestRecord.cpp
    logger/TestSerial.cpp
    logger/TestDictionary.cpp
    logger/TestUnlockedSend.cpp
    logger/TestAsync.cpp
    logger/TestDefer.cpp
    logger/TestGolden.cpp
  )
  target_link_libraries(sb-logger-tests PRIVATE sb::logger gtest_main)
  target_include_directories(sb-logger-tests PRIVATE ${CMAKE_SOURCE_DIR}/libs/logger/tools)
  gtest_discover_tests(sb-logger-tests)

  # Each of these must be rejected, with the message that explains why.
  function(add_compile_fail_test NAME DEFINE MESSAGE)
    set(includes "")
    foreach(lib types meta container logger)
      list(APPEND includes "-I${CMAKE_SOURCE_DIR}/libs/${lib}/include")
    endforeach()
    add_test(NAME compile-fail-${NAME}
      COMMAND ${CMAKE_CXX_COMPILER} -std=c++23 -fsyntax-only ${includes} -D${DEFINE}
        "${CMAKE_CURRENT_SOURCE_DIR}/logger/compile_fail/BadSinks.cpp")
    set_tests_properties(compile-fail-${NAME} PROPERTIES PASS_REGULAR_EXPRESSION "${MESSAGE}")
  endfunction()

  add_compile_fail_test(unknown-option UNKNOWN_OPTION "not a transport, encoding, delivery, platform or record size")
  add_compile_fail_test(two-transports TWO_TRANSPORTS "more than one transport")
  add_compile_fail_test(two-encodings TWO_ENCODINGS "more than one encoding")
  add_compile_fail_test(two-deliveries TWO_DELIVERIES "more than one delivery")
  add_compile_fail_test(option-without-sink OPTION_WITHOUT_SINK "the second argument must be a sink")
  add_compile_fail_test(long-domain LONG_DOMAIN "does not fit in the metadata")
  add_compile_fail_test(empty-buffer EMPTY_BUFFER "Size must be at least 1 byte")
  add_compile_fail_test(small-queue SMALL_QUEUE "the queue is too small for one record")
  add_compile_fail_test(bad-port BAD_PORT "Port needs static void write")

  function(add_lib_compile_fail_test NAME SOURCE DEFINE MESSAGE)
    set(includes "")
    foreach(lib types meta container)
      list(APPEND includes "-I${CMAKE_SOURCE_DIR}/libs/${lib}/include")
    endforeach()
    add_test(NAME compile-fail-${NAME}
      COMMAND ${CMAKE_CXX_COMPILER} -std=c++23 -fsyntax-only ${includes} -D${DEFINE}
        "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE}")
    set_tests_properties(compile-fail-${NAME} PROPERTIES PASS_REGULAR_EXPRESSION "${MESSAGE}")
  endfunction()

  add_lib_compile_fail_test(ring-of-one container/compile_fail/BadRings.cpp RING_OF_ONE "Capacity must be a power of 2, at least 2")
  add_lib_compile_fail_test(unsynced-bridge meta/compile_fail/BadBridges.cpp UNSYNCED "one type for each enumerator before Count")

  function(add_event_compile_fail_test NAME DEFINE MESSAGE)
    set(includes "")
    foreach(lib types meta container logger event)
      list(APPEND includes "-I${CMAKE_SOURCE_DIR}/libs/${lib}/include")
    endforeach()
    add_test(NAME compile-fail-event-${NAME}
      COMMAND ${CMAKE_CXX_COMPILER} -std=c++23 -fsyntax-only ${includes} -D${DEFINE}
        "${CMAKE_CURRENT_SOURCE_DIR}/event/compile_fail/BadBuses.cpp")
    set_tests_properties(compile-fail-event-${NAME} PROPERTIES PASS_REGULAR_EXPRESSION "${MESSAGE}")
  endfunction()

  add_event_compile_fail_test(view VIEW "a view would dangle while queued")
  add_event_compile_fail_test(reference REFERENCE "for a reference parameter use")
  add_event_compile_fail_test(unknown-option UNKNOWN_OPTION "not a delivery, platform, slot size, error handler or name")
  add_event_compile_fail_test(two-deliveries TWO_DELIVERIES "more than one delivery")
  add_event_compile_fail_test(empty-queue EMPTY_QUEUE "Slots must be at least 1")

  add_event_compile_fail_test(too-big TOO_BIG "do not fit in a slot")
  add_event_compile_fail_test(async-without-threads ASYNC_WITHOUT_THREADS "needs a platform with threads")

  add_executable(sb-event-tests event/TestEvent.cpp)
  target_link_libraries(sb-event-tests PRIVATE sb::event gtest_main)
  gtest_discover_tests(sb-event-tests)
endif()

if(ANTIMONY_BUILD_AMALGAMATE_TESTS)
  set(DIST_DIR "${CMAKE_SOURCE_DIR}/dist")

  function(add_amalgamate_test TARGET_NAME)
    add_executable(${TARGET_NAME} ${ARGN})
    target_include_directories(${TARGET_NAME} PRIVATE "${DIST_DIR}")
    target_compile_features(${TARGET_NAME} PRIVATE cxx_std_23)
    target_link_libraries(${TARGET_NAME} PRIVATE gtest_main Threads::Threads)
    gtest_discover_tests(${TARGET_NAME})
  endfunction()

  add_amalgamate_test(amalg-single-types amalgamate/TestSingleTypes.cpp)
  add_amalgamate_test(amalg-single-meta amalgamate/TestSingleMeta.cpp)
  add_amalgamate_test(amalg-single-container amalgamate/TestSingleContainer.cpp)
  add_amalgamate_test(amalg-single-logger amalgamate/TestSingleLogger.cpp)
  add_amalgamate_test(amalg-single-event amalgamate/TestSingleEvent.cpp)
  add_amalgamate_test(amalg-antimony-all amalgamate/TestAntimonyAll.cpp)
  add_amalgamate_test(amalg-mix-headers
    amalgamate/TestMixForward.cpp
    amalgamate/TestMixReverse.cpp
  )
  add_amalgamate_test(amalg-multi-tu
    amalgamate/TestMultiTuA.cpp
    amalgamate/TestMultiTuB.cpp
  )

  # Compile dist/decoder.cpp standalone with NO libs/ include dirs
  add_executable(decoder-standalone "${DIST_DIR}/decoder.cpp")
  target_compile_features(decoder-standalone PRIVATE cxx_std_23)

  if(TARGET DeferApp)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(
      NAME amalg-defer-e2e
      COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/amalgamate/verify_defer_e2e.py"
        --elf "$<TARGET_FILE:DeferApp>"
        --stripped "$<TARGET_FILE_DIR:DeferApp>/DeferApp_stripped"
        --decoder "$<TARGET_FILE:decoder-standalone>"
        --src "${CMAKE_SOURCE_DIR}/libs/logger/examples/DeferApp"
    )
  endif()
endif()
