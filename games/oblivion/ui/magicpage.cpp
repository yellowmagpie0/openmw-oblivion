#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include "activeeffects.hpp"
#include "magicpage.hpp"
#include "recordlabels.hpp"
#include "magiccolumns.hpp"
#include "effectpopup.hpp"
#include "effectterms.hpp"
#include "hotkeywheel.hpp"
#include "windows.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/statemanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/presentationrules.hpp>
#include <apps/openmw/mwgui/quickkeyresources.hpp>
#include <apps/openmw/mwgui/spellwindow.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/debug/debuglog.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadspel.hpp>

#include <MyGUI_Window.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <format>
#include <set>

namespace Oblivion::Ui
{
    bool ReadiedMagic::canCast()
    {
        auto& env = MWBase::Environment::get();
        auto* world = dynamic_cast<MWWorld::World*>(env.getWorldOrNull());
        if (!world || env.getStateManager()->getState() != MWBase::StateManager::State_Running)
            return false;
        const auto* service = MWMechanics::combatService(*world);
        const auto windows = env.getWindowManager();
        const auto scroll = windows->getSelectedEnchantItem();
        if (!scroll.isEmpty())
        {
            const auto& store = world->getStore();
            const auto& ref = scroll.getCellRef();
            const auto key = store.get<ESM4::Book>().findFormKey(ref.getRefId());
            if (!key || ref.getCount() < 1)
                return false;
            if (mSpell != key)
            {
                const auto* book = store.get<ESM4::Book>().search(*key);
                mCast = book ? MWMechanics::resolvePlayerScrollCast(store, *book) : std::nullopt;
                mSpell = key;
            }
            return mCast.has_value();
        }
        const auto id = windows->getSelectedSpell();
        if (!service || id.empty())
        {
            mSpell.reset();
            return false;
        }
        const auto key = id.is<ESM::GeneratedRefId>() ? MWWorld::OblivionInventory::sharedKey(id)
                                                     : world->getStore().get<ESM4::Spell>().findFormKey(id);
        if (!key)
            return false;
        std::array<int, 7> skills;
        for (unsigned int i = 0; i < 6; ++i)
            skills[i] = service->getPlayerIntegerValue(static_cast<std::uint8_t>(ESM4::AV::Alteration + i));
        skills.back() = service->getPlayerIntegerValue(ESM4::AV::Luck);
        if (key != mSpell || skills != mSkills)
        {
            try
            {
                mCast = MWMechanics::resolvePlayerSpellCast(*world, *key);
            }
            catch (const std::exception& error)
            {
                Log(Debug::Warning) << "Cannot determine spell readiness for " << key->serialize() << ": " << error.what();
                mCast.reset();
            }
            mSpell = key;
            mSkills = skills;
        }
        return mCast && mCast->check(*world, *key) == MWMechanics::PlayerSpellCast::Result::Ready;
    }

    namespace
    {
        using namespace MWGui;

        constexpr std::array<std::string_view, 4> sHeaders{
            "magic_greater_header", "magic_lesser_header", "magic_spells_header", "magic_scrolls_header"
        };

        struct Entry
        {
            Spell mSpell;
            int mGroup = 0;
            int mTab = 1;
            std::vector<EffectLine> mEffects;
            std::string mItemIcon;
        };

        class MagicPage final : public ListPanel
        {
            SpellWindow& mSpells;
            EffectPopup mPopup;
            const std::string mEffectiveness;
            std::vector<Entry> mEntries;
            bool mDescending = false;
            bool mSortCost = false;
            float mCheckEffects = 0.f;
            // ActiveIcon names are borrowed for one update. Retain only stable
            // identities and times, including shorter effects on the same item.
            std::vector<std::pair<ESM::RefId, std::optional<float>>> mSources;
            std::vector<ESM4::TimedMagic> mApplications;

