#include "windows.hpp"
#include "textentry.hpp"
#include "tileview.hpp"

#include <MyGUI_EditBox.h>
#include <MyGUI_LayerManager.h>
#include <MyGUI_TextIterator.h>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/consolerules.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadlvli.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/rules/actorvalues.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <deque>
#include <format>
#include <iomanip>
#include <initializer_list>
#include <istream>
#include <limits>
#include <optional>
#include <sstream>
#include <vector>

namespace Oblivion
{
    namespace
    {
        bool isPlugin(std::string_view file)
        {
            return Misc::StringUtils::ciEndsWith(file, ".esm") || Misc::StringUtils::ciEndsWith(file, ".esp");
        }

        // The console numbers plugins in TES4 load order. The engine's
        // content indices also count the built-in and Lua script files.
        std::uint32_t consoleId(const MWWorld::Ptr& object)
        {
            const auto world = MWBase::Environment::get().getWorld();
            if (object == world->getPlayerPtr())
                return 0x14;
            const auto id = object.getCellRef().getRefNum();
            const auto& files = world->getContentFiles();
            if (!id.hasContentFile() || static_cast<std::size_t>(id.mContentFile) >= files.size())
                return 0xff000000 | (id.mIndex & 0xffffff);
            const auto slot = std::count_if(files.begin(), files.begin() + id.mContentFile, isPlugin);
            return (static_cast<std::uint32_t>(slot) << 24) | id.mIndex;
        }

        class ConsoleOverlay final : public MWGui::ConsoleOverlay
        {
            // PC defaults iConsoleVisibleLines and iConsoleHistorySize.
            static constexpr int sRows = 15;
            static constexpr std::size_t sHistory = 50;
            MyGUI::Widget& mRoot;
            MyGUI::EditBox* mInput;
            MyGUI::EditBox* mOutput;
            MyGUI::TextBox* mTarget;
            std::deque<std::string> mLines;
            std::string mPartial;

            void positionHistory()
            {
                // A multi-line EditBox starts at the top of its scroll
                // canvas. Keep the last row just above the command line.
                const int height = std::clamp(mOutput->getTextSize().height, 1, mInput->getHeight() * sRows);
                mOutput->setCoord(mInput->getLeft(), mInput->getTop() - height, mInput->getWidth(), height);
                mOutput->setVScrollPosition(mOutput->getVScrollRange());
            }

        public:
            explicit ConsoleOverlay(MyGUI::Widget& parent)
                : mRoot(parent)
                , mInput(Ui::createTextField(parent))
                , mOutput(Ui::createTextField(parent))
                , mTarget(parent.createWidget<MyGUI::TextBox>("NormalText", {}, MyGUI::Align::Default))
            {
                MyGUI::LayerManager::getInstance().attachToLayerNode("Console", &parent);
                parent.setNeedMouseFocus(false);
                for (MyGUI::TextBox* text : std::array<MyGUI::TextBox*, 3>{mInput, mOutput, mTarget})
                {
                    text->setNeedMouseFocus(false);
                    text->setFontName(Ui::sMenuFonts[2]);
                    text->setTextColour({ 1.f, 251.f / 255.f, 233.f / 255.f });
                }
                mTarget->setTextAlign(MyGUI::Align::Center);
                mInput->setTextAlign(MyGUI::Align::Left | MyGUI::Align::VCenter);
                mInput->setMaxTextLength(4096);
                mOutput->setNeedKeyFocus(false);
                mOutput->setMaxTextLength(65536);
                mOutput->setEditMultiLine(true);
                mOutput->setEditReadOnly(true);
                mOutput->setEditWordWrap(true);
                mOutput->setTextAlign(MyGUI::Align::Left | MyGUI::Align::Top);
            }

            MyGUI::EditBox* commandLine() override { return mInput; }

