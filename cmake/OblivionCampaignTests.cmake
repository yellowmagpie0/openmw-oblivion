# Only register the rendered courses for workers provisioned with private saves.
set(OPENMW_BROTHERHOOD_SEED "" CACHE FILEPATH "Pre-recruitment Bruma save for the Dark Brotherhood course")
set(OPENMW_MAIN_QUEST_SEED "" CACHE FILEPATH "Imperial City shore save for the main quest course")
set(OPENMW_FIGHTERS_GUILD_SEED "" CACHE FILEPATH "Imperial City shore save for the Fighters Guild course")
if (OPENMW_BROTHERHOOD_SEED OR OPENMW_MAIN_QUEST_SEED OR OPENMW_FIGHTERS_GUILD_SEED)
    find_program(OPENMW_CAMPAIGN_PYTHON NAMES python3 DOC "Python with Pillow for campaign tests")
    execute_process(COMMAND "${OPENMW_CAMPAIGN_PYTHON}" -c "from PIL import Image"
        RESULT_VARIABLE pillow_status)
    if (NOT pillow_status EQUAL 0)
        message(FATAL_ERROR "Set OPENMW_CAMPAIGN_PYTHON to a Python 3 interpreter with Pillow")
    endif()
    set(OPENMW_CAMPAIGN_DATA "$ENV{HOME}/.local/share/Steam/steamapps/common/Oblivion/Data"
        CACHE PATH "English Oblivion GOTY data for campaign tests")

    function(add_oblivion_campaign name script seed)
        add_test(NAME ${name}
            COMMAND "${OPENMW_CAMPAIGN_PYTHON}" "${CMAKE_SOURCE_DIR}/scripts/${script}"
                --build "$<TARGET_FILE_DIR:openmw>" --data "${OPENMW_CAMPAIGN_DATA}"
                --seed "${seed}" --output-parent "${CMAKE_BINARY_DIR}/campaign-tests" --retries 2)
        set_tests_properties(${name} PROPERTIES LABELS "oblivion-campaign" RUN_SERIAL TRUE TIMEOUT 86400)
    endfunction()

    if (OPENMW_BROTHERHOOD_SEED)
        add_oblivion_campaign(oblivion-dark-brotherhood run_dark_brotherhood.py "${OPENMW_BROTHERHOOD_SEED}")
    endif()
    if (OPENMW_FIGHTERS_GUILD_SEED)
        add_oblivion_campaign(oblivion-fighters-guild run_fighters_guild.py "${OPENMW_FIGHTERS_GUILD_SEED}")
    endif()
    if (OPENMW_MAIN_QUEST_SEED)
        add_oblivion_campaign(oblivion-main-quest run_main_quest.py "${OPENMW_MAIN_QUEST_SEED}")
    endif()
endif()
