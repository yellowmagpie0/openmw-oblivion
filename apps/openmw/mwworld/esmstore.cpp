#include <components/esm4/records.hpp>

#include "esmstore.hpp"
#include "oblivionnativeidle.hpp"

#include <algorithm>
#include <cassert>
#include <limits>
#include <type_traits>
#include <fstream>
#include <tuple>

#include <components/debug/debuglog.hpp>

#include <components/esm/records.hpp>
#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/readerscache.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/reader.hpp>
#include <components/esm4/readerutils.hpp>
#include <components/esm4/pathgriddata.hpp>
#include <components/files/conversion.hpp>
#include <components/esmloader/load.hpp>
#include <components/loadinglistener/loadinglistener.hpp>
#include <components/lua/configuration.hpp>
#include <components/misc/algorithm.hpp>
#include <components/misc/strings/lower.hpp>

#include "../mwmechanics/spelllist.hpp"

namespace
{
    struct Ref
    {
        ESM::RefNum mRefNum;
        std::size_t mRefID;

        Ref(ESM::RefNum refNum, std::size_t refID)
            : mRefNum(refNum)
            , mRefID(refID)
        {
        }
    };

    constexpr std::size_t deletedRefID = std::numeric_limits<std::size_t>::max();

    void readRefs(const ESM::Cell& cell, std::vector<Ref>& refs, std::vector<ESM::RefId>& refIDs,
        std::set<ESM::RefId>& keyIDs, ESM::ReadersCache& readers)
    {
        // TODO: we have many similar copies of this code.
        for (size_t i = 0; i < cell.mContextList.size(); i++)
        {
            const std::size_t index = static_cast<std::size_t>(cell.mContextList[i].index);
            const ESM::ReadersCache::BusyItem reader = readers.get(index);
            cell.restore(*reader, i);
            ESM::CellRef ref;
            bool deleted = false;
            while (cell.getNextRef(*reader, ref, deleted))
            {
                if (deleted)
                    refs.emplace_back(ref.mRefNum, deletedRefID);
                else if (std::find(cell.mMovedRefs.begin(), cell.mMovedRefs.end(), ref.mRefNum)
                    == cell.mMovedRefs.end())
                {
                    if (!ref.mKey.empty())
                        keyIDs.insert(std::move(ref.mKey));
                    refs.emplace_back(ref.mRefNum, refIDs.size());
                    refIDs.push_back(std::move(ref.mRefID));
                }
            }
        }
        for (const auto& [value, deleted] : cell.mLeasedRefs)
        {
            if (deleted)
                refs.emplace_back(value.mRefNum, deletedRefID);
            else
            {
                if (!value.mKey.empty())
                    keyIDs.insert(std::move(value.mKey));
                refs.emplace_back(value.mRefNum, refIDs.size());
                refIDs.push_back(value.mRefID);
            }
        }
    }

    const ESM::RefId& getDefaultClass(const MWWorld::Store<ESM::Class>& classes)
    {
        auto it = classes.begin();
        if (it != classes.end())
            return it->mId;
        throw std::runtime_error("List of NPC classes is empty!");
    }

    const ESM::RefId& getDefaultRace(const MWWorld::Store<ESM::Race>& races)
    {
        auto it = races.begin();
        if (it != races.end())
            return it->mId;
        throw std::runtime_error("List of NPC races is empty!");
    }

    std::vector<ESM::NPC> getNPCsToReplace(const MWWorld::Store<ESM::Faction>& factions,
        const MWWorld::Store<ESM::Class>& classes, const MWWorld::Store<ESM::Race>& races,
        const MWWorld::Store<ESM::Script>& scripts, const std::unordered_map<ESM::RefId, ESM::NPC>& npcs)
    {
        // Cache first class from store - we will use it if current class is not found
        const ESM::RefId& defaultCls = getDefaultClass(classes);
        // Same for races
        const ESM::RefId& defaultRace = getDefaultRace(races);

        // Validate NPCs for non-existing class and faction.
        // We will replace invalid entries by fixed ones
        std::vector<ESM::NPC> npcsToReplace;

        for (const auto& npcIter : npcs)
        {
            ESM::NPC npc = npcIter.second;
            bool changed = false;

            const ESM::RefId& npcFaction = npc.mFaction;
            if (!npcFaction.empty())
            {
                const ESM::Faction* fact = factions.search(npcFaction);
                if (!fact)
                {
                    Log(Debug::Verbose) << "NPC " << npc.mId << " (" << npc.mName << ") has nonexistent faction "
                                        << npc.mFaction << ", ignoring it.";
                    npc.mFaction = ESM::RefId();
                    npc.mNpdt.mRank = 0;
                    changed = true;
                }
            }

            const ESM::Class* cls = classes.search(npc.mClass);
            if (!cls)
            {
                Log(Debug::Verbose) << "NPC " << npc.mId << " (" << npc.mName << ") has nonexistent class "
                                    << npc.mClass << ", using " << defaultCls << " class as replacement.";
                npc.mClass = defaultCls;
                changed = true;
            }

            const ESM::Race* race = races.search(npc.mRace);
            if (!race)
            {
                Log(Debug::Verbose) << "NPC " << npc.mId << " (" << npc.mName << ") has nonexistent race " << npc.mRace
                                    << ", using " << defaultRace << " race as replacement.";
                npc.mRace = defaultRace;
                changed = true;
            }

            if (!npc.mScript.empty() && !scripts.search(npc.mScript))
            {
                Log(Debug::Verbose) << "NPC " << npc.mId << " (" << npc.mName << ") has nonexistent script "
                                    << npc.mScript << ", ignoring it.";
                npc.mScript = ESM::RefId();
                changed = true;
            }

            if (changed)
                npcsToReplace.push_back(std::move(npc));
        }

        return npcsToReplace;
    }

    template <class RecordType>
    std::vector<RecordType> getSpellsToReplace(
        const MWWorld::Store<RecordType>& spells, const MWWorld::Store<ESM::MagicEffect>& magicEffects)
    {
        std::vector<RecordType> spellsToReplace;

        for (RecordType spell : spells)
        {
            if (spell.mEffects.mList.empty())
                continue;

            bool changed = false;
            auto iter = spell.mEffects.mList.begin();
            while (iter != spell.mEffects.mList.end())
            {
                const ESM::MagicEffect* mgef = magicEffects.search(iter->mData.mEffectID);
                if (!mgef)
                {
                    Log(Debug::Verbose) << RecordType::getRecordType() << " " << spell.mId
                                        << ": dropping invalid effect (" << iter->mData.mEffectID << ")";
                    iter = spell.mEffects.mList.erase(iter);
                    changed = true;
                    continue;
                }

                if (!(mgef->mData.mFlags & ESM::MagicEffect::TargetAttribute) && !iter->mData.mAttribute.empty())
                {
                    iter->mData.mAttribute = ESM::RefId();
                    Log(Debug::Verbose) << RecordType::getRecordType() << " " << spell.mId
                                        << ": dropping unexpected attribute argument of " << iter->mData.mEffectID
                                        << " effect";
                    changed = true;
                }

                if (!(mgef->mData.mFlags & ESM::MagicEffect::TargetSkill) && !iter->mData.mSkill.empty())
                {
                    iter->mData.mSkill = ESM::RefId();
                    Log(Debug::Verbose) << RecordType::getRecordType() << " " << spell.mId
                                        << ": dropping unexpected skill argument of " << iter->mData.mEffectID
                                        << " effect";
                    changed = true;
                }

                ++iter;
            }

            if (changed)
                spellsToReplace.emplace_back(spell);
        }

        return spellsToReplace;
    }

    // Custom enchanted items can reference scripts that no longer exist, this doesn't necessarily mean the base item no
    // longer exists however. So instead of removing the item altogether, we're only removing the script.
    template <class MapT>
    void removeMissingScripts(const MWWorld::Store<ESM::Script>& scripts, MapT& items)
    {
        for (auto& [id, item] : items)
        {
            if (!item.mScript.empty() && !scripts.search(item.mScript))
            {
                Log(Debug::Verbose) << MapT::mapped_type::getRecordType() << ' ' << id << " (" << item.mName
                                    << ") has nonexistent script " << item.mScript << ", ignoring it.";
                item.mScript = ESM::RefId();
            }
        }
    }
}

namespace MWWorld
{
    using IDMap = std::unordered_map<ESM::RefId, int>;

    struct ESMStoreImp
    {
        ESMStore::StoreTuple mStores;

        std::map<ESM::RecNameInts, DynamicStore*> mRecNameToStore;

        // Lookup of all IDs. Makes looking up references faster. Just
        // maps the id name to the record type.
        IDMap mIds;
        IDMap mStaticIds;
        std::uint64_t mDynamicPublicationGeneration = 0;
        std::vector<std::uint32_t> mEsm4ContentIndices;
        std::vector<OblivionNativeIdleLoadEvent> mNativeIdleLoadEvents;
        std::map<std::pair<ESM::FormKey, std::string>, ESM4::Script> mOverriddenScripts;

        template <typename T>
        static void assignStoreToIndex(ESMStore& stores, Store<T>& store)
        {
            const std::size_t storeIndex = ESMStore::getTypeIndex<T>();
            if (stores.mStores.size() <= storeIndex)
                stores.mStores.resize(storeIndex + 1);

            assert(&store == &std::get<Store<T>>(stores.mStoreImp->mStores));

            stores.mStores[storeIndex] = &store;
            if constexpr (std::is_convertible_v<Store<T>*, DynamicStore*>)
            {
                stores.mDynamicStores.push_back(&store);
                constexpr ESM::RecNameInts recName = T::sRecordId;
                if constexpr (recName != ESM::REC_INTERNAL_PLAYER)
                {
                    stores.mStoreImp->mRecNameToStore[recName] = &store;
                }
            }
        }

