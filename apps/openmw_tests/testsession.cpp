#include <apps/openmw/mwgui/menuassets.hpp>
#include <games/oblivion/world/playerstate.hpp>
#include <apps/openmw/mwlua/luarules.hpp>
#include <apps/openmw/mwworld/contentsetup.hpp>
#include <apps/openmw/mwworld/globals.hpp>
#include <apps/openmw/mwworld/playeractions.hpp>
#include <apps/openmw/mwclass/actorrules.hpp>
#include <apps/openmw/mwclass/itemrules.hpp>
#include <apps/openmw/mwworld/scenerules.hpp>
#include <apps/openmw/mwinput/bindingsmanager.hpp>
#include <apps/openmw/mwinput/inputrules.hpp>
#include <apps/openmw/mwsound/constants.hpp>
#include <components/testing/util.hpp>
#include <apps/openmw/session.hpp>
#include <gtest/gtest.h>

TEST(GameSession, SelectsStartupAndTimePolicyTogether)
{
    ESM::GameProfileSelector selector;
    const auto session = OMW::makeSession(selector.observe(ESM::Format::Tes4, "Game.esm"));
    EXPECT_TRUE(session->controlsFrameTime());
    EXPECT_FALSE(session->useGameStrings());
    EXPECT_EQ(session->defaults().at({ "Post Processing", "chain" }), "oblivionhdr");
}

TEST(GameSession, DefaultSessionKeepsMorrowindSettings)
{
    const auto session = OMW::makeSession(ESM::GameProfile::Morrowind);
    EXPECT_FALSE(session->controlsFrameTime());
    EXPECT_TRUE(session->useGameStrings());
    EXPECT_TRUE(session->defaults().empty());
}

TEST(GameSession, SharedSkyTexturesRequireTheSelectedLayout)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->contentSetup();
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup();
    EXPECT_EQ(base.mRenderRules.mQuadraticFalloff, 0.f);
    EXPECT_EQ(game.mRenderRules.mQuadraticFalloff, 16.f);
    EXPECT_EQ(base.mRenderRules.mGrassSampler, nullptr);
    EXPECT_NE(game.mRenderRules.mGrassSampler, nullptr);
    EXPECT_FALSE(base.mRenderRules.useSkyTexture(true));
    EXPECT_FALSE(game.mRenderRules.useSkyTexture(false));
    EXPECT_TRUE(game.mRenderRules.useSkyTexture(true));
    EXPECT_EQ(game.mRenderRules.mInteriorBloom.x(), 0.225f);
}

