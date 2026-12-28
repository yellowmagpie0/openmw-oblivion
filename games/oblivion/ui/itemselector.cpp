#include "itemselector.hpp"

#include "effectpopup.hpp"
#include "inventorypage.hpp"
#include "recordlabels.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>

#include <apps/openmw/mwworld/cellref.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <SDL_gamecontroller.h>
#include <algorithm>
#include <utility>

namespace Oblivion::Ui
{
    namespace
    {
        class SelectorPage final : public ListPanel
        {
            struct Row
            {
                ItemSelector::Option mOption;
                ItemRow mRow;
            };
            std::vector<Row> mOptions;
            std::vector<std::size_t> mIndices;
            EffectPopup mPopup;
            ItemSelector::Select mChoose;
            bool mCanRemove = false;
            bool mCanFilter = false;
            bool mFiltered = false;
            std::string mViewAll;
            std::string mFilter;

            void populate() override
            {
                leave();
                mIndices.clear();
                for (std::size_t i = 0; i < mOptions.size(); ++i)
                    if (!mFiltered || mOptions[i].mOption.mMatches)
                        mIndices.push_back(i);
                mCount = static_cast<int>(mIndices.size());
                mView->set("rep_button_filter", "user0", mFiltered ? mViewAll : mFilter);
                // Keep used ingredients in the list, including in the
                // filtered view. They still have tooltips, but may not be
                // selected twice. Start keyboard navigation on a usable row.
                const auto first = std::ranges::find_if(mIndices, [&](std::size_t index) {
                    return !mOptions[index].mOption.mInUse;
                });
                mSelected = first == mIndices.end() ? 0 : static_cast<int>(first - mIndices.begin());
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const auto& [option, row] = mOptions[mIndices[index]];
                mView->set(tile, "user1", row.mName);
                mView->set(tile, "user5", option.mValue);
                // The repair template normally shows a percentage. Soul charges can take four digits.
                mView->set(tile + "/rep_item_health", "wrapwidth", 80);
                mView->set(tile, "user6", row.mIcon);
                mView->set(tile, "user7", itemAmount(row.mStack.mCount));
                mView->set(tile, "user10", option.mEquipped ? 2 : 1);
                mView->set(tile, "user12", option.mInUse ? 2 : 1);
                mView->set(tile + "/rep_item_icon", "visible", option.mEquipped ? 1 : 2);
                mView->set(tile + "/rep_item_over_icon", "visible", option.mEquipped ? 2 : 1);
                mView->set(tile + "/rep_item_icon", "filename", row.mIcon);
            }

            void activate(int index) override
            {
                const auto& option = mOptions[mIndices[index]].mOption;
                if (!option.mInUse)
                    mChoose(option.mItem);
            }

            void hover(int index) override
            {
                if (index < 0 || index >= mCount)
                    return;
                const auto& item = mOptions[mIndices[index]].mOption.mItem;
                mPopup.show(*mView, "rep_background_general", rowName(index - mTop), mPopup.describe(item));
            }

            void leave() override { mPopup.hide(); }

            void filter()
            {
                if (!mCanFilter)
                    return;
                mFiltered = !mFiltered;
                mTop = 0;
                populate();
                redraw();
                selectRow(mSelected);
            }

            void remove()
            {
                if (mCanRemove)
                    mChoose({});
            }

        public:
            SelectorPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, ItemSelector::Select choose, Command close)
                : ListPanel(parent, menus, "menus/repair_menu.xml")
                , mPopup(*mHost, menus)
                , mChoose(std::move(choose))
            {
                bind("rep_background_general", {});
                makeList("rep_item_template", "rep_list_pane", 7, "rep_scroll_bar");
                mView->set("rep_button_repair_all", "visible", 1);
                mView->set("rep_contents", "clipwindow", 1);
                bind("rep_button_exit", std::move(close));
                bind("rep_button_remove", [this] { remove(); });
                bind("rep_button_filter", [this] { filter(); });
                const auto all = recordWord(mView->string("_takeall"), "All");
                mViewAll = all.empty() ? mView->string("_reset") : mView->string("_view") + " " + all;
                mFilter = recordWord(mView->string("_shadowfiltering"), "Filtering");
                if (mFilter.ends_with("ing"))
                    mFilter.resize(mFilter.size() - 3);
                if (mFilter.empty())
                    mFilter = mView->string("_effects");
            }

