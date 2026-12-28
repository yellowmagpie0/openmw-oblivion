#include "options.hpp"
#include "recordlabels.hpp"
#include "videopreferences.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <components/settings/settings.hpp>
#include <components/settings/values.hpp>
#include <components/settings/windowmode.hpp>

#include <MyGUI_InputManager.h>
#include <SDL_gamecontroller.h>
#include <SDL_video.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <set>

namespace Oblivion::Ui
{
    namespace
    {
        using Settings::Manager;
        using Resolution = std::pair<int, int>;

        Resolution currentResolution()
        {
            return { Settings::video().mResolutionX.get(), Settings::video().mResolutionY.get() };
        }

        std::string resolutionLabel(Resolution mode)
        {
            return std::format("{} x {}", mode.first, mode.second);
        }

        std::vector<Resolution> displayModes(Resolution initial)
        {
            std::set<Resolution> modes{ currentResolution() };
            // A window can have a size that isn't a fullscreen display
            // mode. Keep that option available after selecting another size.
            if (Settings::video().mWindowMode == Settings::WindowMode::Windowed)
                modes.insert(initial);
            const int screen = Settings::video().mScreen;
            const int count = SDL_GetNumDisplayModes(screen);
            for (int i = 0; i < count; ++i)
            {
                SDL_DisplayMode mode{};
                if (SDL_GetDisplayMode(screen, i, &mode) == 0 && mode.w >= 640 && mode.h >= 480)
                    modes.emplace(mode.w, mode.h);
            }
            return { modes.begin(), modes.end() };
        }

        class ResolutionList final : public Panel
        {
            static constexpr std::array sRows{ "video_first_text", "video_second_text", "video_third_text",
                "video_fourth_text", "video_fifth_text" };
            static constexpr int sPageSize = sRows.size();
            std::vector<Resolution> mModes;
            const Resolution mInitial = currentResolution();
            Resolution mCurrent{};
            std::function<void(Resolution)> mChoose;
            Command mReturn;
            int mIndex = 0;
            int mTop = 0;

            int count() const { return static_cast<int>(mModes.size()); }

            void refresh()
            {
                mCurrent = currentResolution();
                mModes = available();
                mIndex = static_cast<int>(std::ranges::find(mModes, mCurrent) - mModes.begin());
                mTop = mIndex / sPageSize * sPageSize;
            }

            void select(int index, bool keyboard)
            {
                if (index < 0 || index > count())
                    return;
                mIndex = index;
                if (mIndex < count())
                    mTop = mIndex / sPageSize * sPageSize;
                redraw();
                if (keyboard)
                    setFocus(mIndex == count() ? "video_display_return_button" : sRows[mIndex - mTop]);
            }

            void choose(int index)
            {
                if (index < count() && mModes[index] != currentResolution())
                    mChoose(mModes[index]);
                else
                    mReturn();
            }

            void scroll(int delta) override
            {
                select(std::clamp(mIndex + delta, 0, count() - 1), true);
            }

        public:
            ResolutionList(MyGUI::Widget& parent, MWGui::MenuFactory menus,
                std::function<void(Resolution)> choose, Command back)
                : Panel(parent, menus, "menus/options/video_display_menu.xml")
                , mChoose(std::move(choose))
                , mReturn(std::move(back))
            {
                bind("video_display_background", {});
                // This XML has one focus image nested under Return. Keep
                // it below the text and move it with the focused row.
                mView->set("return_button_on", "visible", 2);
                for (int i = 0; i < sPageSize; ++i)
                {
                    mView->set(sRows[i], "width", 440);
                    bind(sRows[i], [this, i] { this->choose(mTop + i); }, [this, i] { select(mTop + i, false); });
                }
                mView->set("video_display_return_button", "x", 165);
                bind("video_display_return_button", mReturn, [this] { select(count(), false); });
            }

            void open() override
            {
                refresh();
                Panel::open();
                select(mIndex, true);
            }