TEST(GameSession, MenuAssetsFollowLoadedContent)
{
    EXPECT_EQ(OMW::makeSession(ESM::GameProfile::Morrowind)->menuAssets(), nullptr);
    const auto session = OMW::makeSession(ESM::GameProfile::Oblivion);
    const auto* assets = session->menuAssets();
    ASSERT_NE(assets, nullptr);
    EXPECT_EQ(assets->mAlternateVideo.value(), "video/map loop.bik");
    EXPECT_EQ(assets->mFallbackScreens.value(), "textures/menus/loading/");
    ASSERT_NE(assets->mCursor.mScale, nullptr);
    EXPECT_EQ(assets->mCursor.mTexture.value(), "textures/menus/misc/cursor.dds");
    EXPECT_FLOAT_EQ(assets->mCursor.mScale(1280, 720), .75f);
    EXPECT_FLOAT_EQ(assets->mCursor.mScale(960, 720), .75f);
    EXPECT_FLOAT_EQ(assets->mCursor.mScale(1024, 960), .8f);
    EXPECT_FLOAT_EQ(assets->mCursor.mScale(1920, 1080), 1.125f);
    ASSERT_NE(assets->mPauseOverMenu, nullptr);
    for (const auto mode : { MWGui::GM_Inventory, MWGui::GM_Journal, MWGui::GM_QuickKeysMenu,
             MWGui::GM_Barter, MWGui::GM_Container, MWGui::GM_Rest, MWGui::GM_Dialogue, MWGui::GM_Book,
             MWGui::GM_Scroll, MWGui::GM_Persuasion, MWGui::GM_Training, MWGui::GM_Repair, MWGui::GM_MerchantRepair,
             MWGui::GM_SpellBuying, MWGui::GM_Recharge, MWGui::GM_SpellCreation, MWGui::GM_Enchanting,
             MWGui::GM_Alchemy, MWGui::GM_Race, MWGui::GM_Birth, MWGui::GM_Class, MWGui::GM_ClassGenerate,
             MWGui::GM_ClassPick, MWGui::GM_ClassCreate, MWGui::GM_Review, MWGui::GM_Levelup })
        EXPECT_TRUE(assets->mPauseOverMenu(mode));
    for (const auto mode : { MWGui::GM_None, MWGui::GM_MainMenu, MWGui::GM_Loading })
        EXPECT_FALSE(assets->mPauseOverMenu(mode));
    ASSERT_NE(assets->mPauseOverChoice, nullptr);
    for (const auto mode : { MWGui::GM_Race, MWGui::GM_Birth, MWGui::GM_Class, MWGui::GM_ClassPick,
             MWGui::GM_ClassCreate, MWGui::GM_ClassGenerate, MWGui::GM_Review })
        EXPECT_TRUE(assets->mPauseOverChoice(mode, 2));
    for (const auto mode : { MWGui::GM_SpellBuying, MWGui::GM_Container })
    {
        EXPECT_TRUE(assets->mPauseOverChoice(mode, 1));
        EXPECT_FALSE(assets->mPauseOverChoice(mode, 2));
    }
    EXPECT_FALSE(assets->mPauseOverChoice(MWGui::GM_Class, 1));
    for (const auto mode : { MWGui::GM_Inventory, MWGui::GM_Journal })
    {
        EXPECT_TRUE(assets->mPauseOverChoice(mode, 2));
        EXPECT_TRUE(assets->mPauseOverChoice(mode, 3));
        EXPECT_FALSE(assets->mPauseOverChoice(mode, 1));
        EXPECT_FALSE(assets->mPauseOverChoice(mode, 4));
    }
    // World prompts include the prison bed and the sleeping actor's
    // Feed/Talk or Feed/Pickpocket prompt. A notice has only one button.
    EXPECT_TRUE(assets->mPauseOverChoice(MWGui::GM_None, 2));
    EXPECT_FALSE(assets->mPauseOverChoice(MWGui::GM_None, 1));
    EXPECT_FALSE(assets->mPauseOverChoice(MWGui::GM_None, 3));
    for (const auto mode : { MWGui::GM_MainMenu, MWGui::GM_Barter })
        EXPECT_FALSE(assets->mPauseOverChoice(mode, 2));
}

TEST(GameSession, SharedMusicFilesDoNotSelectGameRules)
{
    const auto both = TestingOpenMW::createTestVFS({
        { VFS::Path::Normalized("music/special/tes4title.mp3"), nullptr },
        { VFS::Path::Normalized("music/special/morrowind title.mp3"), nullptr },
    });
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind);
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion);
    const auto defaults = base->audio(*both);
    EXPECT_EQ(defaults.mTitle, MWSound::titleMusic);
    EXPECT_EQ(defaults.mPlaylist, nullptr);
    const auto selected = game->audio(*both);
    EXPECT_EQ(selected.mTitle, VFS::Path::NormalizedView("music/special/tes4title.mp3"));
    EXPECT_NE(selected.mPlaylist, nullptr);

    const auto fallback = TestingOpenMW::createTestVFS({
        { VFS::Path::Normalized("music/special/morrowind title.mp3"), nullptr },
    });
    EXPECT_EQ(game->audio(*fallback).mTitle, MWSound::titleMusic);
    EXPECT_EQ(game->audio(*fallback).mPlaylist, nullptr);
}

