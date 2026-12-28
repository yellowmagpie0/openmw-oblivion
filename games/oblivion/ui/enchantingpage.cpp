#include "altarpage.hpp"
#include "inventorypage.hpp"
#include "itemselector.hpp"

#include "../world/enchanting.hpp"
#include "../world/game.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <components/esm4/loadsgst.hpp>

#include <algorithm>

namespace Oblivion::Ui
{
    namespace
    {
        using MWWorld::Ptr;
        using Key = MyGUI::KeyCode;

        class EnchantingPage final : public AltarPage
        {
            Ptr mItem;
            Ptr mMaterial;
            MWWorld::Sigil mStone;
            std::unique_ptr<ItemSelector> mPicker;

            bool sigil() const { return mType == Type::Sigil; }
            bool editable() const override { return !sigil() && !mItem.isEmpty() && mSoul > 0; }

            void populate() override
            {
                if (sigil())
                {
                    mChoices.clear();
                    for (auto& line : mPopup.describe(mStone.mEffects, EffectPopup::Details::Sigil))
                    {
                        line.mName = line.mText;
                        mChoices.push_back({ {}, std::move(line) });
                    }
                    mEffects = mStone.forItem(mKind);
                }
                else if (!editable() || (mKind == Kind::Apparel && !mEffects.empty()))
                    mChoices.clear();
                else
                    AltarPage::populate();
            }

            void selectItem(const Ptr& item)
            {
                const auto materials = MWWorld::enchantingMaterials(world());
                const auto it = std::ranges::find(materials.mItems, item, &MWWorld::Enchantable::mItem);
                const auto kind = it == materials.mItems.end() ? Kind::Spell : it->mKind;
                mItem = it == materials.mItems.end() ? Ptr{} : item;
                if (kind != mKind)
                {
                    mEffects.clear();
                    mIndex = {};
                    mTop = {};
                    mKind = kind;
                }
                mColumn = 0;
                refresh();
            }

            void selectGem(const Ptr& item)
            {
                const auto materials = MWWorld::enchantingMaterials(world());
                const auto it = std::ranges::find_if(materials.mGems, [&](const auto& gem) { return gem.first == item; });
                mMaterial = it == materials.mGems.end() ? Ptr{} : item;
                mSoul = it == materials.mGems.end() ? 0 : it->second;
                if (mKind == Kind::Apparel && !mEffects.empty())
                {
                    auto& effect = mEffects.front();
                    if (const auto choice = std::ranges::find(mAltar.mKnown, effect.mId, &ESM4::MagicDesign::mCode);
                        choice != mAltar.mKnown.end())
                        effect.mMagnitude = choice->initial(mKind, mSoul, mAltar.mSettings).mMagnitude;
                }
                refresh();
            }

            void pick(bool gem)
            {
                if (gem && sigil())
                    return;
                const auto materials = MWWorld::enchantingMaterials(world());
                std::vector<ItemSelector::Option> options;
                if (gem)
                {
                    for (const auto& entry : materials.mGems)
                        options.push_back({ entry.first });
                }
                else
                {
                    for (const auto& entry : materials.mItems)
                        options.push_back({ entry.mItem, true, entry.mEquipped });
                }
                if (!mPicker)
                    mPicker = std::make_unique<ItemSelector>(mMenus);
                const auto mode = gem ? ItemSelector::Mode::SoulGem
                    : sigil() ? ItemSelector::Mode::SigilStone : ItemSelector::Mode::Enchantment;
                mPicker->show(mode, std::move(options), false, [this, gem](const Ptr& item) {
                    if (gem)
                        selectGem(item);
                    else
                        selectItem(item);
                });
            }

            void setSlot(std::string_view rect, std::string_view icon, const Ptr& item)
            {
                mView->set(icon, "visible", item.isEmpty() ? 1 : 2);
                if (item.isEmpty())
                {
                    mView->reset(rect, "user0");
                    return;
                }
                const auto row = describeItem(
                    MWGui::ItemStack(item, nullptr, item.getCellRef().getCount()), 0, *mMenus.mVfs);
                mView->set(rect, "user0", row.mName);
                mView->set(icon, "filename", row.mIcon);
            }