            void resize(int width, int height) override
            {
                mRoot.setCoord(0, 0, width, height);
                // iConsoleTextXPos/YPos are relative to the safe area in
                // the same 960-high space as the other desktop menus.
                const auto pixels = [height](int value) {
                    return static_cast<int>(std::lround(value * (height / 960.0)));
                };
                const int left = pixels(30 + 40);
                const int top = pixels(890 - 30);
                const int line = std::max(1, pixels(25));
                const int span = std::max(1, width - left * 2);
                mTarget->setFontHeight(line);
                mTarget->setCoord(left, pixels(12), span, line);
                mInput->setFontHeight(line);
                mInput->setCoord(left, top, span, line);
                mOutput->setFontHeight(line);
                mOutput->setSize(span, line * sRows);
                positionHistory();
            }

            void select(const MWWorld::Ptr& object, std::string_view mode) override
            {
                std::string title(mode);
                if (!object.isEmpty())
                {
                    if (!title.empty())
                        title += ' ';
                    title += std::format("\"{}\" ({:08x})", object.getClass().getName(object), consoleId(object));
                }
                mTarget->setCaption(MyGUI::TextIterator::toTagsString(title));
            }

            void print(std::string_view message) override
            {
                while (!message.empty())
                {
                    const auto end = message.find('\n');
                    mPartial += message.substr(0, end);
                    if (end == std::string_view::npos)
                        break;
                    mLines.push_back(std::move(mPartial));
                    mPartial.clear();
                    if (mLines.size() > sHistory)
                        mLines.pop_front();
                    message.remove_prefix(end + 1);
                }
                std::string text;
                for (const auto& line : mLines)
                {
                    text += line;
                    text += '\n';
                }
                if (mPartial.empty() && !text.empty())
                    text.pop_back();
                mOutput->setOnlyText(text + mPartial);
                positionHistory();
            }

            void scroll(int direction) override
            {
                const auto pos = mOutput->getVScrollPosition();
                const auto step = static_cast<std::size_t>(mOutput->getFontHeight()) * (sRows - 1);
                mOutput->setVScrollPosition(direction < 0 ? pos - std::min(pos, step)
                                                          : std::min(pos + step, mOutput->getVScrollRange()));
            }
        };

