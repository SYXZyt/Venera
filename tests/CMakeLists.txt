include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# Use the DLL runtime (/MD) chosen in the root CMakeLists, rather than GoogleTest's default /MT
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(venera_tests
    VnaTests.cpp
    LanguageTypeTests.cpp
)

target_link_libraries(venera_tests PRIVATE venera_core GTest::gtest_main)

target_compile_definitions(venera_tests PRIVATE
    VENERA_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    VENERA_COMPILER_PATH="$<TARGET_FILE:venera>"
)

# The .vna tests run the real compiler, so build it whenever the tests are built
add_dependencies(venera_tests venera)

# The list of .vna tests is read when the test runner starts, but CTest caches it until
# venera_tests.exe changes. Make VnaTests.cpp depend on every .vna file, so adding, removing
# or renaming one rebuilds the runner on the next build, and the new list shows up.
file(GLOB_RECURSE VENERA_VNA_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.vna")
set_source_files_properties(VnaTests.cpp PROPERTIES OBJECT_DEPENDS "${VENERA_VNA_TESTS}")

include(GoogleTest)
# PRE_TEST: list the tests when CTest runs, not as part of the build
# NO_PRETTY_VALUES: name .vna tests after the file (Vna/VnaTest.Compile/features_comments), not the full path
gtest_discover_tests(venera_tests
    DISCOVERY_MODE PRE_TEST
    NO_PRETTY_VALUES
)
