#ifndef OPENMW_MWWORLD_ESMSTORE_H
#define OPENMW_MWWORLD_ESMSTORE_H

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <unordered_map>

#include <components/esm/luascripts.hpp>
#include <components/esm/refid.hpp>
#include <components/esm3/loadgmst.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/dialoguetopics.hpp>
#include <components/esm4/loadidle.hpp>
#include <components/esm4/loadclmt.hpp>
#include <components/esm4/loadeyes.hpp>
#include <components/esm4/loadgras.hpp>
#include <components/esm4/loadpack.hpp>
#include <components/esm4/loadcsty.hpp>
#include <components/esm4/loadefsh.hpp>
#include <components/esm4/loadskil.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadpgrd.hpp>
#include <components/esm4/pathgriddata.hpp>
#include <components/esm4/loadmusc.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm4/loadregn.hpp>
#include <components/esm4/loadroad.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/loadwatr.hpp>
#include <components/esm4/loadwthr.hpp>
#include <components/misc/tuplemeta.hpp>

#include "store.hpp"

namespace Loading
{
    class Listener;
}

namespace MWMechanics
{
    class SpellList;
}

namespace ESM
{
    class ReadersCache;
    class Script;
    struct Activator;
    struct Apparatus;
    struct Armor;
    struct Attribute;
    struct BirthSign;
    struct BodyPart;
    struct Book;
    struct Cell;
    struct Class;
    struct Clothing;
    struct Climate;
    struct Container;
    struct Creature;
    struct CreatureLevList;
    struct Dialogue;
    struct Door;
    struct Enchantment;
    struct Faction;
    struct GameSetting;
    struct Global;
    struct Ingredient;
    struct ItemLevList;
    struct Land;
    struct LandTexture;
    struct Light;
    struct Lockpick;
    struct MagicEffect;
    struct Miscellaneous;
    struct NPC;
    struct Pathgrid;
    struct Potion;
    struct Probe;
    struct Race;
    struct Region;
    struct Repair;
    struct Skill;
    struct Sound;
    struct SoundGenerator;
    struct Spell;
    struct StartScript;
    struct Static;
    struct Weapon;
}

namespace ESM4
{
    struct RuntimeState;
    class Reader;
    struct Activator;
    struct ActorCharacter;
    struct ActorCreature;
    struct Ammunition;
    struct Apparatus;
    struct Armor;
    struct ArmorAddon;
    struct Book;
    struct BirthSign;
    struct Cell;
    struct Class;
    struct Clothing;
    struct Container;
    struct Creature;
    struct Dialogue;
    struct Door;
    struct Eyes;
    struct Flora;
    struct Furniture;
    struct GameSetting;
    struct GlobalVariable;
    struct Grass;
    struct Hair;
    struct HeadPart;
    struct Ingredient;
    struct ItemMod;
    struct Key;
    struct Land;
    struct LandTexture;
    struct LevelledCreature;
    struct LevelledItem;
    struct LevelledNpc;
    struct Light;
    struct MiscItem;
    struct Music;
    struct MovableStatic;
    struct Npc;
    struct AIPackage;
    struct Pathgrid;
    struct Outfit;
    struct Potion;
    struct Race;
    struct Region;
    struct Road;
    struct SigilStone;
    struct SoulGem;
    struct Reference;
    struct Sound;
    struct SoundReference;
    struct Static;
    struct StaticCollection;
    struct Terminal;
    struct TextureSet;
    struct Tree;
    struct Weapon;
    struct Water;
    struct Weather;
    struct World;
}

namespace MWWorld
{
    struct ESMStoreImp;
    struct VisualAbilityRules;
    struct OblivionNativeIdleLoadEvent;

