add_library(combined-session STATIC session.cpp)
target_link_libraries(combined-session PUBLIC oblivion-session)

if (BUILD_OPENMW)
    target_link_libraries(openmw combined-session)
endif()
