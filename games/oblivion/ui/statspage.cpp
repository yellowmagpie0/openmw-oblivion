#include "statspage.hpp"
#include "characterdata.hpp"

#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/loadgmst.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadrace.hpp>

#include <MyGUI_RenderManager.h>
#include <algorithm>
#include <cmath>

namespace Oblivion::Ui
{
    namespace
    {
        constexpr std::array<std::string_view, 8> sAttributes{
            "strength", "intelligence", "willpower", "agility", "speed", "endurance", "personality", "luck"
        };
        constexpr std::array<std::string_view, 7> sSummary{
            "race", "birthsign", "class", "level", "health", "magica", "fatigue"
        };

        class StatsPage final : public ListPanel
        {
            std::array<CharacterField, sSummary.size()> mSummary;
            std::array<CharacterField, sAttributes.size()> mAttributes;
            std::vector<CharacterSkill> mSkills;
            std::vector<FactionRank> mFactions;
            std::vector<std::pair<std::string, int>> mMisc;
            int mMajors = 0;

            void summary(MWWorld::World& world)
            {
                const auto& store = world.getStore();
                const auto player = world.getPlayerPtr();
                const auto& stats = player.getClass().getNpcStats(player);
                const auto& npc = *player.get<ESM::NPC>()->mBase;
                mSummary = {};
                if (const auto* race = store.get<ESM4::Race>().search(npc.mRace))
                    mSummary[0] = { race->mFullName, race->mDesc, {} };
                if (const auto* sign = store.get<ESM4::BirthSign>().search(world.getPlayer().getBirthSign()))
                    mSummary[1] = { sign->mFullName, sign->mDescription, sign->mIcon };
                if (const auto* cls = store.get<ESM4::Class>().search(npc.mClass))
                    mSummary[2] = { cls->mFullName, cls->mDesc, cls->mIcon };
                else if (const auto* custom = store.get<ESM::Class>().search(npc.mClass))
                    mSummary[2] = { custom->mName, custom->mDescription, {} };
                mView->set("stat_p1", "user1", npc.mName);
                for (int i = 0; i < 3; ++i)
                {
                    const auto& field = mSummary[i];
                    mView->set("stat_p1", "user" + std::to_string(i + 2),
                        field.mName.empty() ? mView->string("_none") : field.mName);
                }
                mView->set("stat_p1", "user5", stats.getLevel());
                const int total = store.get<ESM::GameSetting>().find("iLevelUpTotal")->mValue.getInteger();
                mSummary[3].mDescription = mView->string("_levelprogress") + " "
                    + std::to_string(stats.getLevelProgress()) + "/" + std::to_string(total);
                const std::array bars{ stats.getHealth(), stats.getMagicka(), stats.getFatigue() };
                constexpr std::array names{ "Health", "Magicka", "Fatigue" };
                for (int i = 0; i < 3; ++i)
                {
                    const auto& value = bars[i];
                    mView->set("stat_p1", "user" + std::to_string(i * 2 + 6), std::floor(value.getCurrent()));
                    mView->set("stat_p1", "user" + std::to_string(i * 2 + 7), std::floor(value.getModified()));
                    mView->set("stat_p1", "user" + std::to_string(i + 12), value.getModified() - value.getBase());
                    mSummary[i + 4].mDescription = textSetting(store, std::string("sDerivedAttributeDesc") + names[i]);
                }
                mView->set("stat_p3", "user1", total);
                mView->set("stat_p3", "user2", std::min(total, stats.getLevelProgress()));
            }

            void attributes(MWWorld::World& world)
            {
                const auto* combat = MWMechanics::combatService(world);
                for (std::size_t i = 0; i < sAttributes.size(); ++i)
                {
                    const auto name = std::string(sAttributes[i]);
                    mAttributes[i] = { mView->string("_" + name), textSetting(world.getStore(), "sAttributeDesc" + name),
                        "menus/stats/stat_pop_icon_" + name + ".dds" };
                    mView->set("stat_p2", "user" + std::to_string(i + 1), combat ? combat->getPlayerIntegerValue(i) : 0);
                    mView->set("stat_p2", "user" + std::to_string(i + 9), combat ? combat->getPlayerBaseValue(i) : 0);
                }
            }