        template <typename T>
        static bool typedReadRecordESM4(ESM4::Reader& reader, Store<T>& store, ESMStore& stores)
        {
            auto recordType = static_cast<ESM4::RecordTypes>(reader.hdr().record.typeId);

            ESM::RecNameInts esm4RecName = static_cast<ESM::RecNameInts>(ESM::esm4Recname(recordType));
            if constexpr (HasRecordId<T>)
            {
                if constexpr (ESM::isESM4Rec(T::sRecordId))
                {
                    if (T::sRecordId == esm4RecName)
                    {
                        if constexpr (std::is_same_v<T, ESM4::CombatStyle> || std::is_same_v<T, ESM4::Faction>
                            || std::is_same_v<T, ESM4::Skill> || std::is_same_v<T, ESM4::Spell> || std::is_same_v<T, ESM4::LevelledSpell>
                            || std::is_same_v<T, ESM4::Enchantment>
                            || std::is_same_v<T, ESM4::EffectSetting> || std::is_same_v<T, ESM4::EffectShader>)
                        {
                            if (reader.hasFormVersion() || (reader.esmVersionF() != 0.8f && reader.esmVersionF() != 1.f))
                                return false; // Later-game layouts are not TES4 combat/crime data.
                        }
                        reader.getRecordData();
                        T value{};
                        // TES4 deletion overrides commonly carry no
                        // subrecords at all. They still need to pass through
                        // the stable-key index so the winning record removes
                        // the master entry, but decoding an empty PACK/PGRD
                        // (or another typed record) would incorrectly report
                        // a missing mandatory payload.
                        const bool deleted = (reader.hdr().record.flags & ESM4::Rec_Deleted) != 0;
                        // Keep the historical strict decode for deleted
                        // records that contain a payload (their embedded
                        // references still contribute to the load-order
                        // index).  The common zero-payload tombstone has no
                        // typed data to decode and must be handled from its
                        // header alone.
                        const bool emptyDeleted = deleted && reader.hdr().record.dataSize == 0;
                        if (!emptyDeleted)
                            value.load(reader);
                        bool enableParentInverted = false;
                        if constexpr (requires { value.mEsp.flags; })
                            enableParentInverted = (value.mEsp.flags & ESM4::EnableParent::Flag_Inversed) != 0;

                        ESM::FormRecordMetadata metadata
                            = reader.takeFormRecordMetadata(enableParentInverted);
                        const ESM::FormKey sourceCandidate = ESM::FormKey::content(
                            Files::pathToUnicodeString(reader.getFileName().filename()),
                            reader.hdr().record.getFormId().mIndex);
                        metadata.mKey = stores.mFormKeyIndex.resolveRecordHeader(
                            metadata.mKey, sourceCandidate, metadata.mRecordType);
                        const ESM::FormKey key = metadata.mKey;
                        if constexpr (requires { value.mFormKey = key; })
                            value.mFormKey = key;
                        if constexpr (requires { value.mOwningCell = ESM::FormKey{}; })
                            value.mOwningCell = metadata.mParent.value_or(ESM::FormKey{});
                        if constexpr (requires { value.mParentKey = ESM::FormKey{}; })
                            value.mParentKey = metadata.mParent.value_or(ESM::FormKey{});
                        if (key == sourceCandidate)
                        {
                            if constexpr (requires { value.mId = ESM::FormId{}; })
                                value.mId = ESM::FormId{ key.localId(),
                                    static_cast<std::int32_t>(reader.getModIndex()) };
                        }
                        if constexpr (std::is_same_v<T, ESM4::EffectSetting>)
                        {
                            if (!deleted)
                                value.preparePassiveValueModifierDefinition(store.searchStatic(key));
                        }
                        if constexpr (std::is_same_v<T, ESM4::DialogInfo>)
                        {
                            if (!deleted && metadata.mParent)
                            {
                                stores.mOblivionDialogueTopics.insert(*metadata.mParent,
                                    value.mQuestKey, key, value.mPreviousInfoKey);
                            }
                        }
                        if constexpr (std::is_same_v<T, ESM4::Script>)
                        {
                            if (const auto* previous = stores.mFormKeyIndex.winner(key))
                                if (const auto* script = store.searchStatic(key))
                                    stores.mStoreImp->mOverriddenScripts.insert_or_assign(
                                        std::make_pair(key, previous->mWinningPlugin), *script);
                        }
                        stores.mFormKeyIndex.apply(std::move(metadata));
                        if constexpr (requires { std::string_view(value.mEditorId); })
                        {
                            if (!std::string_view(value.mEditorId).empty())
                                stores.mEsm4EditorIds.insert_or_assign(
                                    Misc::StringUtils::lowerCase(std::string_view(value.mEditorId)), key);
                        }
                        if (deleted)
                            store.eraseStatic(key);
                        else
                            store.insertStatic(value, key);
                        if constexpr (std::is_same_v<T, ESM4::IdleAnimation>)
                        {
                            // Capture only after the typed load succeeded.
                            // Later overrides replace value in the store;
                            // registration must still replay these old DATA
                            // and model inputs in their original order.
                            auto registration = ESM4::nativeIdleRegistrationEvent(value);
                            registration.mFlags = reader.hdr().record.flags;
                            stores.mStoreImp->mNativeIdleLoadEvents.push_back({
                                stores.mFormKeyIndex.history(key)->back(), std::move(registration),
                                !reader.hasFormVersion()
                                    && (reader.esmVersionF() == 0.8f || reader.esmVersionF() == 1.f)});
                        }
                        return true;
                    }
                }
            }
            return false;
        }

        static bool readRecord(ESM4::Reader& reader, ESMStore& store)
        {
            return std::apply(
                [&reader, &store](auto&... x) { return (typedReadRecordESM4(reader, x, store) || ...); },
                store.mStoreImp->mStores);
        }
    };

    int ESMStore::find(const ESM::RefId& id) const
    {
        IDMap::const_iterator it = mStoreImp->mIds.find(id);
        if (it == mStoreImp->mIds.end())
        {
            return 0;
        }
        return it->second;
    }

    bool ESMStore::hasEsm4ContentRecord(const ESM::RefId& id) const
    {
        const auto has = [&id](const auto& typed) {
            if constexpr (requires { typed.findFormKey(id); typed.search(id); })
            {
                const auto key = typed.findFormKey(id);
                return key && key->isContent() && typed.search(id) != nullptr;
            }
            else
                return false;
        };
        return std::apply([&has](const auto&... typed) { return (has(typed) || ...); }, mStoreImp->mStores);
    }

    int ESMStore::findStatic(const ESM::RefId& id) const
    {
        IDMap::const_iterator it = mStoreImp->mStaticIds.find(id);
        if (it == mStoreImp->mStaticIds.end())
        {
            return 0;
        }
        return it->second;
    }

    struct ESMStore::PreparedPlayerRecord::Impl
    {
        using NpcMap = std::unordered_map<ESM::RefId, ESM::NPC>;
        using ClassMap = std::unordered_map<ESM::RefId, ESM::Class>;
        ESMStore* mStore = nullptr;
        NpcMap::node_type mPlayer;
        ClassMap::node_type mClass;
        IDMap::node_type mClassType;
        ESM::NPC* mExistingPlayer = nullptr;
        const ESM::NPC* mCommittedPlayer = nullptr;
        const ESM::Class* mCustomClass = nullptr;
        std::uint64_t mDynamicCount = 0;
        ~Impl()
        {
            if (mStore)
                mStore->mPlayerRecordPrepared = false;
        }
    };