    class ESMStore
    {
        friend struct ESMStoreImp; // This allows StoreImp to extend esmstore without beeing included everywhere
    public:
        // Retain dynamic record nodes and their lookup/cache state. Immutable
        // content and pathgrid overlays remain owned by the store/world layer.
        // Stop users of candidate bases before rollback; stop outgoing users
        // before discard releases their records.
        class RetainedRuntime
        {
            friend class ESMStore;
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit RetainedRuntime(std::unique_ptr<Impl> impl);
        public:
            ~RetainedRuntime();
            RetainedRuntime(RetainedRuntime&&) noexcept;
            RetainedRuntime& operator=(RetainedRuntime&&) noexcept;
            RetainedRuntime(const RetainedRuntime&) = delete;
            bool detach() noexcept;
            // Reserve transfer buckets after incoming records are installed.
            void prepareExchange();
            bool canExchange() const noexcept;
            bool exchange() noexcept;
            bool restore() noexcept;
            void discard() noexcept;
        };
        RetainedRuntime retainRuntime();

        using StoreTuple = std::tuple<Store<ESM::Activator>, Store<ESM::Potion>, Store<ESM::Apparatus>,
            Store<ESM::Armor>, Store<ESM::BodyPart>, Store<ESM::Book>, Store<ESM::BirthSign>, Store<ESM::Class>,
            Store<ESM::Clothing>, Store<ESM::Container>, Store<ESM::Creature>, Store<ESM::Dialogue>, Store<ESM::Door>,
            Store<ESM::Enchantment>, Store<ESM::Faction>, Store<ESM::Global>, Store<ESM::Ingredient>,
            Store<ESM::CreatureLevList>, Store<ESM::ItemLevList>, Store<ESM::Light>, Store<ESM::Lockpick>,
            Store<ESM::Miscellaneous>, Store<ESM::NPC>, Store<ESM::Probe>, Store<ESM::Race>, Store<ESM::Region>,
            Store<ESM::Repair>, Store<ESM::SoundGenerator>, Store<ESM::Sound>, Store<ESM::Spell>,
            Store<ESM::StartScript>, Store<ESM::Static>, Store<ESM::Weapon>, Store<ESM::GameSetting>,
            Store<ESM::Script>,

            // Lists that need special rules
            Store<ESM::Cell>, Store<ESM::Land>, Store<ESM::LandTexture>, Store<ESM::Pathgrid>,

            Store<ESM::MagicEffect>, Store<ESM::Skill>,

            // Special entry which is hardcoded and not loaded from an ESM
            Store<ESM::Attribute>,

            Store<ESM4::Activator>, Store<ESM4::ActorCharacter>, Store<ESM4::ActorCreature>, Store<ESM4::Ammunition>,
            Store<ESM4::Apparatus>,
            Store<ESM4::Armor>, Store<ESM4::ArmorAddon>, Store<ESM4::Book>, Store<ESM4::BirthSign>, Store<ESM4::Cell>, Store<ESM4::Clothing>,
            Store<ESM4::Class>, Store<ESM4::Climate>, Store<ESM4::Container>, Store<ESM4::Creature>, Store<ESM4::Dialogue>,
            Store<ESM4::Door>, Store<ESM4::Eyes>, Store<ESM4::Faction>,
            Store<ESM4::Furniture>, Store<ESM4::Flora>, Store<ESM4::GameSetting>, Store<ESM4::GlobalVariable>,
            Store<ESM4::Grass>,
            Store<ESM4::Hair>, Store<ESM4::HeadPart>, Store<ESM4::Ingredient>, Store<ESM4::ItemMod>,
            Store<ESM4::Key>, Store<ESM4::Land>, Store<ESM4::LandTexture>, Store<ESM4::LevelledCreature>,
            Store<ESM4::LevelledItem>,
            Store<ESM4::LevelledNpc>, Store<ESM4::Light>, Store<ESM4::MiscItem>, Store<ESM4::MovableStatic>,
            Store<ESM4::Music>, Store<ESM4::Npc>, Store<ESM4::Outfit>, Store<ESM4::Potion>, Store<ESM4::Race>,
            Store<ESM4::Region>, Store<ESM4::Road>, Store<ESM4::SigilStone>, Store<ESM4::SoulGem>,
            Store<ESM4::Reference>,
            Store<ESM4::CombatStyle>, Store<ESM4::EffectShader>, Store<ESM4::Skill>, Store<ESM4::Spell>, Store<ESM4::LevelledSpell>, Store<ESM4::Enchantment>, Store<ESM4::EffectSetting>, Store<ESM4::AIPackage>, Store<ESM4::Pathgrid>, Store<ESM4::IdleAnimation>,
            Store<ESM4::Script>, Store<ESM4::Quest>, Store<ESM4::DialogInfo>, Store<ESM4::Sound>,
            Store<ESM4::SoundReference>, Store<ESM4::Static>, Store<ESM4::StaticCollection>,
            Store<ESM4::Terminal>, Store<ESM4::TextureSet>, Store<ESM4::Tree>, Store<ESM4::Water>,
            Store<ESM4::Weapon>, Store<ESM4::Weather>, Store<ESM4::World>>;

