#include "characterdata.hpp"
#include "modewindow.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/levelupdialog.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/rules/characterdefaults.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <format>
#include <vector>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;
        using Attribute = ESM::Attribute::AttributeID;

        class LevelPage final : public Panel
        {
            struct Value
            {
                Attribute mId;
                int mBase;
                int mGain;
                std::string mHelp;
                std::string mIcon;
            };
            const LevelupRules& mRules;
            std::vector<Value> mRows;
            std::vector<Attribute> mChoices;
            std::size_t mRequired = 0;
            int mIndex = 0;

            bool ready() const { return mChoices.size() == mRequired; }

            void accept()
            {
                if (ready() && mRules.mAdvance && mRules.mAdvance(mChoices))
                    Environment::get().getWindowManager()->removeGuiMode(GM_Levelup);
            }

            static std::string tile(int i) { return "attribute" + std::to_string(i); }

            void highlight(int i)
            {
                mIndex = i;
                if (i < int(mRows.size()))
                {
                    mView->set("levelupmenu", "user4", mRows[i].mIcon);
                    mView->set("levelupmenu", "user5", mRows[i].mHelp);
                }
                Panel::redraw();
            }

            void focus(int i)
            {
                const int limit = static_cast<int>(mRows.size()) + int(ready());
                if (!limit)
                    return;
                i = (i + limit) % limit;
                highlight(i);
                setFocus(i == int(mRows.size()) ? "levelup_exit_button" : tile(i));
            }

            void choose(int index)
            {
                if (index >= int(mRows.size()))
                    return accept();
                const auto& row = mRows[index];
                if (row.mGain <= 0)
                    return;
                const auto it = std::ranges::find(mChoices, row.mId);
                if (it != mChoices.end())
                    mChoices.erase(it);
                else if (ready())
                    return;
                else
                    mChoices.push_back(row.mId);
                redraw();
            }

        public:
            LevelPage(MyGUI::Widget& parent, MenuFactory menus, const LevelupRules& rules)
                : Panel(parent, menus, "menus/levelup_menu.xml")
                , mRules(rules)
            {
                for (int i = 0; i < ESM::Attribute::Length; ++i)
                {
                    mView->instantiate("levelup_template", "levelup_pane", tile(i));
                    bind(tile(i), [this, i] { choose(i); }, [this, i] { highlight(i); });
                }
                bind("levelup_exit_button", [this] { accept(); }, [this] { highlight(mRows.size()); });
            }

            void clear() override
            {
                mRows.clear();
                mChoices.clear();
            }

            void close() override
            {
                Panel::close();
                if (!Environment::get().getWindowManager()->containsMode(GM_Levelup))
                    clear();
            }

            void open() override
            {
                if (!mRows.empty())
                {
                    Panel::open();
                    focus(mIndex);
                    return;
                }
                const auto& env = Environment::get();
                const auto player = env.getWorld()->getPlayerPtr();
                const auto& stats = player.getClass().getNpcStats(player);
                const auto& store = *env.getESMStore();
                const int level = stats.getLevel() + 1;
                const auto title = env.getWindowManager()->getGameSettingString("Interface:LevelUpTitle", {});
                mView->set("levelupmenu", "user3", title.empty() ? std::format("{} {}", mView->string("_level"), level)
                    : std::format("{} {}.", title, level));
                auto description = textSetting(store, "sLevelUp" + std::to_string(level));
                if (description.empty())
                    description = textSetting(store, "sLevelDefault");
                mView->set("levelupmenu", "user2", std::move(description));
                std::size_t available = 0;
                for (int i = 0; i < ESM::Attribute::Length; ++i)
                {
                    const auto& attribute = *store.get<ESM::Attribute>().find(ESM::Attribute::indexToRefId(i));
                    const auto& id = attribute.mId;
                    const auto name = Misc::StringUtils::lowerCase(id.getValue());
                    const auto base = static_cast<int>(stats.getAttribute(id).getBase());
                    const auto gain = std::clamp(stats.getLevelupAttributeMultiplier(id), 0,
                        std::max(0, ESM4::AttributeCap - base));
                    available += gain > 0;
                    auto [help, icon] = mRules.mTooltip ? mRules.mTooltip(attribute) : std::pair<std::string, std::string>{};
                    if (help.empty())
                        help = textSetting(store, "sAttributeDesc" + name);
                    mRows.push_back({ id, base, gain, std::move(help), std::move(icon) });
                    mView->set(tile(i), "listindex", i);
                    mView->set(tile(i), "user4", mView->string("_" + name));
                    mView->set(tile(i), "user5", "menus/level_up/attributes_icons/attributes_icon_" + name + ".dds");
                }
                mRequired = std::min<std::size_t>(3, available);
                if (mRequired < 3)
                    mView->set("levelup_instructions", "string", mView->string("_attributes"));
                else
                    mView->reset("levelup_instructions", "string");
                Panel::open();
                focus(mRequired ? 0 : int(mRows.size()));
                env.getSoundManager()->streamMusic(mRules.mMusic, MWSound::MusicType::Normal);
            }

            void redraw() override
            {
                for (std::size_t i = 0; i < mRows.size(); ++i)
                {
                    const auto& row = mRows[i];
                    const bool chosen = std::ranges::find(mChoices, row.mId) != mChoices.end();
                    mView->set(tile(i), "user0", chosen ? 2 : 1);
                    mView->set(tile(i), "user1", row.mGain > 1 && !chosen ? 2 : 1);
                    mView->set(tile(i), "user2", mRules.mMultiplier + std::to_string(row.mGain));
                    mView->set(tile(i), "user3", row.mBase + (chosen ? row.mGain : 0));
                    mView->set(tile(i), "user6", row.mGain > 0 && (chosen || !ready()) ? 2 : 1);
                }
                mView->set("levelupmenu", "user1", ready() ? 2 : 1);
                Panel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::ArrowUp || code == Key::ArrowDown)
                    focus(mIndex + (code == Key::ArrowDown ? 1 : -1));
                else if (code == Key::Home || code == Key::ArrowLeft)
                    focus(0);
                else if (code == Key::End || code == Key::ArrowRight)
                    focus(-1);
                else if (code >= Key::One && code <= Key::Eight)
                {
                    focus(code.getValue() - Key::One);
                    if (!repeat)
                        choose(mIndex);
                }
                else if (code == Key::Return || code == Key::NumpadEnter || code == Key::Space)
                {
                    if (!repeat)
                    {
                        if (ready() && code != Key::Space)
                            accept();
                        else
                            choose(mIndex);
                    }
                }
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: focus(mIndex - 1); return true;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: focus(mIndex + 1); return true;
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: focus(-1); return true;
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: focus(0); return true;
                    case SDL_CONTROLLER_BUTTON_A: choose(mIndex); return true;
                    case SDL_CONTROLLER_BUTTON_B: accept(); return true;
                    default: return false;
                }
            }
        };

        class LevelWindow final : public ModeWindow
        {
            LevelupDialog& mLevel;

            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<LevelPage>(*mMainWidget, mMenus, mLevel.getRules());
            }

        public:
            LevelWindow(MenuFactory menus, LevelupDialog& controller)
                : ModeWindow(menus)
                , mLevel(controller)
            {
            }

            bool exit() override { return false; }
            std::string_view getWindowIdForLua() const override { return mLevel.getWindowIdForLua(); }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createLevelWindow(MWGui::MenuFactory menus, MWGui::WindowBase& controller)
    {
        return std::make_unique<LevelWindow>(menus, dynamic_cast<MWGui::LevelupDialog&>(controller));
    }
}