TEST(GameSession, KeepsJumpCastAndGrabEdgesOnExactlyOneInputPath)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->controls();
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->controls();
    for (int action = 0; action < MWInput::A_Last; ++action)
    {
        EXPECT_EQ(base.mImmediate[action], nullptr) << action;
        EXPECT_EQ(game.mImmediate[action] != nullptr,
            action == MWInput::A_Jump || action == MWInput::A_ToggleSpell || action == MWInput::A_Grab)
            << action;
    }
    EXPECT_EQ(base.mSpell, SDL_SCANCODE_R);
    EXPECT_EQ(base.mView, SDL_SCANCODE_TAB);
    EXPECT_EQ(base.mRightButton, MWInput::A_Inventory);
    EXPECT_FALSE(base.mPlayerMenuShortcuts);
    EXPECT_FALSE(base.mControllerMenus);
    EXPECT_EQ(base.mSwapSticks, nullptr);
    EXPECT_EQ(base.mAdjustStickLook, nullptr);
    EXPECT_EQ(game.mSpell, SDL_SCANCODE_C);
    EXPECT_EQ(game.mView, SDL_SCANCODE_R);
    EXPECT_EQ(game.mInventory, SDL_SCANCODE_TAB);
    EXPECT_EQ(game.mRightButton, MWInput::A_Block);
    EXPECT_TRUE(game.mPlayerMenuShortcuts);
    EXPECT_TRUE(game.mControllerMenus);
    EXPECT_NE(game.mSwapSticks, nullptr);
    EXPECT_NE(game.mAdjustStickLook, nullptr);
}

TEST(GameSession, ControllerStickSwapRedirectsBothAxesWithoutChangingDigitalActions)
{
    using namespace MWInput;
    InputRules rules;
    EXPECT_EQ(rules.stickAction(A_LookUpDown), A_LookUpDown);
    rules.mSwapSticks = [] { return true; };
    EXPECT_EQ(rules.stickAction(A_LookLeftRight), A_MoveLeftRight);
    EXPECT_EQ(rules.stickAction(A_MoveLeftRight), A_LookLeftRight);
    EXPECT_EQ(rules.stickAction(A_LookUpDown), A_MoveForwardBackward);
    EXPECT_EQ(rules.stickAction(A_MoveForwardBackward), A_LookUpDown);
    EXPECT_EQ(rules.stickAction(A_MoveForward), A_MoveForward);
    EXPECT_EQ(rules.stickAction(A_Block), A_Block);
    rules.mSwapSticks = [] { return false; };
    EXPECT_EQ(rules.stickAction(A_MoveForwardBackward), A_MoveForwardBackward);
}