            void miscellaneous(MWWorld::World& world)
            {
                mMisc.clear();
                const auto& store = world.getStore();
                const auto* scripts = MWWorld::scriptHost(world);
                if (!scripts)
                    return;
                const auto add = [&](std::string label, std::int64_t value) {
                    if (!label.empty())
                        mMisc.emplace_back(std::move(label), value);
                };
                const auto* combat = MWMechanics::combatService(world);
                const auto* values = combat ? combat->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
                if (values && values->mReputation)
                {
                    add(textSetting(store, "sMiscFame"), values->mReputation->mFame);
                    add(textSetting(store, "sMiscInfamy"), values->mReputation->mInfamy);
                }
                // Some localized masters only override a subset of the
                // executable's strings. Never display internal record keys.
                add(textSetting(store, "sMiscNumPlacesDiscovered"), scripts->playerMiscStat(ESM4::MiscStat::PlacesFound));
                add(mView->string("_skills"), scripts->playerMiscStat(ESM4::MiscStat::SkillIncreases));
                add(mView->string("_books"), scripts->playerMiscStat(ESM4::MiscStat::BooksRead));
                add(mView->string("_skills") + " / " + mView->string("_books"),
                    scripts->playerMiscStat(ESM4::MiscStat::SkillBooksLearned));
                add(textSetting(store, "sMiscMurders"), scripts->playerMiscStat(ESM4::MiscStat::Murders));
            }

            void populate() override
            {
                leave();
                auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                mView->set("statsmenu", "user0", mTab);
                switch (mTab)
                {
                    case 1:
                        summary(world);
                        useList(0, {}, {});
                        mCount = sSummary.size();
                        break;
                    case 2:
                        attributes(world);
                        useList(0, {}, {});
                        mCount = sAttributes.size();
                        break;
                    case 3:
                        summary(world);
                        mSkills = characterSkills(world);
                        mMajors = std::ranges::count_if(mSkills, &CharacterSkill::mMajor);
                        mView->set("stat_p3", "user3", mMajors);
                        mView->set("stat_p3", "user4", mMajors ? 1 : 2);
                        useList(7, "stat_p3_scroll_bar", "skill");
                        mCount = static_cast<int>(mSkills.size());
                        break;
                    case 4:
                        mFactions = characterFactions(world);
                        useList(3, "stat_p4_scroll_bar", "faction");
                        mCount = static_cast<int>(mFactions.size());
                        break;
                    case 5:
                        miscellaneous(world);
                        useList(14, "stat_p5_scroll_bar", "misc");
                        mCount = static_cast<int>(mMisc.size());
                        break;
                }
            }

            std::string_view header(int index) const override
            {
                return mTab == 3 && index == mMajors ? "stat_p3_minor_label" : "";
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                if (mTab == 3)
                {
                    const auto& skill = mSkills[index];
                    mView->set(tile, "user1", std::max(1.f, skill.mRequirement));
                    mView->set(tile, "user2", skill.mExperience);
                    mView->set(tile, "user3", skill.mValue);
                    mView->set(tile, "user4", skill.mName);
                    mView->set(tile, "user5", skill.mIcon);
                    mView->set(tile + "/stat_item_icon", "zoom", -1);
                    mView->set(tile, "user6", skill.mId);
                    mView->set(tile, "user7", skill.mBase);
                }
                else if (mTab == 4)
                {
                    const auto& faction = mFactions[index];
                    mView->set(tile, "user1", faction.mName);
                    mView->set(tile, "user2", faction.mRank);
                    mView->set(tile, "user3", faction.mNext);
                    mView->set(tile, "user4", faction.mIcon);
                    mView->set(tile, "user5", 2);
                }
                else if (mTab == 5)
                {
                    mView->set(tile, "user1", mMisc[index].first);
                    mView->set(tile, "user2", mMisc[index].second);
                    mView->set(tile, "y", index * 35);
                }
            }

