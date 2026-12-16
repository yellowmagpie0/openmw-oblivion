#ifndef GAME_MWMECHANICS_ACTORS_H
#define GAME_MWMECHANICS_ACTORS_H

#include <list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "actor.hpp"

namespace MWBase { class MechanicsManager; }

namespace ESM
{
    class ESMReader;
    class ESMWriter;
}

namespace osg
{
    class Vec3f;
}

namespace Loading
{
    class Listener;
}

namespace MWWorld
{
    class Ptr;
    class CellStore;
}

namespace MWMechanics
{
    class Actor;
    class CharacterController;
    class SidingCache;
    struct ActorRules;
    struct DefaultActorQueries;

    class Actors
    {
    public:
#ifdef _MSC_VER
        friend void swap(Actors& left, Actors& right) noexcept
        {
            left.mDeathCount.swap(right.mDeathCount);
            left.mActors.swap(right.mActors);
            left.mIndex.swap(right.mIndex);
            using std::swap;
            swap(left.mTimerDisposeSummonsCorpses, right.mTimerDisposeSummonsCorpses);
            swap(left.mTimerUpdateHeadTrack, right.mTimerUpdateHeadTrack);
            swap(left.mTimerUpdateEquippedLight, right.mTimerUpdateEquippedLight);
            swap(left.mTimerUpdateHello, right.mTimerUpdateHello);
            swap(left.mSneakTimer, right.mSneakTimer);
            swap(left.mSneakSkillTimer, right.mSneakSkillTimer);
        }
#endif
        std::list<Actor>::const_iterator begin() const { return mActors.begin(); }
        std::list<Actor>::const_iterator end() const { return mActors.end(); }
        bool hasController(const MWWorld::Ptr& ptr) const { return mIndex.contains(ptr.mRef); }
        std::optional<bool> positionAdjusted(const MWWorld::Ptr& ptr) const;
        bool restorePositionAdjusted(const MWWorld::Ptr& ptr, bool adjusted) const noexcept;

        std::size_t size() const { return mActors.size(); }

        void notifyDied(const MWWorld::Ptr& actor);

        /// Check if the target actor was detected by an observer
        /// If the observer is a non-NPC, check all actors in AI processing distance as observers
        template <class Queries>
        bool isActorDetected(const MWWorld::Ptr& actor, const MWWorld::Ptr& observer) const;

        /// Update magic effects for an actor. Usually done automatically once per frame, but if we're currently
        /// paused we may want to do it manually (after equipping permanent enchantment)
        void updateMagicEffects(const MWWorld::Ptr& ptr) const;

        void addActor(const MWWorld::Ptr& ptr, const ActorRules& rules, bool updateImmediately = false);
        ///< Register an actor for stats management
        ///
        /// \note Dead actors are ignored.

        void removeActor(const MWWorld::Ptr& ptr, bool keepActive);
        ///< Deregister an actor for stats management
        ///
        /// \note Ignored, if \a ptr is not a registered actor.

        void resurrect(const MWWorld::Ptr& ptr) const;

        void castSpell(const MWWorld::Ptr& ptr, const ESM::RefId& spellId, bool scriptedSpell = false) const;

        void updateActor(const MWWorld::Ptr& old, const MWWorld::Ptr& ptr) const;
        ///< Updates an actor with a new Ptr

        void dropActors(const MWWorld::CellStore* cellStore, const MWWorld::Ptr& ignore);
        ///< Deregister all actors (except for \a ignore) in the given cell.

        template <class Frame>
        void updateFrame(float duration, bool paused);

        void update(float duration, bool paused);
        ///< Update actor stats and store desired velocity vectors in \a movement

        // Immediate refresh outside the normal actor batch (character creation, transformation).
        void refresh(const MWWorld::Ptr& ptr) const;
        void updateEffects(const MWWorld::Ptr& ptr, float duration) const;
        void calculateRestoration(const MWWorld::Ptr& ptr, float duration) const;

        /// Removes an actor from combat and makes all of their allies stop fighting the actor's targets
        void stopCombat(const MWWorld::Ptr& ptr) const;

        void playIdleDialogue(const MWWorld::Ptr& actor) const;
        void updateMovementSpeed(const MWWorld::Ptr& actor) const;
        void updateGreetingState(const MWWorld::Ptr& actor, Actor& actorState, bool turnOnly);
        void turnActorToFacePlayer(const MWWorld::Ptr& actor, Actor& actorState, const osg::Vec3f& dir) const;

