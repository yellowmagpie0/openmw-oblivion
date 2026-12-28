#include "oblivionui.hpp"

#include <components/vfs/archive.hpp>
#include <components/vfs/file.hpp>
#include <components/vfs/manager.hpp>

#include <map>
#include <utility>

namespace Resource
{
    namespace
    {
        // Resolve at open time. The resource index has not been built when this
        // archive is registered, and later archives can replace either name.
        class UiFile final : public VFS::File
        {
            const VFS::Manager& mVfs;
            VFS::Path::Normalized mSource;

        public:
            UiFile(const VFS::Manager& vfs, std::string_view source)
                : mVfs(vfs)
                , mSource(source)
            {
            }
            Files::IStreamPtr open() override { return mVfs.get(mSource); }
            std::filesystem::file_time_type getLastModified() const override { return {}; }
            std::string getStem() const override { return std::filesystem::path(mSource.value()).stem().string(); }
        };

        class UiArchive final : public VFS::Archive
        {
            std::map<VFS::Path::Normalized, UiFile, std::less<>> mFiles;

        public:
            explicit UiArchive(const VFS::Manager& vfs)
            {
                const auto alias = [&](std::string_view name, std::string_view source) {
                    mFiles.try_emplace(VFS::Path::Normalized(name), vfs, source);
                };
                // Shared MyGUI skins request each section by its own name.
                for (const auto prefix : { "menu_rightbuttonup_", "menu_rightbuttondown_", "menu_head_block_",
                         "menu_button_frame_", "menu_thick_border_", "menu_thin_border_" })
                {
                    for (const std::string_view suffix : { "top", "bottom", "left", "right", "top_left", "top_right",
                             "bottom_left", "bottom_right", "center", "middle" })
                    {
                        const std::string base = "textures/" + std::string(prefix) + std::string(suffix);
                        const std::string folder = "textures/menus/genericbackground/";
                        if (suffix.find('_') != std::string_view::npos)
                        {
                            const auto source = folder + std::string(suffix) + "_corner.dds";
                            alias(base + ".dds", source);
                            alias(base + "_corner.dds", source);
                        }
                        else if (suffix == "center" || suffix == "middle")
                            alias(base + ".dds", folder + "center_background.dds");
                        else
                            alias(base + ".dds", folder + "edge_" + std::string(suffix) + ".dds");
                    }
                }
                // Two stock hair meshes use export paths absent from the
                // archive. Resolve them to the shipped diffuse textures.
                alias("textures/grey.dds", "textures/characters/hair/grey.dds");
                alias("textures/characters/hair/grey_mane.dds", "textures/characters/hair/mane.dds");
                alias("textures/menu_bar_gray.dds", "textures/menus/misc/healthbar3dbw.dds");
                // Several slider templates omit the Menus directory from
                // the position marker. Other menus use the full path.
                alias("textures/dialog/dialog_selection_cut.dds", "textures/menus/dialog/dialog_selection_cut.dds");
                // The safe-zone menu names a missing mask. The installed focus
                // center is an opaque, uniform patch suitable for XML tinting.
                alias("textures/menus/shared/shared_white.dds", "textures/menus/focus/focus_center_x4.dds");
                alias("textures/menu_small_energy_bar_top.dds", "textures/menus/genericbackground/edge_top.dds");
                alias("textures/menu_small_energy_bar_bottom.dds", "textures/menus/genericbackground/edge_bottom.dds");
                alias("textures/menu_small_energy_bar_vert.dds", "textures/menus/genericbackground/edge_vertical.dds");
                alias("textures/target.dds", "textures/menus/misc/hud_reticle.dds");
                for (const auto cursor : { "tx_cursor", "tx_cursormove", "cursor_drop_ground" })
                    alias("textures/" + std::string(cursor) + ".dds", "textures/menus/misc/cursor.dds");
                alias("textures/door_icon.dds", "textures/menus/map/world/world_map_icon_door.dds");
                alias("textures/compass.dds", "textures/menus/map/world_map_arrow_icon.dds");
                alias("textures/player_hit_01.dds", "textures/effects/blood01.dds");
                alias("textures/tx_menubook.dds", "textures/menus/book/book_background.dds");
                alias("textures/scroll.dds", "textures/menus/book/scroll_background.dds");
                alias("textures/tx_menubook_bookmark.dds", "textures/menus/book/book_mark.dds");
                for (const std::string_view name : { "prev", "next", "cancel", "close", "journal", "topics", "take",
                         "bookmark" })
                    for (const std::string_view state : { "idle", "over", "pressed" })
                    {
                        const auto path = "textures/tx_menubook_" + std::string(name) + "_" + std::string(state) + ".dds";
                        if (name == "prev" || name == "next")
                            alias(path, name == "prev" ? "textures/menus/shared/shared_arrow_left.dds"
                                                       : "textures/menus/shared/shared_arrow_right.dds");
                        else if (name == "close" || name == "cancel")
                            alias(path, state == "idle" ? "textures/menus/dialog/dialog_button_goodbye.dds"
                                                       : "textures/menus/dialog/dialog_button_goodbye_hit.dds");
                        else if (name == "take")
                            alias(path, "textures/menus/misc/cursor.dds");
                        else
                            alias(path, "textures/menus/book/book_mark.dds");
                    }
                alias("icons/k/stealth_handtohand.dds", "textures/menus/icons/weapons/handtohand.dds");
                alias("icons/weapons/handtohand.dds", "textures/menus/icons/weapons/handtohand.dds");
                alias("icons/tx_goldicon.dds", "textures/menus/icons/clutter/icongold.dds");
                alias("icons/k/stealth_sneak.dds", "textures/menus/icons/icon_small_eye.dds");
            }
            void listResources(VFS::FileMap& out) override
            {
                for (auto& [name, file] : mFiles)
                    out.insert_or_assign(name, &file);
            }
            bool contains(VFS::Path::NormalizedView file) const override { return mFiles.contains(file); }
            std::string getDescription() const override { return "Oblivion UI aliases"; }
        };
    }

    std::unique_ptr<VFS::Archive> makeOblivionUiArchive(const VFS::Manager& vfs)
    {
        return std::make_unique<UiArchive>(vfs);
    }
}