TEST(GameSession, KeepsProfileBindingsSeparateAcrossResetAndReload)
{
    using namespace MWInput;
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->controls();
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->controls();
    EXPECT_EQ(base.mBindingsFile, "input_v3.xml");
    EXPECT_EQ(base.mPreviousBindingsFile, "input_v2.xml");
    EXPECT_NE(base.mBindingsFile, game.mBindingsFile);
    EXPECT_TRUE(game.mPreviousBindingsFile.empty());
    EXPECT_FALSE(base.mBoundTriggers);
    EXPECT_TRUE(game.mBoundTriggers);

    const auto dir = TestingOpenMW::currentTestDirPath();
    for (const bool reload : { false, true })
    {
        BindingsManager morrowind(dir / base.mBindingsFile, reload, base);
        BindingsManager oblivion(dir / game.mBindingsFile, reload, game);
        if (!reload)
        {
            oblivion.loadKeyDefaults(true);
            oblivion.loadControllerDefaults(true);
        }
        EXPECT_EQ(morrowind.getKeyBinding(A_TogglePOV), SDL_SCANCODE_TAB);
        EXPECT_EQ(oblivion.getKeyBinding(A_Inventory), SDL_SCANCODE_TAB);
        EXPECT_EQ(oblivion.getKeyBinding(A_ToggleSpell), SDL_SCANCODE_C);
        EXPECT_EQ(oblivion.getKeyBinding(A_Grab), SDL_SCANCODE_Z);
        EXPECT_EQ(morrowind.getKeyBinding(A_Grab), SDL_SCANCODE_UNKNOWN);
        EXPECT_EQ(morrowind.getKeyBinding(A_Block), SDL_SCANCODE_UNKNOWN);
        EXPECT_EQ(oblivion.getKeyBinding(A_Block), SDL_SCANCODE_LALT);
        EXPECT_EQ(oblivion.getActionKeyBindingName(A_Block, BindingDevice::Mouse), "#{sMouse} 3");
        EXPECT_EQ(oblivion.getActionKeyBindingName(A_Use, BindingDevice::Mouse), "#{sMouse} 1");
        EXPECT_EQ(oblivion.getActionKeyBindingName(A_Use, BindingDevice::Keyboard), "#{Interface:None}");
        EXPECT_EQ(oblivion.getActionKeyBindingName(A_MoveForward, BindingDevice::Mouse), "#{Interface:None}");
        EXPECT_EQ(oblivion.getActionKeyBindingName(A_ZoomOut, BindingDevice::Mouse), "Mouse Wheel Down");
        EXPECT_EQ(oblivion.getActionKeyBindingName(A_ZoomOut, BindingDevice::Keyboard), "#{Interface:None}");
        oblivion.loadKeyDefaults(true, BindingDevice::Mouse);
        EXPECT_EQ(oblivion.getKeyBinding(A_Block), SDL_SCANCODE_LALT);
        oblivion.loadKeyDefaults(true, BindingDevice::Keyboard);
        EXPECT_EQ(oblivion.getActionKeyBindingName(A_Block, BindingDevice::Mouse), "#{sMouse} 3");
        EXPECT_EQ(oblivion.getActionControllerBindingName(A_Grab), "Left Shoulder");
        EXPECT_EQ(morrowind.getActionControllerBindingName(A_Journal), "Left Shoulder");
        EXPECT_EQ(morrowind.getActionControllerBindingName(A_Jump), "Left Trigger");
        EXPECT_EQ(morrowind.getActionControllerBindingName(A_ToggleSpell), "Y Button");
        EXPECT_EQ(oblivion.getActionControllerBindingName(A_Block), "Left Trigger");
        EXPECT_EQ(oblivion.getActionControllerBindingName(A_Use), "Right Trigger");
        EXPECT_EQ(oblivion.getActionControllerBindingName(A_Jump), "Y Button");
        EXPECT_EQ(oblivion.getActionControllerBindingName(A_ToggleSpell), "Right Shoulder");
        EXPECT_EQ(oblivion.getActionControllerBindingName(A_Rest), "Back Button");
    }
}

TEST(GameSession, BindsContentServicesToTheSelectedProfile)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->contentSetup();
    EXPECT_EQ(base.mProfile, ESM::GameProfile::Morrowind);
    EXPECT_EQ(base.mClimate, nullptr);
    EXPECT_EQ(base.mAfterContent, nullptr);
    EXPECT_EQ(base.mBeforeGlobals, nullptr);
    EXPECT_EQ(base.mAfterValidation, nullptr);
    EXPECT_EQ(base.mAfterGlobals, nullptr);
    EXPECT_EQ(base.mPrepareClear, nullptr);
    EXPECT_EQ(base.mNewGame.mBegin, nullptr);
    EXPECT_EQ(base.mNewGame.mBeforeRender, nullptr);
    EXPECT_EQ(base.mNewGame.mStartAtReference, nullptr);
    EXPECT_EQ(base.mNewGame.mDefaultStart, nullptr);
    EXPECT_EQ(base.mNewGame.mAfterPlacement, nullptr);
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup();
    EXPECT_EQ(game.mProfile, ESM::GameProfile::Oblivion);
    EXPECT_NE(game.mClimate, nullptr);
    EXPECT_NE(game.mAfterContent, nullptr);
    EXPECT_NE(game.mBeforeGlobals, nullptr);
    EXPECT_NE(game.mAfterValidation, nullptr);
    EXPECT_NE(game.mAfterGlobals, nullptr);
    EXPECT_NE(game.mPrepareClear, nullptr);
    EXPECT_NE(game.mNewGame.mBegin, nullptr);
    EXPECT_NE(game.mNewGame.mBeforeRender, nullptr);
    EXPECT_NE(game.mNewGame.mStartAtReference, nullptr);
    EXPECT_NE(game.mNewGame.mDefaultStart, nullptr);
    EXPECT_NE(game.mNewGame.mAfterPlacement, nullptr);
}

