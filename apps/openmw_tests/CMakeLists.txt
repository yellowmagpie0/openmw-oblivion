include_directories(SYSTEM ${GTEST_INCLUDE_DIRS})
include_directories(SYSTEM ${GMOCK_INCLUDE_DIRS})

file(GLOB UNITTEST_SRC_FILES
    main.cpp

    options.cpp
    testsession.cpp
    testinventoryhotkeys.cpp
    testnativeframeclock.cpp

    mwinput/testruntime.cpp

    mwstate/testsaveadmission.cpp

    mwworld/teststore.cpp
    mwworld/testduration.cpp
    mwworld/testfailedaction.cpp
    mwworld/testoblivionactorstats.cpp
    mwworld/testoblivionenvironmentalfire.cpp
    mwworld/testoblivionworld.cpp
    mwworld/testoblivionmaptravel.cpp
    mwworld/oblivionworldfixture.cpp
    mwworld/testoblivionparalysis.cpp
    mwworld/testoblivionskilltraining.cpp
    mwworld/testoblivionlooseweapon.cpp
    mwworld/testoblivioncombatdata.cpp
    mwworld/testoblivionmagicrecords.cpp
    mwworld/testoblivioncombatmagic.cpp
    mwworld/testoblivioninstalledmagic.cpp
    mwworld/testoblivionarrowrecovery.cpp
    mwworld/testoblivionnativeidle.cpp
    mwworld/testoblivioncombat.cpp
    mwworld/testoblivionai.cpp
    mwworld/testoblivionownership.cpp
    mwworld/testobliviondialogue.cpp
    mwworld/testoblivionpathgridstore.cpp
    mwworld/testoblivionprofileservices.cpp
    mwworld/testtimestamp.cpp
    mwworld/testptr.cpp
    mwworld/testpreparedsaverecords.cpp
    mwworld/testweather.cpp
    mwworld/testworldspaceutils.cpp

    mwdialogue/testkeywordsearch.cpp

    mwsound/testnativeaudio.cpp
    mwsound/testruntime.cpp

    mwphysics/testprojectilesweep.cpp
    mwphysics/testtrigger.cpp
    mwphysics/testactorbounds.cpp
    mwphysics/testactorplacement.cpp
    mwphysics/testactorragdoll.cpp
    mwphysics/testoblivionragdoll.cpp

    mwrender/testgroundcover.cpp
    mwrender/testtes4facegen.cpp
    mwrender/testphysicalpose.cpp
    mwrender/testnativeidle.cpp
    mwrender/testoblivionarrowgeometry.cpp
    mwrender/testobliviondropplacement.cpp
    mwrender/testoblivionattachment.cpp
    mwrender/testoblivioneffectshader.cpp
    mwrender/testpreparedobjects.cpp
    mwrender/testruntimeviewer.cpp
    mwrender/testsky.cpp

    mwgui/tooltips.cpp
    mwgui/questbearing.cpp
    mwgui/weightedsearch.cpp

    mwlua/teststatscache.cpp

    mwscript/testscripts.cpp
)

if (MSVC)
    # these TUs take a lot of memory for codegen
    # in CI, they often go over the 8GB memory limit if another cl.exe is running at the same time
    # this option (make sure you're not looking at the docs for the identically-named linker option) stops four codegen threads being spun off
    # it hurts build time ~33% to enable this unnecessarily, though, so target it to the hungriest boys
    set_source_files_properties(
        mwworld/teststore.cpp
        PROPERTIES
        COMPILE_OPTIONS /cgthreads1
    )
endif()

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # GCC retries these large TUs after exceeding its debug variable
    # tracking budget. Keep line/debug information and sanitizer instrumentation
    # while avoiding that repeated assignment-tracking pass.
    set_property(SOURCE mwworld/teststore.cpp mwworld/testoblivionworld.cpp
        APPEND PROPERTY COMPILE_OPTIONS -fno-var-tracking-assignments)
endif()

source_group(apps\\openmw-tests FILES ${UNITTEST_SRC_FILES})

openmw_add_executable(openmw-tests ${UNITTEST_SRC_FILES})

target_link_libraries(openmw-tests
    GTest::GTest
    GMock::GMock
    openmw-lib
    combined-session
)

# Fix for not visible pthreads functions for linker with glibc 2.15
if (UNIX AND NOT APPLE)
    target_link_libraries(openmw-tests ${CMAKE_THREAD_LIBS_INIT})
endif()

if (WIN32)
    target_sources(openmw-tests PRIVATE ${CMAKE_SOURCE_DIR}/files/windows/other-apps.manifest)
endif()

if (BUILD_WITH_CODE_COVERAGE)
    target_compile_options(openmw-tests PRIVATE --coverage)
    target_link_libraries(openmw-tests gcov)
endif()

target_compile_definitions(openmw-tests
    PRIVATE OPENMW_DATA_DIR=u8"${CMAKE_CURRENT_BINARY_DIR}/data"
            OPENMW_PROJECT_SOURCE_DIR=u8"${PROJECT_SOURCE_DIR}")

if (MSVC AND PRECOMPILE_HEADERS_WITH_MSVC)
    target_precompile_headers(openmw-tests PRIVATE
        <boost/program_options/options_description.hpp>

        <gtest/gtest.h>

        <sol/sol.hpp>

        <algorithm>
        <filesystem>
        <fstream>
        <functional>
        <memory>
        <string>
        <vector>
    )
endif()
