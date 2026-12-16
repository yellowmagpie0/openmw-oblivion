# The inspector needs the condition signatures even in an engine-free build.
add_library(oblivion-conditions STATIC
    aiconditions.cpp
    native_condition_functions.inc
    native_package_queries.inc
)
target_link_libraries(oblivion-conditions PUBLIC components)