            void addSpells(MWBase::World& world)
            {
                SpellModel model(world.getPlayerPtr());
                model.update();
                for (std::size_t i = 0; i < model.getItemCount(); ++i)
                {
                    Entry row;
                    row.mSpell = model.getItem(static_cast<int>(i));
                    std::vector<ESM4::SpellEffect> effects;
                    if (row.mSpell.mType == Spell::Type_EnchantedItem)
                    {
                        const auto& item = row.mSpell.mItem;
                        effects = effectsForItem(item);
                        if (const auto icon = item.getClass().getInventoryIcon(item); !icon.empty())
                            row.mItemIcon = QuickKeyResources::inventoryIcon(icon, *mMenus.mVfs).value();
                        row.mGroup = 4;
                    }
                    else if (row.mSpell.mId.is<ESM::GeneratedRefId>())
                    {
                        effects = effectsForRecord(world.getStore(), row.mSpell.mId);
                        row.mGroup = 3;
                    }
                    else if (const auto* spell = world.getStore().get<ESM4::Spell>().search(row.mSpell.mId);
                             spell && spell->mData)
                    {
                        effects = spell->mEffects;
                        const auto type = spell->mData->mType;
                        row.mGroup = type == ESM4::SpellData::Power ? 1 : type == ESM4::SpellData::LesserPower ? 2 : 3;
                    }
                    else
                        continue;
                    // The range tabs in the archive are target, touch, self.
                    // Multi-effect spells are available under each applicable range.
                    const auto matches = [this](const ESM4::SpellEffect& effect) {
                        return effect.mRange <= 2 && static_cast<int>(4 - effect.mRange) == mTab;
                    };
                    if (mTab != 1 && !std::ranges::any_of(effects, matches))
                        continue;
                    row.mTab = mTab == 1 && !effects.empty() ? 4 - static_cast<int>(effects.front().mRange) : mTab;
                    row.mEffects = mPopup.describe(effects, EffectPopup::Details::Spell);
                    if (row.mItemIcon.empty() && effects.size() > 1)
                        row.mItemIcon = mPopup.icon(spellIcon(world.getStore(), effects));
                    mEntries.push_back(std::move(row));
                }
            }

            static const ESM4::RuntimeActorValues* playerValues(MWBase::World& world)
            {
                const auto* native = dynamic_cast<MWWorld::World*>(&world);
                const auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
                return combat ? combat->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
            }

            std::string sourceType(const MWWorld::ESMStore& store, const ESM::RefId& id,
                const ESM4::TimedMagic* application) const
            {
                const RecordLabels text{ store };
                if (const auto* spell = store.get<ESM4::Spell>().search(id); spell && spell->mData)
                {
                    switch (spell->mData->mType)
                    {
                        case ESM4::SpellData::Ability: return text.book(0x6a835, "ability");
                        case ESM4::SpellData::Disease: return text.book(0x6a808, "disease");
                        case ESM4::SpellData::LesserPower: return mView->string("_lesserpower");
                        case ESM4::SpellData::Power:
                        {
                            auto power = mView->string("_greaterpower");
                            auto label = recordWord(power, "power");
                            return label.empty() ? power : label;
                        }
                    }
                    return recordWord(mView->string("_buy_spell"), "spell");
                }
                if (id.is<ESM::GeneratedRefId>() && store.get<ESM::Spell>().search(id))
                    return recordWord(mView->string("_buy_spell"), "spell");
                if (application && application->mOrigin == ESM4::MagicOrigin::Poison)
                    return text.book(0x81f8d, "poison");
                if (store.get<ESM4::Potion>().search(id)
                    || (id.is<ESM::GeneratedRefId>() && store.get<ESM::Potion>().search(id)))
                    return text.book(0x6a801, "potion");
                if (store.get<ESM4::Ingredient>().search(id))
                {
                    auto label = text.book(0x24567, "wortcraft");
                    return label.empty() ? recordWord(mView->string("_addingredient"), "ingredient") : label;
                }
                return text.book(0x823a1, "enchantment");
            }

            void addActive(MWBase::World& world)
            {
                const auto* rules = MWGui::presentationRules(world);
                if (!rules)
                    return;
                const auto* values = playerValues(world);
                if (values)
                    mApplications = values->mTimedMagic;
                const ESM::FormKeyResolver resolver(world.getContentFiles());
                std::set<ESM::RefId> seen;
                std::vector<ActiveEffect> rows;
                auto sources = rules->mActive(world);
                for (const auto& active : sources)
                    mSources.emplace_back(active.mId, active.mRemaining);
                // Constant abilities precede temporary bonuses in source
                // popups. New casts appear above earlier temporary effects.
                auto timed = std::stable_partition(sources.begin(), sources.end(),
                    [](const ActiveIcon& active) { return !active.mRemaining; });
                std::reverse(timed, sources.end());
                const auto& store = world.getStore();
                for (const auto& active : sources)
                {
                    if (!seen.insert(active.mId).second)
                        continue;
                    auto effects = effectsForRecord(store, active.mId);
                    if (effects.empty())
                        continue;
                    // Eating an ingredient only applies its first effect.
                    if (world.getStore().get<ESM4::Ingredient>().search(active.mId))
                        effects.resize(1);
                    // A bottle or spell may have multiple simultaneous applications,
                    // different durations or a mix of instant and lasting effects.
                    std::vector<const ESM4::TimedMagic*> live;
                    if (!mApplications.empty())
                    {
                        auto source = MWWorld::OblivionInventory::sharedKey(active.mId);
                        if (const auto* id = active.mId.getIf<ESM::FormId>())
                            source = resolver.toFormKey(*id);
                        for (const auto& effect : mApplications)
                            if (source && *source == effect.mSource)
                                live.push_back(&effect);
                    }
                    if (!live.empty())
                    {
                        effects.clear();
                        for (const auto* effect : live)
                            effects.push_back({ effect->mCode, static_cast<unsigned>(std::round(effect->mMagnitude)),
                                0, static_cast<unsigned>(effect->mDuration), ESM4::SpellEffect::Self, effect->mActorValue, {} });
                    }
                    orderActiveEffects(effects);
                    const auto type = sourceType(store, active.mId, live.empty() ? nullptr : live.front());
                    auto name = active.mName;
                    if (const auto* book = store.get<ESM4::Book>().search(active.mId))
                        if (const auto* enchantment = MWWorld::resolveOblivionScrollEnchantment(store, *book))
                            name = enchantment->mFullName;
                    for (const auto& line : mPopup.describe(effects, EffectPopup::Details::Name))
                    {
                        const auto& effect = effects[line.mIndex];
                        const auto* setting = MWWorld::oblivionWeaponEffect(store, effect.mId);
                        addActiveEffect(rows, effect, setting ? effectDisplayFlags(*setting) : 0, line.mName,
                            line.mIcon, type, name);
                    }
                }
                for (auto& effect : rows)
                {
                    auto& row = mEntries.emplace_back();
                    row.mTab = 5;
                    row.mSpell.mName = std::move(effect.mName);
                    if (effect.mTotal)
                        row.mSpell.mCostColumn = std::to_string(effect.mTotal);
                    for (auto& source : effect.mSources)
                        row.mEffects.push_back({ std::move(source.mText), effect.mIcon, {}, row.mEffects.size() });
                }
            }

