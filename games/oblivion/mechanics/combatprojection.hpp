#pragma once

#include <components/esm4/actorvalueids.hpp>
#include "oblivioncombat.hpp"

namespace MWMechanics
{
    // Operations shared by live actor projection and staged combat changes.
    namespace CombatDetail
    {
        void validateNonPlayerIdentity(const MWWorld::Ptr& ptr, const ESM4::RuntimeActorValues& values);
        bool nativeBaseIsCreature(const ESM::FormKey& base, const MWWorld::ESMStore& store);
        void applyActorBase(ESM4::RuntimeActorValues& values, const ESM4::RuntimeActorBaseOverride* base);
        bool nonPlayerContentIsCreature(const ESM4::RuntimeActorValues& values, const MWWorld::ESMStore& store);
        void changeMeleeParalysisModifier(ESM4::RuntimeActorValues& values,
            ESM4::ActorValueModifier category, float delta);
        std::uint8_t nonPlayerValueIndex(bool creature, std::uint8_t value);
        float nonPlayerFloat(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            const ESM4::RuntimeActorBaseOverride* base = nullptr);
        std::int32_t nonPlayerInteger(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            const ESM4::RuntimeActorBaseOverride* base);
        void validatePlayerIdentity(const ESM4::RuntimeActorValues& values);
        void advanceBuoyancy(ESM4::RuntimeActorValues& values, float elapsed, bool dead = false);
        void advanceFrostShell(ESM4::RuntimeActorValues& values, float elapsed, bool dead = false);
        void advanceFortifyEffects(ESM4::RuntimeActorValues& values, float elapsed, bool dead = false,
            const ESM4::RuntimeActorBaseOverride* base = nullptr);
        void applyTimedEnchantmentModifier(
            ESM4::RuntimeActorValues& values, ESM4::RuntimeMeleeEnchantmentModifier incoming);
        void changeMeleeEnchantmentModifier(ESM4::RuntimeActorValues& values, std::uint8_t av, float delta);
        OblivionActorProjectionInput actorProjection(const ESM4::RuntimeActorValues& values,
            const ESM4::RuntimeActorBaseOverride* base = nullptr, const ESM4::RuntimeActorLife* life = nullptr,
            std::span<const float> apparelModifiers = {});
    }

    class OblivionCombatService::PreparedNonPlayerView
    {
        std::optional<OblivionActorProjection> mProjection;
        std::array<float, ESM4::AV::SkillCount> mSkills{};
        std::array<float, ESM4::AV::SkillCount>* mSkillTarget = nullptr;

    public:
        PreparedNonPlayerView(const MWWorld::Ptr& actor, const ESM4::RuntimeActorValues& values,
            const ESM4::RuntimeActorBaseOverride* base, const ESM4::RuntimeActorLife* life = nullptr);

        void commit() noexcept
        {
            mProjection->commit();
            if (mSkillTarget)
                *mSkillTarget = mSkills;
        }
    };
}