        void rest(double hours, bool sleep, const ActorRules& rules) const;
        ///< Update actors while the player is waiting or sleeping.

        void updateSneaking(CharacterController* ctrl, float duration);
        ///< Update the sneaking indicator state according to the given player character controller.

        void restoreDynamicStats(const MWWorld::Ptr& actor, double hours, bool sleep) const;

        int getHoursToRest(const MWWorld::Ptr& ptr) const;
        ///< Calculate how many hours the given actor needs to rest in order to be fully healed

        template <class Queries>
        void fastForwardAi(double hours = 0.0) const;
        ///< Simulate the passing of time

        int countDeaths(const ESM::RefId& id) const;
        void mergeDeathCounts(std::map<ESM::RefId, int>& counts);
        ///< Return the number of deaths for actors with the given ID.

        bool isAttackPreparing(const MWWorld::Ptr& ptr) const;
        bool isRunning(const MWWorld::Ptr& ptr) const;
        bool isSneaking(const MWWorld::Ptr& ptr) const;

        CharacterController* findController(const MWWorld::Ptr& ptr) const;
        void forceStateUpdate(const MWWorld::Ptr& ptr) const;

        bool playAnimationGroup(const MWWorld::Ptr& ptr, std::string_view groupName, int mode, uint32_t number,
            bool scripted = false) const;
        bool playAnimationGroupLua(const MWWorld::Ptr& ptr, std::string_view groupName, uint32_t loops, float speed,
            std::string_view startKey, std::string_view stopKey, bool forceLoop);
        void enableLuaAnimations(const MWWorld::Ptr& ptr, bool enable);
        void skipAnimation(const MWWorld::Ptr& ptr) const;
        bool checkAnimationPlaying(const MWWorld::Ptr& ptr, std::string_view groupName) const;
        bool checkScriptedAnimationPlaying(const MWWorld::Ptr& ptr) const;
        void persistAnimationStates() const;
        void clearAnimationQueue(const MWWorld::Ptr& ptr, bool clearScripted);

        void getObjectsInRange(const osg::Vec3f& position, float radius, std::vector<MWWorld::Ptr>& out) const;

        bool isAnyObjectInRange(const osg::Vec3f& position, float radius) const;

        void cleanupSummonedCreature(ESM::RefNum creature) const;

        /// Returns the list of actors which are siding with the given actor in fights
        /**ie AiFollow or AiEscort is active and the target is the actor **/
        std::vector<MWWorld::Ptr> getActorsSidingWith(const MWWorld::Ptr& actor, bool excludeInfighting = false) const;
        std::vector<MWWorld::Ptr> getActorsFollowing(const MWWorld::Ptr& actor, const ActorRules& rules) const;

        /// Recursive version of getActorsFollowing
        void getActorsFollowing(const MWWorld::Ptr& actor, std::set<MWWorld::Ptr>& out, const ActorRules& rules) const;
        /// Recursive version of getActorsSidingWith
        void getActorsSidingWith(
            const MWWorld::Ptr& actor, std::set<MWWorld::Ptr>& out, bool excludeInfighting = false) const;

        /// Get the list of AiFollow::mFollowIndex for all actors following this target
        std::vector<int> getActorsFollowingIndices(const MWWorld::Ptr& actor) const;
        std::map<int, MWWorld::Ptr> getActorsFollowingByIndex(const MWWorld::Ptr& actor) const;

        /// Returns the list of actors which are fighting the given actor
        /**ie AiCombat is active and the target is the actor **/
        template <class Queries>
        std::vector<MWWorld::Ptr> getActorsFighting(const MWWorld::Ptr& actor) const;

        /// Unlike getActorsFighting, also returns actors that *would* fight the given actor if they saw him.
        std::vector<MWWorld::Ptr> getEnemiesNearby(const MWWorld::Ptr& actor, const ActorRules& rules) const;

        void write(ESM::ESMWriter& writer, Loading::Listener& listener) const;

        void readRecord(ESM::ESMReader& reader, uint32_t type);

        void clear(); // Clear death counter
        /// Retired transaction domain: drop controllers without persisting animation state.
        void discardRuntime() noexcept;