            void sortEntries()
            {
                std::stable_sort(mEntries.begin(), mEntries.end(), [&](const Entry& a, const Entry& b) {
                    if (a.mGroup != b.mGroup)
                        return a.mGroup < b.mGroup;
                    const auto& lhs = mDescending ? b.mSpell : a.mSpell;
                    const auto& rhs = mDescending ? a.mSpell : b.mSpell;
                    if (mSortCost && lhs.mCostColumn != rhs.mCostColumn)
                    {
                        if (lhs.mCostColumn.size() != rhs.mCostColumn.size())
                            return lhs.mCostColumn.size() < rhs.mCostColumn.size();
                        return lhs.mCostColumn < rhs.mCostColumn;
                    }
                    return Misc::StringUtils::ciLess(lhs.mName, rhs.mName);
                });
            }

            void sortBy(bool cost)
            {
                mDescending = mSortCost == cost ? !mDescending : cost;
                mSortCost = cost;
                mSelected = mTop = 0;
                sortEntries();
                redraw();
            }

            void populate() override
            {
                leave();
                mEntries.clear();
                mSources.clear();
                mApplications.clear();
                mCheckEffects = 0.f;
                auto& world = *MWBase::Environment::get().getWorld();
                if (mTab == 5)
                    addActive(world);
                else
                {
                    addSpells(world);
                    sortEntries();
                }
                mCount = static_cast<int>(mEntries.size());
                mView->set("magicmenu", "user0", mTab);
                // Both ornaments derive their positions from the hidden
                // spell header even when the Active Effects heading is used.
                if (mTab == 5)
                    mView->set("magic_headers_top", "_header_0", mView->string("_activeeffects"));
                else
                    mView->reset("magic_headers_top", "_header_0");
                mView->set("magicmenu", "user5", mCount);
                mView->set("magic_list_contents", "user0", mCount);
                const float power = MWMechanics::oblivionCombatSpellPower(world, world.getPlayerPtr());
                const auto percent = std::format("{:.0f}%", power * 100);
                mView->set("magicmenu", "user6", mEffectiveness.empty() ? percent : mEffectiveness + " " + percent);
            }

            std::string_view header(int index) const override
            {
                const int group = mEntries[index].mGroup;
                if (group && group != mEntries[index - 1].mGroup)
                    return sHeaders[group - 1];
                return {};
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const auto& row = mEntries[index];
                const auto& spell = row.mSpell;
                const auto count = spell.mCount > 1 ? " (" + std::to_string(spell.mCount) + ")" : "";
                mView->set(tile, "user1", spell.mName + count);
                mView->set(tile, "user3", "");
                mView->set(tile, "user4", "");
                mView->set(tile, "user5", spell.mCostColumn);
                mView->set(tile, "user6", !row.mItemIcon.empty() || row.mEffects.empty()
                    ? row.mItemIcon : row.mEffects.front().mIcon);
                mView->set(tile, "user7", row.mGroup);
                mView->set(tile, "user8", 2);
                mView->set(tile, "user9", row.mTab - 1);
                mView->set(tile, "user10", spell.mSelected ? 2 : 1);
                mView->set(tile, "user11", index);
                const auto width = magicNameWidth([&](std::string_view name, std::string_view trait) {
                    return mView->number(tile + "/" + std::string(name), trait);
                }, false, false, !spell.mCostColumn.empty());
                if (width > 0)
                    mView->set(tile + "/magic_item_name", "wrapwidth", width);
                else
                    mView->reset(tile + "/magic_item_name", "wrapwidth");
            }