            std::vector<Resolution> available() const { return displayModes(mInitial); }

            void redraw() override
            {
                if (mCurrent != currentResolution())
                    refresh();
                auto title = mView->string("_resolutionlist");
                if (count() > sPageSize)
                    title += std::format(" ({}/{})", mTop / sPageSize + 1, (count() + sPageSize - 1) / sPageSize);
                mView->set("video_display_text", "string", std::move(title));
                for (int i = 0; i < sPageSize; ++i)
                {
                    const int index = mTop + i;
                    mView->set(sRows[i], "visible", index < count() ? 2 : 1);
                    if (index < count())
                    {
                        const auto mode = mModes[index];
                        mView->set(sRows[i], "string", (mode == mCurrent ? "* " : "- ") + resolutionLabel(mode));
                    }
                }
                const bool back = mIndex == count();
                if (back)
                    mView->reset("return_button_on", "filename");
                else
                    mView->set("return_button_on", "filename", "Menus\\Dialog\\dialog_selection_full.dds");
                mView->set("return_button_on", "zoom", back ? 100 : -1);
                const auto tile = back ? "video_display_return_button" : sRows[mIndex - mTop];
                const auto offset = [&](std::string_view axis, int padding) {
                    return back ? 0.f : mView->number(tile, axis)
                        - mView->number("video_display_return_button", axis) - padding;
                };
                mView->set("return_button_on", "x", offset("x", 10));
                mView->set("return_button_on", "y", offset("y", 4));
                mView->set("return_button_on", "width", back ? 190 : 460);
                mView->set("return_button_on", "height", back ? 50 : 46);
                Panel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::Backspace || code == Key::Escape)
                    mReturn();
                else if (code == Key::Return || code == Key::Space || code == Key::NumpadEnter)
                {
                    if (!repeat)
                        choose(mIndex);
                }
                else if (code == Key::Home || code == Key::End)
                    select(code == Key::Home ? 0 : count() - 1, true);
                else if (code == Key::ArrowUp || code == Key::ArrowDown)
                    select((mIndex + (code == Key::ArrowUp ? count() : 1)) % (count() + 1), true);
                else if (code == Key::PageUp || code == Key::ArrowLeft)
                    scroll(-sPageSize);
                else if (code == Key::PageDown || code == Key::ArrowRight)
                    scroll(sPageSize);
                else
                    return false;
                return true;
            }
        };

        class VideoOptions final : public OptionPanel
        {
            int mTop = 0;
            int mRows;
            int mLast;
            Resolution mPending{};
            ResolutionList mList;

            void returnToVideo()
            {
                mList.close();
                OptionPanel::open();
            }

            void focus(int index) override
            {
                const int count = static_cast<int>(mEntries.size());
                index = (count + index) % count;
                if (index < mRows + mLast)
                {
                    mTop = std::clamp(mTop, index - mRows + 1, index);
                    redraw();
                }
                OptionPanel::focus(index);
            }

            void scroll(int delta) override
            {
                mTop = std::clamp(mTop + delta, 0, mLast);
                mSelected = std::clamp(mSelected, mTop, mTop + mRows - 1);
                redraw();
            }

            void scrollTo(int y)
            {
                const auto bar = mView->bounds("video_vertical_scroll");
                if (bar.height)
                    scroll(std::lround(float(y - bar.top) * mLast / bar.height) - mTop);
            }

            void drag(MyGUI::Widget* sender, int x, int y) override
            {
                if (sender == mView->button("video_vertical_scroll")
                    || sender == mView->button("video_vertical_scroll/vertical_scroll_marker"))
                    scrollTo(y);
                else
                    OptionPanel::drag(sender, x, y);
            }

            void acceptResolution()
            {
                Settings::video().mResolutionX.set(mPending.first);
                Settings::video().mResolutionY.set(mPending.second);
                mChanged = true;
                redraw();
            }

