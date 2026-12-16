add_library(oblivion-session STATIC
    boot/session.cpp
    boot/session.hpp
    boot/nativeframeclock.hpp
)
target_link_libraries(oblivion-session PUBLIC openmw-lib)