            std::string fixedTile(int i) const
            {
                if (mTab == 1)
                    return "stat_p1_" + std::string(sSummary[i]) + "_layout";
                return "stat_p2_" + std::string(sAttributes[i]) + "_layout";
            }

            void hover(int index) override
            {
                if (index < 0 || index >= mCount || mTab == 5)
                    return leave();
                const auto name = mTab < 3 ? fixedTile(index) : rowName(index - mTop);
                const auto coord = mView->bounds(name);
                if (mTab == 4)
                {
                    const auto& faction = mFactions[index];
                    if (faction.mNext.empty())
                        return leave();
                    mView->set("stat_pop_background", "user3", mView->string("_nextrank") + " " + faction.mNext);
                    mView->set("stat_pop_background", "user4", 1);
                }
                else
                {
                    const CharacterField& field = mTab == 1 ? mSummary[index]
                        : mTab == 2 ? mAttributes[index] : static_cast<const CharacterField&>(mSkills[index]);
                    if (field.mDescription.empty() && field.mIcon.empty())
                        return leave();
                    mView->set("stat_pop_background", "user2", field.mIcon);
                    mView->set("stat_pop_background", "user3", field.mDescription);
                    mView->set("stat_pop_background", "user4", field.mIcon.empty() ? 1 : 2);
                }
                mView->set("stat_pop_background", "visible", 2);
                mView->set("stat_pop_background", "user0", 1);
                Panel::redraw();
                const auto height = mView->bounds("stat_pop_background").height;
                const int maxY = std::max(0, mHost->getHeight() - height - 8);
                mView->set("stat_pop_background", "y", std::clamp(coord.top - height / 2, 0, maxY) / mView->scale());
                Panel::redraw();
            }

            void leave() override
            {
                mView->set("stat_pop_background", "visible", 1);
                if (mHost->getVisible())
                    Panel::redraw();
            }

            void activate(int index) override { hover(index); }

        public:
            StatsPage(MyGUI::Widget& parent, MWGui::MenuFactory menus)
                : ListPanel(parent, menus, "menus/main/stats_menu.xml")
            {
                makeTabs("stat_tabs_p", 5);
                for (mTab = 1; mTab <= 2; ++mTab)
                {
                    const int count = mTab == 1 ? sSummary.size() : sAttributes.size();
                    for (int i = 0; i < count; ++i)
                    {
                        auto* button = bind(fixedTile(i), [this, i] { hover(i); }, [this, i] {
                            mSelected = i;
                            hover(i);
                        });
                        if (button)
                            button->eventMouseLostFocus += MyGUI::newDelegate(static_cast<ListPanel*>(this), &StatsPage::focusLost);
                    }
                }
                makeList("stat_skill_template", "stat_p3_window_pane", 7, "stat_p3_scroll_bar", "skill");
                makeList("stat_faction_template", "stat_p4_window_pane", 3, "stat_p4_scroll_bar", "faction");
                makeList("stat_misc_template", "stat_p5_window_pane", 14, "stat_p5_scroll_bar", "misc");
                mHeaderStep = 70;
                mTab = 1;
            }

            void open() override
            {
                populate();
                Panel::open();
            }

            void redraw() override
            {
                mView->set("stat_p3_minor_label", "visible", 1);
                if (mTab < 3)
                    Panel::redraw();
                else
                    ListPanel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                if (mTab < 3 && (code == MyGUI::KeyCode::ArrowUp || code == MyGUI::KeyCode::ArrowDown))
                {
                    mSelected = std::clamp(mSelected + (code == MyGUI::KeyCode::ArrowUp ? -1 : 1), 0, mCount - 1);
                    setFocus(fixedTile(mSelected));
                    hover(mSelected);
                    return true;
                }
                return ListPanel::key(code, repeat);
            }
        };
    }

    std::unique_ptr<Panel> createStatsPage(MyGUI::Widget& parent, MWGui::MenuFactory menus)
    {
        return std::make_unique<StatsPage>(parent, menus);
    }
}