            void prepare(ItemSelector::Mode mode, std::string title, std::vector<ItemSelector::Option> options,
                bool removable)
            {
                clear();
                for (auto& option : options)
                {
                    const auto& item = option.mItem;
                    auto row = describeItem(MWGui::ItemStack(item, nullptr, item.getCellRef().getCount()), 0, *mMenus.mVfs);
                    mOptions.push_back({ std::move(option), std::move(row) });
                }
                std::ranges::stable_sort(mOptions, [](const Row& a, const Row& b) {
                    if (a.mOption.mEquipped != b.mOption.mEquipped)
                        return a.mOption.mEquipped;
                    return Misc::StringUtils::ciLess(a.mRow.mName, b.mRow.mName);
                });
                mCanRemove = removable;
                mCanFilter = mode == ItemSelector::Mode::Ingredient
                    && std::ranges::any_of(mOptions, [](const Row& row) { return row.mOption.mInUse; });
                mFiltered = mCanFilter;
                mView->set("RepairMenu", "user0", static_cast<int>(mode));
                mView->set("rep_title", "visible", title.empty() ? 1 : 2);
                mView->set("rep_title", "string", std::move(title));
                mView->set("rep_button_remove", "visible", removable ? 2 : 1);
                mView->set("rep_button_remove", "user3", removable ? 2 : 1);
                mView->set("rep_button_filter", "visible", mCanFilter ? 2 : 1);
                mView->set("rep_button_filter", "user3", mCanFilter ? 2 : 1);
                populate();
            }

            void redraw() override
            {
                ListPanel::redraw();
                mView->set("rep_title", "x", mView->number("rep_background_general", "x")
                    + (mView->number("rep_background_general", "width") - mView->number("rep_title", "width")) / 2);
                mView->set("rep_title", "y", mView->number("rep_background_general", "y") + 38);
                Panel::redraw();
            }

            void open() override
            {
                Panel::open();
                if (!mCount)
                    setFocus("rep_button_exit");
                else if (MWBase::Environment::get().getInputManager()->joystickLastUsed())
                    selectRow(mSelected);
            }

            void clear() override
            {
                leave();
                mOptions.clear();
                mIndices.clear();
                ListPanel::clear();
            }

            bool key(MyGUI::KeyCode key, bool repeat) override
            {
                if (key == MyGUI::KeyCode::Delete || key == MyGUI::KeyCode::Backspace)
                {
                    if (!repeat)
                        remove();
                    return true;
                }
                if (key == MyGUI::KeyCode::F)
                {
                    if (!repeat)
                        filter();
                    return true;
                }
                return ListPanel::key(key, repeat);
            }

            bool controller(int button) override
            {
                if (button == SDL_CONTROLLER_BUTTON_X)
                    remove();
                else if (button == SDL_CONTROLLER_BUTTON_Y)
                    filter();
                else
                    return ListPanel::controller(button);
                return true;
            }
        };
    }

    ItemSelector::ItemSelector(MWGui::MenuFactory menus)
    {
        mPanel = std::make_unique<SelectorPage>(*mMainWidget, menus, [this](MWWorld::Ptr item) {
            auto selected = std::exchange(mSelect, {});
            setVisible(false);
            if (selected)
                selected(item);
        }, [this] { setVisible(false); });
    }

    void ItemSelector::show(Mode mode, std::string title, std::vector<Option> options, bool removable, Select select)
    {
        static_cast<SelectorPage&>(*mPanel).prepare(mode, std::move(title), std::move(options), removable);
        mSelect = std::move(select);
        setVisible(true);
    }

    void ItemSelector::onClose()
    {
        mSelect = {};
        mPanel->clear();
        PanelDialog::onClose();
    }
}
