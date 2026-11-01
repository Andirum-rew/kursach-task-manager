
cmake_minimum_required(VERSION 3.16)

project(TaskManager LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Storage tests
add_executable(storage_test
    src/task.cpp
    src/storage.cpp
    tests/storage_test.cpp
)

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

target_include_directories(search_test PRIVATE
    include
)

# Sorting tests
add_executable(sorting_test
    src/task.cpp
    src/sorting.cpp
    tests/sorting_test.cpp
)

target_include_directories(sorting_test PRIVATE
    include
)


# Filters tests
add_executable(filters_test
    src/task.cpp
    src/filters.cpp
    tests/filters_test.cpp
)

target_include_directories(filters_test PRIVATE
    include
)