    private:
        template <typename T>
        static constexpr std::size_t getTypeIndex()
        {
            static_assert(Misc::TupleHasType<Store<T>, StoreTuple>::value);
            return Misc::TupleTypeIndex<Store<T>, StoreTuple>::value;
        }

        std::unique_ptr<ESMStoreImp> mStoreImp;
        const VisualAbilityRules* mVisualAbilityRules = nullptr;

        // Native TES4 pathgrids are immutable definitions plus mutable node
        // overlays.  Keeping the adapter here gives mechanics and scripts one
        // profile-neutral service without inserting compatibility records into
        // the TES3 pathgrid store.
        ESM4::PathgridService mOblivionPathgrids;

        std::unordered_map<ESM::RefId, int> mRefCount;

        std::vector<StoreBase*> mStores;
        std::vector<DynamicStore*> mDynamicStores;

        ESM::FormKeyIndex mFormKeyIndex;
        ESM4::DialogueTopicIndex mOblivionDialogueTopics;
        std::map<std::string, ESM::FormKey, std::less<>> mEsm4EditorIds;

        uint64_t mDynamicCount;
        bool mPlayerRecordPrepared = false;
        const std::shared_ptr<const char> mDynamicRestoreIdentity = std::make_shared<const char>();
        std::uint64_t mDynamicClearGeneration = 0;

        struct SpellListCacheEntry
        {
            std::weak_ptr<MWMechanics::SpellList> mList;
            bool mFirstBindingPending = false;
        };
        using SpellListCache = std::unordered_map<ESM::RefId, SpellListCacheEntry>;
        mutable SpellListCache mSpellListCache;
        std::vector<std::shared_ptr<MWMechanics::SpellList>> mPreparedSpellListPins;
        RetainedRuntime::Impl* mRetainedRuntime = nullptr;

        void requireMutableRuntime() const;

        /// Validate entries in store after setup
        void validate();

        void countAllCellRefsAndMarkKeys(ESM::ReadersCache& readers);

        template <class T>
        void removeMissingObjects(Store<T>& store);

        void setIdType(const ESM::RefId& id, ESM::RecNameInts type);

        using LuaContent = std::variant<ESM::LuaScriptsCfg, // data from an omwaddon
            std::filesystem::path>; // path to an omwscripts file
        std::vector<LuaContent> mLuaContent;

        bool mIsSetUpDone = false;

    public:
        void addOMWScripts(std::filesystem::path filePath) { mLuaContent.push_back(std::move(filePath)); }
        ESM::LuaScriptsCfg getLuaScriptsCfg() const;

        /// \todo replace with SharedIterator<StoreBase>
        typedef std::vector<DynamicStore*>::const_iterator iterator;

        iterator begin() const { return mDynamicStores.begin(); }

        iterator end() const { return mDynamicStores.end(); }

        /// Look up the given ID in 'all'. Returns 0 if not found.
        int find(const ESM::RefId& id) const;

        int findStatic(const ESM::RefId& id) const;

        // The type index that prepared definition publication would install:
        // immutable content (including late facades) plus accepted incoming
        // records, never outgoing dynamic definitions.
        int findForRestore(const ESM::RefId& id, const ESMStore& incoming) const;
        static bool isSavedDynamicRecordOverrideOnly(std::uint32_t type);

        template <class T>
        const T* searchForRestore(const ESM::RefId& id, const ESMStore& incoming) const
        {
            const auto* immutable = get<T>().searchStatic(id);
            if (isSavedDynamicRecord(T::sRecordId)
                && (!isSavedDynamicRecordOverrideOnly(T::sRecordId)
                    || id.is<ESM::GeneratedRefId>() || immutable))
                if (const auto* saved = incoming.get<T>().search(id))
                    return saved;
            return immutable;
        }