            void confirmResolution(Resolution mode)
            {
                mPending = mode;
                auto* box = MWBase::Environment::get().getWindowManager()->getConfirmationDialog();
                box->askForConfirmation(mView->string("_resolution") + " " + resolutionLabel(mPending) + "?");
                box->eventOkClicked.clear();
                box->eventCancelClicked.clear();
                box->eventOkClicked += MyGUI::newDelegate(this, &VideoOptions::acceptResolution);
            }

            void resolution(int step)
            {
                const auto modes = mList.available();
                if (modes.size() < 2)
                    return;
                const auto pos = std::ranges::find(modes, currentResolution()) - modes.begin();
                const int size = static_cast<int>(modes.size());
                confirmResolution(modes[(pos + size + step % size) % size]);
            }

            void arrows(const std::string& name, Command display, std::function<void(int)> step, Command reset,
                Command click = {})
            {
                const int index = static_cast<int>(mEntries.size());
                if (!click)
                    click = [this, index] { change(index, 1); };
                command(name + "_rect", std::move(click));
                auto& entry = mEntries.back();
                entry.mDisplay = std::move(display);
                entry.mChange = std::move(step);
                entry.mReset = std::move(reset);
                for (int dir : { -1, 1 })
                    bind(name + (dir < 0 ? "_left" : "_right"), [this, index, dir] { change(index, dir); },
                        [this, index] { mSelected = index; });
            }

            void distance(const std::string& name, std::string_view setting)
            {
                slider("video_" + name + "_lod_slider", 100,
                    [setting] { return std::clamp(Manager::getOrDefault<int>(setting, "Oblivion", 100), 0, 100); },
                    [setting](int n) { Manager::setInt(setting, "Oblivion", n); },
                    [setting] { Manager::setInt(setting, "Oblivion", 100); });
            }

            void flag(const std::string& name, std::string_view setting, bool initial)
            {
                const auto set = [setting](bool value) { Manager::setBool(setting, "Oblivion", value); };
                toggle("video_" + name + "_button",
                    [setting, initial] { return Manager::getOrDefault<bool>(setting, "Oblivion", initial); }, set,
                    [set, initial] { set(initial); });
            }

            void quality(const std::string& name, VideoQuality setting, const RecordLabels& words)
            {
                const std::array labels{ onOff(false), words.hint(0x6aaec, "Low"), words.hint(0xca089, "High") };
                button("video_" + name + "_button",
                    [setting, labels] {
                        const int level = static_cast<int>(setting.get());
                        return labels[level].empty() ? std::to_string(level) : labels[level];
                    },
                    [setting](int step) { setting.set((static_cast<int>(setting.get()) + 3 + step % 3) % 3); },
                    [setting] { setting.set(2); });
            }

            void effect(const std::string& name, const std::string& shader, const std::string& alternative)
            {
                auto& post = Settings::postProcessing();
                toggle("video_" + name + "_button",
                    [&post, shader] {
                        const auto& chain = post.mChain.get();
                        return post.mEnabled && std::ranges::find(chain, shader) != chain.end();
                    },
                    [&post, shader, alternative](bool enable) {
                        auto chain = post.mChain.get();
                        std::erase(chain, shader);
                        if (enable)
                        {
                            std::erase(chain, alternative);
                            chain.push_back(shader);
                            post.mEnabled.set(true);
                        }
                        post.mChain.set(chain);
                    },
                    [&post] {
                        post.mEnabled.reset();
                        post.mChain.reset();
                    });
            }