            void activate(int index) override
            {
                if (mTab == 5)
                    return;
                const auto& spell = mEntries[index].mSpell;
                using Type = ESM::QuickKeys::Type;
                if (mWheel && mWheel->assign(
                        { spell.mType == Spell::Type_EnchantedItem ? Type::MagicItem : Type::Magic, spell.mId }))
                    return;
                mSpells.selectSpell(spell);
                populate();
                redraw();
            }

            void hover(int index) override
            {
                if (mWheel && mWheel->selected() >= 0)
                    return leave();
                const auto& row = mEntries[index];
                std::string footer;
                if (mTab != 5 && row.mSpell.mType == Spell::Type_EnchantedItem)
                {
                    const auto& store = MWBase::Environment::get().getWorld()->getStore();
                    const auto* book = store.get<ESM4::Book>().search(row.mSpell.mId);
                    if (!book || !MWMechanics::resolvePlayerScrollCast(store, *book))
                        footer = unavailableItem(row.mSpell.mName);
                }
                else if (mTab != 5)
                {
                    auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                    const auto& id = row.mSpell.mId;
                    const auto key = id.is<ESM::GeneratedRefId>() ? MWWorld::OblivionInventory::sharedKey(id)
                                                                 : world.getStore().get<ESM4::Spell>().findFormKey(id);
                    if (key)
                        footer = spellRequirement(world, *key, row.mSpell.mName);
                }
                mPopup.show(*mView, "magic_background", "entry" + std::to_string(index - mTop),
                    row.mEffects, footer);
            }

            void leave() override { mPopup.hide(); }

        public:
            MagicPage(MyGUI::Widget& parent, MenuFactory menus, SpellWindow& spells)
                : ListPanel(parent, menus, "menus/main/magic_menu.xml")
                , mSpells(spells)
                , mPopup(*mHost, menus)
                , mEffectiveness(effectivenessLabel(*menus.mVfs, *mView))
            {
                makeTabs("magic_tabs_p", 5);
                makeList("magic_item_template", "magic_list_contents", 6, "magic_scroll_bar");
                mHeaderStep = 81;
                bind("magic_p1234_header_top", [this] { sortBy(false); });
                bind("magic_cost_icon", [this] { sortBy(true); });
            }

            void open() override
            {
                populate();
                Panel::open();
            }

            void close() override
            {
                mEntries.clear();
                mSources.clear();
                mApplications.clear();
                mCount = 0;
                Panel::close();
            }

            void update(float dt) override
            {
                // A cast or expiry can finish in the frame the menu opens.
                // Keep the selected row and tooltip undisturbed while paused.
                if (mTab != 5 || (mCheckEffects -= dt) > 0.f)
                    return;
                mCheckEffects = .2f;
                auto& world = *MWBase::Environment::get().getWorld();
                const auto* rules = MWGui::presentationRules(world);
                const auto* values = playerValues(world);
                if (!rules || ((values ? values->mTimedMagic == mApplications : mApplications.empty())
                        && std::ranges::equal(mSources, rules->mActive(world), [](const auto& saved, const ActiveIcon& live) {
                               return saved.first == live.mId && saved.second == live.mRemaining;
                           })))
                    return;
                populate();
                redraw();
                refreshFocus();
            }

            void redraw() override
            {
                const bool selectable = mTab != 5 && mSelected >= 0 && mSelected < mCount;
                const bool choosing = mWheel && mWheel->selected() >= 0;
                if (choosing)
                    leave();
                const bool canSelect = selectable && (choosing || !mEntries[mSelected].mSpell.mSelected);
                mView->set("magicmenu", "user11", canSelect ? 1 : 2);
                mView->set("magic_hint_equip", "user0", mView->string(choosing ? "_quickkey" : "_equip"));
                mView->set("magic_hint_quickkey", "visible", selectable || choosing ? 2 : 1);
                mView->set("magic_hint_quickkey", "user0", mView->string(choosing ? "_done" : "_quickkey"));
                mView->set("magic_hint_left_stick", "user0", mView->string(choosing ? "_move" : "_move_tab"));
                for (auto name : sHeaders)
                    mView->set(name, "visible", 1);
                const auto group = mEntries.empty() ? 0 : mEntries[std::clamp(mTop, 0, firstFor(mCount - 1))].mGroup;
                mView->set("magic_headers_top", "_headernum", group);
                ListPanel::redraw();
            }
        };
    }

    std::unique_ptr<Panel> createMagicPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, MWGui::SpellWindow& spells)
    {
        return std::make_unique<MagicPage>(parent, menus, spells);
    }
}