    ESMStore::PreparedPlayerRecord::PreparedPlayerRecord(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl))
    {
    }

    ESMStore::PreparedPlayerRecord::~PreparedPlayerRecord() = default;
    ESMStore::PreparedPlayerRecord::PreparedPlayerRecord(PreparedPlayerRecord&&) noexcept = default;
    ESMStore::PreparedPlayerRecord& ESMStore::PreparedPlayerRecord::operator=(PreparedPlayerRecord&&) noexcept = default;

    const ESM::NPC& ESMStore::PreparedPlayerRecord::player() const
    {
        if (!mImpl)
            throw std::logic_error("moved native Player record preparation");
        return mImpl->mCommittedPlayer ? *mImpl->mCommittedPlayer : mImpl->mPlayer.mapped();
    }

    const ESM::Class* ESMStore::PreparedPlayerRecord::customClass() const
    {
        return mImpl ? mImpl->mCustomClass : nullptr;
    }

    const ESM::NPC* ESMStore::PreparedPlayerRecord::commit() noexcept
    {
        if (!mImpl || !mImpl->mStore)
            return mImpl ? mImpl->mCommittedPlayer : nullptr;
        auto& store = *mImpl->mStore;
        assert(store.mPlayerRecordPrepared && store.mDynamicCount == mImpl->mDynamicCount);
        auto& npcs = store.getWritable<ESM::NPC>();
        if (mImpl->mCustomClass)
        {
            auto& classes = store.getWritable<ESM::Class>();
            assert(classes.mDynamic.bucket_count() * classes.mDynamic.max_load_factor() >= classes.mDynamic.size() + 1);
            assert(classes.mShared.capacity() > classes.mShared.size());
            const auto inserted = classes.mDynamic.insert(std::move(mImpl->mClass));
            assert(inserted.inserted);
            classes.mShared.push_back(&inserted.position->second);
            const auto indexed = store.mStoreImp->mIds.insert(std::move(mImpl->mClassType));
            assert(indexed.inserted);
            ++store.mDynamicCount;
        }
        if (mImpl->mExistingPlayer)
        {
#ifdef _MSC_VER
            // Keep the published NPC address stable without invoking MSVC's
            // potentially allocating map moves in the aggregate NPC swap.
            const auto fields = [](ESM::NPC& npc) {
                return std::tie(npc.mNpdtType, npc.mNpdt.mAttributes, npc.mNpdt.mSkills,
                    npc.mNpdt.mLevel, npc.mNpdt.mHealth, npc.mNpdt.mMana, npc.mNpdt.mFatigue,
                    npc.mNpdt.mDisposition, npc.mNpdt.mReputation, npc.mNpdt.mRank, npc.mNpdt.mGold,
                    npc.mBloodType, npc.mFlags, npc.mInventory, npc.mSpells, npc.mAiData,
                    npc.mTransport, npc.mAiPackage, npc.mRecordFlags, npc.mId, npc.mRace,
                    npc.mClass, npc.mFaction, npc.mScript, npc.mName, npc.mModel, npc.mHair, npc.mHead);
            };
            auto current = fields(*mImpl->mExistingPlayer);
            auto incoming = fields(mImpl->mPlayer.mapped());
            static_assert(std::is_nothrow_swappable_v<decltype(current)>);
            current.swap(incoming);
#else
            static_assert(std::is_nothrow_swappable_v<ESM::NPC>);
            std::swap(*mImpl->mExistingPlayer, mImpl->mPlayer.mapped());
#endif
            mImpl->mCommittedPlayer = mImpl->mExistingPlayer;
        }
        else
        {
            assert(npcs.mDynamic.bucket_count() * npcs.mDynamic.max_load_factor() >= npcs.mDynamic.size() + 1);
            assert(npcs.mShared.capacity() > npcs.mShared.size());
            const auto inserted = npcs.mDynamic.insert(std::move(mImpl->mPlayer));
            assert(inserted.inserted);
            npcs.mShared.push_back(&inserted.position->second);
            mImpl->mCommittedPlayer = &inserted.position->second;
        }
        store.mPlayerRecordPrepared = false;
        mImpl->mStore = nullptr;
        return mImpl->mCommittedPlayer;
    }

    ESMStore::PreparedPlayerRecord ESMStore::preparePlayerRecord(
        const ESM::NPC& player, const ESM::Class* customClass)
    {
        if (mPlayerRecordPrepared)
            throw std::logic_error("native Player record preparation is already active");
        auto& npcs = getWritable<ESM::NPC>();
        if (player.mId != "Player" || !npcs.search(player.mId) || find(player.mId) != ESM::REC_NPC_)
            throw std::invalid_argument("native Player record preparation requires the existing Player facade");
        auto impl = std::make_unique<PreparedPlayerRecord::Impl>();
        impl->mDynamicCount = mDynamicCount;
        auto candidate = player;
        if (customClass)
        {
            if (mDynamicCount == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("native Player custom class ID exhausted");
            auto custom = *customClass;
            custom.mId = ESM::RefId::generated(mDynamicCount);
            auto& classes = getWritable<ESM::Class>();
            if (classes.search(custom.mId) || mStoreImp->mIds.contains(custom.mId))
                throw std::invalid_argument("native Player custom class ID collision");
            PreparedPlayerRecord::Impl::ClassMap staged;
            staged.emplace(custom.mId, std::move(custom));
            impl->mClass = staged.extract(staged.begin());
            impl->mCustomClass = &impl->mClass.mapped();
            candidate.mClass = impl->mCustomClass->mId;
            IDMap stagedTypes;
            stagedTypes.emplace(candidate.mClass, ESM::REC_CLAS);
            impl->mClassType = stagedTypes.extract(stagedTypes.begin());
            classes.mDynamic.reserve(classes.mDynamic.size() + 1);
            classes.mShared.reserve(classes.mShared.size() + 1);
            mStoreImp->mIds.reserve(mStoreImp->mIds.size() + 1);
        }
        PreparedPlayerRecord::Impl::NpcMap staged;
        staged.emplace(candidate.mId, std::move(candidate));
        impl->mPlayer = staged.extract(staged.begin());
        const auto existing = npcs.mDynamic.find(player.mId);
        if (existing != npcs.mDynamic.end())
            impl->mExistingPlayer = &existing->second;
        else
        {
            npcs.mDynamic.reserve(npcs.mDynamic.size() + 1);
            npcs.mShared.reserve(npcs.mShared.size() + 1);
        }
        // Allocations and ID/type lookups are complete. A synchronous commit
        // uses reserved node insertions and no-throw swaps; no record identity
        // or ID-counter change is visible during preparation.
        impl->mStore = this;
        mPlayerRecordPrepared = true;
        return PreparedPlayerRecord(std::move(impl));
    }

    ESMStore::ESMStore()
    {
        mStoreImp = std::make_unique<ESMStoreImp>();
        std::apply([this](auto&... x) { (ESMStoreImp::assignStoreToIndex(*this, x), ...); }, mStoreImp->mStores);
        mDynamicCount = 0;
        getWritable<ESM::Pathgrid>().setCells(getWritable<ESM::Cell>());
    }

    struct ESMStore::RetainedRuntime::Impl
    {
        struct Binding
        {
            virtual ~Binding() = default;
            virtual bool isUnchanged() const noexcept = 0;
            virtual void swap() noexcept = 0;
            virtual void prepareExchange() {}
            virtual bool canExchange() const noexcept { return true; }
            virtual void exchange() noexcept { swap(); }
        };
        template <class StoreType> struct TypedBinding : Binding
        {
            StoreType* mTarget;
            decltype(StoreType::mDynamic) mDynamic;
            decltype(StoreType::mDynamicFormKeys) mKeys;
            decltype(StoreType::mDynamicIdsToFormKeys) mIdsToKeys;
            decltype(StoreType::mShared) mShared;
            std::size_t mStaticSize;
            std::size_t mDynamicSize;
            std::size_t mSharedSize;
            explicit TypedBinding(StoreType& target)
                : mTarget(&target), mStaticSize(target.mStatic.size())
                , mDynamicSize(target.mDynamic.size()), mSharedSize(target.mShared.size())
            {
                if (mSharedSize < mStaticSize)
                    throw std::logic_error("Invalid shared record ordering during retention");
                mShared.assign(target.mShared.begin(), target.mShared.begin() + mStaticSize);
            }
            bool isUnchanged() const noexcept override
            {
                return mTarget->mStatic.size() == mStaticSize && mTarget->mDynamic.size() == mDynamicSize
                    && mTarget->mShared.size() == mSharedSize;
            }
            void swap() noexcept override
            {
                mDynamic.swap(mTarget->mDynamic); mKeys.swap(mTarget->mDynamicFormKeys);
                mIdsToKeys.swap(mTarget->mDynamicIdsToFormKeys); mShared.swap(mTarget->mShared);
            }
        };
        struct NativeCellBinding final : TypedBinding<Store<ESM4::Cell>>
        {
            decltype(Store<ESM4::Cell>::mCellNameIndex) mNames;
            decltype(Store<ESM4::Cell>::mExteriors) mExteriors;
            explicit NativeCellBinding(Store<ESM4::Cell>& target) : TypedBinding(target)
            {
                for (auto* cell : mShared)
                {
                    if (cell->isExterior() && (cell->mFlags & ESM4::Rec_Persistent)) continue;
                    if (!cell->mEditorId.empty()) mNames.insert_or_assign(cell->mEditorId, cell);
                    if (cell->isExterior()) mExteriors.insert_or_assign(cell->getExteriorCellLocation(), cell);
                }
            }
            void swap() noexcept override
            {
                TypedBinding::swap(); mNames.swap(mTarget->mCellNameIndex); mExteriors.swap(mTarget->mExteriors);
            }
        };
        struct NativeLandBinding final : TypedBinding<Store<ESM4::Land>>
        {
            decltype(Store<ESM4::Land>::mLands) mLands;
            NativeLandBinding(Store<ESM4::Land>& target, const Store<ESM4::Cell>& cells) : TypedBinding(target)
            {
                // Rebuild the candidate baseline from immutable definitions.
                // An outgoing dynamic land may have hidden its static entry.
                for (const auto& [_, land] : target.mStatic)
                    if (const auto* cell = cells.searchStatic(ESM::RefId(land.mCell)))
                        mLands.insert_or_assign(cell->getExteriorCellLocation(), &land);
            }
            void swap() noexcept override { TypedBinding::swap(); mLands.swap(mTarget->mLands); }
        };
        struct CellBinding final : Binding
        {
            Store<ESM::Cell>* mTarget;
            decltype(Store<ESM::Cell>::mCells) mCells;
            decltype(Store<ESM::Cell>::mCells) mStaging;
            decltype(Store<ESM::Cell>::mDynamicInt) mInteriors;
            decltype(Store<ESM::Cell>::mDynamicExt) mExteriors;
            decltype(Store<ESM::Cell>::mSharedInt) mSharedInt;
            decltype(Store<ESM::Cell>::mSharedExt) mSharedExt;
            bool mDetached = false;
            std::size_t mCellCount;
            std::size_t mInteriorCount;
            std::size_t mExteriorCount;
            explicit CellBinding(Store<ESM::Cell>& target) : mTarget(&target)
                , mSharedInt(target.mSharedInt.begin(), target.mSharedInt.begin()+target.mInt.size())
                , mSharedExt(target.mSharedExt.begin(), target.mSharedExt.begin()+target.mExt.size())
                , mCellCount(target.mCells.size()), mInteriorCount(target.mDynamicInt.size())
                , mExteriorCount(target.mDynamicExt.size())
            {
                mCells.reserve(mInteriorCount + mExteriorCount);
                mStaging.reserve(mInteriorCount + mExteriorCount);
            }
            bool isUnchanged() const noexcept override
            {
                return mTarget->mCells.size() == mCellCount && mTarget->mDynamicInt.size() == mInteriorCount
                    && mTarget->mDynamicExt.size() == mExteriorCount;
            }
            void prepareExchange() override
            {
                mStaging.reserve(std::max(mCells.size(), mTarget->mDynamicInt.size() + mTarget->mDynamicExt.size()));
            }
            bool canExchange() const noexcept override
            {
                const auto dynamic = mTarget->mDynamicInt.size() + mTarget->mDynamicExt.size();
                const auto stagingCapacity = mStaging.bucket_count() == 1 ? 0 : mStaging.bucket_count();
                return mDetached && mStaging.empty() && stagingCapacity >= dynamic
                    && mTarget->mCells.bucket_count() >= mTarget->mCells.size() - dynamic + mCells.size();
            }
            void exchange() noexcept override
            {
                // Both runtime record sets remain alive; immutable static nodes stay in place.
                for (const auto& [_, cell] : mTarget->mDynamicInt)
                    mStaging.insert(mTarget->mCells.extract(cell->mId));
                for (const auto& [_, cell] : mTarget->mDynamicExt)
                    mStaging.insert(mTarget->mCells.extract(cell->mId));
                while (!mCells.empty())
                    mTarget->mCells.insert(mCells.extract(mCells.begin()));
                mCells.swap(mStaging);
                mInteriors.swap(mTarget->mDynamicInt);
                mExteriors.swap(mTarget->mDynamicExt);
                mSharedInt.swap(mTarget->mSharedInt);
                mSharedExt.swap(mTarget->mSharedExt);
            }
            void swap() noexcept override
            {
                if (!mDetached)
                {
                    for (const auto& [_, cell] : mTarget->mDynamicInt) mCells.insert(mTarget->mCells.extract(cell->mId));
                    for (const auto& [_, cell] : mTarget->mDynamicExt) mCells.insert(mTarget->mCells.extract(cell->mId));
                }
                else
                {
                    // Candidate records must be released before the original nodes return.
                    mTarget->clearDynamic();
                    while (!mCells.empty()) mTarget->mCells.insert(mCells.extract(mCells.begin()));
                }
                mInteriors.swap(mTarget->mDynamicInt); mExteriors.swap(mTarget->mDynamicExt);
                mSharedInt.swap(mTarget->mSharedInt); mSharedExt.swap(mTarget->mSharedExt);
                mDetached = !mDetached;
            }
        };
        ESMStore* mOwner;
        std::vector<std::unique_ptr<Binding>> mBindings;
        IDMap mIds;
        std::uint64_t mDynamicCount;
        std::uint64_t mClearGeneration;
        std::uint64_t mPublicationGeneration;
        bool mPlayerPrepared;
        SpellListCache mSpellLists;
        std::vector<std::shared_ptr<MWMechanics::SpellList>> mSpellPins;
        bool mDetached = false;
        bool mRetainedSelected = false;
        std::uint64_t mExpectedDynamicCount;
        bool mExpectedPlayerPrepared;
        explicit Impl(ESMStore& owner) : mOwner(&owner), mIds(owner.mStoreImp->mStaticIds)
            , mDynamicCount(0), mClearGeneration(owner.mDynamicClearGeneration)
            , mPublicationGeneration(owner.mStoreImp->mDynamicPublicationGeneration), mPlayerPrepared(false)
            , mExpectedDynamicCount(owner.mDynamicCount), mExpectedPlayerPrepared(owner.mPlayerRecordPrepared)
        {
            const auto bind = [&]<class S>(S& store) {
                if constexpr (std::is_same_v<S, Store<ESM::Cell>>) mBindings.push_back(std::make_unique<CellBinding>(store));
                else if constexpr (std::is_same_v<S, Store<ESM4::Cell>>) mBindings.push_back(std::make_unique<NativeCellBinding>(store));
                else if constexpr (std::is_same_v<S, Store<ESM4::Land>>) mBindings.push_back(std::make_unique<NativeLandBinding>(store, owner.get<ESM4::Cell>()));
                else if constexpr (requires { store.mDynamic; store.mShared; })
                    mBindings.push_back(std::make_unique<TypedBinding<S>>(store));
            };
            std::apply([&](auto&... stores) { (bind(stores), ...); }, owner.mStoreImp->mStores);
        }
        void swap() noexcept
        {
            for (auto& binding : mBindings) binding->swap();
            mIds.swap(mOwner->mStoreImp->mIds);
            std::swap(mDynamicCount,mOwner->mDynamicCount);
            std::swap(mPlayerPrepared,mOwner->mPlayerRecordPrepared);
            mSpellLists.swap(mOwner->mSpellListCache); mSpellPins.swap(mOwner->mPreparedSpellListPins);
        }
    };
    void ESMStore::requireMutableRuntime() const
    {
        if (mRetainedRuntime && !mRetainedRuntime->mDetached)
            throw std::logic_error("Outgoing record store is frozen during runtime preparation");
    }

    ESMStore::RetainedRuntime::RetainedRuntime(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl))
    {
    }

    ESMStore::RetainedRuntime::~RetainedRuntime() { restore(); }
    ESMStore::RetainedRuntime::RetainedRuntime(RetainedRuntime&&) noexcept = default;
    ESMStore::RetainedRuntime& ESMStore::RetainedRuntime::operator=(RetainedRuntime&& other) noexcept
    {
        if (this != &other)
        {
            restore();
            mImpl = std::move(other.mImpl);
        }
        return *this;
    }

    ESMStore::RetainedRuntime ESMStore::retainRuntime()
    {
        if (mRetainedRuntime)
            throw std::logic_error("Store runtime is already retained");
        auto impl = std::make_unique<RetainedRuntime::Impl>(*this);
        mRetainedRuntime = impl.get();
        return RetainedRuntime(std::move(impl));
    }

    bool ESMStore::RetainedRuntime::detach() noexcept
    {
        if (!mImpl || !mImpl->mOwner || mImpl->mDetached)
            return false;
        const auto& owner = *mImpl->mOwner;
        if (owner.mDynamicClearGeneration != mImpl->mClearGeneration
            || owner.mStoreImp->mDynamicPublicationGeneration != mImpl->mPublicationGeneration
            || owner.mDynamicCount != mImpl->mExpectedDynamicCount
            || owner.mPlayerRecordPrepared != mImpl->mExpectedPlayerPrepared
            || !std::ranges::all_of(mImpl->mBindings, [](const auto& binding) { return binding->isUnchanged(); }))
            return false;
        mImpl->swap();
        mImpl->mDetached = true;
        return true;
    }

    void ESMStore::RetainedRuntime::prepareExchange()
    {
        if (!mImpl || !mImpl->mOwner || !mImpl->mDetached)
            throw std::logic_error("Store runtime exchange requires detachment");
        for (auto& binding : mImpl->mBindings) binding->prepareExchange();
    }

    bool ESMStore::RetainedRuntime::canExchange() const noexcept
    {
        return mImpl && mImpl->mOwner && mImpl->mDetached
            && std::ranges::all_of(mImpl->mBindings, [](const auto& binding) { return binding->canExchange(); });
    }

    bool ESMStore::RetainedRuntime::exchange() noexcept
    {
        if (!canExchange()) return false;
        auto& owner = *mImpl->mOwner;
        for (auto& binding : mImpl->mBindings) binding->exchange();
        mImpl->mIds.swap(owner.mStoreImp->mIds);
        std::swap(mImpl->mDynamicCount, owner.mDynamicCount);
        std::swap(mImpl->mPlayerPrepared, owner.mPlayerRecordPrepared);
        mImpl->mSpellLists.swap(owner.mSpellListCache);
        mImpl->mSpellPins.swap(owner.mPreparedSpellListPins);
        std::swap(mImpl->mClearGeneration, owner.mDynamicClearGeneration);
        std::swap(mImpl->mPublicationGeneration, owner.mStoreImp->mDynamicPublicationGeneration);
        mImpl->mRetainedSelected = !mImpl->mRetainedSelected;
        return true;
    }

    bool ESMStore::RetainedRuntime::restore() noexcept
    {
        if (!mImpl || !mImpl->mOwner)
            return false;
        auto& owner = *mImpl->mOwner;
        if (mImpl->mRetainedSelected && !exchange()) std::terminate();
        if (mImpl->mDetached)
        {
            mImpl->swap();
            owner.mDynamicClearGeneration = mImpl->mClearGeneration;
            owner.mStoreImp->mDynamicPublicationGeneration = mImpl->mPublicationGeneration;
        }
        owner.mRetainedRuntime = nullptr;
        mImpl.reset();
        return true;
    }

    void ESMStore::RetainedRuntime::discard() noexcept
    {
        if (!mImpl || !mImpl->mOwner)
            return;
        if (!mImpl->mDetached)
        {
            restore();
            return;
        }
        if (mImpl->mRetainedSelected && !exchange()) std::terminate();
        mImpl->mOwner->mRetainedRuntime = nullptr;
        mImpl.reset();
    }

    ESMStore::~ESMStore()
    {
        if (mRetainedRuntime)
            mRetainedRuntime->mOwner = nullptr;
    }


    std::optional<ESM::FormKey> ESMStore::findEsm4FormKey(std::string_view editorId) const
    {
        const auto found = mEsm4EditorIds.find(Misc::StringUtils::lowerCase(editorId));
        if (found == mEsm4EditorIds.end())
            return std::nullopt;
        const ESM::FormRecordMetadata* winner = mFormKeyIndex.resolve(found->second);
        if (winner == nullptr || winner->mDeleted)
            return std::nullopt;
        return found->second;
    }

    void ESMStore::clearDynamic()
    {
        requireMutableRuntime();
        mPreparedSpellListPins.clear();
        for (const auto& store : mDynamicStores)
            store->clearDynamic();
        mStoreImp->mIds = mStoreImp->mStaticIds;

        movePlayerRecord();
        ++mDynamicClearGeneration;
    }

    static constexpr bool isCacheableRecord(int id)
    {
        switch (id)
        {
            case ESM::REC_ACTI:
            case ESM::REC_ALCH:
            case ESM::REC_APPA:
            case ESM::REC_ARMO:
            case ESM::REC_BOOK:
            case ESM::REC_CLOT:
            case ESM::REC_CONT:
            case ESM::REC_CREA:
            case ESM::REC_DOOR:
            case ESM::REC_INGR:
            case ESM::REC_LEVC:
            case ESM::REC_LEVI:
            case ESM::REC_LIGH:
            case ESM::REC_LOCK:
            case ESM::REC_MISC:
            case ESM::REC_NPC_:
            case ESM::REC_PROB:
            case ESM::REC_REPA:
            case ESM::REC_STAT:
            case ESM::REC_WEAP:
            case ESM::REC_BODY:
            case ESM::REC_ACTI4:
            case ESM::REC_ALCH4:
            case ESM::REC_AMMO4:
            case ESM::REC_APPA4:
            case ESM::REC_ARMO4:
            case ESM::REC_BOOK4:
            case ESM::REC_CONT4:
            case ESM::REC_CREA4:
            case ESM::REC_DOOR4:
            case ESM::REC_FLOR4:
            case ESM::REC_FURN4:
            case ESM::REC_IMOD4:
            case ESM::REC_INGR4:
            case ESM::REC_KEYM4:
            case ESM::REC_LIGH4:
            case ESM::REC_LVLI4:
            case ESM::REC_LVLC4:
            case ESM::REC_LVLN4:
            case ESM::REC_MISC4:
            case ESM::REC_MSTT4:
            case ESM::REC_NPC_4:
            case ESM::REC_SCOL4:
            case ESM::REC_SGST4:
            case ESM::REC_SLGM4:
            case ESM::REC_STAT4:
            case ESM::REC_TERM4:
            case ESM::REC_TREE4:
            case ESM::REC_WEAP4:
                return true;
                break;
        }
        return false;
    }

    struct ESMStore::PreparedDynamicRecords::Impl
    {
        struct Binding
        {
            virtual ~Binding() = default;
            virtual bool isCleared() const noexcept = 0;
            virtual void commit() noexcept = 0;
        };
        template <class T>
        struct TypedBinding final : Binding
        {
            TypedDynamicStore<T>* mTarget;
            TypedDynamicStore<T>* mIncoming;
            ESM::RefId mPlayerId;
            bool isCleared() const noexcept override
            {
                if constexpr (std::is_same_v<T, ESM::NPC>)
                    return mTarget->mDynamic.size() == 1
                        && mTarget->mDynamic.contains(mPlayerId);
                else
                    return mTarget->mDynamic.empty();
            }
            void commit() noexcept override
            {
                mTarget->mDynamic.swap(mIncoming->mDynamic);
                mTarget->mDynamicFormKeys.swap(mIncoming->mDynamicFormKeys);
                mTarget->mDynamicIdsToFormKeys.swap(mIncoming->mDynamicIdsToFormKeys);
                mTarget->mShared.swap(mIncoming->mShared);
            }
        };
        ESMStore* mTarget;
        std::weak_ptr<const char> mIdentity;
        std::uint64_t mClearGeneration;
        std::uint64_t mPublicationGeneration;
        std::unique_ptr<ESMStore> mIncoming;
        std::vector<std::unique_ptr<Binding>> mBindings;
        IDMap mIds;
        const ESM::NPC* mPlayer = nullptr;
    };

    ESMStore::PreparedDynamicRecords::PreparedDynamicRecords(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    ESMStore::PreparedDynamicRecords::~PreparedDynamicRecords() = default;
    ESMStore::PreparedDynamicRecords::PreparedDynamicRecords(PreparedDynamicRecords&&) noexcept = default;
    ESMStore::PreparedDynamicRecords& ESMStore::PreparedDynamicRecords::operator=(PreparedDynamicRecords&&) noexcept = default;

    const ESMStore& ESMStore::PreparedDynamicRecords::definitions() const
    {
        if (!mImpl || mImpl->mIdentity.expired())
            throw std::logic_error("Prepared shared definitions no longer exist");
        return *mImpl->mIncoming;
    }

    bool ESMStore::PreparedDynamicRecords::isValid() const noexcept
    {
        return mImpl && !mImpl->mIdentity.expired()
            && mImpl->mTarget->mDynamicClearGeneration == mImpl->mClearGeneration
            && mImpl->mTarget->mStoreImp->mDynamicPublicationGeneration == mImpl->mPublicationGeneration
            && !mImpl->mTarget->mPlayerRecordPrepared
            && std::ranges::all_of(mImpl->mBindings, [](const auto& binding) { return binding->isCleared(); });
    }

    const ESM::NPC* ESMStore::PreparedDynamicRecords::commit() noexcept
    {
        if (!isValid())
            return nullptr;
        auto& target = *mImpl->mTarget;
        for (auto& binding : mImpl->mBindings)
            binding->commit();
        target.mStoreImp->mIds.swap(mImpl->mIds);
        target.mDynamicCount = mImpl->mIncoming->mDynamicCount;
        ++target.mStoreImp->mDynamicPublicationGeneration;
        const auto* player = mImpl->mPlayer;
        mImpl.reset();
        return player;
    }

    bool ESMStore::isSavedDynamicRecordOverrideOnly(std::uint32_t type)
    {
        switch (type)
        {
            case ESM::REC_NPC_: case ESM::REC_CREA: case ESM::REC_CONT: case ESM::REC_MISC:
            case ESM::REC_ACTI: case ESM::REC_LEVI: case ESM::REC_LEVC: case ESM::REC_LIGH:
            case ESM::REC_STAT: case ESM::REC_DOOR: case ESM::REC_PROB: case ESM::REC_INGR:
                return true;
            default:
                return false;
        }
    }

    int ESMStore::findForRestore(const ESM::RefId& id, const ESMStore& incoming) const
    {
        int type = 0;
        const auto index = [&]<class T>(const Store<T>& typed) {
            if constexpr (requires { typed.mStatic; T::sRecordId; typed.searchStatic(id); })
                if constexpr (isCacheableRecord(T::sRecordId))
                {
                    const bool immutable = typed.searchStatic(id) != nullptr;
                    const bool saved = isSavedDynamicRecord(T::sRecordId)
                        && (!isSavedDynamicRecordOverrideOnly(T::sRecordId)
                            || id.is<ESM::GeneratedRefId>() || immutable)
                        && incoming.get<T>().search(id) != nullptr;
                    if (immutable || saved)
                        type = std::max(type, static_cast<int>(T::sRecordId));
                }
        };
        std::apply([&](const auto&... store) { (index(store), ...); }, mStoreImp->mStores);
        return type;
    }

    ESMStore::PreparedDynamicRecords ESMStore::prepareDynamicRecords(std::unique_ptr<ESMStore> incoming)
    {
        if (!incoming || mDynamicClearGeneration == std::numeric_limits<std::uint64_t>::max()
            || mStoreImp->mDynamicPublicationGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::invalid_argument("Invalid incoming shared definition store");
        auto plan = std::make_unique<PreparedDynamicRecords::Impl>();
        plan->mTarget = this;
        plan->mIdentity = mDynamicRestoreIdentity;
        plan->mClearGeneration = mDynamicClearGeneration + 1;
        plan->mPublicationGeneration = mStoreImp->mDynamicPublicationGeneration;
        plan->mIncoming = std::move(incoming);
        // Include immutable facades installed after initial content setup,
        // and reproduce rebuildIdsIndex's signature precedence without ever
        // including outgoing dynamic records.
        const auto indexStatic = [&]<class T>(const Store<T>& typed) {
            if constexpr (requires { typed.mStatic; T::sRecordId; })
            {
                if constexpr (isCacheableRecord(T::sRecordId))
                    for (const auto& [id, record] : typed.mStatic)
                    {
                        auto [entry, inserted] = plan->mIds.emplace(id, T::sRecordId);
                        if (!inserted && static_cast<ESM::RecNameInts>(entry->second) < T::sRecordId)
                            entry->second = T::sRecordId;
                    }
            }
        };
        std::apply([&](const auto&... store) { (indexStatic(store), ...); }, mStoreImp->mStores);
        auto& source = *plan->mIncoming;
        auto& npcs = source.getWritable<ESM::NPC>();
        const auto playerId = ESM::RefId::stringRefId("Player");
        if (!npcs.search(playerId))
        {
            const auto* player = get<ESM::NPC>().searchStatic(playerId);
            if (!player)
                throw std::runtime_error("Shared definition restoration requires a static Player");
            npcs.insert(*player);
        }
        std::set<ESM::RefId> generatedIds;
        const auto prepare = [&]<class T>() {
            const bool overridesOnly = isSavedDynamicRecordOverrideOnly(T::sRecordId);
            auto& target = getWritable<T>();
            auto& saved = source.getWritable<T>();
            if (!saved.mStatic.empty())
                throw std::invalid_argument("Incoming shared definition store contains static records");
            // Preserve static order, followed by accepted incoming order, just
            // like ordinary clearDynamic()/readRecord(). Outgoing dynamic
            // records never supply missing incoming definitions.
            std::vector<T*> shared(target.mShared.begin(), target.mShared.begin() + target.mStatic.size());
            std::vector<ESM::RefId> ignored;
            for (T* record : saved.mShared)
            {
                const auto& id = record->mId;
                if (overridesOnly && !id.template is<ESM::GeneratedRefId>() && !target.mStatic.contains(id))
                {
                    ignored.push_back(id);
                    continue;
                }
                if (const auto* generated = id.template getIf<ESM::GeneratedRefId>())
                {
                    if (generated->getValue() >= source.mDynamicCount)
                        throw std::invalid_argument("Shared definition counter would reuse a saved generated identity");
                    if (!generatedIds.insert(id).second)
                        throw std::invalid_argument("Duplicate generated identity across shared definition types");
                }
                shared.push_back(record);
                if (isCacheableRecord(T::sRecordId))
                {
                    auto [entry, inserted] = plan->mIds.emplace(id, T::sRecordId);
                    // rebuildIdsIndex enumerates record families in signature
                    // order. Preserve winning native types for projected IDs.
                    if (!inserted && static_cast<ESM::RecNameInts>(entry->second) < T::sRecordId)
                        entry->second = T::sRecordId;
                }
            }
            for (const auto& id : ignored)
                saved.mDynamic.erase(id);
            saved.mShared.swap(shared);
            auto binding = std::make_unique<PreparedDynamicRecords::Impl::TypedBinding<T>>();
            binding->mTarget = &target;
            binding->mIncoming = &saved;
            if constexpr (std::is_same_v<T, ESM::NPC>)
                binding->mPlayerId = playerId;
            plan->mBindings.push_back(std::move(binding));
        };
        prepare.template operator()<ESM::Potion>();
        prepare.template operator()<ESM::Armor>();
        prepare.template operator()<ESM::Book>();
        prepare.template operator()<ESM::Class>();
        prepare.template operator()<ESM::Clothing>();
        prepare.template operator()<ESM::Enchantment>();
        prepare.template operator()<ESM::Spell>();
        prepare.template operator()<ESM::Weapon>();
        prepare.template operator()<ESM::NPC>();
        prepare.template operator()<ESM::Creature>();
        prepare.template operator()<ESM::Container>();
        prepare.template operator()<ESM::Miscellaneous>();
        prepare.template operator()<ESM::Activator>();
        prepare.template operator()<ESM::ItemLevList>();
        prepare.template operator()<ESM::CreatureLevList>();
        prepare.template operator()<ESM::Light>();
        prepare.template operator()<ESM::Static>();
        prepare.template operator()<ESM::Door>();
        prepare.template operator()<ESM::Probe>();
        prepare.template operator()<ESM::Ingredient>();
        // Inventory preparation dispatches generated IDs through this owned
        // view, including callers that supplied records without an ID index.
        source.rebuildIdsIndex();
        plan->mPlayer = source.get<ESM::NPC>().find(playerId);
        return PreparedDynamicRecords(std::move(plan));
    }

    ESM::NPC ESMStore::prepareRestoredPlayerMetadata(const ESM4::RuntimeState& state,
        const ESMStore& incoming, const std::vector<std::string>& contentFiles) const
    {
        const auto* source = searchForRestore<ESM::NPC>(ESM::RefId::stringRefId("Player"), incoming);
        if (!source)
            throw std::runtime_error("TES4 runtime-state player class cannot be resolved");
        auto player = *source;
        if (state.mVersion < 3)
            return player;
        const ESM::FormKeyResolver resolver(contentFiles);
        const auto race = resolver.toFormId(state.mPlayer.mRace);
        const auto characterClass = resolver.toFormId(state.mPlayer.mClass);
        if (!characterClass && !state.mPlayer.mClass.isDynamic())
            throw std::runtime_error("TES4 runtime-state player class cannot be resolved");
        const auto classId = characterClass ? ESM::RefId(*characterClass) : source->mClass;
        if (!race || !get<ESM::Race>().searchStatic(ESM::RefId(*race))
            || !searchForRestore<ESM::Class>(classId, incoming))
            throw std::runtime_error("TES4 runtime-state player race/class cannot be resolved");
        player.mName = state.mPlayer.mName;
        player.mRace = ESM::RefId(*race);
        player.mClass = classId;
        player.setIsMale(!state.mPlayer.mFemale);
        return player;
    }

    bool ESMStore::isSavedDynamicRecord(std::uint32_t type)
    {
        switch (type)
        {
            case ESM::REC_ALCH: case ESM::REC_ARMO: case ESM::REC_BOOK: case ESM::REC_CLAS:
            case ESM::REC_CLOT: case ESM::REC_ENCH: case ESM::REC_SPEL: case ESM::REC_WEAP:
            case ESM::REC_NPC_: case ESM::REC_CREA: case ESM::REC_CONT: case ESM::REC_MISC:
            case ESM::REC_ACTI: case ESM::REC_LEVI: case ESM::REC_LEVC: case ESM::REC_LIGH:
            case ESM::REC_STAT: case ESM::REC_DOOR: case ESM::REC_PROB: case ESM::REC_INGR:
            case ESM::REC_DYNA:
                return true;
            default:
                return false;
        }
    }

    void ESMStore::load(ESM::ESMReader& esm, Loading::Listener* listener, ESM::Dialogue*& dialogue)
    {
        if (listener != nullptr)
            listener->setProgressRange(::EsmLoader::fileProgress);

        // Loop through all records
        while (esm.hasMoreRecs())
        {
            ESM::NAME n = esm.getRecName();
            esm.getRecHeader();
            if (esm.getRecordFlags() & ESM::FLAG_Ignored)
            {
                esm.skipRecord();
                continue;
            }

            // Look up the record type.
            ESM::RecNameInts recName = static_cast<ESM::RecNameInts>(n.toInt());
            const auto& it = mStoreImp->mRecNameToStore.find(recName);

            if (it == mStoreImp->mRecNameToStore.end())
            {
                if (recName == ESM::REC_INFO)
                {
                    if (dialogue)
                    {
                        dialogue->readInfo(esm);
                    }
                    else
                    {
                        Log(Debug::Error) << "Error: info record without dialog";
                        esm.skipRecord();
                    }
                }
                else if (n.toInt() == ESM::REC_MGEF)
                {
                    getWritable<ESM::MagicEffect>().load(esm);
                }
                else if (n.toInt() == ESM::REC_SKIL)
                {
                    getWritable<ESM::Skill>().load(esm);
                }
                else if (n.toInt() == ESM::REC_FILT || n.toInt() == ESM::REC_DBGP)
                {
                    // ignore project file only records
                    esm.skipRecord();
                }
                else if (n.toInt() == ESM::REC_LUAL)
                {
                    ESM::LuaScriptsCfg cfg;
                    cfg.load(esm);
                    cfg.adjustRefNums(esm);
                    mLuaContent.push_back(std::move(cfg));
                }
                else
                {
                    throw std::runtime_error("Unknown record: " + n.toString());
                }
            }
            else
            {
                RecordId id = it->second->load(esm);
                if (id.mIsDeleted)
                {
                    it->second->eraseStatic(id.mId);
                    continue;
                }

                if (n.toInt() == ESM::REC_DIAL)
                {
                    dialogue = const_cast<ESM::Dialogue*>(getWritable<ESM::Dialogue>().find(id.mId));
                }
                else
                {
                    dialogue = nullptr;
                }
            }
            if (listener != nullptr)
                listener->setProgress(::EsmLoader::fileProgress * esm.getFileOffset() / esm.getFileSize());
        }
    }

    void ESMStore::loadESM4(ESM4::Reader& reader, Loading::Listener* listener)
    {
        auto& indices = mStoreImp->mEsm4ContentIndices;
        const auto index = reader.getModIndex();
        if (std::find(indices.begin(), indices.end(), index) == indices.end())
            indices.push_back(index);
        if (listener != nullptr)
            listener->setProgressRange(::EsmLoader::fileProgress);
        auto visitorRec = [this, listener](ESM4::Reader& r) {
            bool result = ESMStoreImp::readRecord(r, *this);
            if (listener != nullptr)
                listener->setProgress(::EsmLoader::fileProgress * r.getFileOffset() / r.getFileSize());
            return result;
        };
        ESM4::ReaderUtils::readAll(reader, visitorRec, [](ESM4::Reader&) {});
    }

    const ESM4::Script* ESMStore::findOverriddenOblivionScript(
        const ESM::FormKey& key, const std::string& plugin) const
    {
        const auto found = mStoreImp->mOverriddenScripts.find({ key, plugin });
        return found == mStoreImp->mOverriddenScripts.end() ? nullptr : &found->second;
    }

    const std::vector<OblivionNativeIdleLoadEvent>& ESMStore::getOblivionNativeIdleLoadEvents() const
    {
        return mStoreImp->mNativeIdleLoadEvents;
    }

    std::optional<ESM::FormId> ESMStore::resolveEsm4RuntimeFormId(std::uint32_t value) const
    {
        if (value == 0)
            return std::nullopt;
        auto id = ESM::FormId::fromUint32(value);
        const auto& indices = mStoreImp->mEsm4ContentIndices;
        if (indices.empty())
            return id;
        if (static_cast<std::size_t>(id.mContentFile) >= indices.size())
            return std::nullopt;
        const auto resolved = indices[id.mContentFile];
        if (resolved > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
            throw std::invalid_argument("native runtime FormID content index exceeds the resolved domain");
        id.mContentFile = static_cast<std::int32_t>(resolved);
        return id;
    }

    void ESMStore::setIdType(const ESM::RefId& id, ESM::RecNameInts type)
    {
        mStoreImp->mIds[id] = type;
    }

    ESM::LuaScriptsCfg ESMStore::getLuaScriptsCfg() const
    {
        ESM::LuaScriptsCfg cfg;
        for (const LuaContent& c : mLuaContent)
        {
            if (std::holds_alternative<std::filesystem::path>(c))
            {
                // *.omwscripts are intentionally reloaded every time when `getLuaScriptsCfg` is called.
                // It is important for the `reloadlua` console command.
                try
                {
                    auto file = std::ifstream(std::get<std::filesystem::path>(c));
                    std::string fileContent(std::istreambuf_iterator<char>(file), {});
                    LuaUtil::parseOMWScripts(cfg, fileContent);
                }
                catch (std::exception& e)
                {
                    Log(Debug::Error) << e.what();
                }
            }
            else
            {
                const ESM::LuaScriptsCfg& addition = std::get<ESM::LuaScriptsCfg>(c);
                cfg.mScripts.insert(cfg.mScripts.end(), addition.mScripts.begin(), addition.mScripts.end());
            }
        }
        return cfg;
    }

    void ESMStore::setUp()
    {
        if (mIsSetUpDone)
            throw std::logic_error("ESMStore::setUp() is called twice");
        mIsSetUpDone = true;

        for (const auto& [_, store] : mStoreImp->mRecNameToStore)
            store->setUp();

        getWritable<ESM::Skill>().setUp(get<ESM::GameSetting>());
        getWritable<ESM::Attribute>().setUp(get<ESM::GameSetting>());
        getWritable<ESM4::Land>().updateLandPositions(get<ESM4::Cell>());
        getWritable<ESM4::Reference>().preprocessReferences(get<ESM4::Cell>());
        getWritable<ESM4::ActorCharacter>().preprocessReferences(get<ESM4::Cell>());
        getWritable<ESM4::ActorCreature>().preprocessReferences(get<ESM4::Cell>());

        // Build the native pathgrid view only after the complete load order is
        // indexed.  The generic loader has already copied the first stable
        // group parent into mOwningCell, so no file-order or numeric FormID
        // inference is needed here.
        std::vector<ESM4::PathgridRegistration> pathgrids;
        pathgrids.reserve(get<ESM4::Pathgrid>().getSize());
        for (const ESM4::Pathgrid& pathgrid : get<ESM4::Pathgrid>())
        {
            if (pathgrid.mOwningCell.isNull())
            {
                Log(Debug::Error) << "TES4 PGRD " << pathgrid.mFormKey
                                  << " has no stable owning CELL parent";
                continue;
            }

            const ESM4::Cell* cell = get<ESM4::Cell>().search(pathgrid.mOwningCell);
            if (cell == nullptr)
            {
                Log(Debug::Error) << "TES4 PGRD " << pathgrid.mFormKey << " references missing CELL "
                                  << pathgrid.mOwningCell;
                continue;
            }

            ESM4::PathgridTransform transform;
            // Oblivion stores interior PGRP/PGRI coordinates relative to the
            // cell, but exterior pathgrids in the released data are already
            // in Tamriel world coordinates.  Applying the exterior cell
            // origin a second time would move every native node by one cell.
            transform.mCoordinatesAreLocal = !cell->isExterior();

            pathgrids.push_back({ pathgrid, pathgrid.mOwningCell, transform });
        }
        mOblivionPathgrids = ESM4::PathgridService(pathgrids);
        // PGRI destinations are resolved only after every winning graph is
        // present.  A missing/ambiguous endpoint remains typed as such and is
        // never converted into a wall-crossing fallback.
        mOblivionPathgrids.resolveForeignLinks(128.0f);
        // FormKey metadata retains on-disk TES4 signatures, not the internal
        // ESM::esm4Recname IDs used to dispatch typed stores/classes.
        mOblivionPathgrids.classifyObjectLinks([this](const ESM::FormKey& object) {
            const auto classifyBase = [this](const ESM::FormKey& base) {
                if (base.isNull())
                    return ESM4::PathgridObjectKind::Missing;
                const ESM::FormRecordMetadata* winner = mFormKeyIndex.winner(base);
                if (winner == nullptr)
                    return ESM4::PathgridObjectKind::Missing;
                if (winner->mDeleted)
                    return ESM4::PathgridObjectKind::Deleted;
                if (winner->mRecordType == ESM4::REC_DOOR)
                    return ESM4::PathgridObjectKind::Door;
                if (winner->mRecordType == ESM4::REC_FURN)
                    return ESM4::PathgridObjectKind::Furniture;
                return ESM4::PathgridObjectKind::Other;
            };

            const ESM::FormRecordMetadata* winner = mFormKeyIndex.winner(object);
            if (winner == nullptr)
                return ESM4::PathgridObjectKind::Missing;
            if (winner->mDeleted)
                return ESM4::PathgridObjectKind::Deleted;
            // Accept the direct-base representation used by some TES4
            // writers, while treating the native PGRL representation as a
            // placed reference whose NAME selects the base object.
            if (winner->mRecordType == ESM4::REC_DOOR)
                return ESM4::PathgridObjectKind::Door;
            if (winner->mRecordType == ESM4::REC_FURN)
                return ESM4::PathgridObjectKind::Furniture;
            if (winner->mRecordType == ESM4::REC_REFR)
            {
                const ESM4::Reference* reference = get<ESM4::Reference>().search(object);
                return reference == nullptr ? ESM4::PathgridObjectKind::Missing
                                             : classifyBase(reference->mBaseKey);
            }
            if (winner->mRecordType == ESM4::REC_ACHR)
            {
                const ESM4::ActorCharacter* reference = get<ESM4::ActorCharacter>().search(object);
                return reference == nullptr ? ESM4::PathgridObjectKind::Missing
                                             : classifyBase(reference->mBaseKey);
            }
            if (winner->mRecordType == ESM4::REC_ACRE)
            {
                const ESM4::ActorCreature* reference = get<ESM4::ActorCreature>().search(object);
                return reference == nullptr ? ESM4::PathgridObjectKind::Missing
                                             : classifyBase(reference->mBaseKey);
            }
            return ESM4::PathgridObjectKind::Other;
        });

        rebuildIdsIndex();
        mStoreImp->mStaticIds = mStoreImp->mIds;
    }

    void ESMStore::rebuildIdsIndex()
    {
        mStoreImp->mIds.clear();
        for (const auto& [recordType, store] : mStoreImp->mRecNameToStore)
        {
            if (isCacheableRecord(recordType))
            {
                std::vector<ESM::RefId> identifiers;
                store->listIdentifier(identifiers);
                for (auto& record : identifiers)
                    mStoreImp->mIds[record] = recordType;
            }
        }
    }

    void ESMStore::validateRecords(ESM::ReadersCache& readers)
    {
        validate();
        countAllCellRefsAndMarkKeys(readers);
    }

    void ESMStore::countAllCellRefsAndMarkKeys(ESM::ReadersCache& readers)
    {
        // TODO: We currently need to read entire files here again.
        // We should consider consolidating or deferring this reading.
        if (!mRefCount.empty())
            return;
        std::vector<Ref> refs;
        std::set<ESM::RefId> keyIDs;
        std::vector<ESM::RefId> refIDs;
        const Store<ESM::Cell>& cells = get<ESM::Cell>();
        for (auto it = cells.intBegin(); it != cells.intEnd(); ++it)
            readRefs(*it, refs, refIDs, keyIDs, readers);
        for (auto it = cells.extBegin(); it != cells.extEnd(); ++it)
            readRefs(*it, refs, refIDs, keyIDs, readers);
        const auto lessByRefNum = [](const Ref& l, const Ref& r) { return l.mRefNum < r.mRefNum; };
        std::stable_sort(refs.begin(), refs.end(), lessByRefNum);
        const auto equalByRefNum = [](const Ref& l, const Ref& r) { return l.mRefNum == r.mRefNum; };
        const auto incrementRefCount = [&](const Ref& value) {
            if (value.mRefID != deletedRefID)
            {
                ESM::RefId& refId = refIDs[value.mRefID];
                ++mRefCount[std::move(refId)];
            }
        };
        Misc::forEachUnique(refs.rbegin(), refs.rend(), equalByRefNum, incrementRefCount);
        auto& store = getWritable<ESM::Miscellaneous>().mStatic;
        for (const auto& id : keyIDs)
        {
            auto it = store.find(id);
            if (it != store.end())
                it->second.mData.mFlags |= ESM::Miscellaneous::Key;
        }
    }

    int ESMStore::getRefCount(const ESM::RefId& id) const
    {
        auto it = mRefCount.find(id);
        if (it == mRefCount.end())
            return 0;
        return it->second;
    }

    void ESMStore::validate()
    {
        auto& npcs = getWritable<ESM::NPC>();
        std::vector<ESM::NPC> npcsToReplace = getNPCsToReplace(getWritable<ESM::Faction>(), getWritable<ESM::Class>(),
            getWritable<ESM::Race>(), getWritable<ESM::Script>(), npcs.mStatic);

        for (const ESM::NPC& npc : npcsToReplace)
        {
            npcs.eraseStatic(npc.mId);
            npcs.insertStatic(npc);
        }

        removeMissingScripts(getWritable<ESM::Script>(), getWritable<ESM::Creature>().mStatic);

        // Validate spell effects and enchantments for invalid arguments
        auto& spells = getWritable<ESM::Spell>();
        auto& enchantments = getWritable<ESM::Enchantment>();
        auto& magicEffects = getWritable<ESM::MagicEffect>();

        std::vector<ESM::Spell> spellsToReplace = getSpellsToReplace(spells, magicEffects);
        for (const ESM::Spell& spell : spellsToReplace)
        {
            spells.eraseStatic(spell.mId);
            spells.insertStatic(spell);
        }

        std::vector<ESM::Enchantment> enchantmentsToReplace = getSpellsToReplace(enchantments, magicEffects);
        for (const ESM::Enchantment& enchantment : enchantmentsToReplace)
        {
            enchantments.eraseStatic(enchantment.mId);
            enchantments.insertStatic(enchantment);
        }
    }

    void ESMStore::movePlayerRecord()
    {
        auto& npcs = getWritable<ESM::NPC>();
        auto player = npcs.find(ESM::RefId::stringRefId("Player"));
        npcs.insert(*player);
    }

    void ESMStore::validateDynamic()
    {
        auto& npcs = getWritable<ESM::NPC>();
        auto& scripts = getWritable<ESM::Script>();

        std::vector<ESM::NPC> npcsToReplace = getNPCsToReplace(getWritable<ESM::Faction>(), getWritable<ESM::Class>(),
            getWritable<ESM::Race>(), getWritable<ESM::Script>(), npcs.mDynamic);

        for (const ESM::NPC& npc : npcsToReplace)
            npcs.insert(npc);

        removeMissingScripts(scripts, getWritable<ESM::Armor>().mDynamic);
        removeMissingScripts(scripts, getWritable<ESM::Book>().mDynamic);
        removeMissingScripts(scripts, getWritable<ESM::Clothing>().mDynamic);
        removeMissingScripts(scripts, getWritable<ESM::Creature>().mDynamic);
        removeMissingScripts(scripts, getWritable<ESM::Weapon>().mDynamic);

        removeMissingObjects(getWritable<ESM::CreatureLevList>());
        removeMissingObjects(getWritable<ESM::ItemLevList>());
    }

    // Leveled lists can be modified by scripts. This removes items that no longer exist (presumably because the
    // plugin was removed) from modified lists
    template <class T>
    void ESMStore::removeMissingObjects(Store<T>& store)
    {
        for (auto& entry : store.mDynamic)
        {
            auto first = std::remove_if(entry.second.mList.begin(), entry.second.mList.end(), [&](const auto& item) {
                if (!find(item.mId))
                {
                    Log(Debug::Verbose) << "Leveled list " << entry.first << " has nonexistent object " << item.mId
                                        << ", ignoring it.";
                    return true;
                }
                return false;
            });
            entry.second.mList.erase(first, entry.second.mList.end());
        }
    }

    size_t ESMStore::countSavedGameRecords() const
    {
        return 1 // DYNA (dynamic name counter)
            + get<ESM::Potion>().getDynamicSize() + get<ESM::Armor>().getDynamicSize()
            + get<ESM::Book>().getDynamicSize() + get<ESM::Class>().getDynamicSize()
            + get<ESM::Clothing>().getDynamicSize() + get<ESM::Enchantment>().getDynamicSize()
            + get<ESM::NPC>().getDynamicSize() + get<ESM::Spell>().getDynamicSize()
            + get<ESM::Activator>().getDynamicSize() + get<ESM::Miscellaneous>().getDynamicSize()
            + get<ESM::Weapon>().getDynamicSize() + get<ESM::CreatureLevList>().getDynamicSize()
            + get<ESM::ItemLevList>().getDynamicSize() + get<ESM::Creature>().getDynamicSize()
            + get<ESM::Container>().getDynamicSize() + get<ESM::Light>().getDynamicSize()
            + get<ESM::Static>().getDynamicSize() + get<ESM::Door>().getDynamicSize()
            + get<ESM::Probe>().getDynamicSize() + get<ESM::Ingredient>().getDynamicSize();
    }

    void ESMStore::write(ESM::ESMWriter& writer, Loading::Listener& progress) const
    {
        writer.startRecord(ESM::REC_DYNA);
        writer.startSubRecord("COUN");
        writer.writeT(mDynamicCount);
        writer.endRecord("COUN");
        writer.endRecord(ESM::REC_DYNA);

        get<ESM::Potion>().write(writer, progress);
        get<ESM::Armor>().write(writer, progress);
        get<ESM::Book>().write(writer, progress);
        get<ESM::Class>().write(writer, progress);
        get<ESM::Clothing>().write(writer, progress);
        get<ESM::Enchantment>().write(writer, progress);
        get<ESM::NPC>().write(writer, progress);
        get<ESM::Miscellaneous>().write(writer, progress);
        get<ESM::Activator>().write(writer, progress);
        get<ESM::Spell>().write(writer, progress);
        get<ESM::Weapon>().write(writer, progress);
        get<ESM::CreatureLevList>().write(writer, progress);
        get<ESM::ItemLevList>().write(writer, progress);
        get<ESM::Creature>().write(writer, progress);
        get<ESM::Container>().write(writer, progress);
        get<ESM::Light>().write(writer, progress);
        get<ESM::Static>().write(writer, progress);
        get<ESM::Door>().write(writer, progress);
        get<ESM::Probe>().write(writer, progress);
        get<ESM::Ingredient>().write(writer, progress);
    }

    bool ESMStore::readRecord(ESM::ESMReader& reader, uint32_t typeId, bool contentOverridesOnly)
    {
        requireMutableRuntime();
        ESM::RecNameInts type = static_cast<ESM::RecNameInts>(typeId);
        switch (type)
        {
            case ESM::REC_ALCH:
            case ESM::REC_ARMO:
            case ESM::REC_BOOK:
            case ESM::REC_CLAS:
            case ESM::REC_CLOT:
            case ESM::REC_ENCH:
            case ESM::REC_SPEL:
            case ESM::REC_WEAP:
                mStoreImp->mRecNameToStore[type]->read(reader);
                return true;
            case ESM::REC_NPC_:
            case ESM::REC_CREA:
            case ESM::REC_CONT:
            case ESM::REC_MISC:
            case ESM::REC_ACTI:
            case ESM::REC_LEVI:
            case ESM::REC_LEVC:
            case ESM::REC_LIGH:
            case ESM::REC_STAT:
            case ESM::REC_DOOR:
            case ESM::REC_PROB:
            case ESM::REC_INGR:
                mStoreImp->mRecNameToStore[type]->read(reader, contentOverridesOnly);
                return true;

            case ESM::REC_DYNA:
                reader.getSubNameIs("COUN");
                if (reader.getFormatVersion() <= ESM::MaxActiveSpellTypeVersion)
                {
                    uint32_t dynamicCount32 = 0;
                    reader.getHT(dynamicCount32);
                    mDynamicCount = dynamicCount32;
                }
                else
                {
                    reader.getHT(mDynamicCount);
                }
                return true;

            default:

                return false;
        }
    }

    void ESMStore::checkPlayer()
    {
        const ESM::NPC* player = get<ESM::NPC>().find(ESM::RefId::stringRefId("Player"));

        if (!get<ESM::Race>().find(player->mRace) || !get<ESM::Class>().find(player->mClass))
            throw std::runtime_error("Invalid player record (race or class unavailable");
    }

    ESMStore::PreparedSpellLists ESMStore::prepareSpellLists(const SpellListRequests& requests) const
    {
        PreparedSpellLists prepared;
        prepared.mIdentity = mDynamicRestoreIdentity;
        prepared.mExpectedClear = mDynamicClearGeneration + 1;
        prepared.mCache.reserve(requests.size());
        prepared.mPins.reserve(requests.size());
        for (const auto& [id, request] : requests)
        {
            const auto [type, count] = request;
            if (id.empty() || (type != ESM::REC_NPC_ && type != ESM::REC_CREA) || count == 0)
                throw std::invalid_argument("Invalid prepared shared spell-list request");
            auto list = std::make_shared<MWMechanics::SpellList>(id, type);
            list->reserveListeners(count);
            prepared.mCache.emplace(id, SpellListCacheEntry{list, true});
            prepared.mPins.push_back(std::move(list));
        }
        return prepared;
    }

    bool ESMStore::PreparedSpellLists::install(ESMStore& store)
    {
        if (mConsumed || mIdentity.lock() != store.mDynamicRestoreIdentity
            || mExpectedClear != store.mDynamicClearGeneration)
            return false;
        store.mSpellListCache.swap(mCache);
        store.mPreparedSpellListPins.swap(mPins);
        mConsumed = true;
        return true;
    }

    void ESMStore::finishSpellListRestore()
    {
        mPreparedSpellListPins.clear();
    }

    std::pair<std::shared_ptr<MWMechanics::SpellList>, bool> ESMStore::getSpellList(const ESM::RefId& id) const
    {
        auto result = mSpellListCache.find(id);
        std::shared_ptr<MWMechanics::SpellList> ptr;
        if (result != mSpellListCache.end())
            ptr = result->second.mList.lock();
        if (!ptr)
        {
            int type = find(id);
            ptr = std::make_shared<MWMechanics::SpellList>(id, type);
            if (result != mSpellListCache.end())
                result->second = SpellListCacheEntry{ptr, false};
            else
                mSpellListCache.emplace(id, SpellListCacheEntry{ptr, false});
            return {ptr, false};
        }
        const bool first = result->second.mFirstBindingPending;
        result->second.mFirstBindingPending = false;
        return {ptr, !first};
    }

    template <>
    const ESM::Cell* ESMStore::insert<ESM::Cell>(const ESM::Cell& cell)
    {
        return getWritable<ESM::Cell>().insert(cell);
    }

    template <>
    const ESM::NPC* ESMStore::insert<ESM::NPC>(const ESM::NPC& npc)
    {

        auto& npcs = getWritable<ESM::NPC>();
        if (npc.mId == "Player")
        {
            return npcs.insert(npc);
        }
        const ESM::RefId id = ESM::RefId::generated(mDynamicCount++);
        if (npcs.search(id) != nullptr)
            throw std::runtime_error("Try to override existing record: " + id.toDebugString());
        ESM::NPC record = npc;

        record.mId = id;

        ESM::NPC* ptr = npcs.insert(record);
        mStoreImp->mIds[ptr->mId] = ESM::REC_NPC_;
        return ptr;
    }

} // end namespace
