#pragma once

#include "effecttext.hpp"

#include <components/vfs/manager.hpp>

namespace Oblivion::Ui
{
    // Several words in the PC menus normally come from executable defaults.
    // The English data also uses these units in XML trait documentation.
    // Read the words from the mounted archive. A replacement that drops the
    // annotations can still use editor labels and localized game settings.
    inline std::string menuAnnotation(const VFS::Manager& vfs, VFS::Path::NormalizedView path,
        std::string_view trait, std::string_view prefix)
    {
        if (!vfs.exists(path))
            return {};
        auto file = vfs.get(path);
        std::string line;
        while (std::getline(*file, line))
        {
            const auto pos = line.find(prefix);
            if (pos == line.npos || line.find(trait) == line.npos)
                continue;
            const auto word = pos + prefix.size();
            const auto end = line.find_first_not_of("abcdefghijklmnopqrstuvwxyz", word);
            if (end != word && end != line.npos && line.find("-->", end) != line.npos)
                return line.substr(word, end - word);
        }
        return {};
    }

    template <class Menu>
    std::string effectivenessLabel(const VFS::Manager& vfs, const Menu& menu)
    {
        if (const auto label = menu.string("_spelleffectiveness"); !label.empty())
            return label;
        const auto spell = menu.string("_buy_spell");
        if (!spell.starts_with("Buy "))
            return {};
        const auto term = menuAnnotation(
            vfs, VFS::Path::NormalizedView("menus/main/magic_menu.xml"), "<user6>", "<!-- magic ");
        if (term.empty())
            return {};
        return spell.substr(4) + " " + term + ":";
    }

    template <class Menu>
    void supplyEffectTerms(EffectLabels& labels, const VFS::Manager& vfs, const Menu& menu)
    {
        if (menu.string("_magic") != "Magic" || menu.string("_spells") != "Spells")
            return;
        const auto wait = menu.string("_saveonwait");
        if (labels.mOn.empty() && wait.starts_with("Save ") && wait.ends_with(" Wait:"))
            labels.mOn = wait.substr(wait.find(' ') + 1, wait.rfind(' ') - wait.find(' ') - 1);
        const auto price = menu.string("_septimsfor");
        if (labels.mFor.empty() && price.starts_with("gp "))
            labels.mFor = price.substr(3);
        const auto points = menuAnnotation(
            vfs, VFS::Path::NormalizedView("menus/recharge_menu.xml"), "<user4>", "<!-- Soul gem ");
        if (points.ends_with('s'))
        {
            if (labels.mPoints[0].empty())
                labels.mPoints[0] = points.substr(0, points.size() - 1);
            if (labels.mPoints[1].empty())
                labels.mPoints[1] = points;
        }
        const auto seconds = menuAnnotation(
            vfs, VFS::Path::NormalizedView("menus/main/stats_menu.xml"), "<user1>", "<!-- animation speed in ");
        if (seconds.size() > 3 && seconds.ends_with('s'))
        {
            if (labels.mSeconds[0].empty())
                labels.mSeconds[0] = seconds.substr(0, 3);
            if (labels.mSeconds[1].empty())
                labels.mSeconds[1] = seconds.substr(0, 3) + seconds.back();
        }
        constexpr VFS::Path::NormalizedView hud("menus/main/hud_main_menu.xml");
        if (labels.mFeet.empty())
        {
            labels.mFeet = menuAnnotation(vfs, hud, "<user1>", "<!-- distance to icon in ");
            // The HUD annotation spells the unit out. The magic menus
            // abbreviate it beside both radii and effect magnitudes.
            if (labels.mFeet == "feet")
                labels.mFeet.erase(1, 2);
        }
        if (labels.mIn.empty() && !labels.mFeet.empty())
            labels.mIn = menuAnnotation(vfs, hud, "<user1>", "<!-- distance to icon ");
    }
}