            void details() override
            {
                mQuote = sigil() ? MWWorld::sigilQuote(mAltar, mStone, mKind)
                                 : ESM4::designQuote(mKind, mSoul, mAltar.mKnown, mEffects, mAltar.mSettings);
                if (sigil())
                {
                    setSlot("sigil_item_enchant_rect", "sigil_item_icon", mItem);
                    setSlot("sigil_stone_rect", "soulgem_icon", mMaterial);
                    mView->set("SigilStoneMenu", "user0", mQuote ? mQuote->mCost : -1);
                    mView->set("SigilStoneMenu", "user1", mQuote ? mQuote->mUses : -1);
                }
                else
                {
                    setSlot("ench_item_rect", "ench_item_icon", mItem);
                    setSlot("ench_soulgem_rect", "ench_soulgem_icon", mMaterial);
                    mView->set("ench_soulgem_rect", "user1", mSoul > 0 ? mSoul : -1);
                    const bool weapon = mKind == Kind::Weapon;
                    mView->set("ench_soul_cost_icon", "visible", mQuote || (editable() && !weapon) ? 2 : 1);
                    mView->set("ench_soul_cost_icon", "user0", weapon
                        ? std::to_string(mQuote ? mQuote->mCost : 0) : mView->string("_constant_effect"));
                    mView->set("ench_soul_cost_icon", "user1", mQuote && !mQuote->mAffordableCharge ? 2 : 1);
                    mView->set("ench_uses_icon", "visible", mQuote && weapon ? 2 : 1);
                    mView->set("ench_uses_icon", "user0", mQuote ? mQuote->mUses : 0);
                    mView->set("ench_gold_cost_text", "string", std::to_string(mQuote ? mQuote->mGold : 0));
                    mView->set("ench_gold_cost_text", "user0", mQuote && mQuote->mGold > mAltar.mGold ? 2 : 1);
                    mView->set("ench_gold_cost_text2", "string", std::to_string(mAltar.mGold));
                }
            }

            std::string_view creationError() const override
            {
                if (mItem.isEmpty())
                    return "Interface:SelectEnchantItem";
                if (mMaterial.isEmpty())
                    return "sNoSoul";
                if (!mQuote)
                    return "Interface:AddEnchantEffect";
                if (!mQuote->mAffordableCharge)
                    return "sLowSoul";
                if (mQuote->mGold > mAltar.mGold)
                    return "Interface:NotEnoughGold";
                if (mName.empty())
                    return "Interface:NameEnchantment";
                return {};
            }

            bool publish() override
            {
                return mQuote && MWWorld::enchantItem(world(), mItem, mMaterial, mName, mEffects, *mQuote);
            }

        public:
            EnchantingPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, Type type)
                : AltarPage(parent, menus, type)
            {
                bind(sigil() ? "sigil_item_enchant_rect" : "ench_item_rect", [this] { pick(false); });
                if (!sigil())
                    bind("ench_soulgem_rect", [this] { pick(true); });
            }

            void prepare(const Ptr& item)
            {
                clear();
                if (sigil())
                {
                    mMaterial = item;
                    mStone = MWWorld::sigilStone(world(), item);
                }
                open();
            }

            void close() override
            {
                if (mPicker)
                    mPicker->setVisible(false);
                AltarPage::close();
            }

            void clear() override
            {
                AltarPage::clear();
                mItem = {};
                mMaterial = {};
                mKind = Kind::Spell;
                mSoul = 0;
                mStone = {};
            }

            bool key(Key code, bool repeat) override
            {
                const bool choose = code == Key::Return || code == Key::NumpadEnter || code == Key::Space;
                if (code == Key::I || code == Key::One || (choose && mItem.isEmpty()))
                {
                    if (!repeat)
                        pick(false);
                    return true;
                }
                if (code == Key::G || code == Key::Two || (choose && mMaterial.isEmpty()))
                {
                    if (!repeat)
                        pick(true);
                    return true;
                }
                return AltarPage::key(code, repeat);
            }

            bool controller(int button) override
            {
                if (button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER || button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
                {
                    pick(!sigil() && button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
                    return true;
                }
                return AltarPage::controller(button);
            }
        };

        class EnchantingWindow final : public ModeWindow
        {
            bool mSigil = false;
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<EnchantingPage>(*mMainWidget, mMenus,
                    mSigil ? AltarPage::Type::Sigil : AltarPage::Type::Enchantment);
            }

        public:
            using ModeWindow::ModeWindow;

            void setPtr(const Ptr& item) override
            {
                const auto& store = *MWBase::Environment::get().getESMStore();
                const bool sigil = !item.isEmpty() && store.get<ESM4::SigilStone>().search(item.getCellRef().getRefId());
                // The world stays in colour at an altar. A carried sigil stone uses the inventory tint.
                mKeepSceneColour = !sigil;
                if (sigil != mSigil)
                {
                    mSigil = sigil;
                    mPanel = makePanel();
                }
                static_cast<EnchantingPage&>(*mPanel).prepare(item);
            }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createEnchantingWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<EnchantingWindow>(menus);
    }
}