        bool isCastingSpell(const MWWorld::Ptr& ptr) const;
        bool isReadyToBlock(const MWWorld::Ptr& ptr) const;
        bool isAttackingOrSpell(const MWWorld::Ptr& ptr) const;

        int getGreetingTimer(const MWWorld::Ptr& ptr) const;
        float getAngleToPlayer(const MWWorld::Ptr& ptr) const;
        GreetingState getGreetingState(const MWWorld::Ptr& ptr) const;

    private:
        std::map<ESM::RefId, int> mDeathCount;
        std::list<Actor> mActors;
        std::map<const MWWorld::LiveCellRefBase*, std::list<Actor>::iterator> mIndex;
        // We should add a delay between summoned creature death and its corpse despawning
        float mTimerDisposeSummonsCorpses = 0.2f;
        float mTimerUpdateHeadTrack = 0;
        float mTimerUpdateEquippedLight = 0;
        float mTimerUpdateHello = 0;
        float mSneakTimer = 0; // Times update of sneak icon
        float mSneakSkillTimer = 0; // Times sneak skill progress from "avoid notice"

        void updateVisibility(const MWWorld::Ptr& ptr, CharacterController& ctrl) const;

        void adjustMagicEffects(const MWWorld::Ptr& creature, float duration) const;

        void updateCrimePursuit(const MWWorld::Ptr& ptr, float duration, SidingCache& cachedAllies) const;

        void finishFrame(const MWWorld::Ptr& player, CharacterController* playerCharacter, float duration,
            bool (*hasDyingWords)(const MWWorld::Ptr&));
        void killDeadActors(bool (*hasDyingWords)(const MWWorld::Ptr&));

        void purgeSpellEffects(ESM::RefNum creature) const;

        template <class Frame>
        void predictAndAvoidCollisions(float duration, const Frame& frame) const;

        /** Start combat between two actors
            @Notes: If againstPlayer = true then actor2 should be the Player.
                    If one of the combatants is creature it should be actor1.
        */
        void engageCombat(const MWWorld::Ptr& actor1, const MWWorld::Ptr& actor2, SidingCache& cachedAllies,
            bool againstPlayer) const;
    };

    // Fixed for the lifetime of the manager, including when replacing the actor list.
    struct ActorRules
    {
        void (Actors::*mUpdate)(float, bool) = &Actors::update;
        void (*mRefresh)(const Actors&, const MWWorld::Ptr&)
            = [](const Actors& actors, const MWWorld::Ptr& ptr) { actors.refresh(ptr); };
        void (*mActivate)(const MWWorld::Ptr&) = nullptr;
        void (*mBeforeController)(const MWWorld::Ptr&) = nullptr;
        bool (Actors::*mDetect)(const MWWorld::Ptr&, const MWWorld::Ptr&) const
            = &Actors::isActorDetected<DefaultActorQueries>;
        void (Actors::*mFastForward)(double) const = &Actors::fastForwardAi<DefaultActorQueries>;
        std::vector<MWWorld::Ptr> (Actors::*mFighting)(const MWWorld::Ptr&) const
            = &Actors::getActorsFighting<DefaultActorQueries>;
        void (*mPlayerFollowers)(const Actors&, std::vector<MWWorld::Ptr>&) = nullptr;
        bool (*mEngagedOnly)(const MWWorld::Ptr&) = nullptr;
        std::optional<int> mFixedSpellChance;
        int (*mBarterOffer)(MWBase::MechanicsManager&, const MWWorld::Ptr& player,
            const MWWorld::Ptr& merchant, int price, bool buying) = nullptr;
        std::string_view (*mSleepCombatError)() = nullptr;
        void (*mTheft)(const MWWorld::Ptr& source) = nullptr;
        bool mExternalCrimeHandling = false;
    };

    class SidingCache
    {
        const Actors& mActors;
        const bool mExcludeInfighting;
        std::map<MWWorld::Ptr, std::set<MWWorld::Ptr>> mCache;

    public:
        SidingCache(const Actors& actors, bool excludeInfighting)
            : mActors(actors)
            , mExcludeInfighting(excludeInfighting)
        {
        }

        /// Recursive version of getActorsSidingWith that takes, returns a cached set of allies
        const std::set<MWWorld::Ptr>& getActorsSidingWith(const MWWorld::Ptr& actor);
    };
}

#endif
