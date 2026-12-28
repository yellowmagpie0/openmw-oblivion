#include "effectpopup.hpp"
#include "inventorypage.hpp"
#include "itemselector.hpp"
#include "modewindow.hpp"
#include "recordlabels.hpp"
#include "textentry.hpp"

#include <games/oblivion/audio/menusound.hpp>
#include <games/oblivion/world/alchemybench.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <SDL_gamecontroller.h>
#include <algorithm>

namespace Oblivion::Ui
{
    namespace
    {
        using MWBase::Environment;
        using MWWorld::Ptr;
        using namespace MWGui;
        constexpr std::array sSlots{ "ingredient_one", "ingredient_two", "ingredient_three", "ingredient_four" };
        constexpr std::array sTools{ "mortar_icon", "alembic_icon", "calcinator_icon", "retort_icon" };

        class AlchemyPage final : public ListPanel
        {
            MWWorld::AlchemyKit mKit;
            std::array<Ptr, 4> mIngredients;
            ESM4::AlchemyResult mRecipe;
            EffectPopup mPopup;
            CraftNameField mNameField;
            std::vector<EffectLine> mEffects;
            std::unique_ptr<NameDialog> mEditor;
            std::unique_ptr<ItemSelector> mPicker;
            std::string mNamePrompt;
            std::string mName;
            bool mNamed = false;
            int mFocus = 0;

            static MWWorld::World& world() { return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld()); }

            ItemRow describe(const Ptr& item) const
            {
                return describeItem(ItemStack(item, nullptr, item.getCellRef().getCount()), 0, *mMenus.mVfs);
            }

            void focus(int slot)
            {
                mFocus = std::clamp(slot, -1, 5);
                setFocus(mFocus < 0 ? "name_background" : mFocus == 4 ? "alchemy_button_create"
                    : mFocus == 5 ? "alchemy_button_exit" : sSlots[mFocus]);
            }

            void inspect(int slot)
            {
                mFocus = slot;
                if (mIngredients[slot].isEmpty())
                    return leave();
                mPopup.show(*mView, "alchemy_background", sSlots[slot], mPopup.describe(mIngredients[slot]));
            }

            void leave() override { mPopup.hide(); }

            void rename()
            {
                leave();
                if (!mEditor)
                    mEditor = std::make_unique<NameDialog>(mMenus);
                mEditor->show(mView->string("_name"), mName, [this](std::string name) {
                    mNamed = true;
                    mName = std::move(name);
                    redraw();
                });
            }

            void create()
            {
                mNameField.finish(true);
                leave();
                if (mRecipe.mEffects.empty())
                    return;
                if (mName.empty())
                    return rename();
                MWWorld::createMixture(world(), mIngredients, mName, mRecipe);
                populate();
                redraw();
            }

            void select(int slot, const Ptr& item)
            {
                if (slot < 0 || slot >= 4)
                    return;
                mIngredients[slot] = item;
                playMenuSound(world().getStore(), item.isEmpty() ? "ITMIngredientDown" : "ITMIngredientUp");
                populate();
                redraw();
                if (!item.isEmpty() && slot < 3 && mIngredients[slot + 1].isEmpty())
                    ++slot;
                focus(slot);
            }

            bool compatible(const MWWorld::AlchemyKit::Ingredient& option, int slot) const
            {
                bool single = true;
                for (int i = 0; i < 4; ++i)
                {
                    if (slot == i || mIngredients[i].isEmpty())
                        continue;
                    single = false;
                    const std::array pair{ mIngredients[i], option.mItem };
                    if (!mKit.mixture(pair).mEffects.empty())
                        return true;
                }
                return single;
            }

            void choose(int slot)
            {
                leave();
                if (slot < 0)
                    return rename();
                if (slot == 4)
                    return create();
                if (slot == 5)
                    return Environment::get().getWindowManager()->exitCurrentGuiMode();
                populate();
                std::vector<ItemSelector::Option> options;
                for (const auto& candidate : mKit.mIngredients)
                {
                    const bool inUse = std::ranges::any_of(mIngredients, [&](const Ptr& item) {
                        return !item.isEmpty() && item.getCellRef().getRefId() == candidate.mRecipe.mId;
                    });
                    options.push_back({ candidate.mItem, inUse || compatible(candidate, slot), false, inUse });
                }
                if (!mPicker)
                    mPicker = std::make_unique<ItemSelector>(mMenus);
                // The modal covers the left side. The recipe and its
                // effects remain visible to the right of the parchment.
                mPicker->show(ItemSelector::Mode::Ingredient, std::move(options),
                    !mIngredients[slot].isEmpty(), [this, slot](Ptr item) { select(slot, item); });
            }

            void populate() override
            {
                leave();
                mKit = MWWorld::availableAlchemy(world());
                for (auto& item : mIngredients)
                    if (std::ranges::find(mKit.mIngredients, item, &MWWorld::AlchemyKit::Ingredient::mItem)
                        == mKit.mIngredients.end())
                        item = {};
                mRecipe = mKit.mixture(mIngredients);
                // A poison is applied to a weapon. Its stored Self range
                // does not describe who will receive the effect.
                mEffects = mPopup.describe(mRecipe.mEffects,
                    mRecipe.mPoison ? EffectPopup::Details::Effect : EffectPopup::Details::Spell);
                mTop = 0;
                mCount = static_cast<int>(mEffects.size());
                if (std::ranges::all_of(mIngredients, [](const Ptr& item) { return item.isEmpty(); }))
                    mNamed = false;
                if (!mNamed)
                {
                    const auto primary = std::ranges::find(mEffects, mRecipe.mPrimary, &EffectLine::mIndex);
                    mName = primary == mEffects.end() ? std::string() : primary->mName;
                }
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                mView->set(tile, "user0", index);
                mView->set(tile, "user1", mEffects[index].mIcon);
                mView->set(tile, "user3", mEffects[index].mText);
            }