TEST(GameSession, ScenePolicySurvivesReplacementWithoutBindingSceneObjects)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->contentSetup();
    EXPECT_EQ(base.mScene, nullptr);
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup();
    ASSERT_NE(game.mScene, nullptr);
    EXPECT_EQ(game.mScene, OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup().mScene);
    EXPECT_NE(game.mScene->mAnimateDoor, nullptr);
    EXPECT_NE(game.mScene->mRefineFocus, nullptr);
    EXPECT_NE(game.mScene->mRetain, nullptr);
    EXPECT_NE(game.mScene->mLoadPathgrid, nullptr);
    EXPECT_NE(game.mScene->mUnloadPathgrid, nullptr);
    EXPECT_NE(game.mScene->mRefreshPathgrid, nullptr);
    EXPECT_NE(game.mScene->mActorRotation, nullptr);
    EXPECT_NE(game.mScene->mRestoreObject, nullptr);
    EXPECT_NE(game.mScene->mAfterInsert, nullptr);
    EXPECT_TRUE(game.mScene->mLimitInteriorDrop);
    EXPECT_TRUE(game.mScene->mLimitActorDrop);
}

TEST(GameSession, LoadedContentOwnsCalendarAliasesEntryMarkersAndInventoryRules)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->contentSetup();
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup();
    const MWWorld::GlobalVariableName day{ std::string_view("gAmEDaY") };
    const MWWorld::GlobalVariableName unrelated{ std::string_view("GameDayExtra") };
    EXPECT_EQ(base.canonicalGlobal(day), day);
    EXPECT_EQ(game.canonicalGlobal(day), MWWorld::Globals::sDay);
    EXPECT_EQ(game.canonicalGlobal(unrelated), unrelated);
    EXPECT_TRUE(base.mInteriorEntryMarkers.empty());
    ASSERT_FALSE(game.mInteriorEntryMarkers.empty());
    EXPECT_EQ(game.mInteriorEntryMarkers.front().first, "ImperialDungeon01");
    EXPECT_EQ(game.mInteriorEntryMarkers.front().second, "CGPlayerStartMarker");
    EXPECT_EQ(base.mPlayerActions, nullptr);
    EXPECT_EQ(base.mClassRules, nullptr);
    ASSERT_NE(game.mPlayerActions, nullptr);
    ASSERT_NE(game.mClassRules, nullptr);
    EXPECT_NE(game.mPlayerActions->mDrop, nullptr);
    EXPECT_NE(game.mClassRules->mSavedInventory, nullptr);
    EXPECT_NE(game.mClassRules->mAfterActorCreated, nullptr);
    EXPECT_NE(game.mClassRules->mQuestItem, nullptr);
}

TEST(GameSession, PlayerViewsAndItemRulesAreSelectedWithContent)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->contentSetup();
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup();
    EXPECT_EQ(base.mClassRules, nullptr);
    EXPECT_EQ(base.mScene, nullptr);
    ASSERT_NE(game.mScene, nullptr);
    EXPECT_NE(game.mScene->mConfigureObjects, nullptr);
    EXPECT_NE(game.mScene->mConfigureCamera, nullptr);
    ASSERT_NE(game.mClassRules, nullptr);
    EXPECT_NE(game.mClassRules->mTravel, nullptr);
    EXPECT_NE(game.mClassRules->mPresentation, nullptr);
    ASSERT_NE(game.mClassRules->mItems, nullptr);
    const auto& items = *game.mClassRules->mItems;
    EXPECT_NE(items.mText, nullptr);
    EXPECT_NE(items.mUse, nullptr);
    EXPECT_NE(items.mWeight, nullptr);
    EXPECT_NE(items.mBrewing, nullptr);
    EXPECT_NE(items.mBooks, nullptr);
    EXPECT_NE(items.mServices, nullptr);
    EXPECT_NE(items.mInventory, nullptr);
    EXPECT_NE(items.mTrade, nullptr);
    EXPECT_FALSE(items.mRequireIngredientEffect);
    EXPECT_TRUE(MWClass::ItemRules{}.mRequireIngredientEffect);
}

