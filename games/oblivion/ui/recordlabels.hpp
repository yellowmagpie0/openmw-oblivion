#pragma once

#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loaddial.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadlscr.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace Oblivion::Ui
{
    // Some UI settings have no DATA in the base master. Use the winning
    // setting when supplied by a plugin. Otherwise only return words present
    // in installed text. The lookup keys themselves are never displayed.
    inline std::string recordWord(std::string_view source, std::string_view key)
    {
        if (key.empty())
            return {};
        const auto boundary = [](unsigned char c) { return c < 128 && !std::isalnum(c); };
        for (;;)
        {
            const auto pos = Misc::StringUtils::ciFind(source, key);
            if (pos == std::string_view::npos)
                return {};
            const auto end = pos + key.size();
            if ((pos == 0 || boundary(source[pos - 1])) && (end == source.size() || boundary(source[end])))
            {
                std::string result(source.substr(pos, key.size()));
                result[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(result[0])));
                return result;
            }
            source.remove_prefix(end);
        }
    }

    struct RecordLabels
    {
        const MWWorld::ESMStore& mStore;

        template<class T>
        const T* record(unsigned id) const
        {
            const auto* value = mStore.search<T>(ESM::FormKey::content("Oblivion.esm", id));
            return value && !(value->mFlags & ESM4::Rec_Deleted) ? value : nullptr;
        }

        std::string topic(unsigned id, std::string_view key = {}) const
        {
            if (const auto* topic = record<ESM4::Dialogue>(id))
                return key.empty() ? topic->mTopicName : recordWord(topic->mTopicName, key);
            return {};
        }

        std::string reply(unsigned id, std::string_view key) const
        {
            if (const auto* info = record<ESM4::DialogInfo>(id))
                for (const auto& response : info->mResponses)
                    if (auto label = recordWord(response.mText, key); !label.empty())
                        return label;
            return {};
        }

        std::string hint(unsigned id, std::string_view key) const
        {
            if (const auto* screen = record<ESM4::LoadScreen>(id))
                return recordWord(screen->mDescription, key);
            return {};
        }

        std::string book(unsigned id, std::string_view key) const
        {
            if (const auto* source = record<ESM4::Book>(id))
                return recordWord(source->mText, key);
            return {};
        }

        auto skillRanks() const
        {
            return std::array{ hint(0x6ab1c, "Novice"), reply(0x1badc, "Apprentice"),
                reply(0x1bada, "Journeyman"), hint(0x6ab1a, "Expert"), hint(0x6ab1b, "Master") };
        }

        std::string bounty() const
        {
            const auto* note = record<ESM4::Book>(0xb073d);
            return note ? recordWord(note->mFullName, "Bounty") : std::string{};
        }
    };
}