            void activate(int) override {}

        public:
            AlchemyPage(MyGUI::Widget& parent, MenuFactory menus)
                : ListPanel(parent, menus, "menus/dialog/alchemy.xml")
                , mPopup(*mHost, menus)
                , mNameField(*this, "", [this](std::string name) {
                    mNamed = !name.empty();
                    mName = std::move(name);
                    if (!mNamed)
                        populate();
                })
            {
                bind("alchemy_background", {});
                makeList("effect_template", "effect_list", 5, "effect_list_scroll_bar");
                bind("name_background", [this] { leave(); mNameField.begin(mName); }, [this] { mFocus = -1; });
                for (int i = 0; i < 4; ++i)
                    if (auto* row = bind(sSlots[i], [this, i] { choose(i); }, [this, i] { inspect(i); }))
                        row->eventMouseLostFocus += MyGUI::newDelegate(static_cast<ListPanel*>(this), &AlchemyPage::focusLost);
                bind("alchemy_button_create", [this] { create(); }, [this] { mFocus = 4; });
                bind("alchemy_button_exit", [this] { choose(5); }, [this] { mFocus = 5; });
            }

            void open() override
            {
                mNamePrompt = mView->string("_name");
                const auto name = recordWord(mNamePrompt, "Name");
                const auto potion = RecordLabels{ world().getStore() }.book(0x6a801, "Potion");
                if (!name.empty() && !potion.empty())
                    mNamePrompt = name + " " + potion;
                populate();
                Panel::open();
                focus(mFocus);
            }

            void update(float) override { mNameField.update(); }

            void close() override
            {
                mNameField.reset();
                if (mPicker)
                    mPicker->setVisible(false);
                if (mEditor)
                    mEditor->setVisible(false);
                leave();
                Panel::close();
            }

            void clear() override
            {
                mNameField.reset();
                ListPanel::clear();
                mKit = {};
                mIngredients = {};
                mRecipe = {};
                mEffects.clear();
                mNamed = false;
                mName.clear();
                mFocus = 0;
            }

            void redraw() override
            {
                mView->set("name_text", "string", mName.empty() ? mNamePrompt : mName);
                for (std::size_t i = 0; i < 4; ++i)
                {
                    const auto& tool = mKit.mApparatus[i];
                    mView->set(sTools[i], "visible", tool.isEmpty() ? 1 : 2);
                    if (!tool.isEmpty())
                        mView->set(sTools[i], "filename", describe(tool).mIcon);
                    const auto& item = mIngredients[i];
                    const auto icon = std::string(sSlots[i]) + "_icon";
                    mView->set(icon, "visible", item.isEmpty() ? 1 : 2);
                    if (item.isEmpty())
                    {
                        mView->set(sSlots[i], "user0", mView->string("_addingredient"));
                        continue;
                    }
                    const auto row = describe(item);
                    mView->set(icon, "filename", row.mIcon);
                    mView->set(icon, "user0", itemAmount(row.mStack.mCount));
                    mView->set(sSlots[i], "user0", row.mName);
                }
                mView->set("alchemy_button_create", "user1", mCount ? 2 : 1);
                ListPanel::redraw();
                mNameField.place();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::Escape)
                    return mNameField.finish(false);
                if (code == Key::ArrowUp || code == Key::ArrowDown)
                    focus(mFocus + (code == Key::ArrowUp ? -1 : 1));
                else if (code == Key::ArrowRight && mFocus == 4)
                    focus(5);
                else if (code == Key::ArrowLeft && mFocus == 5)
                    focus(4);
                else if (code == Key::PageDown || code == Key::PageUp)
                    scroll(code == Key::PageDown ? 1 : -1);
                else if (code == Key::Return || code == Key::Space || code == Key::NumpadEnter)
                {
                    if (!repeat)
                        choose(mFocus);
                }
                else if ((code == Key::C || code == Key::X) && !repeat)
                    create();
                else if (code == Key::N && !repeat)
                    rename();
                else if ((code == Key::Backspace || code == Key::Delete) && !repeat)
                    select(mFocus, {});
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(MyGUI::KeyCode::ArrowUp, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(MyGUI::KeyCode::ArrowDown, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(MyGUI::KeyCode::ArrowLeft, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(MyGUI::KeyCode::ArrowRight, false);
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: scroll(-1); return true;
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: scroll(1); return true;
                    case SDL_CONTROLLER_BUTTON_A: choose(mFocus); return true;
                    case SDL_CONTROLLER_BUTTON_X: create(); return true;
                    case SDL_CONTROLLER_BUTTON_Y: rename(); return true;
                    default: return false;
                }
            }
        };

        class AlchemyWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override { return std::make_unique<AlchemyPage>(*mMainWidget, mMenus); }

        public:
            using ModeWindow::ModeWindow;
            void setPtr(const Ptr&) override
            {
                mPanel->clear();
                mPanel->open();
            }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createAlchemyWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<AlchemyWindow>(menus);
    }
}
