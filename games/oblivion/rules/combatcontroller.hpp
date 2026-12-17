#ifndef OPENMW_ESM4_COMBATCONTROLLER_H
#define OPENMW_ESM4_COMBATCONTROLLER_H

#include <components/esm/formkey.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ESM4
{
    float combatControllerDistance(const std::array<float, 3>& source, const std::array<float, 3>& target);

    struct CombatControllerTarget
    {
        ESM::FormKey mTarget;
        std::int32_t mPriority = 0;
        std::uint8_t mMarker = 0;
        float mValue0C = 0;
        float mValue10 = 0;

        friend bool operator==(const CombatControllerTarget&, const CombatControllerTarget&) = default;
    };

    // Compare canonical actor identities.
    bool admitsCombatControllerTarget(const ESM::FormKey& owner, const ESM::FormKey& target,
        const ESM::FormKey& targetCommandSource, std::int32_t speed, float naturalReach, float distance);

    // Logical contents of one native CombatController's directed target list.
    // Package installation, constructor RNG and decision updates belong to the
    // caller. Symmetric combat engagement does not establish this authority.
    class CombatControllerTargets
    {
    public:
        CombatControllerTargets() = default;
        explicit CombatControllerTargets(std::vector<CombatControllerTarget> entries);

        std::span<const CombatControllerTarget> entries() const { return mEntries; }
        bool contains(const ESM::FormKey& target) const;
        ESM::FormKey first() const;
        // Call admission first. Duplicates are complete no-ops; new equal
        // priorities precede old ones. Raw marker and finite float bits survive.
        bool add(const CombatControllerTarget& entry);
        bool remove(const ESM::FormKey& target);

        // Script StartCombat captures this before calling the process. Empty
        // controllers use the native default instead of a front-target override.
        std::optional<std::int32_t> nextScriptPriority() const;
        // The script wrapper performs this after the process call, even when
        // the target already existed. Retain native marker and Shell-sort rules.
        bool applyScriptPriority(const ESM::FormKey& target, std::int32_t priority);

    private:
        std::vector<CombatControllerTarget> mEntries;
    };
}

#endif
