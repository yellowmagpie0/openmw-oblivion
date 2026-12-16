#ifndef OPENMW_MWWORLD_SCRIPTRUNTIME_H
#define OPENMW_MWWORLD_SCRIPTRUNTIME_H

#include "oblivionmaptravel.hpp"
#include "ptr.hpp"

#include <components/esm4/runtimestate.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string_view>

namespace ESM4
{
    struct Ingredient;
    struct Potion;
    struct Reference;
    struct SpellEffect;
}

namespace MWWorld
{
    // Compatibility surface for native record consumers that still live in
    // the engine. Keep VM types, script phases and restore transactions private
    // to the session. Remove operations as their last consumer moves there.
    class ScriptRuntime
    {
    public:
        virtual ~ScriptRuntime() = default;

        class PreparedItemScriptTransfer
        {
        public:
            virtual ~PreparedItemScriptTransfer() = default;
            virtual bool isValid() const noexcept = 0;
            virtual bool commit() noexcept = 0;
        };

        static constexpr char NoRumorsKey[] = "obscript.no_rumors";
        static constexpr char ActorAiDisabledKey[] = "obscript.actor_ai_disabled";
        static constexpr char ActorAlphaKey[] = "obscript.actor_alpha";
        virtual bool dispatchObjectEvent(const Ptr& self, std::string_view event, const Ptr& actionReference = {}) = 0;
        virtual bool dispatchObjectEvent(const ESM::FormKey& self, std::string_view event,
            const ESM::FormKey& actionReference = {}, const ESM::FormKey& filter = {}) = 0;
        virtual void dispatchWeaponHit(const Ptr& victim, const Ptr& attacker, const ESM::FormKey& weapon) = 0;
        virtual bool dispatchActivation(const Ptr& self, const Ptr& actionReference) = 0;
        virtual Ptr dispatchLootedItem(const Ptr& source, const Ptr& item) = 0;
        virtual bool dispatchInventoryEquip(const Ptr& actor, const Ptr& item) = 0;
        virtual std::function<void()> prepareInventoryUnequip(const Ptr& actor, const Ptr& item) = 0;
        virtual bool deliverPackageItem(const Ptr& source, const Ptr& destination, const ESM::FormKey& item, int count) = 0;
        virtual bool hasActorPackageEvent(const ESM::FormKey& actor, const ESM::FormKey& base, std::string_view event) const = 0;
        virtual const std::set<ESM::FormKey>& playerScriptedAbilities() const = 0;
        virtual bool hasInventoryAddEvent(const ESM::FormKey& base) const = 0;
        virtual bool hasMiscInventoryFrameEvent(const ESM::FormKey& base) const = 0;
        virtual bool hasOnlyInventoryEvents(const ESM::FormKey& base) const = 0;
        virtual bool hasStatelessInventoryEvents(const ESM::FormKey& base) const = 0;
        virtual bool dispatchInventoryAdd(const Ptr& actor, const Ptr& item) = 0;
        virtual bool canRetireConsumedInventoryOwner() const = 0;
        virtual void retireConsumedInventoryOwner(const ESM::FormKey& owner) = 0;
        virtual std::unique_ptr<PreparedItemScriptTransfer> prepareItemScriptTransfer(
            const ESM::FormKey& base, const ESM::FormKey& from, const ESM::FormKey& to,
            bool initializeStateless = false) = 0;
        virtual MapMarkerReveals revealedMapMarkers() const = 0;
        virtual bool hasTalkedToPlayer(const ESM::FormKey& actor) const = 0;
        virtual std::uint32_t playerMiscStat(std::int64_t index) const = 0;
        virtual bool playerIsMurderer() const = 0;
        virtual bool hasNoRumors(const ESM::FormKey& actor) const = 0;
        virtual const ESM4::Reference* resolveRandomOblivionGate(const ESM4::Reference& entrance) = 0;
        virtual bool isUnconscious(const ESM::FormKey& actor) const = 0;
        virtual bool isGhost(const ESM::FormKey& actor) const = 0;
        virtual bool isActorAiDisabled(const ESM::FormKey& actor) const = 0;
        virtual float scriptedActorAlpha(const ESM::FormKey& actor) const = 0;
        virtual bool isScriptActivating(const ESM::FormKey& key) const = 0;
        virtual std::int64_t playerInfamy() const = 0;
        virtual std::optional<ESM::FormKey> selectNativeDialogueInfo(
            const ESM::FormKey& topic, const Ptr& actor, const Ptr& target,
            std::optional<int> serviceMenu = std::nullopt) const = 0;
        virtual void dispatchAutomaticDialogueResponse(const ESM::FormKey& topic, const Ptr& actor, const Ptr& target) = 0;
        virtual std::optional<ESM::FormKey> nextConversationInfo(const ESM::FormKey& previous,
            Ptr& speaker, Ptr& listener) const = 0;
        virtual bool playSelectedIdle(const Ptr& actor, std::optional<unsigned> packageUses) = 0;
        virtual std::string_view selectedIdleAnimation(const Ptr& actor) const = 0;
        virtual double playPackageDialogue(const ESM::FormKey& info, const Ptr& speaker, const Ptr& listener) = 0;
        virtual void dispatchEffect(
            const ESM::FormKey& script, std::string_view event, const Ptr& target, const Ptr& caster = {}) = 0;
        virtual bool supportsInstantWeaponEffect(const ESM::FormKey& script) const = 0;
        virtual void dispatchInstantWeaponEffect(const ESM::FormKey& script, const Ptr& target, const Ptr& caster) = 0;
        virtual bool supportsUpdatingEffect(const ESM::FormKey& script) const = 0;
        virtual bool supportsStartFinishEffect(const ESM::FormKey& script) const = 0;
        virtual bool supportsStartEffect(const ESM::FormKey& script) const = 0;
        virtual bool supportsFinishEffect(const ESM::FormKey& script) const = 0;
        virtual void dispatchSelfEffect(const ESM::FormKey& source, const ESM4::SpellEffect& effect) = 0;
        virtual bool dispatchTimedEffect(const ESM::FormKey& source, const ESM::FormKey& caster,
            const ESM4::SpellEffect& effect, const Ptr& target) = 0;
        virtual bool dispatchVoiceOfSheogorath(const ESM::FormKey& source, const ESM4::SpellEffect& effect, const Ptr& target) = 0;
        virtual bool supportsScriptedWeaponPoison(const ESM4::Potion& potion) const = 0;
        virtual void dispatchScriptedWeaponPoison(const ESM::FormKey& poison, const Ptr& target, const Ptr& caster) = 0;
        virtual bool isActorSpellRemoved(const ESM::FormKey& actor, const ESM::FormKey& spell) const = 0;
        virtual bool consumeInstantScriptedPotion(const Ptr& item, const Ptr& actor, const ESM4::Potion& potion) = 0;
        virtual bool consumeInstantScriptedIngredient(const Ptr& item, const Ptr& actor, const ESM4::Ingredient& ingredient) = 0;
        virtual void capture(ESM4::RuntimeState& state) const = 0;
        virtual const ESM4::RuntimeQuestState* findQuestState(const ESM::FormKey& quest) const = 0;
        virtual std::optional<double> scriptVariable(const ESM::FormKey& target, std::int32_t index) const = 0;
        virtual std::optional<double> scriptVariable(const Ptr& target, std::string_view name) const = 0;
        virtual std::optional<double> questVariable(const ESM::FormKey& quest, std::int32_t index) const = 0;
        virtual std::optional<Ptr> scriptedLookTarget(const Ptr& actor) const = 0;
        virtual void persistAnimationState(const ESM::FormKey& reference, std::string_view group,
            int mode, bool playing, bool scripted) = 0;
    };
}

#endif