        std::optional<std::uint32_t> formNumber(std::string_view text)
        {
            if (text.starts_with("0x") || text.starts_with("0X"))
                text.remove_prefix(2);
            if (text.empty() || text.size() > 8)
                return {};
            std::uint32_t value;
            const auto end = text.data() + text.size();
            const auto parsed = std::from_chars(text.data(), end, value, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
                return {};
            return value;
        }

        std::optional<ESM::FormId> formId(std::string_view text)
        {
            auto& environment = MWBase::Environment::get();
            if (const auto number = formNumber(text))
            {
                if ((*number >> 24) == 0xff)
                    return ESM::FormId{ *number & 0xffffff, -1 };
                return environment.getESMStore()->resolveEsm4RuntimeFormId(*number);
            }
            const auto key = text.starts_with("content:") ? ESM::FormKey::deserialize(text)
                : environment.getESMStore()->findEsm4FormKey(text).value_or(ESM::FormKey{});
            if (!key.isContent())
                return {};
            const ESM::FormKeyResolver resolver(environment.getWorld()->getContentFiles());
            return resolver.toFormId(key);
        }

        MWWorld::Ptr resolve(std::istream& input)
        {
            auto& environment = MWBase::Environment::get();
            std::string reference, extra;
            if (!(input >> std::quoted(reference)) || (input >> extra))
                throw std::runtime_error("prid requires one FormID, stable FormKey or placed-reference editor ID");
            if (formNumber(reference) == 0x14 || Misc::StringUtils::ciEqual(reference, "player"))
                return environment.getWorld()->getPlayerPtr();
            const auto id = formId(reference);
            if (!id || id->isZeroOrUnset())
                throw std::runtime_error("prid requires a reference in the current load order");
            const auto ptr = environment.getWorldModel()->getResidentPtr(*id);
            if (ptr.isEmpty() || !ptr.isInCell() || ptr.mRef->isDeleted())
                throw std::runtime_error("prid reference is not loaded or is deleted");
            return ptr;
        }

        enum class Scope { Object, Quest, Global };
        enum class Argument
        {
            ActorValue, Axis, Form, Faction, Item, ItemOrList, QuestBase, Spell, Reference, Number, Count,
            Marker, Coordinate, Offset, Owner
        };
        enum class Output { Value, None };

        struct Command
        {
            std::string_view mName;
            std::initializer_list<Argument> mArguments = {};
            Scope mScope = Scope::Object;
            Output mOutput = Output::Value;
            std::string_view mAlias = {};
        };

        // Dispatch only commands with a known signature. In particular a
        // numeric token can denote an item FormID in hex or a decimal stage.
        constexpr Command sCommands[] = {
            { "GetActorValue", { Argument::ActorValue }, Scope::Object, Output::Value, "GetAV" },
            { "GetBaseActorValue", { Argument::ActorValue }, Scope::Object, Output::Value, "GetBaseAV" },
            { "GetPos", { Argument::Axis } }, { "GetAngle", { Argument::Axis } }, { "GetScale" },
            { "IsRidingHorse" }, { "IsPlayersLastRiddenHorse" },
            { "IsOwner", { Argument::Owner } },
            { "SetOwnership", { Argument::Owner }, Scope::Object, Output::None },
            { "ClearOwnership", {}, Scope::Object, Output::None },
            { "SetPos", { Argument::Axis, Argument::Coordinate }, Scope::Object, Output::None },
            { "SetAngle", { Argument::Axis, Argument::Coordinate }, Scope::Object, Output::None },
            { "MoveTo", { Argument::Marker, Argument::Offset, Argument::Offset, Argument::Offset },
                Scope::Object, Output::None, "MoveToMarker" },
            { "GetLevel" }, { "GetDead" }, { "IsEssential" }, { "GetDisabled" },
            { "GetLocked" }, { "GetLockLevel" }, { "GetCrimeGold" }, { "CanPayCrimeGold" },
            { "IsTrespassing" }, { "GetTrespassWarningLevel" },
            { "Lock", { Argument::Number }, Scope::Object, Output::None },
            { "Unlock", {}, Scope::Object, Output::None },
            { "GetItemCount", { Argument::Item } }, { "GetDistance", { Argument::Reference } },
            { "GetEquipped", { Argument::Item } },
            { "AddItem", { Argument::ItemOrList, Argument::Count }, Scope::Object, Output::None },
            { "RemoveItem", { Argument::Item, Argument::Count }, Scope::Object, Output::None },
            { "EquipItem", { Argument::Item }, Scope::Object, Output::None },
            { "UnequipItem", { Argument::Item }, Scope::Object, Output::None },
            { "AddSpell", { Argument::Spell }, Scope::Object, Output::None },
            { "RemoveSpell", { Argument::Spell }, Scope::Object, Output::None },
            { "GetInSameCell", { Argument::Reference } }, { "GetInCell", { Argument::Form } },
            { "GetInFaction", { Argument::Faction } }, { "GetFactionRank", { Argument::Faction } },
            { "SetFactionRank", { Argument::Faction, Argument::Number }, Scope::Object, Output::None },
            { "GetPCInFaction", { Argument::Faction }, Scope::Global },
            { "GetPCExpelled", { Argument::Faction }, Scope::Global },
            { "SetPCExpelled", { Argument::Faction, Argument::Number }, Scope::Global, Output::None },
            { "GetPCFactionSteal", { Argument::Faction }, Scope::Global },
            { "SetPCFactionSteal", { Argument::Faction, Argument::Number }, Scope::Global, Output::None },
            { "GetPCFactionMurder", { Argument::Faction }, Scope::Global },
            { "SetPCFactionMurder", { Argument::Faction, Argument::Number }, Scope::Global, Output::None },
            { "GetPCFactionAttack", { Argument::Faction }, Scope::Global },
            { "SetPCFactionAttack", { Argument::Faction, Argument::Number }, Scope::Global, Output::None },
            { "GetAmountSoldStolen", {}, Scope::Global },
            { "ModAmountSoldStolen", { Argument::Number }, Scope::Global, Output::None },
            { "GetCurrentAIPackage" }, { "GetCurrentAIProcedure" }, { "GetOffersServicesNow" },
            { "GetIsCurrentPackage", { Argument::Form } },
            { "GetBarterGold" }, { "GetInvestmentGold" },
            { "SetInvestmentGold", { Argument::Number }, Scope::Object, Output::None },
            { "GetDisposition", { Argument::Reference } },
            { "GetPCMiscStat", { Argument::Number }, Scope::Global },
            { "SetQuestObject", { Argument::QuestBase, Argument::Number }, Scope::Global, Output::None },
            { "SetShowQuestItems", { Argument::Number }, Scope::Global, Output::None },
            { "GetStage", {}, Scope::Quest }, { "GetStageDone", { Argument::Number }, Scope::Quest },
            { "GetQuestRunning", {}, Scope::Quest },
            { "GetCurrentTime", {}, Scope::Global },
            { "ShowRaceMenu", {}, Scope::Global, Output::None },
            { "ShowClassMenu", {}, Scope::Global, Output::None },
            { "ShowBirthsignMenu", {}, Scope::Global, Output::None },
            { "ShowSpellMaking", {}, Scope::Global, Output::None },
            { "ShowEnchantment", {}, Scope::Global, Output::None },
            { "ModPCSkill", { Argument::ActorValue, Argument::Number }, Scope::Global, Output::None },
            { "SetActorValue", { Argument::ActorValue, Argument::Number }, Scope::Object, Output::None, "SetAV" },
            { "ModActorValue", { Argument::ActorValue, Argument::Number }, Scope::Object, Output::None, "ModAV" },
            { "ForceActorValue", { Argument::ActorValue, Argument::Number }, Scope::Object, Output::None, "ForceAV" },
            { "SetCrimeGold", { Argument::Number }, Scope::Object, Output::None },
            { "ModCrimeGold", { Argument::Number }, Scope::Object, Output::None },
            { "SetStage", { Argument::Number }, Scope::Quest, Output::None },
            { "StartQuest", {}, Scope::Quest, Output::None },
            { "StopQuest", {}, Scope::Quest, Output::None },
            { "CompleteQuest", {}, Scope::Quest, Output::None },
        };

        ESM::FormKey contentKey(MWWorld::World& world, std::string_view text)
        {
            const auto id = formId(text);
            if (!id || !id->hasContentFile() || !world.getStore().hasEsm4ContentRecord(ESM::RefId(*id)))
                throw std::runtime_error("Unknown FormID: " + std::string(text));
            return ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*id);
        }