        public:
            VideoOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus, Command back)
                : OptionPanel(parent, menus, "menus/options/video_menu.xml")
                , mRows(std::max(1, static_cast<int>(mView->number("videomenu", "user1"))))
                , mLast(std::max(0, static_cast<int>(mView->number("videomenu", "user0")) - mRows))
                , mList(parent, menus, [this](Resolution mode) {
                    returnToVideo();
                    confirmResolution(mode);
                }, [this] { returnToVideo(); })
            {
                bind("video_main_rect", {});
                bind("video_vertical_scroll", [this] {
                    scrollTo(MyGUI::InputManager::getInstance().getMousePosition().top);
                });
                bind("video_vertical_scroll/vertical_scroll_marker", {});
                bind("video_vertical_scroll/vertical_scroll_top", [this] { scroll(-1); });
                bind("video_vertical_scroll/vertical_scroll_bottom", [this] { scroll(1); });

                // Keep the active display mode on Defaults. Resolution changes
                // are always confirmed separately using a mode reported by SDL.
                arrows("video_resolution", [this] {
                    const auto mode = currentResolution();
                    auto text = resolutionLabel(mode);
                    const auto legend = mView->string("_widescreen");
                    if (mode.first * 3 > mode.second * 4 && !legend.empty())
                        text += " " + legend.substr(0, legend.find(' '));
                    mView->set("videomenu", "user4", std::move(text));
                }, [this](int step) { resolution(step); }, {}, [this] {
                    Panel::close();
                    mList.open();
                });
                range("video_gamma_slider", Settings::video().mGamma, .5f, 2.f);
                const auto mip = [] { return std::clamp(Manager::getOrDefault<int>("texture mip", "Oblivion", 0), 0, 2); };
                const RecordLabels words{ *MWBase::Environment::get().getESMStore() };
                const std::array sizes{ words.reply(0x921b, "Large"), words.book(0x2440b, "Medium"),
                    words.reply(0x4ed8b, "Small") };
                button("video_texsize_button", [mip, sizes] {
                    const int level = mip();
                    return sizes[level].empty() ? std::to_string(100 >> level) + "%" : sizes[level];
                },
                    [mip](int step) { Manager::setInt("texture mip", "Oblivion", (mip() + 3 + step % 3) % 3); },
                    [] { Manager::setInt("texture mip", "Oblivion", 0); });
                distance("tree", "tree distance");
                distance("actor", "actor distance");
                distance("item", "item distance");
                distance("object", "object distance");
                range("video_grass_slider", Settings::groundcover().mRenderingDistance, 0, 16384);
                range("video_viewdist_slider", Settings::camera().mViewingDistance, 2048, 65536);
                toggle("video_lod_button", Settings::terrain().mDistantTerrain);
                flag("distbuild", "distant buildings", true);
                flag("disttrees", "distant trees", true);

                auto& shadow = Settings::shadows();
                slider("video_intshad_slider", 16,
                    [&shadow] {
                        return shadow.mEnableIndoorShadows ? Manager::getOrDefault<int>("indoor shadows", "Oblivion", 8) : 0;
                    },
                    [&shadow](int value) {
                        Manager::setInt("indoor shadows", "Oblivion", value);
                        shadow.mEnableIndoorShadows.set(value > 0);
                        if (value > 0)
                            shadow.mEnableShadows.set(true);
                    },
                    [&shadow] {
                        Manager::setInt("indoor shadows", "Oblivion", 8);
                        shadow.mEnableIndoorShadows.reset();
                    });
                slider("video_extshad_slider", 32,
                    [&shadow] {
                        return shadow.mEnableShadows
                            ? std::clamp(int(shadow.mMaximumShadowMapDistance.get() / 512), 1, 32)
                            : 0;
                    },
                    [&shadow](int n) {
                        shadow.mEnableShadows.set(n > 0);
                        if (n > 0)
                            shadow.mMaximumShadowMapDistance.set(n * 512.f);
                    },
                    [&shadow] {
                        shadow.mEnableShadows.reset();
                        shadow.mMaximumShadowMapDistance.reset();
                    });
                toggle("video_self_shadows_button", shadow.mPlayerShadows);
                flag("grass_shadows", "grass shadows", false);
                flag("canopy", "canopy shadows", true);
                quality("shadow_filter", shadowFiltering, words);
                range("video_speclight_slider", Settings::shaders().mMaximumLightDistance, 0, 16384);
                effect("hdr", "oblivionhdr", "bloomlinear");
                effect("bloom", "bloomlinear", "oblivionhdr");

                auto& water = Settings::water();
                const std::array waterLevels{ words.hint(0xc75b6, "Normal"), words.hint(0xca089, "High") };
                button("video_water_detail_button", [this, &water, waterLevels] {
                    const bool high = water.mRttSize.get() >= 1024;
                    return waterLevels[high].empty() ? onOff(high) : waterLevels[high];
                }, [&water](int) { water.mRttSize.set(water.mRttSize.get() >= 1024 ? 512 : 1024); },
                    [&water] { water.mRttSize.reset(); });
                toggle("video_water_reflections_button", water.mShader);
                toggle("video_water_displacement_button", [&water] { return water.mRainRippleDetail.get() > 0; },
                    [&water](bool value) { water.mRainRippleDetail.set(value ? 2 : 0); },
                    [&water] { water.mRainRippleDetail.reset(); });
                flag("window_reflections", "window reflections", true);
                quality("blood", bloodDecals, words);
                auto& samples = Settings::video().mAntialiasing;
                arrows("video_antialias", [this, &samples] {
                    mView->set("videomenu", "user5", samples.get() ? std::to_string(samples.get()) + "x" : onOff(false));
                }, [&samples](int step) {
                    constexpr std::array<int, 4> levels{ 0, 2, 4, 8 };
                    const int i = std::ranges::find(levels, samples.get()) - levels.begin();
                    samples.set(levels[(i + 4 + step % 4) % 4]);
                }, [&samples] { samples.reset(); });
                footer("video", std::move(back));
            }

