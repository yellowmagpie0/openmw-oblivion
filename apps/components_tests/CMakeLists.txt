include_directories(SYSTEM ${GTEST_INCLUDE_DIRS})
include_directories(SYSTEM ${GMOCK_INCLUDE_DIRS})

file(GLOB UNITTEST_SRC_FILES
    main.cpp

    esm/testfixedstring.cpp
    esm/testrefid.cpp
    esm/variant.cpp

    lua/testasync.cpp
    lua/testconfiguration.cpp
    lua/testinputactions.cpp
    lua/testl10n.cpp
    lua/testlua.cpp
    lua/testscriptscontainer.cpp
    lua/testserialization.cpp
    lua/teststorage.cpp
    lua/testuicontent.cpp
    lua/testutilpackage.cpp
    lua/testyaml.cpp

    misc/compression.cpp
    misc/progressreporter.cpp
    misc/testendianness.cpp
    misc/testmathutil.cpp
    misc/testresourcehelpers.cpp
    misc/teststringops.cpp

    nifloader/testbulletnifloader.cpp

    detournavigator/navigator.cpp
    detournavigator/settingsutils.cpp
    detournavigator/recastmeshbuilder.cpp
    detournavigator/gettilespositions.cpp
    detournavigator/recastmeshobject.cpp
    detournavigator/navmeshtilescache.cpp
    detournavigator/tilecachedrecastmeshmanager.cpp
    detournavigator/navmeshdb.cpp
    detournavigator/serialization.cpp
    detournavigator/asyncnavmeshupdater.cpp

    serialization/binaryreader.cpp
    serialization/binarywriter.cpp
    serialization/sizeaccumulator.cpp
    serialization/integration.cpp

    settings/parser.cpp
    settings/shadermanager.cpp
    settings/testscenedetail.cpp
    settings/testvalues.cpp

    shader/parsedefines.cpp
    shader/parsefors.cpp
    shader/parselinks.cpp
    shader/shadermanager.cpp

    sqlite3/db.cpp
    sqlite3/request.cpp
    sqlite3/statement.cpp
    sqlite3/transaction.cpp

    esmloader/load.cpp
    esmloader/esmdata.cpp
    esmloader/record.cpp

    files/conversiontests.cpp
    files/hash.cpp

    toutf8/toutf8.cpp

    esm4/includes.cpp

    fx/lexer.cpp
    fx/technique.cpp

    esm3/readerscache.cpp
    esm3/testsaveload.cpp
    esm3/testesmwriter.cpp
    esm3/testinfoorder.cpp
    esm3/testcstringids.cpp

    nifosg/testnifloader.cpp

    esmterrain/testgridsampling.cpp

    resource/testobjectcache.cpp
    resource/testresourcesystem.cpp

    vfs/testpathutil.cpp

    sceneutil/osgacontroller.cpp

    bsa/testbsafile.cpp
    bsa/testcompressedbsafile.cpp

    nif/node.hpp
    nif/testphysics.cpp
)

