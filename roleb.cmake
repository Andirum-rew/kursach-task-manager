# ===== Role B: граф зависимостей, BST, статистика =====
enable_testing()

add_library(roleb_core
    src/dependency_graph.cpp
    src/bst.cpp
    src/statistics.cpp
)
target_include_directories(roleb_core PUBLIC include)
if(MSVC)
    target_compile_options(roleb_core PUBLIC /utf-8)
endif()

foreach(t dependency_graph bst statistics)
    add_executable(${t}_test tests/${t}_test.cpp)
    target_link_libraries(${t}_test PRIVATE roleb_core)
    add_test(NAME ${t}_test COMMAND ${t}_test)
endforeach()