        // Winning typed native content records, including record types omitted
        // from the placeable-object ID cache. No load, insertion or mutation.
        bool hasEsm4ContentRecord(const ESM::RefId& id) const;

        ESMStore();
        ~ESMStore();

        void setVisualAbilityRules(const VisualAbilityRules* rules) { mVisualAbilityRules = rules; }
        const VisualAbilityRules* visualAbilityRules() const { return mVisualAbilityRules; }

        void clearDynamic();
        void rebuildIdsIndex();
        class PreparedDynamicRecords
        {
            friend class ESMStore;
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit PreparedDynamicRecords(std::unique_ptr<Impl> impl);

        public:
            ~PreparedDynamicRecords();
            PreparedDynamicRecords(PreparedDynamicRecords&&) noexcept;
            PreparedDynamicRecords& operator=(PreparedDynamicRecords&&) noexcept;
            bool isValid() const noexcept;
            // Borrowed until commit/destruction; incoming record addresses survive commit.
            const ESMStore& definitions() const;
            const ESM::NPC* commit() noexcept;
        };
        // Own decoded incoming shared definitions. Commit once after exactly
        // the next clearDynamic(); static definitions and incoming addresses
        // remain stable. No registry callbacks or record parsing at commit.
        PreparedDynamicRecords prepareDynamicRecords(std::unique_ptr<ESMStore> incoming);
        ESM::NPC prepareRestoredPlayerMetadata(const ESM4::RuntimeState& state,
            const ESMStore& incoming, const std::vector<std::string>& contentFiles) const;
        static bool isSavedDynamicRecord(std::uint32_t type);

        ESM::RefId generateId() { requireMutableRuntime(); return ESM::RefId::generated(mDynamicCount++); }

        class PreparedPlayerRecord
        {
            friend class ESMStore;
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit PreparedPlayerRecord(std::unique_ptr<Impl> impl);

        public:
            ~PreparedPlayerRecord();
            PreparedPlayerRecord(PreparedPlayerRecord&&) noexcept;
            PreparedPlayerRecord& operator=(PreparedPlayerRecord&&) noexcept;
            const ESM::NPC& player() const;
            const ESM::Class* customClass() const;
            const ESM::NPC* commit() noexcept;
        };

        // Stage the Player facade and an optional new shared custom class.
        // Dropping the handle publishes nothing and consumes no generated ID.
        // The store must outlive it; NPC/class/ID stores and the ID generator
        // must not change between preparation and synchronous commit.
        PreparedPlayerRecord preparePlayerRecord(const ESM::NPC& player, const ESM::Class* customClass = nullptr);

        void movePlayerRecord();

        /// Validate entries in store after loading a save
        void validateDynamic();

        void load(ESM::ESMReader& esm, Loading::Listener* listener, ESM::Dialogue*& dialogue);
        void loadESM4(ESM4::Reader& esm, Loading::Listener* listener);

        const ESM::FormKeyIndex& getFormKeyIndex() const { return mFormKeyIndex; }
        const ESM4::Script* findOverriddenOblivionScript(
            const ESM::FormKey& key, const std::string& plugin) const;
        const std::vector<OblivionNativeIdleLoadEvent>& getOblivionNativeIdleLoadEvents() const;
        const ESM4::DialogueTopicIndex& getOblivionDialogueTopics() const { return mOblivionDialogueTopics; }
        std::optional<ESM::FormKey> findEsm4FormKey(std::string_view editorId) const;
        // Native integer FormIDs count TES4 plugins, excluding Lua/TES3 files.
        // Return the corresponding resolved fork ID, or no ID for null/missing
        // slots. Content-free constructed stores already use resolved IDs.
        std::optional<ESM::FormId> resolveEsm4RuntimeFormId(std::uint32_t value) const;

        ESM4::PathgridService& getOblivionPathgridService() { return mOblivionPathgrids; }
        const ESM4::PathgridService& getOblivionPathgridService() const { return mOblivionPathgrids; }