TEST(GameSession, PhysicsAndLegacyActionGuardsFollowLoadedContent)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->contentSetup();
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup();
    EXPECT_FALSE(base.mInitializeClimateBeforeSky);
    EXPECT_EQ(base.mPreparePhysics, nullptr);
    EXPECT_EQ(base.mBeforePhysics, nullptr);
    EXPECT_EQ(base.mObserveRest, nullptr);
    EXPECT_EQ(base.mUnsupportedSpell, nullptr);
    EXPECT_EQ(base.mBeforeJail, nullptr);
    EXPECT_TRUE(game.mInitializeClimateBeforeSky);
    EXPECT_NE(game.mPreparePhysics, nullptr);
    EXPECT_NE(game.mBeforePhysics, nullptr);
    EXPECT_NE(game.mObserveRest, nullptr);
    EXPECT_NE(game.mUnsupportedSpell, nullptr);
    ASSERT_NE(game.mBeforeJail, nullptr);
    EXPECT_THROW(game.mBeforeJail(), std::logic_error);
}

TEST(GameSession, LuaCacheAndWorldUseTheSameStatBindings)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind);
    EXPECT_EQ(base->luaRules().mBindings, nullptr);
    EXPECT_EQ(base->contentSetup().mBindings, nullptr);
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion);
    ASSERT_NE(game->luaRules().mBindings, nullptr);
    EXPECT_EQ(game->luaRules().mBindings, game->contentSetup().mBindings);
}

TEST(GameSession, PlayerRequestsAndCharacterChoicesBelongToOneSimulation)
{
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind)->contentSetup();
    EXPECT_EQ(base.mClassRules, nullptr);
    EXPECT_EQ(base.mPlayerActions, nullptr);
    EXPECT_FALSE(base.mSupportsBackendStaging);
    EXPECT_EQ(base.mActorGeometry.mMaxSlope, Constants::sMaxSlope);
    EXPECT_EQ(base.mActorGeometry.mFallbackNpcRadius, 0.f);
    EXPECT_EQ(base.mActorGeometry.mSelectHull, nullptr);
    EXPECT_EQ(base.mKnockback, nullptr);
    EXPECT_EQ(base.mCreatePlayerSession, nullptr);

    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion)->contentSetup();
    ASSERT_NE(game.mClassRules, nullptr);
    ASSERT_NE(game.mPlayerActions, nullptr);
    EXPECT_TRUE(game.mSupportsBackendStaging);
    EXPECT_EQ(game.mActorGeometry.mMaxSlope, 50.f);
    EXPECT_EQ(game.mActorGeometry.mFallbackNpcRadius, 23.f);
    EXPECT_NE(game.mActorGeometry.mSelectHull, nullptr);
    ASSERT_NE(game.mKnockback, nullptr);
    ASSERT_NE(game.mCreatePlayerSession, nullptr);
    auto retained = game.mCreatePlayerSession();
    auto incoming = game.mCreatePlayerSession();
    auto* live = dynamic_cast<Oblivion::PlayerState*>(retained.get());
    auto* next = dynamic_cast<Oblivion::PlayerState*>(incoming.get());
    ASSERT_NE(live, nullptr);
    ASSERT_NE(next, nullptr);

    retained->nameChanged();
    live->requestJump();
    live->requestCast();
    live->requestGrab();
    live->heldObject().emplace();
    EXPECT_FALSE(next->consumeGrabRequest());
    EXPECT_FALSE(next->heldObject());
    EXPECT_TRUE(live->consumeGrabRequest());
    EXPECT_FALSE(live->consumeGrabRequest());
    EXPECT_FALSE(next->consumeJumpRequest());
    EXPECT_FALSE(next->consumeCastRequest());
    EXPECT_EQ(next->getCharacterGenerationFlags(), 0);
    EXPECT_TRUE(live->consumeJumpRequest());
    EXPECT_FALSE(live->consumeJumpRequest());
    retained->discardRequests();
    EXPECT_FALSE(live->consumeCastRequest());
    EXPECT_FALSE(live->heldObject());
    retained->reviewCompleted();
    EXPECT_EQ(live->getCharacterGenerationFlags(), 0x11);
    live->requestJump();
    retained->clear();
    EXPECT_FALSE(live->consumeJumpRequest());
    EXPECT_EQ(live->getCharacterGenerationFlags(), 0);
}