list(APPEND UNITTEST_SRC_FILES
    esm/formkey.cpp
    esm/gameprofile.cpp
    esm3/savedgameprofile.cpp
    esm3/testweatherstate.cpp
    esm4/ability.cpp
    esm4/actionledger.cpp
    esm4/actorclock.cpp
    esm4/actorstats.cpp
    esm4/actorvalues.cpp
    esm4/aiconditions.cpp
    esm4/aipackagedata.cpp
    esm4/aiphase.cpp
    esm4/aiselection.cpp
    esm4/animationblend.cpp
    esm4/bipedmodel.cpp
    esm4/boundequipment.cpp
    esm4/charactergen.cpp
    esm4/combatairules.cpp
    esm4/combatcontroller.cpp
    esm4/combatmagicprofile.cpp
    esm4/combatsettings.cpp
    esm4/combatstylepolicy.cpp
    esm4/craftedmagic.cpp
    esm4/timedmagic.cpp
    esm4/magicdesigntest.cpp
    esm4/crimecontracts.cpp
    esm4/crimerules.cpp
    esm4/detection.cpp
    esm4/dropplacement.cpp
    esm4/facegen.cpp
    esm4/firstpersonview.cpp
    esm4/formidfields.cpp
    esm4/friendhit.cpp
    esm4/inventorymechanics.cpp
    esm4/localluascripts.cpp
    esm4/magiccaster.cpp
    esm4/masteryrules.cpp
    esm4/nativeclampsequence.cpp
    esm4/nativeidle.cpp
    esm4/nativeidleregistration.cpp
    esm4/nativeidlerequest.cpp
    esm4/npcplacement.cpp
    esm4/observation.cpp
    esm4/pathgriddata.cpp
    esm4/physicalcombat.cpp
    esm4/physicalregistration.cpp
    esm4/playermechanics.cpp
    esm4/potionattributes.cpp
    esm4/projectilerules.cpp
    esm4/ragdoll.cpp
    esm4/rawrecord.cpp
    esm4/reference.cpp
    esm4/referenceflags.cpp
    esm4/referenceplacement.cpp
    esm4/runtimestate.cpp
    esm4/stealthrules.cpp
    esm4/testloadcell.cpp
    esm4/testloadcrea.cpp
    esm4/testloadcsty.cpp
    esm4/testloadefsh.cpp
    esm4/testloadfact.cpp
    esm4/testloadfurn.cpp
    esm4/testloadgmst.cpp
    esm4/testloadlvsp.cpp
    esm4/testloadmgef.cpp
    esm4/testloadnpc.cpp
    esm4/testloadpack.cpp
    esm4/testloadpgrd.cpp
    esm4/testloadskil.cpp
    esm4/testloadspel.cpp
    esm4/trapdamage.cpp
    lua/testretainedstorage.cpp
    nif/testdata.cpp
    nifloader/testactorragdoll.cpp
    nifloader/testactorragdollphysics.cpp
    nifloader/testnativecollisiondispatcher.cpp
    nifloader/testnativedynamicsworld.cpp
    nifloader/testnativetransform.cpp
    nifloader/testorderedragdollregistration.cpp
    nifloader/testragdollbonepose.cpp
    nifosg/testnifanimation.cpp
    obscript/frontend.cpp
    resource/testoblivionui.cpp
    resource/testtilemenu.cpp
    resource/testcreditlist.cpp
    sceneutil/actorragdollpose.cpp
    sceneutil/nifscenetraversal.cpp
    sceneutil/riggeometry.cpp
    vfs/testarchivediscovery.cpp
)

source_group(apps\\components-tests FILES ${UNITTEST_SRC_FILES})

openmw_add_executable(components-tests ${UNITTEST_SRC_FILES})

target_link_libraries(components-tests
    GTest::GTest
    GMock::GMock
    components
    oblivion-resources
    oblivion-obscript
)

if (WIN32)
    target_sources(components-tests PRIVATE ${CMAKE_SOURCE_DIR}/files/windows/other-apps.manifest)
endif()

# Fix for not visible pthreads functions for linker with glibc 2.15
if (UNIX AND NOT APPLE)
    target_link_libraries(components-tests ${CMAKE_THREAD_LIBS_INIT})
endif()

if (BUILD_WITH_CODE_COVERAGE)
    target_compile_options(components-tests PRIVATE --coverage)
    target_link_libraries(components-tests gcov)
endif()

file(DOWNLOAD
    https://gitlab.com/OpenMW/example-suite/-/raw/8966dab24692555eec720c854fb0f73d108070cd/data/template.omwgame
    ${CMAKE_CURRENT_BINARY_DIR}/data/template.omwgame
    EXPECTED_HASH SHA512=6e38642bcf013c5f496a9cb0bf3ec7c9553b6e86b836e7844824c5a05f556c9391167214469b6318401684b702d7569896bf743c85aee4198612b3315ba778d6
)

target_compile_definitions(components-tests
    PRIVATE OPENMW_DATA_DIR=u8"${CMAKE_CURRENT_BINARY_DIR}/data"
            OPENMW_PROJECT_SOURCE_DIR=u8"${PROJECT_SOURCE_DIR}")

if (MSVC AND PRECOMPILE_HEADERS_WITH_MSVC)
    target_precompile_headers(components-tests PRIVATE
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