        ESM::FormKey referenceKey(MWWorld::World& world, const MWWorld::Ptr& selected, std::string_view prefix)
        {
            auto ptr = selected;
            if (!prefix.empty())
            {
                std::istringstream input{ std::string(prefix) };
                ptr = resolve(input);
            }
            if (ptr.isEmpty() || !ptr.isInCell() || ptr.mRef->isDeleted())
                throw std::runtime_error("No selected reference");
            if (ptr == world.getPlayerPtr())
                return ESM::FormKey::dynamic("player", 1);
            const auto key = ptr.getCellRef().getFormKey();
            if (key.isNull())
                throw std::runtime_error("Selected reference has no script identity");
            return key;
        }

        ESM::FormKey markerKey(MWWorld::World& world, std::string_view text)
        {
            // The script host can load a marker's parent cell. Selecting
            // it with the console first would require it to be resident.
            const auto id = formId(text);
            if (id && id->hasContentFile() && formNumber(text) != 0x14)
            {
                const auto key = ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*id);
                const auto* record = world.getStore().getFormKeyIndex().resolve(key);
                if (record && (record->mRecordType == ESM4::REC_REFR || record->mRecordType == ESM4::REC_ACHR
                                  || record->mRecordType == ESM4::REC_ACRE))
                    return key;
            }
            return referenceKey(world, {}, text);
        }

        std::string nextArgument(std::istream& input)
        {
            std::string token;
            if (!(input >> std::quoted(token)) || token.empty())
                throw std::runtime_error("Missing command argument");
            return token;
        }

