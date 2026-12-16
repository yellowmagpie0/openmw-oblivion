add_library(oblivion-resources STATIC
    scripts/localluascripts.cpp
    scripts/localluascripts.hpp
    boot/archives.cpp
    boot/archives.hpp
    ui/oblivionui.cpp
    ui/oblivionui.hpp
)
target_link_libraries(oblivion-resources PUBLIC components)

if ((BUILD_OPENMW AND OPENMW_WITH_OBLIVION) OR BUILD_OPENMW_TESTS)
    add_library(oblivion-session STATIC
        audio/music.cpp
        audio/music.hpp
        audio/region.cpp
        audio/region.hpp
        world/contentsetup.cpp
        world/start.cpp
        world/start.hpp
        boot/session.cpp
        input/controls.cpp
        input/controls.hpp
        mechanics/oblivionai.cpp
        mechanics/oblivionai.hpp
        mechanics/questlocations.cpp
        mechanics/combatselection.cpp
        mechanics/combatselection.hpp
        mechanics/playback.cpp
        mechanics/playback.hpp
        mechanics/actors.cpp
        mechanics/resources.cpp
        mechanics/actors.hpp
        scene/rules.cpp
        scene/rules.hpp
        scripts/bindings.cpp
        scripts/bindings.hpp
        scripts/luarules.cpp
        scripts/luarules.hpp
        scripts/gate.cpp
        scripts/oblivionscriptmanager.cpp
        scripts/oblivionscriptmanager.hpp
        scripts/phase.cpp
        scripts/visualabilities.cpp
        scripts/visualabilities.hpp
        ui/oblivionjournalwindow.cpp
        ui/questguidance.cpp
        ui/dialogue.cpp
        ui/dialogue.hpp
        ui/windows.cpp
        ui/hotkeys.cpp
        ui/oblivionlockpick.cpp
        state/apply.cpp
        state/movement.cpp
        state/nativeloadtransaction.cpp
        state/validation.cpp
        state/preparedsave.cpp
        state/quickkeys.cpp
        state/records.cpp
        state/retention.cpp
        state/saveadmission.cpp
        state/statemanager.cpp
        boot/session.hpp
        boot/nativeframeclock.hpp
    )
    target_link_libraries(oblivion-session PUBLIC openmw-lib oblivion-resources oblivion-obscript)
endif()