        template <class T>
        const T* search(const ESM::FormKey& key) const
        {
            return get<T>().search(key);
        }

        template <class T>
        const Store<T>& get() const
        {
            return static_cast<const Store<T>&>(*mStores[getTypeIndex<T>()]);
        }

        template <class T>
        Store<T>& getWritable()
        {
            return static_cast<Store<T>&>(*mStores[getTypeIndex<T>()]);
        }

        /// Insert a custom record (i.e. with a generated ID that will not clash will pre-existing records)
        /// \return pointer to created record
        template <class T>
        const T* insert(const T& x)
        {
            const ESM::RefId id = generateId();

            Store<T>& store = getWritable<T>();
            if (store.search(id) != nullptr)
                throw std::runtime_error("Try to override existing record: " + id.toDebugString());
            T record = x;

            record.mId = id;

            T* ptr = store.insert(record);
            if constexpr (std::is_convertible_v<Store<T>*, DynamicStore*>)
            {
                setIdType(ptr->mId, T::sRecordId);
            }
            return ptr;
        }

        /// Insert a record with set ID, and allow it to override a pre-existing static record.
        template <class T>
        const T* overrideRecord(const T& x)
        {
            Store<T>& store = getWritable<T>();

            T* ptr = store.insert(x);
            if constexpr (std::is_convertible_v<Store<T>*, DynamicStore*>)
            {
                setIdType(ptr->mId, T::sRecordId);
            }
            return ptr;
        }

        template <class T>
        const T* insertStatic(const T& x)
        {
            Store<T>& store = getWritable<T>();
            if (store.search(x.mId) != nullptr)
                throw std::runtime_error("Try to override existing record " + x.mId.toDebugString());

            T* ptr = store.insertStatic(x);
            if constexpr (std::is_convertible_v<Store<T>*, DynamicStore*>)
            {
                setIdType(ptr->mId, T::sRecordId);
            }
            return ptr;
        }

        // This method must be called once, after loading all master/plugin files. This can only be done
        //  from the outside, so it must be public.
        void setUp();
        void validateRecords(ESM::ReadersCache& readers);

        size_t countSavedGameRecords() const;

        void write(ESM::ESMWriter& writer, Loading::Listener& progress) const;

        bool readRecord(ESM::ESMReader& reader, uint32_t typeId, bool contentOverridesOnly = true);
        ///< \return Known type?

        // To be called when we are done with dynamic record loading
        void checkPlayer();

        /// @return The number of instances defined in the base files. Excludes changes from the save file.
        int getRefCount(const ESM::RefId& id) const;

        /// Actors with the same ID share spells, abilities, etc.
        /// @return The shared spell list to use for this actor and whether or not it has already been initialized.
        std::pair<std::shared_ptr<MWMechanics::SpellList>, bool> getSpellList(const ESM::RefId& id) const;

        using SpellListRequests = std::map<ESM::RefId, std::pair<int, std::size_t>>;
        class PreparedSpellLists
        {
            friend class ESMStore;
            std::weak_ptr<const char> mIdentity;
            std::uint64_t mExpectedClear = 0;
            SpellListCache mCache;
            std::vector<std::shared_ptr<MWMechanics::SpellList>> mPins;
            bool mConsumed = false;
            PreparedSpellLists() = default;

        public:
            PreparedSpellLists(const PreparedSpellLists&) = delete;
            PreparedSpellLists& operator=(const PreparedSpellLists&) = delete;
            PreparedSpellLists(PreparedSpellLists&&) = default;
            PreparedSpellLists& operator=(PreparedSpellLists&&) = default;
            bool install(ESMStore& store);
        };
        PreparedSpellLists prepareSpellLists(const SpellListRequests& requests) const;
        void finishSpellListRestore();
    };
    template <>
    const ESM::Cell* ESMStore::insert<ESM::Cell>(const ESM::Cell& cell);

    template <>
    const ESM::NPC* ESMStore::insert<ESM::NPC>(const ESM::NPC& npc);

    template <class T>
    concept HasRecordId = requires
    {
        T::sRecordId;
    };
}

#endif
