
cmake_minimum_required(VERSION 3.16)

project(TaskManager LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# Общие текстовые утилиты (UTF-8, кириллица)
add_library(text_utils STATIC src/text_utils.cpp)
target_include_directories(text_utils PUBLIC include)

# Storage tests
add_executable(storage_test
    src/task.cpp
    src/storage.cpp
    tests/storage_test.cpp
)

target_link_libraries(storage_test PRIVATE text_utils)
target_include_directories(storage_test PRIVATE
    include
    third_party
)

# Search tests
add_executable(search_test
    src/task.cpp
    src/search.cpp
    tests/search_test.cpp
)

target_link_libraries(search_test PRIVATE text_utils)
target_include_directories(search_test PRIVATE
    include
)

# Sorting tests
add_executable(sorting_test
    src/task.cpp
    src/sorting.cpp
    tests/sorting_test.cpp
)

target_link_libraries(sorting_test PRIVATE text_utils)
target_include_directories(sorting_test PRIVATE
    include
)


# Filters tests
add_executable(filters_test
    src/task.cpp
    src/filters.cpp
    tests/filters_test.cpp
)

target_link_libraries(filters_test PRIVATE text_utils)
target_include_directories(filters_test PRIVATE
    include
)

# Enable CTest
enable_testing()

# Register tests
add_test(NAME storage_test COMMAND storage_test)
add_test(NAME search_test COMMAND search_test)
add_test(NAME sorting_test COMMAND sorting_test)
add_test(NAME filters_test COMMAND filters_test)

add_executable(search_edge_cases_test
    src/task.cpp
    src/search.cpp
    tests/search_edge_cases_test.cpp
)

target_link_libraries(search_edge_cases_test PRIVATE text_utils)
target_include_directories(search_edge_cases_test PRIVATE
    include
)

add_test(NAME search_edge_cases_test COMMAND search_edge_cases_test)

add_executable(storage_edge_cases_test
    src/task.cpp
    src/storage.cpp
    tests/storage_edge_cases_test.cpp
)

target_link_libraries(storage_edge_cases_test PRIVATE text_utils)
target_include_directories(storage_edge_cases_test PRIVATE
    include
    third_party
)

add_test(
    NAME storage_edge_cases_test
    COMMAND storage_edge_cases_test
)


# Performance testing
add_executable(performance_test
    src/task.cpp
    src/search.cpp
    src/sorting.cpp
    tests/performance/performance_test.cpp
)

target_link_libraries(performance_test PRIVATE text_utils)
target_include_directories(performance_test PRIVATE
    include
)

# Text utils / Cyrillic tests
add_executable(text_utils_test
    src/task.cpp
    src/search.cpp
    src/sorting.cpp
    src/filters.cpp
    tests/text_utils_test.cpp
)

target_link_libraries(text_utils_test PRIVATE text_utils)

target_include_directories(text_utils_test PRIVATE
    include
)

add_test(NAME text_utils_test COMMAND text_utils_test)


# Data files tests (Role V): tests/data
add_executable(data_files_test
    src/task.cpp
    src/storage.cpp
    src/search.cpp
    src/sorting.cpp
    src/filters.cpp
    tests/data_files_test.cpp
)

target_link_libraries(data_files_test PRIVATE text_utils)

target_include_directories(data_files_test PRIVATE
    include
    third_party
)

target_compile_definitions(data_files_test PRIVATE
    TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
)

add_test(NAME data_files_test COMMAND data_files_test)