        std::int32_t number(std::string_view text)
        {
            std::int32_t value;
            const auto end = text.data() + text.size();
            const auto parsed = std::from_chars(text.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
                throw std::runtime_error("Expected a decimal integer");
            return value;
        }

        std::optional<std::string> execute(std::string_view line, const MWWorld::Ptr& selected)
        {
            std::istringstream input{ std::string(line) };
            std::string head;
            input >> head;
            std::string_view verb = head, prefix;
            if (const auto dot = verb.rfind('.'); dot != std::string_view::npos)
            {
                prefix = verb.substr(0, dot);
                verb.remove_prefix(dot + 1);
            }
            using Misc::StringUtils::ciEqual;
            if (prefix.empty() && ciEqual(verb, "Show"))
            {
                // A selected reference does not shadow a global. Leave
                // member access and compound expressions to the console.
                std::string name, extra;
                if (!(input >> std::quoted(name)) || (input >> extra))
                    return std::nullopt;
                auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                const auto key = world.getStore().findEsm4FormKey(name);
                if (!key || !world.getStore().search<ESM4::GlobalVariable>(*key))
                    return std::nullopt;
                auto* host = MWWorld::scriptHost(world);
                if (!host)
                    throw std::runtime_error("No active script runtime");
                return std::format("Value = {:.4f}", ObScript::asNumber(host->resolveName(name, {})));
            }
            const auto command = std::ranges::find_if(sCommands, [&](const auto& c) {
                return ciEqual(c.mName, verb) || (!c.mAlias.empty() && ciEqual(c.mAlias, verb));
            });
            if (command == std::end(sCommands))
                return std::nullopt;
            if (command->mScope == Scope::Global && !prefix.empty())
                throw std::runtime_error("Unexpected command target: " + std::string(prefix));

            auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
            auto* host = MWWorld::scriptHost(world);
            if (!host)
                throw std::runtime_error("No active script runtime");
            ObScript::RuntimeContext context;
            context.mEvent = "console";
            std::optional<ObScript::Value> target;
            if (command->mScope != Scope::Global)
            {
                if (command->mScope == Scope::Quest)
                {
                    context.mSelf = prefix.empty() ? contentKey(world, nextArgument(input)) : contentKey(world, prefix);
                    if (!world.getStore().search<ESM4::Quest>(context.mSelf))
                        throw std::runtime_error("Expected a quest");
                }
                else
                    context.mSelf = referenceKey(world, selected, prefix);
                target = ObScript::ReferenceValue{ context.mSelf, {} };
                context.mUnit.mOwner = context.mInstance = context.mSelf;
            }
            std::vector<ObScript::Value> arguments;
            std::string label(command->mName);
            for (const auto argument : command->mArguments)
            {
                // Bare Lock reuses the placement's difficulty. Owner
                // defaults to the player. MoveTo offsets are optional.
                if ((command->mName == "Lock" || argument == Argument::Offset || argument == Argument::Owner)
                    && (input >> std::ws).eof())
                    break;
                auto text = nextArgument(input);
                switch (argument)
                {
                    case Argument::ActorValue:
                        if (!ESM4::actorValueIndex(text))
                            throw std::runtime_error("Unknown actor value: " + text);
                        if (text.front() >= 'a' && text.front() <= 'z')
                            text.front() -= 'a' - 'A';
                        label += ": " + text;
                        arguments.emplace_back(text);
                        break;
                    case Argument::Axis:
                        if (!ciEqual(text, "x") && !ciEqual(text, "y") && !ciEqual(text, "z"))
                            throw std::runtime_error("Expected X, Y or Z");
                        arguments.emplace_back(text);
                        break;
                    case Argument::Form:
                    case Argument::Faction:
                    case Argument::Item:
                    case Argument::ItemOrList:
                    case Argument::Owner:
                    case Argument::QuestBase:
                    case Argument::Spell:
                    {
                        if (argument == Argument::Owner && formNumber(text) == 0)
                        {
                            arguments.emplace_back(std::int64_t{ 0 });
                            break;
                        }
                        const auto key = contentKey(world, text);
                        const auto& store = world.getStore();
                        if (argument == Argument::Owner && !store.search<ESM4::Npc>(key)
                            && !store.search<ESM4::Faction>(key))
                            throw std::runtime_error("Expected an NPC or faction owner");
                        if (argument == Argument::Faction && !store.search<ESM4::Faction>(key))
                            throw std::runtime_error("Expected a faction");
                        if (argument == Argument::Spell && !store.search<ESM4::Spell>(key))
                            throw std::runtime_error("Expected a spell");
                        if (argument == Argument::QuestBase && !MWWorld::hasOblivionQuestItemBase(store, key))
                            throw std::runtime_error("Expected a base form with a quest flag");
                        if (argument == Argument::Item || argument == Argument::ItemOrList)
                        {
                            const auto id = ESM::FormKeyResolver(world.getContentFiles()).toFormId(key);
                            const bool list = argument == Argument::ItemOrList && store.search<ESM4::LevelledItem>(key);
                            if (!list && (!id || !MWWorld::OblivionProfileServices::itemDefinition(store, ESM::RefId(*id))))
                                throw std::runtime_error("Expected an inventory item");
                        }
                        arguments.emplace_back(ObScript::ReferenceValue{ key, text });
                        break;
                    }
                    case Argument::Reference:
                        arguments.emplace_back(ObScript::ReferenceValue{ referenceKey(world, {}, text), text });
                        break;
                    case Argument::Marker:
                        arguments.emplace_back(ObScript::ReferenceValue{ markerKey(world, text), text });
                        break;
                    case Argument::Offset:
                    case Argument::Coordinate:
                    {
                        double value;
                        const auto end = text.data() + text.size();
                        const auto parsed = std::from_chars(text.data(), end, value);
                        // Coordinates become floats and are also converted
                        // to signed indices for exterior cell lookups.
                        if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value)
                            || std::abs(value) > std::numeric_limits<std::int32_t>::max())
                            throw std::runtime_error("Expected a finite world coordinate");
                        arguments.emplace_back(value);
                        break;
                    }
                    case Argument::Number:
                    case Argument::Count:
                    {
                        const auto value = number(text);
                        if (argument == Argument::Count && value <= 0)
                            throw std::runtime_error("Expected a positive item count");
                        arguments.emplace_back(value);
                        break;
                    }
                }
            }
            if (input >> head)
                throw std::runtime_error("Unexpected command argument: " + head);
            const auto result = host->call(command->mName, target, arguments, context, {});
            if (command->mOutput == Output::None)
                return std::string{};
            return std::format("{} >> {:.2f}", label, ObScript::asNumber(result));
        }

        bool setGlobal(std::string_view name, std::variant<int, float> value)
        {
            auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
            const auto key = world.getStore().findEsm4FormKey(name);
            if (!key || !world.getStore().search<ESM4::GlobalVariable>(*key))
                return false;
            auto* host = MWWorld::scriptHost(world);
            if (!host)
                throw std::runtime_error("No active script runtime");
            // storeExternal updates both the value read by quest scripts and
            // the world projection used by subsequent console expressions.
            if (const auto* number = std::get_if<float>(&value))
            {
                if (!std::isfinite(*number))
                    throw std::runtime_error("Expected a finite global value");
                host->storeExternal(name, double(*number), {});
            }
            else
                host->storeExternal(name, std::int64_t(std::get<int>(value)), {});
            return true;
        }

        void report(const MWWorld::Ptr& ptr)
        {
            auto& environment = MWBase::Environment::get();
            const auto refNum = ptr.getCellRef().getRefNum();
            if (!refNum.hasContentFile() || refNum.isZeroOrUnset())
                return;
            const ESM::FormKeyResolver resolver(environment.getWorld()->getContentFiles());
            const auto key = resolver.toFormKey(refNum);
            Log(Debug::Info) << "Native console reference state: reference=" << key.serialize()
                << " enabled=" << (ptr.getRefData().isEnabled() ? 1 : 0)
                << " deleted=" << (ptr.mRef->isDeleted() ? 1 : 0);
        }
    }

    const MWGui::ConsoleRules& consoleRules()
    {
        static constexpr MWGui::ConsoleRules rules{ "prid", resolve, report,
            [](MyGUI::Widget& parent) -> std::unique_ptr<MWGui::ConsoleOverlay> {
                return std::make_unique<ConsoleOverlay>(parent);
            }, execute, setGlobal };
        return rules;
    }
}
