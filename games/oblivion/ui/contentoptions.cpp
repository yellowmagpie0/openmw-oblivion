#include "options.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/reader.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/toutf8/toutf8.hpp>
#include <components/vfs/manager.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include <algorithm>
#include <format>

namespace Oblivion::Ui
{
    std::vector<std::string> installedContent(const VFS::Manager& vfs)
    {
        std::vector<std::string> result;
        for (const auto& path : vfs.getRecursiveDirectoryIterator())
        {
            const std::string_view name = path.value();
            if (name == "oblivion.esm" || name.find('/') != name.npos
                || !(name.ends_with(".esp") || name.ends_with(".esm")))
                continue;
            // The index is normalized. Keep the casing of the installed name on screen.
            result.push_back(vfs.getStem(path) + std::string(name.substr(name.size() - 4)));
        }
        return result;
    }

    namespace
    {
        class ContentPage final : public ListPanel
        {
            const std::vector<std::string>& mPlugins;
            std::vector<std::string> mLabels;

            void populate() override
            {
                const auto& active = MWBase::Environment::get().getWorld()->getContentFiles();
                mLabels.clear();
                for (const std::string& plugin : mPlugins)
                {
                    const bool enabled = std::ranges::any_of(active,
                        [&](const auto& file) { return Misc::StringUtils::ciEqual(file, plugin); });
                    mLabels.push_back(std::format("{} ({})", plugin, optionState(*mView, enabled)));
                }
                mCount = static_cast<int>(mLabels.size());
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                mView->set(tile, "target", 2);
                mView->set(tile, "user1", mLabels[index]);
                mView->set(tile, "height", mView->number("downloads_content_rect", "height") / mRows);
                mView->set(tile + "/downloads_template_item_text", "red", index == mSelected ? 193 : 117);
            }

            void hover(int) override { redraw(); }

            void activate(int index) override
            {
                std::string message = mLabels[index];
                try
                {
                    // Read only the header, including for an installed but inactive file.
                    const VFS::Path::Normalized path(mPlugins[index]);
                    const ToUTF8::StatelessUtf8Encoder encoder(ToUTF8::WINDOWS_1252);
                    ESM4::Reader reader(mMenus.mVfs->get(path), mPlugins[index], mMenus.mVfs, &encoder);
                    if (auto author = reader.getAuthor(); !author.empty())
                        message += "\n" + author;
                    if (auto description = reader.getDesc(); !description.empty())
                        message += "\n\n" + description;
                }
                catch (const std::exception& e)
                {
                    Log(Debug::Warning) << "Reading " << mPlugins[index] << " for the content menu: " << e.what();
                }
                MWBase::Environment::get().getWindowManager()->interactiveMessageBox(
                    message, { mView->string("_ok") }, false, 0);
            }

        public:
            ContentPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, Command back,
                const std::vector<std::string>& plugins)
                : ListPanel(parent, menus, "menus/options/downloads_menu.xml")
                , mPlugins(plugins)
            {
                // The frame and the scroll arrows sit outside the content rectangle.
                mView->set("downloads_content_rect", "clipwindow", 1);
                makeList("downloads_template", "downloads_list_pane", 6, "downloads_vertical_scroll");
                bind("downloads_return_button", std::move(back));
                populate();
            }
        };
    }

    std::unique_ptr<Panel> createContentOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        Panel::Command back, const std::vector<std::string>& plugins)
    {
        return std::make_unique<ContentPage>(parent, menus, std::move(back), plugins);
    }
}