            void update(float dt) override
            {
                OptionPanel::update(dt);
                if (mList.host().getVisible())
                    return;
                // The selection frame covers the resolution and both arrows.
                // The legend disappears when focus moves to a different row.
                const auto mode = currentResolution();
                const bool wide = mode.first * 3 > mode.second * 4;
                const bool selected = mTop == 0 && mView->number("video_resolution_floating", "alpha") > 0;
                const int visible = wide && selected ? 2 : 1;
                if (mView->number("videomenu", "user3") != visible)
                {
                    mView->set("videomenu", "user3", visible);
                    Panel::redraw();
                }
            }

            void redraw() override
            {
                if (mList.host().getVisible())
                    return mList.redraw();
                if (mChanged)
                    if (auto* detail = Settings::SceneDetail::active())
                        loadVideoPreferences(*detail);
                mView->set("video_vertical_scroll", "user5", mTop);
                mView->set("video_vertical_scroll", "user7", mTop);
                OptionPanel::redraw();
            }

            void close() override
            {
                mList.close();
                OptionPanel::close();
            }

            bool controller(int button) override
            {
                if (mList.host().getVisible() && button == SDL_CONTROLLER_BUTTON_Y)
                    return true;
                return OptionPanel::controller(button);
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                if (mList.host().getVisible())
                    return mList.key(code, repeat);
                using Key = MyGUI::KeyCode;
                if (code == Key::Home || code == Key::End)
                    focus(code == Key::Home ? 0 : mRows + mLast - 1);
                else if (code == Key::PageUp || code == Key::PageDown)
                {
                    const int step = code == Key::PageUp ? -mRows : mRows;
                    mTop = std::clamp(mTop + step, 0, mLast);
                    focus(std::clamp(mSelected + step, mTop, mTop + mRows - 1));
                }
                else
                    return OptionPanel::key(code, repeat);
                return true;
            }
        };
    }

    std::unique_ptr<Panel> createVideoOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus, Panel::Command back)
    {
        return std::make_unique<VideoOptions>(parent, menus, std::move(back));
    }
}
