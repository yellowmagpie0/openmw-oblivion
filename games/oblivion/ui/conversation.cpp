#include "dialogue.hpp"
#include "modewindow.hpp"
#include "preferences.hpp"
#include "windows.hpp"

#include <apps/openmw/mwbase/dialoguemanager.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/dialoguerules.hpp>
#include <apps/openmw/mwgui/referenceinterface.hpp>
#include <apps/openmw/mwgui/windowmanagerimp.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm/position.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm4/loadnpc.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;
        using MWWorld::Ptr;
        using Manager = MWBase::DialogueManager;

        class Conversation final : public ListPanel, public Manager::ResponseCallback, public ReferenceInterface
        {
            struct Topic
            {
                std::string mText;
                std::optional<int> mChoice;
                bool mHeard = false;
            };
            struct Service
            {
                std::string_view mTile;
                GuiMode mMode;
                Manager::ServiceType mCheck;
            };
            std::vector<Service> mServices;
            std::vector<Topic> mTopics;
            std::vector<std::string> mLines;
            std::vector<std::string> mFiles;
            std::vector<std::string> mNotices;
            std::size_t mLine = 0;
            int mService = -1;
            float mRemaining = 0;
            bool mSpeaking = false;
            bool mVoiced = false;
            std::optional<ESM::Position> mFramedPosition;

            void frameSpeaker()
            {
                const auto begin = dialogueRules().mBegin;
                if (!begin)
                    return;
                // A greeting can interrupt a package before its final move
                // or turn has reached the actor. The dialogue pose can also
                // turn the speaker itself, so remember the resulting yaw.
                const auto& position = mPtr.getRefData().getPosition();
                if (mFramedPosition && (position.asVec3() - mFramedPosition->asVec3()).length2() < 1.f
                    && std::abs(position.rot[2] - mFramedPosition->rot[2]) < .01f)
                    return;
                begin(mPtr);
                mFramedPosition = mPtr.getRefData().getPosition();
            }

            static Manager& manager() { return *Environment::get().getDialogueManager(); }
            static MWBase::WindowManager& windows() { return *Environment::get().getWindowManager(); }

            void stopVoice()
            {
                auto sound = Environment::get().getSoundManager();
                if (mVoiced && !mPtr.isEmpty() && mLine < mFiles.size()
                    && sound->getSaySoundFile(mPtr).value() == mFiles[mLine])
                    sound->stopSay(mPtr);
                mVoiced = false;
            }

            void resetLines()
            {
                stopVoice();
                mLines.clear();
                mFiles.clear();
                mNotices.clear();
                mLine = 0;
                mSpeaking = false;
            }

            void speak()
            {
                if (mPtr.isEmpty())
                    return;
                if (mLine >= mLines.size() && mLine >= mFiles.size())
                {
                    // Result scripts run as the response is assembled. Start
                    // their notices when the player can read the choices,
                    // even if the voiced line was skipped.
                    for (const auto& notice : mNotices)
                        showScriptMessage(notice, false);
                    resetLines();
                    if (manager().isGoodbye())
                        return goodbye();
                    populate();
                    redraw();
                    if (mCount)
                        selectRow(mSelected);
                    else if (!mServices.empty())
                        focusService(0);
                    Log(Debug::Verbose) << "Native dialogue options ready: topics=" << mCount
                                        << " services=" << mServices.size();
                    return;
                }
                mSpeaking = true;
                mVoiced = false;
                const std::string line = mLine < mLines.size() ? mLines[mLine] : std::string{};
                if (mLine < mFiles.size() && !mFiles[mLine].empty())
                {
                    auto sound = Environment::get().getSoundManager();
                    const VFS::Path::Normalized file(mFiles[mLine]);
                    sound->say(mPtr, file);
                    mVoiced = sound->sayActive(mPtr);
                    Log(Debug::Verbose) << "Native menu voice: " << file << " active=" << mVoiced;
                }
                mRemaining = std::clamp(static_cast<float>(line.size()) / 15.f, 2.f, 12.f);
                mView->set("dialog_text", "string", !mVoiced || dialogueSubtitles() ? line : "");
                redraw();
            }

            void next()
            {
                if (mSpeaking)
                {
                    stopVoice();
                    ++mLine;
                    speak();
                }
            }

            void goodbye()
            {
                if (manager().isInChoice())
                    return;
                manager().goodbyeSelected();
                windows().removeGuiMode(GM_Dialogue);
            }

            void onReferenceUnavailable() override { windows().removeGuiMode(GM_Dialogue); }

            void addResponse(std::string_view, std::string_view line) override
            {
                mLines.emplace_back(line);
                expandActionNames(mLines.back());
            }

            void setVoiceFiles(std::vector<std::string> files) override { mFiles = std::move(files); }

            void populate() override
            {
                mServices.clear();
                mTopics.clear();
                const auto& actor = mPtr;
                if (actor.isEmpty())
                    return;
                const bool forced = manager().isInChoice();
                for (const auto& [text, id] : manager().getChoices())
                    mTopics.push_back({ text, id });
                if (!forced)
                    for (auto& text : manager().getAvailableTopics())
                    {
                        const int flags = manager().getTopicFlag(ESM::RefId::stringRefId(text));
                        mTopics.push_back({ std::move(text), std::nullopt, (flags & Manager::Exhausted) != 0 });
                    }
                mCount = static_cast<int>(mTopics.size());
                const auto service = [&](std::string_view tile, GuiMode mode, Manager::ServiceType check, bool available) {
                    mView->set(tile, "visible", available && !forced ? 2 : 1);
                    if (available && !forced)
                        mServices.push_back({ tile, mode, check });
                };
                const auto* npc = actor.getType() == ESM::REC_NPC_4 ? actor.get<ESM4::Npc>()->mBase : nullptr;
                const auto& world = dynamic_cast<const MWWorld::World&>(*Environment::get().getWorld());
                const auto* ai = MWMechanics::packageService(world);
                const bool open = !forced && npc && npc->mAIData.aiFlags && ai
                    && ai->offersServicesNow(actor.getCellRef().getFormKey());
                const auto flags = open ? npc->mAIData.aiFlags : 0;
                service("dialog_persuade", GM_Persuasion, Manager::Any,
                    npc && !(npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_NoPersuasion));
                service("dialog_barter", GM_Barter, Manager::Barter,
                    open && (actor.getClass().getServices(actor) & ESM::NPC::AllItems));
                service("dialog_spell_buy", GM_SpellBuying, Manager::Spells, flags & ESM::NPC::Spells);
                service("dialog_repair", GM_MerchantRepair, Manager::Repair, flags & ESM::NPC::Repair);
                service("dialog_training", GM_Training, Manager::Training, flags & ESM::NPC::Training);
                service("dialog_recharge", GM_Recharge, Manager::Enchanting, flags & ESM::NPC::Enchanting);
                service("dialog_goodbye", GM_None, Manager::Any, true);
                mService = -1;
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                mView->set(tile, "string", mTopics[index].mText);
                mView->set(tile, "focusinset", -3);
                // Rows are reused when scrolling and when a topic becomes
                // a forced choice. Restore the template color in both cases.
                const auto color = [&](std::string_view channel, std::string_view trait) {
                    if (mTopics[index].mHeard)
                        mView->set(tile, channel, mView->number("dialog_topics_scroll_pane", trait));
                    else
                        mView->reset(tile, channel);
                };
                color("red", "user7");
                color("green", "user8");
                color("blue", "user9");
            }

            void hover(int index) override
            {
                if (!mSpeaking)
                {
                    mService = -1;
                    redraw();
                }
            }

            void activate(int index) override
            {
                if (index < 0 || index >= mCount || mPtr.isEmpty())
                    return;
                const auto topic = mTopics[index];
                resetLines();
                if (topic.mChoice)
                    manager().questionAnswered(*topic.mChoice, this);
                else
                    manager().keywordSelected(topic.mText, this);
                speak();
            }

            void focusService(int index)
            {
                const int count = static_cast<int>(mServices.size());
                if (count)
                {
                    mService = (index + count) % count;
                    setFocus(mServices[mService].mTile);
                    redraw();
                }
            }

            void service(int index)
            {
                if (mSpeaking || mPtr.isEmpty() || index < 0 || index >= static_cast<int>(mServices.size()))
                    return;
                const auto offer = mServices[index];
                if (offer.mMode == GM_None)
                    return goodbye();
                resetLines();
                if (manager().checkServiceRefused(this, offer.mCheck))
                    return speak();
                windows().pushGuiMode(offer.mMode, mPtr);
            }

        public:
            Conversation(MyGUI::Widget& parent, MenuFactory menus)
                : ListPanel(parent, menus, "menus/dialog/dialog_menu.xml")
            {
                makeList("topic_template", "dialog_topics_scroll_pane", 5, "dialog_scroll_bar");
                bind("dialog_text_layout", [this] { next(); });
                for (std::string_view tile : { "dialog_persuade", "dialog_barter", "dialog_spell_buy", "dialog_repair",
                         "dialog_training", "dialog_recharge", "dialog_goodbye" })
                {
                    const auto index = [this, tile] {
                        return static_cast<int>(std::ranges::find(mServices, tile, &Service::mTile) - mServices.begin());
                    };
                    bind(tile, [this, index] { service(index()); }, [this, index] {
                        mService = index();
                        redraw();
                    });
                }
            }

            void start(const Ptr& actor)
            {
                clear();
                if (actor.isEmpty() || !actor.getClass().isActor())
                    return onReferenceUnavailable();
                mPtr = actor;
                mView->set("dialogmenu", "user4", std::string(actor.getClass().getName(actor)));
                if (!manager().startDialogue(actor, this))
                    return onReferenceUnavailable();
                if (mPtr.isEmpty())
                    return;
                frameSpeaker();
                speak();
            }

            bool deferNotice(const std::string& text)
            {
                if (mPtr.isEmpty() || mLines.empty())
                    return false;
                mNotices.push_back(text);
                return true;
            }

            bool exit()
            {
                if (manager().isInChoice())
                    return false;
                manager().goodbyeSelected();
                return true;
            }

            void open() override
            {
                if (!mPtr.isEmpty() && !mSpeaking)
                    populate();
                Panel::open();
            }

            void close() override
            {
                Panel::close();
                if (!windows().containsMode(GM_Dialogue))
                    clear();
            }

            void clear() override
            {
                if (mFramedPosition && !mPtr.isEmpty() && dialogueRules().mEnd)
                    dialogueRules().mEnd(mPtr);
                mFramedPosition.reset();
                resetLines();
                resetReference();
                mTopics.clear();
                mServices.clear();
                ListPanel::clear();
            }

            void update(float dt) override
            {
                checkReferenceAvailable();
                if (mPtr.isEmpty())
                    return;
                frameSpeaker();
                if (dialogueRules().mUpdate)
                    dialogueRules().mUpdate(mPtr, dt);
                if (mSpeaking && (mVoiced ? !Environment::get().getSoundManager()->sayActive(mPtr)
                                           : (mRemaining -= dt) <= 0.f))
                    next();
            }

            void redraw() override
            {
                const bool show = !mSpeaking && !mPtr.isEmpty();
                mView->set("dialog_topics", "visible", show ? 2 : 1);
                ListPanel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                const bool accept = code == Key::Return || code == Key::NumpadEnter || code == Key::Space;
                if (code >= Key::One && code <= Key::Nine)
                {
                    if (!repeat)
                    {
                        if (mSpeaking)
                            populate();
                        activate(code.getValue() - Key::One);
                    }
                    return true;
                }
                if (mSpeaking)
                {
                    if (accept && !repeat)
                        next();
                    return accept;
                }
                if (code == Key::ArrowLeft || code == Key::ArrowRight || code == Key::Tab)
                {
                    focusService(code == Key::ArrowLeft ? std::max(-1, mService - 1) : mService + 1);
                    return true;
                }
                if (accept)
                {
                    if (!repeat)
                    {
                        if (mService >= 0)
                            service(mService);
                        else
                            activate(mSelected);
                    }
                    return true;
                }
                return ListPanel::key(code, repeat);
            }
        };

        class DialogueWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<Conversation>(*mMainWidget, mMenus);
            }

        public:
            using ModeWindow::ModeWindow;
            void setPtr(const Ptr& actor) override { static_cast<Conversation&>(*mPanel).start(actor); }
            bool deferNotice(const std::string& text)
            {
                return mPanel && static_cast<Conversation&>(*mPanel).deferNotice(text);
            }
            bool exit() override { return !mPanel || static_cast<Conversation&>(*mPanel).exit(); }
            std::optional<float> getSubtitleBottom() const override
            {
                if (!mPanel)
                    return {};
                const auto& view = mPanel->view();
                const auto topics = view.bounds("dialog_topics");
                if (topics.height <= 0 || view.number("dialog_topics", "visible") != 2)
                    return {};
                return topics.top / view.scale();
            }
            std::string_view getWindowIdForLua() const override { return "Dialogue"; }
        };
    }

    void showScriptMessage(const std::string& text, bool afterResponse)
    {
        MWBase::WindowManager* manager = MWBase::Environment::get().getWindowManager();
        if (auto* windows = dynamic_cast<MWGui::WindowManager*>(manager))
        {
            if (afterResponse && windows->getMode() == MWGui::GM_Dialogue)
                if (auto* page = dynamic_cast<DialogueWindow*>(windows->getActiveControllerWindow());
                    page && page->deferNotice(text))
                    return;
            // Both the lever's Message (..., 5) and Crime's bounty
            // (..., 10) stay visible for about three seconds in game.
            windows->queueHudNotice(text, {}, 3.f);
        }
        else
            manager->messageBox(text);
    }

    std::unique_ptr<MWGui::GameWindow> createDialogueWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<DialogueWindow>(menus);
    }
}
