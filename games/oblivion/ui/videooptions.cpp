#include "options.hpp"
#include "videopreferences.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <components/settings/settings.hpp>
#include <components/settings/values.hpp>

#include <MyGUI_InputManager.h>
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

        std::vector<Resolution> displayModes()
        {
            std::set<Resolution> modes{ currentResolution() };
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

        class VideoOptions final : public OptionPanel
        {
            int mTop = 0;
            int mRows;
            int mLast;
            Resolution mPending{};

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

            void resolution(int step)
            {
                const auto modes = displayModes();
                if (modes.size() < 2)
                    return;
                const auto pos = std::ranges::find(modes, currentResolution()) - modes.begin();
                const int size = static_cast<int>(modes.size());
                mPending = modes[(pos + size + step % size) % size];
                auto* box = MWBase::Environment::get().getWindowManager()->getConfirmationDialog();
                box->askForConfirmation(mView->string("_resolution") + " " + resolutionLabel(mPending) + "?");
                box->eventOkClicked.clear();
                box->eventCancelClicked.clear();
                box->eventOkClicked += MyGUI::newDelegate(this, &VideoOptions::acceptResolution);
            }

            void arrows(const std::string& name, Command display, std::function<void(int)> step, Command reset)
            {
                const int index = static_cast<int>(mEntries.size());
                command(name + "_rect", [this, index] { change(index, 1); });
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
                    const bool wide = mode.first * 3 > mode.second * 4;
                    mView->set("videomenu", "user4", resolutionLabel(mode) + (wide ? " *" : ""));
                    mView->set("videomenu", "user3", wide && mTop == 0 ? 2 : 1);
                }, [this](int step) { resolution(step); }, {});
                range("video_gamma_slider", Settings::video().mGamma, .5f, 2.f);
                const auto mip = [] { return std::clamp(Manager::getOrDefault<int>("texture mip", "Oblivion", 0), 0, 2); };
                button("video_texsize_button", [mip] { return std::to_string(100 >> mip()) + "%"; },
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
                flag("shadow_filter", "shadow filtering", true);
                range("video_speclight_slider", Settings::shaders().mMaximumLightDistance, 0, 16384);
                effect("hdr", "oblivionhdr", "bloomlinear");
                effect("bloom", "bloomlinear", "oblivionhdr");

                auto& water = Settings::water();
                toggle("video_water_detail_button", [&water] { return water.mRttSize.get() >= 1024; },
                    [&water](bool value) { water.mRttSize.set(value ? 1024 : 512); }, [&water] { water.mRttSize.reset(); });
                toggle("video_water_reflections_button", water.mShader);
                toggle("video_water_displacement_button", [&water] { return water.mRainRippleDetail.get() > 0; },
                    [&water](bool value) { water.mRainRippleDetail.set(value ? 2 : 0); },
                    [&water] { water.mRainRippleDetail.reset(); });
                flag("window_reflections", "window reflections", true);
                flag("blood", "blood decals", true);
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

            void redraw() override
            {
                if (mChanged)
                    if (auto* detail = Settings::SceneDetail::active())
                        loadVideoPreferences(*detail);
                mView->set("video_vertical_scroll", "user5", mTop);
                mView->set("video_vertical_scroll", "user7", mTop);
                OptionPanel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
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
