#include "getupslots.hpp"
#include <games/oblivion/state/saveversion.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>

#include <components/esm4/ability.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/nativeidle.hpp>
#include <games/oblivion/rules/nativesequencedeactivation.hpp>
#include "crimecontractsio.hpp"
#include <components/esm4/runtimelimits.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <tuple>

#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm/defs.hpp>
#include <components/esm4/loadfact.hpp>

namespace ESM4
{
    namespace
    {
        constexpr std::string_view sMagic = "OMW4STATE";
        constexpr std::size_t sMaximumPayloadSize = 256 * 1024 * 1024;
        constexpr std::size_t sChunkSize = 60 * 1024;

        class BinaryWriter
        {
        public:
            void bytes(const void* value, std::size_t size)
            {
                const auto* begin = static_cast<const std::uint8_t*>(value);
                mData.insert(mData.end(), begin, begin + size);
            }

            template <class T>
            void integer(T value)
            {
                using U = std::make_unsigned_t<T>;
                U bits = static_cast<U>(value);
                for (std::size_t i = 0; i < sizeof(T); ++i)
                    mData.push_back(static_cast<std::uint8_t>(bits >> (i * 8)));
            }

            void floating(float value) { integer(std::bit_cast<std::uint32_t>(value)); }
            void floating(double value) { integer(std::bit_cast<std::uint64_t>(value)); }

            void string(std::string_view value)
            {
                if (value.size() > sMaximumStringSize)
                    throw std::runtime_error("TES4 runtime-state string exceeds the size limit");
                integer<std::uint32_t>(static_cast<std::uint32_t>(value.size()));
                bytes(value.data(), value.size());
            }

            std::vector<std::uint8_t> take() { return std::move(mData); }

        private:
            std::vector<std::uint8_t> mData;
        };

        class BinaryReader
        {
        public:
            explicit BinaryReader(const std::vector<std::uint8_t>& data)
                : mData(data)
            {
            }

            void bytes(void* value, std::size_t size)
            {
                require(size);
                std::copy_n(mData.data() + mOffset, size, static_cast<std::uint8_t*>(value));
                mOffset += size;
            }

            template <class T>
            T integer()
            {
                require(sizeof(T));
                using U = std::make_unsigned_t<T>;
                U result = 0;
                for (std::size_t i = 0; i < sizeof(T); ++i)
                    result |= static_cast<U>(mData[mOffset++]) << (i * 8);
                return static_cast<T>(result);
            }

            float float32() { return std::bit_cast<float>(integer<std::uint32_t>()); }
            double float64() { return std::bit_cast<double>(integer<std::uint64_t>()); }

            std::string string()
            {
                const std::uint32_t size = integer<std::uint32_t>();
                if (size > sMaximumStringSize)
                    throw std::runtime_error("TES4 runtime-state string exceeds the size limit");
                require(size);
                std::string result(reinterpret_cast<const char*>(mData.data() + mOffset), size);
                mOffset += size;
                return result;
            }

            std::uint32_t count()
            {
                const std::uint32_t result = integer<std::uint32_t>();
                if (result > sMaximumCollectionSize)
                    throw std::runtime_error("TES4 runtime-state collection exceeds the size limit");
                return result;
            }

            bool eof() const { return mOffset == mData.size(); }

        private:
            void require(std::size_t size) const
            {
                if (size > mData.size() - mOffset)
                    throw std::runtime_error("Truncated TES4 runtime-state payload");
            }

            const std::vector<std::uint8_t>& mData;
            std::size_t mOffset = 0;
        };

        void writeMeleePose(BinaryWriter&, const RuntimeMeleePoseSnapshot&);
        RuntimeMeleePoseSnapshot readMeleePose(BinaryReader&);

        void writeGetUpPlayback(BinaryWriter& writer, const RuntimeGetUpPlayback& graph, std::uint32_t version)
        {
            writer.integer(graph.mNextIdentity);
            for (auto id : {graph.mCachedSequence, graph.mResidentSequence, graph.mActionSequence}) writer.integer(id);
            for (const auto* slot : getUpSlots(graph.mRequests))
            {
                writer.integer<std::uint8_t>(slot->has_value());
                if (!*slot) continue;
                const auto& request = **slot;
                writer.integer(request.mIdentity); writer.integer(request.mResource); writer.integer(request.mSequence);
                writer.integer(request.mStatus); writer.integer<std::uint8_t>(request.mActorBound);
            }
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(graph.mResources.size()));
            for (const auto& [id, resource] : graph.mResources)
            {
                writer.integer(id);
                for (const auto& text : {resource.mBase.serialize(), resource.mIdle.serialize(),
                         resource.mActorModel, resource.mModel, resource.mAssetHash}) writer.string(text);
            }
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(graph.mSequences.size()));
            const auto optional = [&](std::optional<float> value) {
                writer.integer<std::uint8_t>(value.has_value()); if (value) writer.floating(*value);
            };
            for (const auto& [id, sequence] : graph.mSequences)
            {
                writer.integer(id); writer.integer(sequence.mResource);
                writer.integer<std::uint8_t>(sequence.mManaged);
                const auto& state = sequence.mState;
                writer.integer<std::uint8_t>(state.mStarted); writer.integer<std::uint8_t>(state.mInactive);
                const auto& timing = state.mTiming;
                writer.integer<std::uint8_t>(timing.mEasing);
                optional(timing.mOffset); optional(timing.mEaseStart); optional(timing.mLastInput);
                writer.floating(timing.mEaseEnd); writer.floating(timing.mWeightedTime); writer.floating(timing.mOutputTime);
                optional(sequence.mTransitionFrame);
                writer.integer<std::uint8_t>(sequence.mPoseSnapshot.has_value());
                if (sequence.mPoseSnapshot) writeMeleePose(writer, *sequence.mPoseSnapshot);
                writer.integer<std::uint8_t>(state.mRetirement.has_value());
                if (state.mRetirement) { writer.floating(state.mRetirement->mDuration); optional(state.mRetirement->mStartClock); }
            }
            if (version >= SaveVersion::GetUpSelections)
            {
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(graph.mRequestSelections.size()));
                for (const auto& [request, selection] : graph.mRequestSelections)
                {
                    writer.integer(request);
                    for (const auto& text : {selection.mBase.serialize(), selection.mIdle.serialize(),
                             selection.mActorModel, selection.mModel, selection.mAssetHash}) writer.string(text);
                }
            }
            if (version >= SaveVersion::PendingGetUpRequests)
            {
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(graph.mPendingRequests.size()));
                for (const auto& [request, pending] : graph.mPendingRequests)
                {
                    writer.integer(request);
                    for (const auto& text : {pending.mBase.serialize(), pending.mIdle.serialize(),
                             pending.mActorModel, pending.mModel}) writer.string(text);
                    writer.integer<std::uint8_t>(pending.mLoadPending);
                }
            }
            if (version >= SaveVersion::PhysicalHit)
            {
                writer.integer<std::uint8_t>(graph.mPhysicalHit.has_value());
                if (graph.mPhysicalHit)
                {
                    const auto& hit = *graph.mPhysicalHit;
                    writer.integer(hit.mCauseAction);
                    for (float value : hit.mSourcePosition) writer.floating(value);
                    writer.floating(hit.mForce); writer.floating(hit.mStartedHour);
                    writer.integer<std::uint8_t>(hit.mApplied);
                }
            }
        }

        RuntimeGetUpPlayback readGetUpPlayback(BinaryReader& reader, std::uint32_t version)
        {
            const auto boolean = [&] {
                const auto value = reader.integer<std::uint8_t>();
                if (value > 1) throw std::runtime_error("Invalid GetUp graph boolean");
                return value != 0;
            };
            const auto optional = [&]() -> std::optional<float> {
                if (!boolean()) return {};
                return reader.float32();
            };
            const auto key = [&] {
                const auto text = reader.string();
                try {
                    auto value = ESM::FormKey::deserialize(text);
                    if (value.serialize() != text) throw std::runtime_error("Noncanonical GetUp graph key");
                    return value;
                } catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
            };
            RuntimeGetUpPlayback graph;
            graph.mNextIdentity = reader.integer<std::uint64_t>();
            graph.mCachedSequence = reader.integer<std::uint64_t>();
            graph.mResidentSequence = reader.integer<std::uint64_t>();
            graph.mActionSequence = reader.integer<std::uint64_t>();
            for (auto* slot : getUpSlots(graph.mRequests))
            {
                if (!boolean()) continue;
                NativeIdleRequest request;
                request.mIdentity = reader.integer<std::uint64_t>(); request.mResource = reader.integer<std::uint64_t>();
                request.mSequence = reader.integer<std::uint64_t>(); request.mStatus = reader.integer<std::uint32_t>();
                request.mActorBound = boolean(); *slot = request;
            }
            auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto id = reader.integer<std::uint64_t>();
                RuntimeGetUpIdle resource;
                resource.mBase = key(); resource.mIdle = key(); resource.mActorModel = reader.string();
                resource.mModel = reader.string(); resource.mAssetHash = reader.string();
                if (!graph.mResources.emplace(id, std::move(resource)).second)
                    throw std::runtime_error("Duplicate GetUp graph resource");
            }
            count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto id = reader.integer<std::uint64_t>();
                RuntimeGetUpSequence sequence;
                sequence.mResource = reader.integer<std::uint64_t>(); sequence.mManaged = boolean();
                auto& state = sequence.mState;
                state.mStarted = boolean(); state.mInactive = boolean(); auto& timing = state.mTiming;
                timing.mEasing = boolean(); timing.mOffset = optional(); timing.mEaseStart = optional();
                timing.mLastInput = optional(); timing.mEaseEnd = reader.float32();
                timing.mWeightedTime = reader.float32(); timing.mOutputTime = reader.float32();
                sequence.mTransitionFrame = optional();
                if (boolean()) sequence.mPoseSnapshot = readMeleePose(reader);
                if (boolean()) state.mRetirement = MeleeSequenceRetirement{reader.float32(), optional()};
                if (!graph.mSequences.emplace(id, std::move(sequence)).second)
                    throw std::runtime_error("Duplicate GetUp graph sequence");
            }
            if (version >= SaveVersion::GetUpSelections)
            {
                count = reader.count();
                if (count > getUpSlots(graph.mRequests).size()) throw std::runtime_error("Too many GetUp request selections");
                for (std::uint32_t i = 0; i < count; ++i)
                {
                    const auto request = reader.integer<std::uint64_t>();
                    RuntimeGetUpIdle selection;
                    selection.mBase = key(); selection.mIdle = key(); selection.mActorModel = reader.string();
                    selection.mModel = reader.string(); selection.mAssetHash = reader.string();
                    if (!graph.mRequestSelections.emplace(request, std::move(selection)).second)
                        throw std::runtime_error("Duplicate GetUp request selection");
                }
            }
            if (version >= SaveVersion::PendingGetUpRequests)
            {
                count = reader.count();
                if (count > getUpSlots(graph.mRequests).size()) throw std::runtime_error("Too many pending GetUp requests");
                for (std::uint32_t i = 0; i < count; ++i)
                {
                    const auto request = reader.integer<std::uint64_t>();
                    RuntimeGetUpPendingRequest pending;
                    pending.mBase = key(); pending.mIdle = key(); pending.mActorModel = reader.string();
                    pending.mModel = reader.string(); pending.mLoadPending = boolean();
                    if (!graph.mPendingRequests.emplace(request, std::move(pending)).second)
                        throw std::runtime_error("Duplicate pending GetUp request");
                }
            }
            if (version >= SaveVersion::PhysicalHit && boolean())
            {
                RuntimePhysicalHit hit;
                hit.mCauseAction = reader.integer<std::uint64_t>();
                for (float& value : hit.mSourcePosition) value = reader.float32();
                hit.mForce = reader.float32(); hit.mStartedHour = reader.float32();
                hit.mApplied = boolean(); graph.mPhysicalHit = hit;
            }
            return graph;
        }

        void writeMeleePose(BinaryWriter& writer, const RuntimeMeleePoseSnapshot& pose)
        {
            writer.floating(pose.mDestinationFrame);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pose.mTracks.size()));
            for (const auto& track : pose.mTracks)
            {
                writer.string(track.mBone);
                for (float value : track.mTranslation) writer.floating(value);
                for (float value : track.mRotation) writer.floating(value);
                writer.floating(track.mScale);
                writer.integer(track.mPriority);
            }
        }

        void writeMeleeReaction(BinaryWriter& writer, const RuntimeMeleeReaction& reaction, std::uint32_t version)
        {
            writer.integer(reaction.mContactId);
            writer.integer<std::uint8_t>(static_cast<std::uint8_t>(reaction.mKind));
            writer.string(reaction.mAnimationGroup);
            writer.floating(reaction.mAnimationTime);
            writer.integer<std::uint8_t>(reaction.mStarted);
            const auto& timing = reaction.mSequenceTiming;
            writer.integer<std::uint8_t>(timing.mEasing);
            for (const auto value : {timing.mOffset, timing.mEaseStart, timing.mLastInput})
            {
                writer.integer<std::uint8_t>(value.has_value());
                if (value) writer.floating(*value);
            }
            writer.floating(timing.mEaseEnd);
            writer.floating(timing.mWeightedTime);
            writer.floating(timing.mOutputTime);
            writer.integer<std::uint8_t>(reaction.mRetirement.has_value());
            if (reaction.mRetirement)
            {
                writer.floating(reaction.mRetirement->mDuration);
                writer.integer<std::uint8_t>(reaction.mRetirement->mStartClock.has_value());
                if (reaction.mRetirement->mStartClock)
                    writer.floating(*reaction.mRetirement->mStartClock);
            }
            if (version >= SaveVersion::SequenceRetirement) writer.integer<std::uint8_t>(reaction.mInactive);
            if (version >= SaveVersion::ReactionPose)
            {
                writer.integer<std::uint8_t>(reaction.mPoseSnapshot.has_value());
                if (reaction.mPoseSnapshot)
                {
                    writeMeleePose(writer, *reaction.mPoseSnapshot);
                }
            }
        }

        RuntimeMeleePoseSnapshot readMeleePose(BinaryReader& reader)
        {
            RuntimeMeleePoseSnapshot pose;
            pose.mDestinationFrame = reader.float32();
            const auto tracks = reader.count();
            pose.mTracks.reserve(tracks);
            for (std::uint32_t k = 0; k < tracks; ++k)
            {
                RuntimeMeleePoseTrack track;
                track.mBone = reader.string();
                for (float& value : track.mTranslation) value = reader.float32();
                for (float& value : track.mRotation) value = reader.float32();
                track.mScale = reader.float32();
                track.mPriority = reader.integer<std::uint8_t>();
                pose.mTracks.push_back(std::move(track));
            }
            return pose;
        }

        RuntimeMeleeReaction readMeleeReaction(BinaryReader& reader, std::uint32_t version)
        {
            const auto boolean = [&reader]() {
                const auto value = reader.integer<std::uint8_t>();
                if (value > 1) throw std::runtime_error("Invalid TES4 melee boolean");
                return value != 0;
            };
            RuntimeMeleeReaction reaction;
            reaction.mContactId = reader.integer<std::uint64_t>();
            reaction.mKind = static_cast<MeleeReactionKind>(reader.integer<std::uint8_t>());
            reaction.mAnimationGroup = reader.string();
            reaction.mAnimationTime = reader.float32();
            reaction.mStarted = boolean();
            auto& timing = reaction.mSequenceTiming;
            timing.mEasing = boolean();
            for (auto* value : {&timing.mOffset, &timing.mEaseStart, &timing.mLastInput})
                if (boolean()) *value = reader.float32();
            timing.mEaseEnd = reader.float32();
            timing.mWeightedTime = reader.float32();
            timing.mOutputTime = reader.float32();
            if (boolean())
            {
                RuntimeReactionRetirement retirement;
                retirement.mDuration = reader.float32();
                if (boolean()) retirement.mStartClock = reader.float32();
                reaction.mRetirement = retirement;
            }
            if (version >= SaveVersion::SequenceRetirement) reaction.mInactive = boolean();
            if (version >= SaveVersion::ReactionPose && boolean())
            {
                reaction.mPoseSnapshot = readMeleePose(reader);
            }
            return reaction;
        }

        void writeHeldBlocks(BinaryWriter& writer, const std::vector<RuntimeHeldBlockSequence>& sequences)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(sequences.size()));
            for (const auto& sequence : sequences)
            {
                writer.string(sequence.mAnimationGroup);
                writer.floating(sequence.mAnimationTime);
                const auto& timing = sequence.mSequenceTiming;
                writer.integer<std::uint8_t>(timing.mEasing);
                for (const auto value : {timing.mOffset, timing.mEaseStart, timing.mLastInput})
                {
                    writer.integer<std::uint8_t>(value.has_value());
                    if (value) writer.floating(*value);
                }
                writer.floating(timing.mEaseEnd);
                writer.floating(timing.mWeightedTime);
                writer.floating(timing.mOutputTime);
                writer.integer<std::uint8_t>(sequence.mRetirement.has_value());
                if (sequence.mRetirement)
                {
                    writer.floating(sequence.mRetirement->mDuration);
                    writer.integer<std::uint8_t>(sequence.mRetirement->mStartClock.has_value());
                    if (sequence.mRetirement->mStartClock) writer.floating(*sequence.mRetirement->mStartClock);
                }
                writer.integer<std::uint8_t>(sequence.mInactive);
                writer.integer<std::uint8_t>(sequence.mPoseSnapshot.has_value());
                if (sequence.mPoseSnapshot) writeMeleePose(writer, *sequence.mPoseSnapshot);
            }
        }

        std::vector<RuntimeHeldBlockSequence> readHeldBlocks(BinaryReader& reader)
        {
            const auto boolean = [&reader]() {
                const auto value = reader.integer<std::uint8_t>();
                if (value > 1) throw std::runtime_error("Invalid TES4 held-block boolean");
                return value != 0;
            };
            std::vector<RuntimeHeldBlockSequence> sequences;
            const auto count = reader.count();
            sequences.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimeHeldBlockSequence sequence;
                sequence.mAnimationGroup = reader.string();
                sequence.mAnimationTime = reader.float32();
                auto& timing = sequence.mSequenceTiming;
                timing.mEasing = boolean();
                for (auto* value : {&timing.mOffset, &timing.mEaseStart, &timing.mLastInput})
                    if (boolean()) *value = reader.float32();
                timing.mEaseEnd = reader.float32();
                timing.mWeightedTime = reader.float32();
                timing.mOutputTime = reader.float32();
                if (boolean())
                {
                    RuntimeReactionRetirement span{reader.float32(), {}};
                    if (boolean()) span.mStartClock = reader.float32();
                    sequence.mRetirement = span;
                }
                sequence.mInactive = boolean();
                if (boolean()) sequence.mPoseSnapshot = readMeleePose(reader);
                sequences.push_back(std::move(sequence));
            }
            return sequences;
        }

        void writeKey(BinaryWriter& writer, const ESM::FormKey& key)
        {
            writer.string(key.serialize());
        }

        ESM::FormKey readKey(BinaryReader& reader)
        {
            return ESM::FormKey::deserialize(reader.string());
        }

        ESM::FormKey readDropRelationKey(BinaryReader& reader)
        {
            const auto text = reader.string();
            const auto key = ESM::FormKey::deserialize(text);
            if (key.isNull() || key.serialize() != text)
                throw std::runtime_error("Invalid native drop relation wire identity");
            return key;
        }

        void writePosition(BinaryWriter& writer, const ESM::Position& position)
        {
            for (float value : position.pos)
                writer.floating(value);
            for (float value : position.rot)
                writer.floating(value);
        }

        ESM::Position readPosition(BinaryReader& reader)
        {
            ESM::Position result;
            for (float& value : result.pos)
                value = reader.float32();
            for (float& value : result.rot)
                value = reader.float32();
            return result;
        }

        void writeCalendar(BinaryWriter& writer, const CalendarInstant& instant)
        {
            writer.integer(instant.mYear);
            writer.integer(instant.mMonth);
            writer.integer(instant.mDay);
            writer.floating(instant.mHour);
        }

        CalendarInstant readCalendar(BinaryReader& reader)
        {
            CalendarInstant result;
            result.mYear = reader.integer<std::int32_t>();
            result.mMonth = reader.integer<std::int32_t>();
            result.mDay = reader.integer<std::int32_t>();
            result.mHour = reader.float64();
            return result;
        }

        enum class ValueTag : std::uint8_t
        {
            Boolean = 1,
            Integer = 2,
            Number = 3,
            String = 4,
        };

        void writeValue(BinaryWriter& writer, const RuntimeValue& value)
        {
            std::visit(
                [&writer](const auto& item) {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, bool>)
                    {
                        writer.integer(static_cast<std::uint8_t>(ValueTag::Boolean));
                        writer.integer<std::uint8_t>(item ? 1 : 0);
                    }
                    else if constexpr (std::is_same_v<T, std::int64_t>)
                    {
                        writer.integer(static_cast<std::uint8_t>(ValueTag::Integer));
                        writer.integer(item);
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        writer.integer(static_cast<std::uint8_t>(ValueTag::Number));
                        writer.floating(item);
                    }
                    else
                    {
                        writer.integer(static_cast<std::uint8_t>(ValueTag::String));
                        writer.string(item);
                    }
                },
                value);
        }

        RuntimeValue readValue(BinaryReader& reader)
        {
            switch (static_cast<ValueTag>(reader.integer<std::uint8_t>()))
            {
                case ValueTag::Boolean:
                {
                    const std::uint8_t value = reader.integer<std::uint8_t>();
                    if (value > 1)
                        throw std::runtime_error("Invalid TES4 runtime-state boolean");
                    return value != 0;
                }
                case ValueTag::Integer:
                    return reader.integer<std::int64_t>();
                case ValueTag::Number:
                    return reader.float64();
                case ValueTag::String:
                    return reader.string();
                default:
                    throw std::runtime_error("Unknown TES4 runtime-state value type");
            }
        }

        enum class ScriptTag : std::uint8_t
        {
            Empty = 0,
            Integer = 1,
            Number = 2,
            String = 3,
            Reference = 4,
        };

        void writeScriptValue(BinaryWriter& writer, const RuntimeScriptValue& value)
        {
            std::visit(
                [&writer](const auto& item) {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, std::monostate>)
                        writer.integer(static_cast<std::uint8_t>(ScriptTag::Empty));
                    else if constexpr (std::is_same_v<T, std::int64_t>)
                    {
                        writer.integer(static_cast<std::uint8_t>(ScriptTag::Integer));
                        writer.integer(item);
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        writer.integer(static_cast<std::uint8_t>(ScriptTag::Number));
                        writer.floating(item);
                    }
                    else if constexpr (std::is_same_v<T, std::string>)
                    {
                        writer.integer(static_cast<std::uint8_t>(ScriptTag::String));
                        writer.string(item);
                    }
                    else
                    {
                        writer.integer(static_cast<std::uint8_t>(ScriptTag::Reference));
                        writeKey(writer, item);
                    }
                },
                value);
        }

        RuntimeScriptValue readScriptValue(BinaryReader& reader)
        {
            switch (static_cast<ScriptTag>(reader.integer<std::uint8_t>()))
            {
                case ScriptTag::Empty:
                    return std::monostate{};
                case ScriptTag::Integer:
                    return reader.integer<std::int64_t>();
                case ScriptTag::Number:
                    return reader.float64();
                case ScriptTag::String:
                    return reader.string();
                case ScriptTag::Reference:
                    return readKey(reader);
                default:
                    throw std::runtime_error("Unknown TES4 runtime-state script value type");
            }
        }

        std::string escapeJson(std::string_view value);

        void writeMeleePoseJson(std::ostream& stream, const RuntimeMeleePoseSnapshot& pose)
        {
            const auto floating = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            stream << "{\"destination_frame\":"; floating(pose.mDestinationFrame);
            stream << ",\"tracks\":[";
            bool firstTrack = true;
            for (const auto& track : pose.mTracks)
            {
                if (!firstTrack) stream << ',';
                firstTrack = false;
                stream << "{\"bone\":\"" << escapeJson(track.mBone) << "\",\"translation\":[";
                for (std::size_t i = 0; i < track.mTranslation.size(); ++i)
                {
                    if (i) stream << ',';
                    floating(track.mTranslation[i]);
                }
                stream << "],\"rotation\":[";
                for (std::size_t i = 0; i < track.mRotation.size(); ++i)
                {
                    if (i) stream << ',';
                    floating(track.mRotation[i]);
                }
                stream << "],\"scale\":"; floating(track.mScale);
                stream << ",\"priority\":" << unsigned(track.mPriority) << '}';
            }
            stream << "]}";
        }

        void writeMeleeReactionJson(std::ostream& stream, const RuntimeMeleeReaction& reaction, std::uint32_t version)
        {
            const auto floating = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            stream << "{\"contact_id\":" << reaction.mContactId
                << ",\"kind\":" << static_cast<unsigned>(reaction.mKind)
                << ",\"animation_group\":\"" << escapeJson(reaction.mAnimationGroup)
                << "\",\"animation_time\":";
            floating(reaction.mAnimationTime);
            stream << ",\"started\":" << (reaction.mStarted ? "true" : "false")
                << ",\"sequence_timing\":{\"easing\":"
                << (reaction.mSequenceTiming.mEasing ? "true" : "false");
            const auto optional = [&](std::string_view name, std::optional<float> value) {
                stream << ",\"" << name << "\":";
                if (value) floating(*value);
                else stream << "null";
            };
            const auto& timing = reaction.mSequenceTiming;
            optional("offset", timing.mOffset);
            optional("ease_start", timing.mEaseStart);
            optional("last_input", timing.mLastInput);
            stream << ",\"ease_end\":"; floating(timing.mEaseEnd);
            stream << ",\"weighted_time\":"; floating(timing.mWeightedTime);
            stream << ",\"output_time\":"; floating(timing.mOutputTime);
            stream << "},\"retirement\":";
            if (!reaction.mRetirement) stream << "null";
            else
            {
                stream << "{\"duration\":"; floating(reaction.mRetirement->mDuration);
                optional("start_clock", reaction.mRetirement->mStartClock);
                stream << '}';
            }
            if (version >= SaveVersion::SequenceRetirement) stream << ",\"inactive\":" << (reaction.mInactive ? "true" : "false");
            if (version >= SaveVersion::ReactionPose)
            {
                stream << ",\"pose_snapshot\":";
                if (!reaction.mPoseSnapshot) stream << "null";
                else
                {
                    writeMeleePoseJson(stream, *reaction.mPoseSnapshot);
                }
            }
            stream << '}';
        }

        void writeHeldBlocksJson(std::ostream& stream, const std::vector<RuntimeHeldBlockSequence>& sequences)
        {
            const auto floating = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            stream << '[';
            bool first = true;
            for (const auto& sequence : sequences)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"animation_group\":\"" << escapeJson(sequence.mAnimationGroup)
                    << "\",\"animation_time\":";
                floating(sequence.mAnimationTime);
                stream << ",\"sequence_timing\":{\"easing\":"
                    << (sequence.mSequenceTiming.mEasing ? "true" : "false");
                const auto optional = [&](std::string_view name, std::optional<float> value) {
                    stream << ",\"" << name << "\":";
                    if (value) floating(*value);
                    else stream << "null";
                };
                const auto& timing = sequence.mSequenceTiming;
                optional("offset", timing.mOffset);
                optional("ease_start", timing.mEaseStart);
                optional("last_input", timing.mLastInput);
                stream << ",\"ease_end\":"; floating(timing.mEaseEnd);
                stream << ",\"weighted_time\":"; floating(timing.mWeightedTime);
                stream << ",\"output_time\":"; floating(timing.mOutputTime);
                stream << "},\"retirement\":";
                if (!sequence.mRetirement) stream << "null";
                else
                {
                    stream << "{\"duration\":"; floating(sequence.mRetirement->mDuration);
                    optional("start_clock", sequence.mRetirement->mStartClock);
                    stream << '}';
                }
                stream << ",\"inactive\":" << (sequence.mInactive ? "true" : "false");
                stream << ",\"pose_snapshot\":";
                if (!sequence.mPoseSnapshot) stream << "null";
                else writeMeleePoseJson(stream, *sequence.mPoseSnapshot);
                stream << '}';
            }
            stream << ']';
        }



        void writeOwnershipExtras(BinaryWriter& writer, std::optional<std::int32_t> rank,
            const ESM::FormKey& global)
        {
            writer.integer<std::uint8_t>(rank.has_value() ? 1 : 0);
            if (rank) writer.integer(*rank);
            writeKey(writer, global);
        }

        void readOwnershipExtras(BinaryReader& reader, std::optional<std::int32_t>& rank,
            ESM::FormKey& global)
        {
            const auto present = reader.integer<std::uint8_t>();
            if (present > 1)
                throw std::runtime_error("Invalid TES4 ownership rank presence flag");
            if (present) rank = reader.integer<std::int32_t>();
            const auto encoded = reader.string();
            global = ESM::FormKey::deserialize(encoded);
            if (global.isNull() && encoded != "null")
                throw std::runtime_error("Native ownership global cannot encode a zero content identity");
        }

        void writeJsonOwnershipExtras(std::ostream& stream, std::optional<std::int32_t> rank,
            const ESM::FormKey& global)
        {
            stream << ",\"ownership_rank\":";
            if (rank) stream << *rank;
            else stream << "null";
            stream << ",\"ownership_global\":\"" << escapeJson(global.serialize()) << '\"';
        }

        void writeInventory(BinaryWriter& writer, const std::vector<RuntimeInventoryItem>& inventory,
            std::uint32_t version)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(inventory.size()));
            for (const RuntimeInventoryItem& item : inventory)
            {
                writeKey(writer, item.mBase);
                writer.integer(item.mNegativeCount ? -item.mCount : item.mCount);
                if (version >= SaveVersion::InventoryExtras)
                {
                    if (version >= SaveVersion::FloatItemCondition) writer.floating(static_cast<float>(item.mCondition));
                    else writer.integer(static_cast<std::int32_t>(item.mCondition));
                    writer.floating(item.mCharge);
                    writer.integer(item.mEquippedSlots);
                    writer.integer(item.mHotkey);
                    writeKey(writer, item.mOwner);
                    writer.floating(item.mRemainingUsageTime);
                    if (version >= SaveVersion::OwnershipExtras) writeOwnershipExtras(writer, item.mOwnershipRank, item.mOwnershipGlobal);
                    if (version >= SaveVersion::InventoryScale)
                    {
                        writer.integer<std::uint8_t>(item.mExtraScale.has_value());
                        if (item.mExtraScale) writer.floating(*item.mExtraScale);
                    }
                    if (version >= SaveVersion::BoundEquipment)
                    {
                        writer.integer<std::uint8_t>(item.mBoundSource.has_value());
                        if (item.mBoundSource)
                        {
                            writeKey(writer, item.mBoundSource->mSpell);
                            writer.integer(item.mBoundSource->mEffectIndex);
                        }
                    }
                    if (version >= SaveVersion::InventoryScripts)
                    {
                        writer.integer<std::uint8_t>(!item.mScriptOwner.isNull());
                        if (!item.mScriptOwner.isNull()) writeKey(writer, item.mScriptOwner);
                    }
                    if (version >= SaveVersion::WeaponPoison) writeKey(writer, item.mWeaponPoison);
                    if (version >= SaveVersion::CapturedSouls) writer.integer(item.mSoulLevel);
                }
            }
        }

        std::vector<RuntimeInventoryItem> readInventory(BinaryReader& reader, std::uint32_t version)
        {
            std::vector<RuntimeInventoryItem> result;
            const std::uint32_t count = reader.count();
            result.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimeInventoryItem item;
                item.mBase = readKey(reader);
                item.mCount = reader.integer<std::int32_t>();
                if (version >= SaveVersion::NegativeInventoryCounts && item.mCount < 0)
                {
                    if (item.mCount == std::numeric_limits<std::int32_t>::min())
                        throw std::runtime_error("Native inventory quantity exceeds int32 range");
                    item.mCount = -item.mCount;
                    item.mNegativeCount = true;
                }
                if (version >= SaveVersion::InventoryExtras)
                {
                    item.mCondition = version >= SaveVersion::FloatItemCondition ? reader.float32()
                        : static_cast<double>(reader.integer<std::int32_t>());
                    item.mCharge = reader.float32();
                    item.mEquippedSlots = reader.integer<std::uint32_t>();
                    item.mHotkey = reader.integer<std::int8_t>();
                    item.mOwner = readKey(reader);
                    item.mRemainingUsageTime = reader.float32();
                    if (version >= SaveVersion::OwnershipExtras) readOwnershipExtras(reader, item.mOwnershipRank, item.mOwnershipGlobal);
                    if (version >= SaveVersion::InventoryScale)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1) throw std::runtime_error("Invalid inventory scale presence flag");
                        if (present) item.mExtraScale = reader.float32();
                    }
                    if (version >= SaveVersion::BoundEquipment)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1) throw std::runtime_error("Invalid bound item source presence");
                        if (present) item.mBoundSource = BoundItemSource{readKey(reader), reader.integer<std::uint32_t>()};
                    }
                    if (version >= SaveVersion::InventoryScripts)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1) throw std::runtime_error("Invalid inventory script identity presence");
                        if (present) item.mScriptOwner = readKey(reader);
                    }
                    if (version >= SaveVersion::WeaponPoison) item.mWeaponPoison = readKey(reader);
                    if (version >= SaveVersion::CapturedSouls) item.mSoulLevel = reader.integer<std::uint8_t>();
                }
                result.push_back(std::move(item));
            }
            return result;
        }

        void writeJsonInventory(
            std::ostream& stream, const std::vector<RuntimeInventoryItem>& inventory, std::uint32_t version)
        {
            stream << '[';
            for (std::size_t i = 0; i < inventory.size(); ++i)
            {
                if (i)
                    stream << ',';
                const RuntimeInventoryItem& item = inventory[i];
                stream << "{\"base\":\"" << escapeJson(item.mBase.serialize()) << "\",\"count\":"
                       << item.mCount;
                if (item.mNegativeCount) stream << ",\"negative_count\":true";
                if (version >= SaveVersion::InventoryExtras)
                {
                    const double condition = version >= SaveVersion::FloatItemCondition ? static_cast<float>(item.mCondition) : item.mCondition;
                    stream << ",\"condition\":" << std::setprecision(std::numeric_limits<double>::max_digits10);
                    if (condition == 0 && std::signbit(condition)) stream << "-0.0";
                    else stream << condition;
                    stream << ",\"charge\":"
                           << std::setprecision(std::numeric_limits<double>::max_digits10) << item.mCharge << ",\"equipped_slots\":"
                           << item.mEquippedSlots << ",\"hotkey\":" << static_cast<int>(item.mHotkey)
                           << ",\"owner\":\"" << escapeJson(item.mOwner.serialize())
                           << "\",\"remaining_usage_time\":" << std::setprecision(std::numeric_limits<double>::max_digits10)
                           << item.mRemainingUsageTime;
                    if (version >= SaveVersion::OwnershipExtras) writeJsonOwnershipExtras(stream, item.mOwnershipRank, item.mOwnershipGlobal);
                    if (version >= SaveVersion::InventoryScale)
                    {
                        stream << ",\"extra_scale\":";
                        if (!item.mExtraScale) stream << "null";
                        else if (*item.mExtraScale == 0 && std::signbit(*item.mExtraScale)) stream << "-0.0";
                        else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << *item.mExtraScale;
                    }
                    if (version >= SaveVersion::BoundEquipment)
                    {
                        stream << ",\"bound_source\":";
                        if (!item.mBoundSource) stream << "null";
                        else stream << "{\"spell\":\"" << escapeJson(item.mBoundSource->mSpell.serialize())
                            << "\",\"effect_index\":" << item.mBoundSource->mEffectIndex << '}';
                    }
                    if (version >= SaveVersion::InventoryScripts)
                    {
                        stream << ",\"script_owner\":";
                        if (item.mScriptOwner.isNull()) stream << "null";
                        else stream << '"' << escapeJson(item.mScriptOwner.serialize()) << '"';
                    }
                    if (version >= SaveVersion::WeaponPoison)
                    {
                        stream << ",\"weapon_poison\":";
                        if (item.mWeaponPoison.isNull()) stream << "null";
                        else stream << '"' << escapeJson(item.mWeaponPoison.serialize()) << '"';
                    }
                    if (item.mSoulLevel) stream << ",\"soul_level\":" << unsigned(item.mSoulLevel);
                }
                stream << '}';
            }
            stream << ']';
        }

        std::string escapeJson(std::string_view value)
        {
            std::ostringstream stream;
            for (const unsigned char c : value)
            {
                switch (c)
                {
                    case '\\':
                        stream << "\\\\";
                        break;
                    case '"':
                        stream << "\\\"";
                        break;
                    case '\n':
                        stream << "\\n";
                        break;
                    case '\r':
                        stream << "\\r";
                        break;
                    case '\t':
                        stream << "\\t";
                        break;
                    default:
                        if (c < 0x20)
                            stream << "\\u" << std::hex << std::setw(4) << std::setfill('0') << unsigned(c);
                        else
                            stream << c;
                }
            }
            return stream.str();
        }

        void writeJsonDouble(std::ostream& stream, double value)
        {
            // Both value variants distinguish integers from doubles. Keep a
            // decimal/exponent marker, including for either sign of zero.
            std::ostringstream number;
            number.imbue(std::locale::classic());
            number << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            auto text = number.str();
            if (text.find_first_of(".eE") == std::string::npos) text += ".0";
            stream << text;
        }

        void writeJsonValue(std::ostream& stream, const RuntimeValue& value)
        {
            std::visit(
                [&stream](const auto& item) {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, bool>)
                        stream << (item ? "true" : "false");
                    else if constexpr (std::is_same_v<T, std::string>)
                        stream << '"' << escapeJson(item) << '"';
                    else if constexpr (std::is_floating_point_v<T>)
                        writeJsonDouble(stream, item);
                    else
                        stream << std::setprecision(std::numeric_limits<double>::max_digits10) << item;
                },
                value);
        }

        void writeJsonScriptValue(std::ostream& stream, const RuntimeScriptValue& value)
        {
            std::visit(
                [&stream](const auto& item) {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, std::monostate>)
                        stream << "null";
                    else if constexpr (std::is_same_v<T, std::string>)
                        stream << "{\"type\":\"string\",\"value\":\"" << escapeJson(item) << "\"}";
                    else if constexpr (std::is_same_v<T, ESM::FormKey>)
                        stream << "{\"type\":\"reference\",\"value\":\"" << escapeJson(item.serialize())
                               << "\"}";
                    else if constexpr (std::is_floating_point_v<T>)
                    {
                        stream << "{\"type\":\"number\",\"value\":";
                        writeJsonDouble(stream, item);
                        stream << '}';
                    }
                    else
                        stream << "{\"type\":\"number\",\"value\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << item << '}';
                },
                value);
        }

        void writeJsonPosition(std::ostream& stream, const ESM::Position& position)
        {
            const auto write = [&stream](float value) {
                // JSON readers commonly parse bare -0 as an integer and lose
                // its sign. Position/rotation diagnostics must retain the same
                // binary32 zero as the authoritative save, like native clocks.
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            stream << '[';
            for (int i = 0; i < 3; ++i)
            {
                if (i) stream << ',';
                write(position.pos[i]);
            }
            for (float value : position.rot)
            {
                stream << ',';
                write(value);
            }
            stream << ']';
        }
    }

    std::vector<std::uint8_t> RuntimeState::serializeBinary() const
    {
        validate();
        BinaryWriter writer;
        writer.bytes(sMagic.data(), sMagic.size());
        writer.integer(mVersion);
        writer.integer<std::uint8_t>(static_cast<std::uint8_t>(mProfile));
        writer.integer(mNextDynamicSerial);

        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mContent.size()));
        for (const RuntimeContentIdentity& content : mContent)
        {
            writer.string(ESM::normalizePluginName(content.mPlugin));
            writer.string(content.mFingerprint);
        }

        writer.integer(mClock.mYear);
        writer.integer(mClock.mMonth);
        writer.integer(mClock.mDay);
        writer.floating(mClock.mHour);
        writer.floating(mClock.mTimeScale);

        writeKey(writer, mPlayer.mReference);
        writeKey(writer, mPlayer.mCell);
        writePosition(writer, mPlayer.mPosition);
        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayer.mActorValues.size()));
        for (const auto& [name, value] : mPlayer.mActorValues)
        {
            writer.string(name);
            writer.floating(value);
        }
        writeInventory(writer, mPlayer.mInventory, mVersion);
        if (mVersion >= SaveVersion::PlayerMetadata)
        {
            writer.string(mPlayer.mName);
            writeKey(writer, mPlayer.mRace);
            writeKey(writer, mPlayer.mClass);
            writeKey(writer, mPlayer.mBirthSign);
            writer.integer<std::uint8_t>(mPlayer.mFemale ? 1 : 0);
            writer.integer(mPlayer.mCharacterGenerationFlags);
        }

        if (mVersion >= SaveVersion::CharacterGenerationHistory)
        {
            writer.integer<std::uint8_t>(mPlayer.mCharacterGeneration.has_value());
            if (mPlayer.mCharacterGeneration)
            {
                const auto& generation = *mPlayer.mCharacterGeneration;
                writer.integer<std::uint8_t>(generation.mTracking);
                writer.integer<std::uint8_t>(generation.mSkillUses.has_value());
                if (generation.mSkillUses)
                    for (const float value : *generation.mSkillUses) writer.floating(value);
                writeKey(writer, generation.mRecommendedClass);
            }
        }

        if (mVersion >= SaveVersion::SkillBookHistory)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayer.mAwardedSkillBooks.size()));
            for (const auto& book : mPlayer.mAwardedSkillBooks) writeKey(writer, book);
        }
        if (mVersion >= SaveVersion::PlayerAppearance)
        {
            writer.integer<std::uint8_t>(mPlayer.mAppearance.has_value());
            if (mPlayer.mAppearance)
            {
                const auto& face = *mPlayer.mAppearance;
                writeKey(writer, face.mHair);
                writeKey(writer, face.mEyes);
                for (const auto value : face.mHairColour)
                    writer.integer(value);
                writer.floating(face.mHairLength);
                for (const auto value : face.mShape)
                    writer.floating(value);
                for (const auto value : face.mAsymmetry)
                    writer.floating(value);
                for (const auto value : face.mTexture)
                    writer.floating(value);
            }
        }
        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mGlobals.size()));
        for (const auto& [key, value] : mGlobals)
        {
            writeKey(writer, key);
            writeValue(writer, value);
        }

        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mReferences.size()));
        for (const RuntimeReferenceState& reference : mReferences)
        {
            writeKey(writer, reference.mKey);
            writeKey(writer, reference.mBase);
            writeKey(writer, reference.mCell);
            writer.integer<std::uint8_t>(reference.mEnabled ? 1 : 0);
            writer.integer<std::uint8_t>(reference.mDeleted ? 1 : 0);
            writePosition(writer, reference.mPosition);
            writer.integer<std::uint8_t>(reference.mOwner.has_value() ? 1 : 0);
            if (reference.mOwner)
                writeKey(writer, *reference.mOwner);
            writer.integer(reference.mLockLevel);
            writeInventory(writer, reference.mInventory, mVersion);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(reference.mCustomState.size()));
            for (const auto& [name, value] : reference.mCustomState)
            {
                writer.string(name);
                writeValue(writer, value);
            }
            if (mVersion >= SaveVersion::DrawState)
            {
                writer.integer<std::uint8_t>(reference.mActorDrawState.has_value() ? 1 : 0);
                if (reference.mActorDrawState)
                    writer.integer<std::uint8_t>(static_cast<std::uint8_t>(*reference.mActorDrawState));
            }
            if (mVersion >= SaveVersion::PlacedItemState)
                for (const auto extra : {reference.mItemCondition, reference.mItemCharge})
                {
                    writer.integer<std::uint8_t>(extra.has_value() ? 1 : 0);
                    if (extra) writer.floating(*extra);
                }
            if (mVersion >= SaveVersion::WeaponPoison) writeKey(writer, reference.mWeaponPoison);
            if (mVersion >= SaveVersion::CapturedSouls) writer.integer(reference.mSoulLevel);
            if (mVersion >= SaveVersion::OwnershipExtras)
                writeOwnershipExtras(writer, reference.mOwnershipRank, reference.mOwnershipGlobal);
            if (mVersion >= SaveVersion::DropRelations)
            {
                const auto& relations = reference.mDropRelations;
                writer.integer<std::uint8_t>(relations.mDropper.has_value());
                if (relations.mDropper) writeKey(writer, *relations.mDropper);
                writer.integer<std::uint8_t>(relations.mItems.has_value());
                if (relations.mItems)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(relations.mItems->size()));
                    for (const auto& item : *relations.mItems) writeKey(writer, item);
                }
            }
        }

        if (mVersion >= SaveVersion::ScriptInstances)
        {
            writer.integer(mScriptEventSequence);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mScriptInstances.size()));
            for (const RuntimeScriptInstance& script : mScriptInstances)
            {
                writer.string(script.mUnit);
                writeKey(writer, script.mContext);
                writer.integer<std::uint8_t>(script.mOnLoadFired ? 1 : 0);
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(script.mLocals.size()));
                for (const RuntimeScriptValue& value : script.mLocals)
                    writeScriptValue(writer, value);
                if (mVersion >= SaveVersion::TimedScriptEffects)
                {
                    const auto& effect = script.mTimedEffect;
                    writer.integer<std::uint8_t>(effect.has_value());
                    if (effect)
                    {
                        writeKey(writer, effect->mSource);
                        writer.floating(effect->mRemainingSeconds);
                        if (mVersion >= SaveVersion::TimedEffectCaster) writeKey(writer, effect->mCaster);
                    }
                }
            }
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mQuests.size()));
            for (const RuntimeQuestState& quest : mQuests)
            {
                writeKey(writer, quest.mQuest);
                writer.integer(quest.mStage);
                writer.integer<std::uint8_t>((quest.mRunning ? 1 : 0) | (quest.mCompleted ? 2 : 0));
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(quest.mCompletedStages.size()));
                for (const std::int32_t stage : quest.mCompletedStages)
                    writer.integer(stage);
                if (mVersion >= SaveVersion::QuestJournal)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(quest.mJournal.size()));
                    for (const auto& update : quest.mJournal)
                    {
                        writer.integer(update.mStage);
                        writer.integer<std::uint8_t>(update.mUnresolved);
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(update.mEntries.size()));
                        for (const auto entry : update.mEntries)
                            writer.integer(entry);
                    }
                }
            }
        }

        if (mVersion >= SaveVersion::ActorAI)
        {
            writer.integer(mAiRngState);

            std::vector<RuntimeActorAiState> actors = mActorAi;
            std::sort(actors.begin(), actors.end(), [](const auto& left, const auto& right) {
                return left.mActor < right.mActor;
            });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actors.size()));
            for (const RuntimeActorAiState& actor : actors)
            {
                writeKey(writer, actor.mActor);
                writeKey(writer, actor.mBase);
                writeKey(writer, actor.mPackage);
                writeKey(writer, actor.mScriptPackage);
                writeKey(writer, actor.mTarget);
                writeKey(writer, actor.mTargetBase);
                writeKey(writer, actor.mCell);
                writeKey(writer, actor.mPathgrid);
                writeKey(writer, actor.mDoor);
                writeKey(writer, actor.mDestinationCell);
                writeKey(writer, actor.mLastValidCell);
                writeKey(writer, actor.mActionItem);
                writeKey(writer, actor.mLastTransitionDoor);
                writeKey(writer, actor.mCompanionGroup);
                writeKey(writer, actor.mCompanionSideWith);
                writeKey(writer, actor.mMount);
                writeKey(writer, actor.mRider);
                writer.integer<std::uint8_t>(actor.mScheduleWindow ? 1 : 0);
                if (actor.mScheduleWindow)
                {
                    writeCalendar(writer, actor.mScheduleWindow->mStart);
                    writeCalendar(writer, actor.mScheduleWindow->mEnd);
                    writer.floating(actor.mScheduleWindow->mDurationHours);
                }
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mConditionResult));
                writePosition(writer, actor.mDestinationPosition);
                writePosition(writer, actor.mLastValidPosition);
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mSource));
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mPackageType));
                writer.integer<std::uint16_t>(static_cast<std::uint16_t>(actor.mProcedure));
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mPhase));
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mTier));
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mBoundary));
                writer.integer(actor.mListIndex);
                writer.integer(actor.mPathNode);
                writer.integer(actor.mRepathAttempts);
                writer.integer(actor.mFormationIndex);
                writer.integer(actor.mSelectionGeneration);
                writer.integer(actor.mRouteGeneration);
                writer.integer(actor.mTransitionGeneration);
                writer.floating(actor.mActionTimer);
                writer.floating(actor.mDurationRemaining);
                writer.floating(actor.mNoProgressSeconds);
                writer.floating(actor.mDoorCooldown);
                writer.floating(actor.mLowProcessTimer);
                writer.floating(actor.mNextLowProcessTick);
                writer.integer<std::uint8_t>(actor.mRestrained ? 1 : 0);
                writer.integer<std::uint8_t>(actor.mActionReserved ? 1 : 0);
                writer.integer<std::uint8_t>(actor.mHasDestination ? 1 : 0);
                if (mVersion >= SaveVersion::DoorAnimation)
                    writer.integer<std::uint8_t>(actor.mDoorAnimationStarted ? 1 : 0);
                writer.string(actor.mInterruptionReason);
            }

            std::vector<RuntimePathPointState> points = mPathPoints;
            std::sort(points.begin(), points.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mPathgrid, left.mNode) < std::tie(right.mPathgrid, right.mNode);
            });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(points.size()));
            for (const RuntimePathPointState& point : points)
            {
                writeKey(writer, point.mPathgrid);
                writer.integer(point.mNode);
                writer.integer<std::uint8_t>(point.mEnabled ? 1 : 0);
            }

            std::vector<RuntimeCompanionRelation> companions = mCompanions;
            std::sort(companions.begin(), companions.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mLeader, left.mMember) < std::tie(right.mLeader, right.mMember);
            });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(companions.size()));
            for (const RuntimeCompanionRelation& relation : companions)
            {
                writeKey(writer, relation.mLeader);
                writeKey(writer, relation.mMember);
                writeKey(writer, relation.mGroup);
                writeKey(writer, relation.mSideWith);
                writer.integer(relation.mFormationIndex);
            }

            std::vector<RuntimeMountRelation> mounts = mMounts;
            std::sort(mounts.begin(), mounts.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mHorse, left.mRider) < std::tie(right.mHorse, right.mRider);
            });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mounts.size()));
            for (const RuntimeMountRelation& relation : mounts)
            {
                writeKey(writer, relation.mHorse);
                writeKey(writer, relation.mRider);
                writeKey(writer, relation.mOwner);
                writeKey(writer, relation.mLastRidden);
                writer.integer<std::uint8_t>(relation.mMounted ? 1 : 0);
            }

            std::vector<RuntimeDetectionVector> detectionVectors = mDetectionVectors;
            std::sort(detectionVectors.begin(), detectionVectors.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mObserver, left.mTarget) < std::tie(right.mObserver, right.mTarget);
            });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(detectionVectors.size()));
            for (const RuntimeDetectionVector& vector : detectionVectors)
            {
                writeKey(writer, vector.mObserver);
                writeKey(writer, vector.mTarget);
                writer.floating(vector.mScore);
                writer.integer<std::uint8_t>(vector.mDetected ? 1 : 0);
                writer.integer<std::uint8_t>(vector.mLineOfSight ? 1 : 0);
            }
        }

        if (mVersion >= SaveVersion::PackageEvents)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPendingPackageDone.size()));
            for (const RuntimePackageDoneEvent& event : mPendingPackageDone)
            {
                writeKey(writer, event.mActor);
                writeKey(writer, event.mPackage);
                if (mVersion >= SaveVersion::PackageEventKind) writer.integer(static_cast<std::uint8_t>(event.mKind));
            }
        }
        if (mVersion >= SaveVersion::PhysicalActions)
        {
            writer.integer(mPhysicalActions.mNext);
            auto pending = mPhysicalActions.mPending;
            std::sort(pending.begin(), pending.end());
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pending.size()));
            for (const auto id : pending)
                writer.integer(id);
        }
        if (mVersion >= SaveVersion::ActorValues)
        {
            auto actors = mNativeActorValues;
            std::sort(actors.begin(), actors.end(), [](const auto& a, const auto& b) { return a.mActor < b.mActor; });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actors.size()));
            for (const auto& actor : actors)
            {
                writeKey(writer, actor.mActor);
                writeKey(writer, actor.mBase);
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mOwner));
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(actor.mProcess));
                for (const auto& value : actor.mValues)
                {
                    writer.floating(value.mBase);
                    std::uint8_t mask = 0;
                    for (std::size_t i = 0; i < value.mModifiers.size(); ++i)
                        if (value.mModifiers[i])
                            mask |= 1 << i;
                    writer.integer(mask);
                    for (const auto& modifier : value.mModifiers)
                        if (modifier)
                            writer.floating(*modifier);
                }
                if (mVersion >= SaveVersion::KnockedState)
                {
                    writer.integer<std::uint8_t>(actor.mProcessKnockedState.has_value());
                    if (actor.mProcessKnockedState)
                        writer.integer<std::int8_t>(*actor.mProcessKnockedState);
                }
                if (mVersion >= SaveVersion::ProcessAction)
                {
                    writer.integer<std::uint8_t>(actor.mProcessAction.has_value());
                    if (actor.mProcessAction)
                        writer.integer<std::int16_t>(*actor.mProcessAction);
                }
                if (mVersion >= SaveVersion::AlertState)
                {
                    writer.integer<std::uint8_t>(actor.mProcessAlerted.has_value());
                    if (actor.mProcessAlerted) writer.integer<std::uint8_t>(*actor.mProcessAlerted);
                }
                if (mVersion >= SaveVersion::Bounty)
                {
                    writer.integer<std::uint8_t>(actor.mBounty.has_value());
                    if (actor.mBounty)
                    {
                        writer.floating(actor.mBounty->mNormal);
                        writer.floating(actor.mBounty->mShiveringIsles);
                        writer.integer<std::uint8_t>(actor.mPlayerInShiveringIsles);
                    }
                }
                if (mVersion >= SaveVersion::Reputation)
                {
                    writer.integer<std::uint8_t>(actor.mReputation.has_value());
                    if (actor.mReputation)
                    {
                        writer.integer(actor.mReputation->mFame);
                        writer.integer(actor.mReputation->mInfamy);
                        writer.integer<std::uint8_t>(actor.mReputation->mBountyAccumulator.has_value());
                        if (actor.mReputation->mBountyAccumulator)
                            writer.integer(*actor.mReputation->mBountyAccumulator);
                    }
                }
                if (mVersion >= SaveVersion::PlayerFormValues)
                {
                    writer.integer<std::uint8_t>(actor.mPlayerFormValues.has_value());
                    if (actor.mPlayerFormValues)
                        for (const auto value : *actor.mPlayerFormValues)
                            writer.integer(value);
                }
                if (mVersion >= SaveVersion::NonPlayerHealth)
                {
                    writer.integer<std::uint8_t>(actor.mNonPlayerFormHealth.has_value());
                    if (actor.mNonPlayerFormHealth)
                        writer.integer(*actor.mNonPlayerFormHealth);
                }
                if (mVersion >= SaveVersion::PassiveAbilities)
                {
                    writer.integer<std::uint8_t>(actor.mPassiveAbilities.has_value());
                    if (actor.mPassiveAbilities)
                    {
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mPassiveAbilities->size()));
                        for (const auto& ability : *actor.mPassiveAbilities)
                        {
                            writeKey(writer, ability.mSpell);
                            if (mVersion >= SaveVersion::PassiveSpellType)
                                writer.integer(ability.mSpellType);
                            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(ability.mEffects.size()));
                            for (const auto& effect : ability.mEffects)
                            {
                                writer.integer(effect.mEffectIndex);
                                writer.integer(effect.mCode);
                                writer.integer(effect.mActorValue);
                                writer.floating(effect.mStoredMagnitude);
                                if (mVersion >= SaveVersion::InitialAbilityMagnitude)
                                {
                                    writer.integer<std::uint8_t>(effect.mInitialMagnitude.has_value());
                                    if (effect.mInitialMagnitude)
                                        writer.floating(*effect.mInitialMagnitude);
                                }
                            }
                        }
                    }
                }
                if (mVersion >= SaveVersion::LeveledContactSpells)
                {
                    writer.integer<std::uint8_t>(actor.mLeveledContactSpells.has_value());
                    if (actor.mLeveledContactSpells)
                    {
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mLeveledContactSpells->size()));
                        for (const auto& spell : *actor.mLeveledContactSpells)
                            writeKey(writer, spell);
                    }
                }
                if (mVersion >= SaveVersion::MeleeParalysis)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mMeleeParalysis.size()));
                    for (const auto& effect : actor.mMeleeParalysis)
                    {
                        writer.integer(effect.mCauseAction);
                        writer.floating(effect.mState.mDuration);
                        writer.floating(effect.mState.mElapsed);
                        writer.integer<std::uint8_t>(effect.mState.mApplied
                            | (effect.mState.mTerminated << 1) | (effect.mState.mRemoved << 2));
                    }
                }
                if (mVersion >= SaveVersion::IngredientRestoration)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mIngredientRestoration.size()));
                    for (const auto& effect : actor.mIngredientRestoration)
                    {
                        writeKey(writer, effect.mIngredient);
                        writer.floating(effect.mElapsed);
                        if (mVersion >= SaveVersion::IngredientPotency)
                        {
                            writer.floating(effect.mMagnitude);
                            writer.floating(effect.mDuration);
                        }
                        if (mVersion >= SaveVersion::IngredientTarget) writer.integer(effect.mActorValue);
                    }
                }
                if (mVersion >= SaveVersion::FireWeakness)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mFireWeakness.size()));
                    for (const auto& effect : actor.mFireWeakness)
                    {
                        writeKey(writer, effect.mSpell);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mRemaining);
                    }
                }
                if (mVersion >= SaveVersion::ScrollChameleon)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mScrollChameleon.size()));
                    for (const auto& effect : actor.mScrollChameleon)
                    {
                        writeKey(writer, effect.mScroll);
                        writeKey(writer, effect.mEnchantment);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mElapsed);
                        if (mVersion >= SaveVersion::ScrollChameleonDuration) writer.floating(effect.mDuration);
                    }
                }
                if (mVersion >= SaveVersion::PotionAttributes)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mPotionAttributeEffects.size()));
                    for (const auto& effect : actor.mPotionAttributeEffects)
                    {
                        writeKey(writer, effect.mPotion);
                        writer.floating(effect.mDuration);
                        writer.floating(effect.mElapsed);
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(effect.mModifiers.size()));
                        for (const auto& modifier : effect.mModifiers)
                        {
                            writer.integer<std::uint8_t>(modifier.mAttribute);
                            writer.floating(modifier.mDelta);
                        }
                    }
                }
                if (mVersion >= SaveVersion::UsedPowers)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mUsedPowers.size()));
                    for (const auto& power : actor.mUsedPowers)
                    {
                        writeKey(writer, power.mSpell);
                        writer.floating(power.mUsedAt);
                    }
                }
                if (mVersion >= SaveVersion::PotionLight)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mPotionLightEffects.size()));
                    for (const auto& effect : actor.mPotionLightEffects)
                    {
                        writeKey(writer, effect.mPotion);
                        writeKey(writer, effect.mLight);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mDuration);
                        writer.floating(effect.mElapsed);
                    }
                }
                if (mVersion >= SaveVersion::TimedWeaponPoison)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mWeaponPoisonEffects.size()));
                    for (const auto& effect : actor.mWeaponPoisonEffects)
                    {
                        writeKey(writer, effect.mPoison);
                        writeKey(writer, effect.mAttacker);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mDuration);
                        writer.floating(effect.mElapsed);
                    }
                }
                if (mVersion >= SaveVersion::TimedMagic)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mTimedMagic.size()));
                    for (const auto& effect : actor.mTimedMagic)
                    {
                        writeKey(writer, effect.mSource);
                        writer.integer<std::uint8_t>(static_cast<std::uint8_t>(effect.mOrigin));
                        writer.integer<std::uint32_t>(effect.mApplication);
                        writer.integer<std::uint32_t>(effect.mCode);
                        writer.integer<std::uint32_t>(effect.mActorValue);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mDuration);
                        writer.floating(effect.mElapsed);
                    }
                }
                if (mVersion >= SaveVersion::MeleeEnchantments)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mMeleeEnchantmentModifiers.size()));
                    for (const auto& effect : actor.mMeleeEnchantmentModifiers)
                    {
                        writeKey(writer, effect.mEnchantment);
                        writeKey(writer, effect.mOtherActor);
                        writer.integer<std::uint8_t>(effect.mActorValue);
                        writer.floating(effect.mDelta);
                        writer.floating(effect.mRemaining);
                    }
                }
                if (mVersion >= SaveVersion::SpellChameleon)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mSpellChameleon.size()));
                    for (const auto& effect : actor.mSpellChameleon)
                    {
                        writeKey(writer, effect.mSpell);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mRemaining);
                    }
                }
                if (mVersion >= SaveVersion::Buoyancy)
                {
                    writer.integer<std::uint8_t>(actor.mBuoyancy.has_value());
                    if (const auto& effect = actor.mBuoyancy)
                    {
                        writeKey(writer, effect->mSpell);
                        writer.floating(effect->mMagnitude);
                        writer.floating(effect->mRemaining);
                    }
                }
                if (mVersion >= SaveVersion::FrostShell)
                {
                    writer.integer<std::uint8_t>(actor.mFrostShell.has_value());
                    if (const auto& effect = actor.mFrostShell)
                    {
                        writeKey(writer, effect->mSpell);
                        writer.floating(effect->mMagnitude);
                        writer.floating(effect->mRemaining);
                    }
                }
                if (mVersion >= SaveVersion::FortifyEffects)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mFortifyEffects.size()));
                    for (const auto& effect : actor.mFortifyEffects)
                    {
                        writeKey(writer, effect.mSpell);
                        writer.integer(effect.mActorValue);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mRemaining);
                    }
                }
            }
        }
        if (mVersion >= SaveVersion::ActorBases)
        {
            auto bases = mNativeActorBases;
            std::sort(bases.begin(), bases.end(), [](const auto& a, const auto& b) { return a.mBase < b.mBase; });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(bases.size()));
            for (auto& base : bases)
            {
                writeKey(writer, base.mBase);
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(base.mKind));
                std::sort(base.mValues.begin(), base.mValues.end(),
                    [](const auto& a, const auto& b) { return a.mActorValue < b.mActorValue; });
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(base.mValues.size()));
                for (const auto& value : base.mValues)
                {
                    writer.integer(value.mActorValue);
                    writer.integer<std::uint8_t>(static_cast<std::uint8_t>(value.mValue.index()));
                    if (const auto* integer = std::get_if<std::int32_t>(&value.mValue))
                        writer.integer(*integer);
                    else
                        writer.floating(std::get<float>(value.mValue));
                }
                if (mVersion >= SaveVersion::EssentialOverrides)
                    writer.integer<std::uint8_t>(base.mEssential ? (*base.mEssential ? 2 : 1) : 0);
                if (mVersion >= SaveVersion::FactionOverrides)
                {
                    writer.integer<std::uint8_t>(base.mFactions.has_value());
                    if (base.mFactions)
                    {
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(base.mFactions->size()));
                        for (const auto& faction : *base.mFactions)
                        {
                            writeKey(writer, faction.mFaction);
                            writer.integer(faction.mRank);
                        }
                    }
                }
                if (mVersion >= SaveVersion::ActorNameAndLevel)
                {
                    writer.integer<std::uint8_t>(base.mFullName.has_value());
                    if (base.mFullName) writer.string(*base.mFullName);
                    writer.integer<std::uint8_t>(base.mLevel.has_value());
                    if (base.mLevel)
                    {
                        writer.integer(base.mLevel->mLevelOrOffset);
                        writer.integer<std::uint8_t>(base.mLevel->mScaled);
                        writer.integer(base.mLevel->mMinimum);
                        writer.integer(base.mLevel->mMaximum);
                    }
                }
                if (mVersion >= SaveVersion::CombatStyleOverrides)
                {
                    writer.integer<std::uint8_t>(base.mCombatStyle.has_value());
                    if (base.mCombatStyle)
                        writeKey(writer, *base.mCombatStyle);
                }
                if (mVersion >= SaveVersion::ClassOverrides)
                {
                    writer.integer<std::uint8_t>(base.mClass.has_value());
                    if (base.mClass)
                        writeKey(writer, *base.mClass);
                }
            }
        }
        if (mVersion >= SaveVersion::ActorLife)
        {
            auto lives = mNativeActorLife;
            std::sort(lives.begin(), lives.end(), [](const auto& a, const auto& b) { return a.mActor < b.mActor; });
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(lives.size()));
            for (const auto& life : lives)
            {
                writeKey(writer, life.mActor);
                writeKey(writer, life.mBase);
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(life.mPhase));
                writer.floating(life.mRecoveryRemaining);
                writeKey(writer, life.mKiller);
            }
            writer.integer(mNextDeathEvent);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPendingDeathEvents.size()));
            for (const auto& event : mPendingDeathEvents)
            {
                writer.integer(event.mId);
                writeKey(writer, event.mActor);
                writeKey(writer, event.mKiller);
                if (mVersion >= SaveVersion::CapturedSouls)
                    writer.integer<std::uint8_t>(event.mSoulTrapped);
            }
        }
        if (mVersion >= SaveVersion::DeathCounts)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeDeathCounts.size()));
            for (const auto& [base, count] : mNativeDeathCounts)
            {
                writeKey(writer, base);
                writer.integer(count);
            }
        }
        if (mVersion >= SaveVersion::ActorBreath)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeActorBreath.size()));
            for (const auto& [actor, remaining] : mNativeActorBreath)
            {
                writeKey(writer, actor);
                writer.floating(remaining);
            }
        }
        if (mVersion >= SaveVersion::CombatEngagements)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeCombatEngagements.size()));
            for (const auto& [first, second] : mNativeCombatEngagements)
            {
                writeKey(writer, first);
                writeKey(writer, second);
            }
        }
        if (mVersion >= SaveVersion::ActorClocks)
        {
            writer.floating(mNativeActorManagerTime);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeActorUpdateTimes.size()));
            for (const auto& [actor, time] : mNativeActorUpdateTimes)
            {
                writeKey(writer, actor);
                writer.floating(time);
            }
        }
        if (mVersion >= SaveVersion::PhysicalActionOwners)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPhysicalActionOwners.size()));
            for (const auto& [id, actor] : mPhysicalActionOwners)
            {
                writer.integer(id);
                writeKey(writer, actor);
            }
        }
        if (mVersion >= SaveVersion::MeleeStates)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeMeleeStates.size()));
            for (const auto& [actor, melee] : mNativeMeleeStates)
            {
                writeKey(writer, actor);
                writer.floating(melee.mInput.mHeldSeconds);
                writer.integer<std::uint8_t>(melee.mInput.mInputHeld);
                writer.integer<std::uint8_t>(melee.mInput.mPreferLeft);
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(melee.mInput.mQueued));
                if (mVersion >= SaveVersion::MeleeReleaseLatch)
                    writer.integer<std::uint8_t>(melee.mInput.mRequireRelease);
                writer.integer<std::uint8_t>(melee.mStrike.has_value());
                const auto writeStrike = [&](const RuntimeMeleeStrike& strike) {
                    writer.integer(strike.mActionId);
                    writer.integer<std::uint8_t>(static_cast<std::uint8_t>(strike.mKind));
                    writeKey(writer, strike.mWeaponBase);
                    writer.string(strike.mAnimationGroup);
                    writer.floating(strike.mPlaybackSpeed);
                    writer.floating(strike.mAnimationTime);
                    writer.integer<std::uint8_t>(strike.mContactCommitted);
                    if (mVersion >= SaveVersion::OrdinaryMeleePhase)
                        writer.integer<std::uint8_t>(static_cast<std::uint8_t>(strike.mOrdinaryPhase));
                    if (mVersion >= SaveVersion::AnimationClocks)
                    {
                        writer.integer<std::uint8_t>(strike.mSequenceTiming.has_value());
                        if (strike.mSequenceTiming)
                        {
                            const auto& timing = *strike.mSequenceTiming;
                            writer.integer<std::uint8_t>(timing.mEasing);
                            for (const auto value : {timing.mOffset, timing.mEaseStart, timing.mLastInput})
                            {
                                writer.integer<std::uint8_t>(value.has_value());
                                if (value) writer.floating(*value);
                            }
                            writer.floating(timing.mEaseEnd);
                            writer.floating(timing.mWeightedTime);
                            writer.floating(timing.mOutputTime);
                        }
                    }
                    if (mVersion >= SaveVersion::PowerAttackPhase)
                    {
                        writer.integer<std::uint8_t>(strike.mPowerPhase.has_value());
                        if (strike.mPowerPhase)
                            writer.integer<std::uint8_t>(static_cast<std::uint8_t>(*strike.mPowerPhase));
                    }
                    if (mVersion >= SaveVersion::StrikePoses)
                    {
                        writer.integer<std::uint8_t>(strike.mPoseSnapshot.has_value());
                        if (strike.mPoseSnapshot) writeMeleePose(writer, *strike.mPoseSnapshot);
                    }
                    if (mVersion >= SaveVersion::CounterAttacks && strike.mKind == MeleeStrikeKind::Counter)
                    {
                        writer.integer<std::uint8_t>(strike.mRetirement.has_value());
                        if (strike.mRetirement)
                        {
                            writer.floating(strike.mRetirement->mDuration);
                            writer.integer<std::uint8_t>(strike.mRetirement->mStartClock.has_value());
                            if (strike.mRetirement->mStartClock) writer.floating(*strike.mRetirement->mStartClock);
                        }
                        writer.integer<std::uint8_t>(strike.mInactive);
                    }
                };
                if (melee.mStrike) writeStrike(*melee.mStrike);
                const auto writePassive = [&](const std::optional<RuntimePassiveMeleeSequence>& passive) {
                    writer.integer<std::uint8_t>(!passive ? 0
                        : std::holds_alternative<RuntimeMeleeStrike>(passive->mSequence) ? 1 : 2);
                    if (!passive) return;
                    if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&passive->mSequence)) writeStrike(*strike);
                    else writeMeleeReaction(writer, std::get<RuntimeMeleeReaction>(passive->mSequence), mVersion);
                };
                if (mVersion >= SaveVersion::MeleeIntent)
                {
                    writer.integer<std::uint8_t>(melee.mAiIntent.has_value());
                    if (melee.mAiIntent)
                    {
                        writeKey(writer, melee.mAiIntent->mTarget);
                        writeKey(writer, melee.mAiIntent->mStyle);
                    }
                }
                if (mVersion >= SaveVersion::MeleeReactions)
                {
                    writer.integer<std::uint8_t>(melee.mReaction.has_value());
                    if (melee.mReaction) writeMeleeReaction(writer, *melee.mReaction, mVersion);
                }
                const auto writeRetiring = [&](const std::vector<RuntimeRetiringMeleeSequence>& sequences) {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(sequences.size()));
                    for (const auto& sequence : sequences)
                    {
                        writer.integer(sequence.mContactId);
                        writer.string(sequence.mAnimationGroup);
                        writer.floating(sequence.mAnimationTime);
                        const auto& timing = sequence.mSequenceTiming;
                        writer.integer<std::uint8_t>(timing.mEasing);
                        for (const auto value : {timing.mOffset, timing.mEaseStart, timing.mLastInput})
                        {
                            writer.integer<std::uint8_t>(value.has_value());
                            if (value) writer.floating(*value);
                        }
                        writer.floating(timing.mEaseEnd);
                        writer.floating(timing.mWeightedTime);
                        writer.floating(timing.mOutputTime);
                        writer.floating(sequence.mRetirement.mDuration);
                        writer.integer<std::uint8_t>(sequence.mRetirement.mStartClock.has_value());
                        if (sequence.mRetirement.mStartClock) writer.floating(*sequence.mRetirement.mStartClock);
                    }
                };
                if (mVersion >= SaveVersion::SequenceRetirement) writeRetiring(melee.mRetiringSequences);
                if (mVersion >= SaveVersion::FirstPersonMelee)
                {
                    writer.integer<std::uint8_t>(melee.mFirstPerson.has_value());
                    if (melee.mFirstPerson)
                    {
                        writer.floating(melee.mFirstPerson->mClock);
                        writer.integer<std::uint8_t>(melee.mFirstPerson->mReaction.has_value());
                        if (melee.mFirstPerson->mReaction)
                            writeMeleeReaction(writer, *melee.mFirstPerson->mReaction, mVersion);
                        if (mVersion >= SaveVersion::StrikePoses)
                        {
                            writer.integer<std::uint8_t>(melee.mFirstPerson->mStrike.has_value());
                            if (melee.mFirstPerson->mStrike) writeStrike(*melee.mFirstPerson->mStrike);
                            writeRetiring(melee.mFirstPerson->mRetiringSequences);
                        }
                    }
                }
                if (mVersion >= SaveVersion::PassiveSequences)
                {
                    writePassive(melee.mPassiveSequence);
                    if (melee.mFirstPerson) writePassive(melee.mFirstPerson->mPassiveSequence);
                }
                if (mVersion >= SaveVersion::HeldBlocks)
                {
                    writeHeldBlocks(writer, melee.mHeldBlocks);
                    if (melee.mFirstPerson) writeHeldBlocks(writer, melee.mFirstPerson->mHeldBlocks);
                }
                if (mVersion >= SaveVersion::Dodge)
                {
                    writer.integer<std::uint8_t>(melee.mDodge.has_value());
                    if (melee.mDodge)
                    {
                        const auto& dodge = *melee.mDodge;
                        writer.integer(dodge.mActionId);
                        writer.integer(dodge.mNativeGroup);
                        const auto view = [&](const RuntimeDodgeView& value) {
                            writer.string(value.mGroup);
                            for (float f : {value.mTime, value.mBegin, value.mEnd, value.mRate}) writer.floating(f);
                        };
                        view(dodge.mBody);
                        writer.integer<std::uint8_t>(dodge.mFirstPerson.has_value());
                        if (dodge.mFirstPerson) view(*dodge.mFirstPerson);
                    }
                }
            }
        }
        if (mVersion >= SaveVersion::AnimationClocks)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeAnimationClocks.size()));
            for (const auto& [actor, clock] : mNativeAnimationClocks)
            {
                writeKey(writer, actor);
                writer.floating(clock);
            }
        }
        if (mVersion >= SaveVersion::CombatRandomState)
            writer.integer(mCombatRngState);
        if (mVersion >= SaveVersion::ActorKnockback)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeActorKnockback.size()));
            for (const auto& [actor, pulse] : mNativeActorKnockback)
            {
                writeKey(writer, actor);
                for (float component : pulse.mAcceleration)
                    writer.floating(component);
                writer.floating(pulse.mRemaining);
            }
        }
        if (mVersion >= SaveVersion::GetUpIdles)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeGetUpIdles.size()));
            for (const auto& [actor, idle] : mNativeGetUpIdles)
            {
                writeKey(writer, actor);
                writeKey(writer, idle.mBase);
                writeKey(writer, idle.mIdle);
                writer.string(idle.mActorModel);
                writer.string(idle.mModel);
                writer.string(idle.mAssetHash);
            }
        }
        if (mVersion >= SaveVersion::GetUpPlayback)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeGetUpPlayback.size()));
            for (const auto& [actor, graph] : mNativeGetUpPlayback) { writeKey(writer, actor); writeGetUpPlayback(writer, graph, mVersion); }
        }
        for (int collection = 0; mVersion >= SaveVersion::ActorRagdolls && collection < (mVersion >= SaveVersion::AnimatedReferences ? 2 : 1); ++collection)
        {
            const auto& graphs = collection == 0 ? mNativeActorRagdolls : mNativeAnimatedReferences;
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(graphs.size()));
            for (const auto& [actor, pose] : graphs)
            {
                writeKey(writer, actor);
                writeKey(writer, pose.mBase);
                writer.string(pose.mModel);
                writer.string(pose.mAssetHash);
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pose.mBodies.size()));
                for (const auto& body : pose.mBodies)
                {
                    writer.integer(body.mRecord);
                    writer.integer(body.mNodeRecord);
                    for (float value : body.mRotation)
                        writer.floating(value);
                    for (const auto& vector : {body.mPosition, body.mLinearVelocity, body.mAngularVelocity})
                        for (float value : vector)
                            writer.floating(value);
                    if (mVersion >= SaveVersion::PackedVelocity)
                    {
                        writer.integer<std::uint8_t>(body.mNativePackedVelocity.has_value());
                        if (body.mNativePackedVelocity)
                            for (const auto& vector : {body.mNativePackedVelocity->mLinear, body.mNativePackedVelocity->mAngular})
                                for (float value : vector)
                                    writer.floating(value);
                    }
                    if (mVersion >= SaveVersion::RagdollMotion)
                    {
                        writer.integer<std::uint8_t>(body.mNativeMotion.has_value());
                        if (body.mNativeMotion)
                            writer.integer<std::uint8_t>(static_cast<std::uint8_t>(*body.mNativeMotion));
                    }
                }
                if (mVersion >= SaveVersion::BlendSnapshots)
                {
                    writer.integer<std::uint8_t>(pose.mNativeBlends.has_value());
                    if (pose.mNativeBlends)
                    {
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pose.mNativeBlends->size()));
                        for (const auto& blend : *pose.mNativeBlends)
                        {
                            writer.integer(blend.mBodyRecord);
                            writer.integer(blend.mCollisionFlags);
                            writer.integer(blend.mRequestedMotion);
                            writer.floating(blend.mHierarchyGain);
                            writer.floating(blend.mVelocityGain);
                            if (mVersion >= SaveVersion::BlendRegistration)
                            {
                                writer.integer<std::uint8_t>(blend.mRegistration.has_value());
                                if (blend.mRegistration)
                                {
                                    writer.integer(blend.mRegistration->mCounter);
                                    writer.integer<std::uint8_t>(blend.mRegistration->mHasRememberedWorldOwner);
                                }
                            }
                        }
                    }
                }
                if (mVersion >= SaveVersion::RagdollControllers)
                {
                    writer.integer<std::uint8_t>(pose.mNativeControllers.has_value());
                    if (pose.mNativeControllers)
                    {
                        const auto target = [&](std::optional<std::uint32_t> node) {
                            writer.integer<std::uint8_t>(node.has_value());
                            if (node) writer.integer(*node);
                        };
                        const auto common = [&](const PhysicalBlendTiming& timing, const PhysicalBlendClock& clock) {
                            writer.integer(timing.mFlags);
                            for (float value : {timing.mFrequency, timing.mPhase, timing.mStartKey, timing.mStopKey,
                                    clock.mStartTime, clock.mPreviousTime, clock.mElapsed}) writer.floating(value);
                        };
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pose.mNativeControllers->mBlends.size()));
                        for (const auto& controller : pose.mNativeControllers->mBlends)
                        {
                            writer.integer(controller.mRecord); writer.integer(controller.mAttachedNode);
                            target(controller.mTargetNode); const auto& state = controller.mState;
                            common(state.mTiming, state.mClock); writer.integer(state.mCursor);
                            writer.floating(state.mCachedGains.mHierarchy); writer.floating(state.mCachedGains.mVelocity);
                            writer.integer(state.mSetupState);
                            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(state.mKeys.size()));
                            for (const auto& key : state.mKeys)
                            {
                                writer.floating(key.mTime); writer.floating(key.mGains.mHierarchy); writer.floating(key.mGains.mVelocity);
                            }
                        }
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pose.mNativeControllers->mVelocities.size()));
                        for (const auto& controller : pose.mNativeControllers->mVelocities)
                        {
                            writer.integer(controller.mAttachedNode); target(controller.mTargetNode);
                            writer.integer<std::uint8_t>(controller.mPrecedesBlend); const auto& state = controller.mState;
                            common(state.mTiming, state.mClock);
                            for (float value : state.mForceVector) writer.floating(value);
                            writer.floating(state.mFrameDelta);
                        }
                    }
                }
                if (mVersion >= SaveVersion::WorldRegistration)
                {
                    writer.integer<std::uint8_t>(pose.mWorldRegistration.has_value());
                    if (pose.mWorldRegistration)
                        for (const auto* records : {&pose.mWorldRegistration->mBodies, &pose.mWorldRegistration->mConstraints})
                        {
                            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(records->size()));
                            for (auto record : *records) writer.integer(record);
                        }
                }
                if (mVersion >= SaveVersion::InternalFilters)
                {
                    writer.integer<std::uint8_t>(pose.mInternalFilters.has_value());
                    if (pose.mInternalFilters)
                    {
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pose.mInternalFilters->size()));
                        for (const auto& filter : *pose.mInternalFilters)
                        {
                            writer.integer(filter.mBodyRecord);
                            writer.integer(filter.mPackedFilter);
                        }
                    }
                }
            }
        }
        if (mVersion >= SaveVersion::BlendTimeCache)
        {
            writer.integer<std::uint8_t>(mNativePhysicalBlendTimeCache.has_value());
            if (mNativePhysicalBlendTimeCache)
            {
                const auto& cache = *mNativePhysicalBlendTimeCache;
                writer.integer(cache.mCycle);
                for (float value : {cache.mStopKey, cache.mStartKey, cache.mKeyTime, cache.mResult})
                    writer.floating(value);
            }
        }
        if (mVersion >= SaveVersion::PlayerBowTimer)
        {
            writer.integer<std::uint8_t>(mNativePlayerBowTimer.has_value());
            if (mNativePlayerBowTimer)
                writer.floating(*mNativePlayerBowTimer);
        }
        if (mVersion >= SaveVersion::BowPlayback)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeBowStates.size()));
            for (const auto& [actor, bow] : mNativeBowStates)
            {
                writer.string(actor.serialize());
                writer.integer(bow.mActionId);
                writer.string(bow.mBowBase.serialize());
                writer.string(bow.mAmmoBase.serialize());
                writer.string(bow.mAnimationGroup);
                writer.floating(bow.mPlaybackRate);
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(bow.mProgress.mPhase));
                writer.floating(bow.mProgress.mSequenceOffset);
                for (float time : bow.mKeyTimes) writer.floating(time);
                writer.integer(bow.mAction);
                writer.integer<std::uint8_t>(bow.mReleaseCommitted);
                if (mVersion >= SaveVersion::BowHoldLatch) writer.integer<std::uint8_t>(bow.mPlayerHoldLatched);
            }
        }
        if (mVersion >= SaveVersion::CrimeContracts)
            Detail::CrimeBinaryWriter<BinaryWriter>{writer, mVersion}.write(mNativeCrime);
        if (mVersion >= SaveVersion::LooseWeapons)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeLooseWeapons.size()));
            for (const auto& [reference, weapon] : mNativeLooseWeapons)
            {
                writeKey(writer, reference);
                writeKey(writer, weapon.mBase);
                writer.string(weapon.mModel);
                writer.string(weapon.mAssetHash);
                writer.floating(weapon.mPhysicalScale);
                writer.integer(weapon.mSceneCollisionFlags);
                const auto writeBody = [&](const RuntimeRagdollBody& body) {
                    writer.integer(body.mRecord);
                    writer.integer(body.mNodeRecord);
                    for (float value : body.mRotation) writer.floating(value);
                    for (const auto& vector : {body.mPosition, body.mLinearVelocity, body.mAngularVelocity})
                        for (float value : vector) writer.floating(value);
                    for (const auto& vector : {body.mNativePackedVelocity->mLinear, body.mNativePackedVelocity->mAngular})
                        for (float value : vector) writer.floating(value);
                    writer.integer<std::uint8_t>(static_cast<std::uint8_t>(*body.mNativeMotion));
                };
                writeBody(weapon.mBody);
                writer.integer<std::uint8_t>(weapon.mRootLocal.has_value());
                if (weapon.mRootLocal)
                {
                    for (float value : weapon.mRootLocal->mRotation) writer.floating(value);
                    for (float value : weapon.mRootLocal->mPosition) writer.floating(value);
                    writer.floating(weapon.mRootLocal->mScale);
                }
                if (mVersion >= SaveVersion::ExtraWeaponBodies)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(weapon.mAdditionalBodies.size()));
                    for (const auto& body : weapon.mAdditionalBodies) writeBody(body);
                }
            }
        }
        if (mVersion >= SaveVersion::ActorMovement)
        {
            writer.integer<std::uint8_t>(mNativeMovement.has_value());
            if (mNativeMovement)
            {
                writer.integer<std::uint8_t>(mNativeMovement->mDiscardMovements);
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeMovement->mActors.size()));
                for (const auto& [actor, movement] : mNativeMovement->mActors)
                {
                    writeKey(writer, actor);
                    writeKey(writer, movement.mBase);
                    writeKey(writer, movement.mStandingOn);
                    for (const auto* vector : {&movement.mPosition, &movement.mPreviousPosition})
                        for (double value : *vector) writer.floating(value);
                    for (const auto* vector : {&movement.mSimulationPosition, &movement.mVelocity,
                             &movement.mPositionOffset, &movement.mInertia, &movement.mLastStuckPosition})
                        for (float value : *vector) writer.floating(value);
                    writer.integer(movement.mStuckFrames);
                    for (bool value : {movement.mOnGround, movement.mOnSlope, movement.mWalkingOnWater,
                             movement.mSkipSimulation, movement.mActive, movement.mCollisionMode,
                             movement.mCollisionBody, movement.mCanWaterWalk})
                        writer.integer<std::uint8_t>(value);
                    if (mVersion >= SaveVersion::AdjustedPosition)
                    {
                        writer.integer<std::uint8_t>(movement.mPositionAdjusted.has_value());
                        if (movement.mPositionAdjusted)
                            writer.integer<std::uint8_t>(*movement.mPositionAdjusted);
                    }
                }
            }
        }
        if (mVersion >= SaveVersion::SpokenDialogue)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mSpokenDialogueInfos.size()));
            for (const auto& info : mSpokenDialogueInfos)
                writeKey(writer, info);
        }
        if (mVersion >= SaveVersion::IgnoreFriendlyHits)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mIgnoreFriendlyHits.size()));
            for (const auto& [key, ignored] : mIgnoreFriendlyHits)
            {
                writeKey(writer, key);
                writer.integer<std::uint8_t>(ignored);
            }
        }
        if (mVersion >= SaveVersion::DispositionModifiers)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mDispositionModifiers.size()));
            for (const auto& [pair, value] : mDispositionModifiers)
            {
                writeKey(writer, pair.first);
                writeKey(writer, pair.second);
                writer.integer<std::int32_t>(value);
            }
        }
        if (mVersion >= SaveVersion::FriendHitCounters)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mFriendHitCounters.size()));
            for (const auto& [owner, entries] : mFriendHitCounters)
            {
                writeKey(writer, owner);
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(entries.size()));
                for (const auto& entry : entries)
                {
                    writeKey(writer, entry.mTarget);
                    writer.integer<std::uint16_t>(entry.mCount);
                    writer.floating(entry.mElapsed);
                }
            }
        }
        if (mVersion >= SaveVersion::CombatControllers)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mCombatControllers.size()));
            for (const auto& [owner, entries] : mCombatControllers)
            {
                writeKey(writer, owner);
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(entries.size()));
                for (const auto& entry : entries)
                {
                    writeKey(writer, entry.mTarget);
                    writer.integer<std::int32_t>(entry.mPriority);
                    writer.integer<std::uint8_t>(entry.mMarker);
                    writer.floating(entry.mValue0C);
                    writer.floating(entry.mValue10);
                }
            }
        }
        if (mVersion >= SaveVersion::FactionReactions)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mFactionReactions.size()));
            for (const auto& [pair, value] : mFactionReactions)
            {
                writeKey(writer, pair.first);
                writeKey(writer, pair.second);
                writer.integer<std::int32_t>(value);
            }
        }
        if (mVersion >= SaveVersion::BoundEquipment)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeBoundAbilities.size()));
            for (const auto& [actor, abilities] : mNativeBoundAbilities)
            {
                writeKey(writer, actor);
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(abilities.size()));
                for (const auto& ability : abilities)
                {
                    writeKey(writer, ability.mSpell);
                    writeInventory(writer, ability.mDisplacedEquipment, SaveVersion::displacedInventory(mVersion));
                    if (mVersion >= SaveVersion::BoundAbilityDuration && actor == mPlayer.mReference)
                        writer.floating(ability.mRemainingSeconds);
                }
            }
        }
        if (mVersion >= SaveVersion::TrapContacts)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeTrapContacts.size()));
            for (const auto& contact : mNativeTrapContacts)
            {
                writeKey(writer, contact.mReference);
                writer.integer(contact.mBodyRecord);
                writeKey(writer, contact.mActor);
            }
        }
        if (mVersion >= SaveVersion::SpellCasts)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeSpellCasts.size()));
            for (const auto& [actor, cast] : mNativeSpellCasts)
            {
                writeKey(writer, actor); writeKey(writer, cast.mSpell);
                writer.string(cast.mAnimationGroup);
                writer.floating(cast.mCost); writer.floating(cast.mElapsed);
                writer.floating(cast.mReleaseTime); writer.floating(cast.mDuration);
                writer.integer<std::uint8_t>(cast.mReleased);
            }
        }
        if (mVersion >= SaveVersion::MagicProjectiles)
        {
            writer.integer(mNextMagicProjectile);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeMagicProjectiles.size()));
            for (const auto& [id, projectile] : mNativeMagicProjectiles)
            {
                writer.integer(id);
                writeKey(writer, projectile.mCaster); writeKey(writer, projectile.mSource); writeKey(writer, projectile.mCell);
                writer.integer(projectile.mEffectCode); writer.floating(projectile.mMagnitude);
                for (float value : projectile.mPosition) writer.floating(value);
                for (float value : projectile.mVelocity) writer.floating(value);
                writer.floating(projectile.mDistance); writer.floating(projectile.mMaximumDistance);
                writer.string(projectile.mModel);
                if (mVersion >= SaveVersion::ProjectileTargets) writeKey(writer, projectile.mTarget);
            }
        }
        if (mVersion >= SaveVersion::DailyPackageHistory)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mDailyPackageCompletions.size()));
            for (const auto& [pair, day] : mDailyPackageCompletions)
            {
                writeKey(writer, pair.first); writeKey(writer, pair.second);
                writeCalendar(writer, day);
            }
        }
        if (mVersion >= SaveVersion::PackageWaiting)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPackageWaiting.size()));
            for (const auto& [key, waiting] : mPackageWaiting)
            {
                writeKey(writer, key);
                writer.integer<std::uint8_t>(waiting ? 1 : 0);
            }
        }
        if (mVersion >= SaveVersion::ArrowProjectiles)
        {
            writer.integer(mNextArrowProjectile);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeArrowProjectiles.size()));
            for (const auto& [id, arrow] : mNativeArrowProjectiles)
            {
                writer.integer(id);
                writeKey(writer, arrow.mCaster); writeKey(writer, arrow.mBow);
                writeKey(writer, arrow.mAmmunition); writeKey(writer, arrow.mCell);
                for (float value : arrow.mPosition) writer.floating(value);
                for (float value : arrow.mVelocity) writer.floating(value);
                writer.floating(arrow.mDamage); writer.floating(arrow.mGravityFactor);
                writer.floating(arrow.mDistance); writer.floating(arrow.mMaximumDistance);
                writer.string(arrow.mModel);
                if (mVersion >= SaveVersion::EnchantedArrows) writer.integer<std::uint8_t>(arrow.mEnchanted);
                if (mVersion >= SaveVersion::PoisonedArrows) writeKey(writer, arrow.mPoison);
            }
        }
        if (mVersion >= SaveVersion::PlayerFurniture)
        {
            writer.integer<std::uint8_t>(mNativePlayerFurniture.has_value());
            if (mNativePlayerFurniture)
            {
                const auto& seat = *mNativePlayerFurniture;
                writeKey(writer, seat.mReference); writeKey(writer, seat.mBase); writeKey(writer, seat.mCell);
                writePosition(writer, seat.mPlacement);
                writer.floating(seat.mScale);
                writer.integer(seat.mMarker); writer.integer(seat.mPhase); writer.floating(seat.mElapsed); writer.floating(seat.mLookYaw);
                writer.string(seat.mActorModel); writer.string(seat.mModelHash);
                for (const auto& hash : seat.mClipHashes) writer.string(hash);
            }
        }
        if (mVersion >= SaveVersion::QuestBookFlags)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mQuestBookFlags.size()));
            for (const auto& [base, flag] : mQuestBookFlags)
            {
                writeKey(writer, base);
                writer.integer<std::uint8_t>(flag);
            }
        }
        if (mVersion >= SaveVersion::ItemValues)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mItemValues.size()));
            for (const auto& [base, value] : mItemValues)
            {
                writeKey(writer, base);
                writer.integer<std::int32_t>(value);
            }
        }
        if (mVersion >= SaveVersion::ScriptedAbilities)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayerScriptedAbilities.size()));
            for (const auto& spell : mPlayerScriptedAbilities)
                writeKey(writer, spell);
        }
        if (mVersion >= SaveVersion::CellPublicFlags)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mCellPublicFlags.size()));
            for (const auto& [cell, flag] : mCellPublicFlags)
            {
                writeKey(writer, cell);
                writer.integer<std::uint8_t>(flag);
            }
        }
        if (mVersion >= SaveVersion::PlayerSpellOverrides)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayerSpellOverrides.size()));
            for (const auto& [spell, known] : mPlayerSpellOverrides)
            {
                writeKey(writer, spell);
                writer.integer<std::uint8_t>(known);
            }
        }
        if (mVersion >= SaveVersion::PlayerFactionFlags)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayerFactionFlags.size()));
            for (const auto& [faction, flags] : mPlayerFactionFlags)
            {
                writeKey(writer, faction);
                writer.integer(flags);
            }
        }
        if (mVersion >= SaveVersion::CellOwners)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mCellOwners.size()));
            for (const auto& [cell, owner] : mCellOwners)
            {
                writeKey(writer, cell);
                writeKey(writer, owner);
            }
        }
        if (mVersion >= SaveVersion::InteriorResets)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPendingInteriorResets.size()));
            for (const auto& cell : mPendingInteriorResets)
                writeKey(writer, cell);
        }
        if (mVersion >= SaveVersion::HiddenQuestItems)
            writer.integer<std::uint8_t>(mHidePlayerQuestItems);
        if (mVersion >= SaveVersion::CellDisplayNames)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mCellDisplayNames.size()));
            for (const auto& [cell, name] : mCellDisplayNames)
            {
                writeKey(writer, cell);
                writer.string(name);
            }
        }
        std::vector<std::uint8_t> result = writer.take();
        if (result.size() > sMaximumPayloadSize)
            throw std::runtime_error("TES4 runtime-state payload exceeds the size limit");
        return result;
    }

    RuntimeState RuntimeState::deserializeBinary(const std::vector<std::uint8_t>& data)
    {
        if (data.size() > sMaximumPayloadSize)
            throw std::runtime_error("TES4 runtime-state payload exceeds the size limit");
        BinaryReader reader(data);
        std::string magic(sMagic.size(), '\0');
        reader.bytes(magic.data(), magic.size());
        if (magic != sMagic)
            throw std::runtime_error("Invalid TES4 runtime-state magic");

        RuntimeState result;
        result.mVersion = reader.integer<std::uint32_t>();
        const std::uint8_t profile = reader.integer<std::uint8_t>();
        if (profile > static_cast<std::uint8_t>(ESM::GameProfile::Oblivion))
            throw std::runtime_error("Unknown TES4 runtime-state game profile");
        result.mProfile = static_cast<ESM::GameProfile>(profile);
        result.mNextDynamicSerial = reader.integer<std::uint64_t>();

        const std::uint32_t contentCount = reader.count();
        result.mContent.reserve(contentCount);
        for (std::uint32_t i = 0; i < contentCount; ++i)
            result.mContent.push_back({ reader.string(), reader.string() });

        result.mClock.mYear = reader.integer<std::int32_t>();
        result.mClock.mMonth = reader.integer<std::int32_t>();
        result.mClock.mDay = reader.integer<std::int32_t>();
        result.mClock.mHour = reader.float64();
        result.mClock.mTimeScale = reader.float64();

        result.mPlayer.mReference = readKey(reader);
        result.mPlayer.mCell = readKey(reader);
        result.mPlayer.mPosition = readPosition(reader);
        const std::uint32_t actorValueCount = reader.count();
        for (std::uint32_t i = 0; i < actorValueCount; ++i)
        {
            const std::string name = reader.string();
            if (!result.mPlayer.mActorValues.emplace(name, reader.float64()).second)
                throw std::runtime_error("Duplicate TES4 runtime-state player actor value");
        }
        result.mPlayer.mInventory = readInventory(reader, result.mVersion);
        if (result.mVersion >= SaveVersion::PlayerMetadata)
        {
            result.mPlayer.mName = reader.string();
            result.mPlayer.mRace = readKey(reader);
            result.mPlayer.mClass = readKey(reader);
            result.mPlayer.mBirthSign = readKey(reader);
            const std::uint8_t female = reader.integer<std::uint8_t>();
            if (female > 1)
                throw std::runtime_error("Invalid TES4 runtime-state player sex");
            result.mPlayer.mFemale = female != 0;
            result.mPlayer.mCharacterGenerationFlags = reader.integer<std::uint8_t>();
        }

        if (result.mVersion >= SaveVersion::CharacterGenerationHistory)
        {
            const auto boolean = [&] {
                const auto value = reader.integer<std::uint8_t>();
                if (value > 1) throw std::runtime_error("invalid native chargen presence flag");
                return value != 0;
            };
            if (boolean())
            {
                auto& generation = result.mPlayer.mCharacterGeneration.emplace();
                generation.mTracking = boolean();
                if (boolean())
                    for (float& value : *generation.mSkillUses) value = reader.float32();
                else generation.mSkillUses.reset();
                generation.mRecommendedClass = readKey(reader);
            }
        }

        if (result.mVersion >= SaveVersion::SkillBookHistory)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
                if (!result.mPlayer.mAwardedSkillBooks.insert(readKey(reader)).second)
                    throw std::runtime_error("Duplicate TES4 awarded skill-book base");
        }
        if (result.mVersion >= SaveVersion::PlayerAppearance)
        {
            const auto hasAppearance = reader.integer<std::uint8_t>();
            if (hasAppearance > 1)
                throw std::runtime_error("Invalid TES4 player appearance presence flag");
            if (hasAppearance)
            {
                auto& face = result.mPlayer.mAppearance.emplace();
                face.mHair = readKey(reader);
                face.mEyes = readKey(reader);
                for (auto& value : face.mHairColour)
                    value = reader.integer<std::uint8_t>();
                face.mHairLength = reader.float32();
                for (auto& value : face.mShape)
                    value = reader.float32();
                for (auto& value : face.mAsymmetry)
                    value = reader.float32();
                for (auto& value : face.mTexture)
                    value = reader.float32();
            }
        }
        const std::uint32_t globalCount = reader.count();
        for (std::uint32_t i = 0; i < globalCount; ++i)
        {
            const ESM::FormKey key = readKey(reader);
            if (!result.mGlobals.emplace(key, readValue(reader)).second)
                throw std::runtime_error("Duplicate TES4 runtime-state global");
        }

        const std::uint32_t referenceCount = reader.count();
        result.mReferences.reserve(referenceCount);
        for (std::uint32_t i = 0; i < referenceCount; ++i)
        {
            RuntimeReferenceState reference;
            reference.mKey = readKey(reader);
            reference.mBase = readKey(reader);
            reference.mCell = readKey(reader);
            const std::uint8_t enabled = reader.integer<std::uint8_t>();
            const std::uint8_t deleted = reader.integer<std::uint8_t>();
            if (enabled > 1 || deleted > 1)
                throw std::runtime_error("Invalid TES4 runtime-state reference flags");
            reference.mEnabled = enabled != 0;
            reference.mDeleted = deleted != 0;
            reference.mPosition = readPosition(reader);
            const std::uint8_t hasOwner = reader.integer<std::uint8_t>();
            if (hasOwner > 1)
                throw std::runtime_error("Invalid TES4 runtime-state owner flag");
            if (hasOwner)
                reference.mOwner = readKey(reader);
            reference.mLockLevel = reader.integer<std::int32_t>();
            reference.mInventory = readInventory(reader, result.mVersion);
            const std::uint32_t customCount = reader.count();
            for (std::uint32_t j = 0; j < customCount; ++j)
            {
                const std::string name = reader.string();
                if (!reference.mCustomState.emplace(name, readValue(reader)).second)
                    throw std::runtime_error("Duplicate TES4 runtime-state custom-state key");
            }
            if (result.mVersion >= SaveVersion::DrawState)
            {
                const auto hasDrawState = reader.integer<std::uint8_t>();
                if (hasDrawState > 1)
                    throw std::runtime_error("Invalid TES4 native actor draw state flag");
                if (hasDrawState)
                    reference.mActorDrawState = static_cast<ActorDrawState>(reader.integer<std::uint8_t>());
            }

            if (result.mVersion >= SaveVersion::PlacedItemState)
                for (auto* extra : {&reference.mItemCondition, &reference.mItemCharge})
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 loose item extra flag");
                    if (present) *extra = reader.float32();
                }
            if (result.mVersion >= SaveVersion::WeaponPoison) reference.mWeaponPoison = readKey(reader);
            if (result.mVersion >= SaveVersion::CapturedSouls) reference.mSoulLevel = reader.integer<std::uint8_t>();
            if (result.mVersion >= SaveVersion::OwnershipExtras)
                readOwnershipExtras(reader, reference.mOwnershipRank, reference.mOwnershipGlobal);
            if (result.mVersion >= SaveVersion::DropRelations)
            {
                const auto present = reader.integer<std::uint8_t>();
                if (present > 1) throw std::runtime_error("Invalid native dropper presence flag");
                if (present) reference.mDropRelations.mDropper = readDropRelationKey(reader);
                const auto listPresent = reader.integer<std::uint8_t>();
                if (listPresent > 1) throw std::runtime_error("Invalid native dropped-list presence flag");
                if (listPresent)
                {
                    auto& items = reference.mDropRelations.mItems.emplace();
                    const auto count = reader.count(); items.reserve(count);
                    for (std::uint32_t itemIndex = 0; itemIndex < count; ++itemIndex)
                        items.push_back(readDropRelationKey(reader));
                }
            }
            result.mReferences.push_back(std::move(reference));
        }

        if (result.mVersion >= SaveVersion::ScriptInstances)
        {
            result.mScriptEventSequence = reader.integer<std::uint64_t>();
            const std::uint32_t scriptCount = reader.count();
            result.mScriptInstances.reserve(scriptCount);
            for (std::uint32_t i = 0; i < scriptCount; ++i)
            {
                RuntimeScriptInstance script;
                script.mUnit = reader.string();
                script.mContext = readKey(reader);
                const std::uint8_t onLoad = reader.integer<std::uint8_t>();
                if (onLoad > 1)
                    throw std::runtime_error("Invalid TES4 runtime-state OnLoad flag");
                script.mOnLoadFired = onLoad != 0;
                const std::uint32_t localCount = reader.count();
                script.mLocals.reserve(localCount);
                for (std::uint32_t j = 0; j < localCount; ++j)
                    script.mLocals.push_back(readScriptValue(reader));
                if (result.mVersion >= SaveVersion::TimedScriptEffects)
                {
                    const auto timed = reader.integer<std::uint8_t>();
                    if (timed > 1)
                        throw std::runtime_error("Invalid TES4 timed script effect flag");
                    if (timed)
                        script.mTimedEffect = RuntimeTimedScriptEffect{ readKey(reader), reader.float64(),
                            result.mVersion >= SaveVersion::TimedEffectCaster ? readKey(reader) : ESM::FormKey{} };
                }
                result.mScriptInstances.push_back(std::move(script));
            }
            const std::uint32_t questCount = reader.count();
            result.mQuests.reserve(questCount);
            for (std::uint32_t i = 0; i < questCount; ++i)
            {
                RuntimeQuestState quest;
                quest.mQuest = readKey(reader);
                quest.mStage = reader.integer<std::int32_t>();
                const std::uint8_t flags = reader.integer<std::uint8_t>();
                if (flags > (result.mVersion >= SaveVersion::QuestCompletion ? 3 : 1))
                    throw std::runtime_error("Invalid TES4 runtime-state quest flags");
                quest.mRunning = (flags & 1) != 0;
                quest.mCompleted = (flags & 2) != 0;
                const std::uint32_t completedCount = reader.count();
                quest.mCompletedStages.reserve(completedCount);
                for (std::uint32_t j = 0; j < completedCount; ++j)
                    quest.mCompletedStages.push_back(reader.integer<std::int32_t>());
                if (result.mVersion >= SaveVersion::QuestJournal)
                {
                    const auto updateCount = reader.count();
                    quest.mJournal.reserve(updateCount);
                    for (std::uint32_t j = 0; j < updateCount; ++j)
                    {
                        auto& update = quest.mJournal.emplace_back();
                        update.mStage = reader.integer<std::int32_t>();
                        const auto unresolved = reader.integer<std::uint8_t>();
                        if (unresolved > 1)
                            throw std::runtime_error("Invalid TES4 runtime-state quest journal flag");
                        update.mUnresolved = unresolved != 0;
                        const auto entryCount = reader.count();
                        update.mEntries.reserve(entryCount);
                        for (std::uint32_t k = 0; k < entryCount; ++k)
                            update.mEntries.push_back(reader.integer<std::uint32_t>());
                    }
                }
                result.mQuests.push_back(std::move(quest));
            }
        }

        if (result.mVersion >= SaveVersion::ActorAI)
        {
            result.mAiRngState = reader.integer<std::uint64_t>();
            const std::uint32_t actorCount = reader.count();
            result.mActorAi.reserve(actorCount);
            for (std::uint32_t i = 0; i < actorCount; ++i)
            {
                RuntimeActorAiState actor;
                actor.mActor = readKey(reader);
                actor.mBase = readKey(reader);
                actor.mPackage = readKey(reader);
                actor.mScriptPackage = readKey(reader);
                actor.mTarget = readKey(reader);
                actor.mTargetBase = readKey(reader);
                actor.mCell = readKey(reader);
                actor.mPathgrid = readKey(reader);
                actor.mDoor = readKey(reader);
                actor.mDestinationCell = readKey(reader);
                actor.mLastValidCell = readKey(reader);
                actor.mActionItem = readKey(reader);
                actor.mLastTransitionDoor = readKey(reader);
                actor.mCompanionGroup = readKey(reader);
                actor.mCompanionSideWith = readKey(reader);
                actor.mMount = readKey(reader);
                actor.mRider = readKey(reader);
                const std::uint8_t hasScheduleWindow = reader.integer<std::uint8_t>();
                if (hasScheduleWindow > 1)
                    throw std::runtime_error("Invalid TES4 actor AI schedule-window flag");
                if (hasScheduleWindow)
                {
                    ScheduleWindow window;
                    window.mStart = readCalendar(reader);
                    window.mEnd = readCalendar(reader);
                    window.mDurationHours = reader.float64();
                    actor.mScheduleWindow = std::move(window);
                }
                const std::uint8_t conditionResult = reader.integer<std::uint8_t>();
                if (conditionResult > static_cast<std::uint8_t>(ConditionResult::Unsupported))
                    throw std::runtime_error("Invalid TES4 actor AI condition result");
                actor.mConditionResult = static_cast<ConditionResult>(conditionResult);
                actor.mDestinationPosition = readPosition(reader);
                actor.mLastValidPosition = readPosition(reader);
                actor.mSource = static_cast<PackageSource>(reader.integer<std::uint8_t>());
                actor.mPackageType = static_cast<AIPackageType>(reader.integer<std::uint8_t>());
                actor.mProcedure = static_cast<PackageProcedure>(reader.integer<std::uint16_t>());
                actor.mPhase = static_cast<PackagePhase>(reader.integer<std::uint8_t>());
                actor.mTier = static_cast<ProcessTier>(reader.integer<std::uint8_t>());
                actor.mBoundary = static_cast<PhaseBoundary>(reader.integer<std::uint8_t>());
                actor.mListIndex = reader.integer<std::uint32_t>();
                actor.mPathNode = reader.integer<std::uint32_t>();
                actor.mRepathAttempts = reader.integer<std::uint32_t>();
                actor.mFormationIndex = reader.integer<std::int32_t>();
                actor.mSelectionGeneration = reader.integer<std::uint64_t>();
                actor.mRouteGeneration = reader.integer<std::uint64_t>();
                actor.mTransitionGeneration = reader.integer<std::uint64_t>();
                actor.mActionTimer = reader.float32();
                actor.mDurationRemaining = reader.float32();
                actor.mNoProgressSeconds = reader.float32();
                actor.mDoorCooldown = reader.float32();
                actor.mLowProcessTimer = reader.float32();
                actor.mNextLowProcessTick = reader.float32();
                const std::uint8_t restrained = reader.integer<std::uint8_t>();
                const std::uint8_t reserved = reader.integer<std::uint8_t>();
                const std::uint8_t hasDestination = reader.integer<std::uint8_t>();
                if (restrained > 1 || reserved > 1 || hasDestination > 1)
                    throw std::runtime_error("Invalid TES4 actor AI flags");
                actor.mRestrained = restrained != 0;
                actor.mActionReserved = reserved != 0;
                actor.mHasDestination = hasDestination != 0;
                if (result.mVersion >= SaveVersion::DoorAnimation)
                {
                    const std::uint8_t doorAnimationStarted = reader.integer<std::uint8_t>();
                    if (doorAnimationStarted > 1)
                        throw std::runtime_error("Invalid TES4 actor AI door-animation flag");
                    actor.mDoorAnimationStarted = doorAnimationStarted != 0;
                }
                actor.mInterruptionReason = reader.string();
                result.mActorAi.push_back(std::move(actor));
            }

            const std::uint32_t pointCount = reader.count();
            result.mPathPoints.reserve(pointCount);
            for (std::uint32_t i = 0; i < pointCount; ++i)
            {
                RuntimePathPointState point;
                point.mPathgrid = readKey(reader);
                point.mNode = reader.integer<std::uint32_t>();
                const std::uint8_t enabled = reader.integer<std::uint8_t>();
                if (enabled > 1)
                    throw std::runtime_error("Invalid TES4 path-point overlay flag");
                point.mEnabled = enabled != 0;
                result.mPathPoints.push_back(std::move(point));
            }

            const std::uint32_t companionCount = reader.count();
            result.mCompanions.reserve(companionCount);
            for (std::uint32_t i = 0; i < companionCount; ++i)
            {
                RuntimeCompanionRelation relation;
                relation.mLeader = readKey(reader);
                relation.mMember = readKey(reader);
                relation.mGroup = readKey(reader);
                relation.mSideWith = readKey(reader);
                relation.mFormationIndex = reader.integer<std::int32_t>();
                result.mCompanions.push_back(std::move(relation));
            }

            const std::uint32_t mountCount = reader.count();
            result.mMounts.reserve(mountCount);
            for (std::uint32_t i = 0; i < mountCount; ++i)
            {
                RuntimeMountRelation relation;
                relation.mHorse = readKey(reader);
                relation.mRider = readKey(reader);
                relation.mOwner = readKey(reader);
                relation.mLastRidden = readKey(reader);
                const std::uint8_t mounted = reader.integer<std::uint8_t>();
                if (mounted > 1)
                    throw std::runtime_error("Invalid TES4 mount relation flag");
                relation.mMounted = mounted != 0;
                result.mMounts.push_back(std::move(relation));
            }

            const std::uint32_t detectionCount = reader.count();
            result.mDetectionVectors.reserve(detectionCount);
            for (std::uint32_t i = 0; i < detectionCount; ++i)
            {
                RuntimeDetectionVector vector;
                vector.mObserver = readKey(reader);
                vector.mTarget = readKey(reader);
                vector.mScore = reader.float64();
                const std::uint8_t detected = reader.integer<std::uint8_t>();
                const std::uint8_t lineOfSight = reader.integer<std::uint8_t>();
                if (detected > 1 || lineOfSight > 1)
                    throw std::runtime_error("Invalid TES4 runtime-state detection vector flags");
                vector.mDetected = detected != 0;
                vector.mLineOfSight = lineOfSight != 0;
                result.mDetectionVectors.push_back(std::move(vector));
            }
        }
        else
        {
            // Older saves did not persist an AI stream. Derive a stable seed
            // from state that already existed instead of consuming gameplay RNG.
            result.mAiRngState = result.mNextDynamicSerial == 0 ? 1 : result.mNextDynamicSerial;
        }

        if (result.mVersion >= SaveVersion::PackageEvents)
        {
            const std::uint32_t count = reader.count();
            result.mPendingPackageDone.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimePackageDoneEvent event{ readKey(reader), readKey(reader) };
                if (result.mVersion >= SaveVersion::PackageEventKind) event.mKind = static_cast<PackageEventKind>(reader.integer<std::uint8_t>());
                result.mPendingPackageDone.push_back(std::move(event));
            }
        }
        if (result.mVersion >= SaveVersion::PhysicalActions)
        {
            result.mPhysicalActions.mNext = reader.integer<std::uint64_t>();
            const auto count = reader.count();
            result.mPhysicalActions.mPending.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i)
                result.mPhysicalActions.mPending.push_back(reader.integer<std::uint64_t>());
        }
        if (result.mVersion >= SaveVersion::ActorValues)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimeActorValues actor;
                const auto nativeKey = [&reader]() {
                    const auto text = reader.string();
                    try
                    {
                        const auto key = ESM::FormKey::deserialize(text);
                        if (!key.isNull() && key.serialize() == text)
                            return key;
                    }
                    catch (const std::invalid_argument&)
                    {
                    }
                    throw std::runtime_error("Invalid or noncanonical TES4 native actor-value identity");
                };
                actor.mActor = nativeKey();
                actor.mBase = nativeKey();
                actor.mOwner = static_cast<ActorValueOwner>(reader.integer<std::uint8_t>());
                actor.mProcess = static_cast<ActorValueProcess>(reader.integer<std::uint8_t>());
                for (auto& value : actor.mValues)
                {
                    value.mBase = reader.float32();
                    const auto mask = reader.integer<std::uint8_t>();
                    if (mask > 7)
                        throw std::runtime_error("Invalid TES4 native actor-value modifier mask");
                    for (std::size_t j = 0; j < value.mModifiers.size(); ++j)
                        if (mask & (1 << j))
                            value.mModifiers[j] = reader.float32();
                }
                if (result.mVersion >= SaveVersion::KnockedState)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 native knocked byte presence");
                    if (present)
                        actor.mProcessKnockedState = reader.integer<std::int8_t>();
                }
                if (result.mVersion >= SaveVersion::ProcessAction)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 native action-code presence");
                    if (present)
                        actor.mProcessAction = reader.integer<std::int16_t>();
                }
                if (result.mVersion >= SaveVersion::AlertState)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid native alert presence");
                    if (present)
                    {
                        const auto value = reader.integer<std::uint8_t>();
                        if (value > 1) throw std::runtime_error("Invalid native alert boolean");
                        actor.mProcessAlerted = value != 0;
                    }
                }
                if (result.mVersion >= SaveVersion::Bounty)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid crime gold presence");
                    if (present)
                    {
                        actor.mBounty = CrimeBountyState{reader.float32(), reader.float32()};
                        const auto realm = reader.integer<std::uint8_t>();
                        if (realm > 1)
                            throw std::runtime_error("Invalid Player crime realm flag");
                        actor.mPlayerInShiveringIsles = realm != 0;
                    }
                }
                if (result.mVersion >= SaveVersion::Reputation)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid Player reputation presence");
                    if (present)
                    {
                        actor.mReputation.emplace();
                        actor.mReputation->mFame = reader.integer<std::int32_t>();
                        actor.mReputation->mInfamy = reader.integer<std::int32_t>();
                        const auto accumulated = reader.integer<std::uint8_t>();
                        if (accumulated > 1)
                            throw std::runtime_error("Invalid Player reputation accumulator presence");
                        actor.mReputation->mBountyAccumulator = accumulated
                            ? std::optional(reader.integer<std::int32_t>()) : std::nullopt;
                    }
                }
                if (result.mVersion >= SaveVersion::PlayerFormValues)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 player form-value presence");
                    if (present)
                    {
                        actor.mPlayerFormValues.emplace();
                        for (auto& value : *actor.mPlayerFormValues)
                            value = reader.integer<std::int32_t>();
                    }
                }
                if (result.mVersion >= SaveVersion::NonPlayerHealth)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 nonplayer form Health presence");
                    if (present)
                        actor.mNonPlayerFormHealth = reader.integer<std::int32_t>();
                }
                if (result.mVersion >= SaveVersion::PassiveAbilities)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 passive ability ownership presence");
                    if (present)
                    {
                        actor.mPassiveAbilities.emplace();
                        const auto abilityCount = reader.count();
                        for (std::uint32_t j = 0; j < abilityCount; ++j)
                        {
                            RuntimePassiveAbility ability;
                            ability.mSpell = nativeKey();
                            if (result.mVersion >= SaveVersion::PassiveSpellType)
                                ability.mSpellType = reader.integer<std::uint32_t>();
                            const auto effectCount = reader.count();
                            for (std::uint32_t k = 0; k < effectCount; ++k)
                            {
                                RuntimePassiveValueModifier effect{reader.integer<std::uint32_t>(),
                                    reader.integer<std::uint32_t>(), reader.integer<std::uint32_t>(), reader.float32()};
                                if (result.mVersion >= SaveVersion::InitialAbilityMagnitude)
                                {
                                    const auto initialPresent = reader.integer<std::uint8_t>();
                                    if (initialPresent > 1)
                                        throw std::runtime_error("Invalid TES4 passive initial magnitude presence");
                                    if (initialPresent)
                                        effect.mInitialMagnitude = reader.float32();
                                }
                                ability.mEffects.push_back(std::move(effect));
                            }
                            actor.mPassiveAbilities->push_back(std::move(ability));
                        }
                    }
                }
                if (result.mVersion >= SaveVersion::LeveledContactSpells)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 leveled contact spell presence");
                    if (present)
                    {
                        actor.mLeveledContactSpells.emplace();
                        const auto count = reader.count();
                        for (std::uint32_t j = 0; j < count; ++j)
                            actor.mLeveledContactSpells->push_back(nativeKey());
                    }
                }
                if (result.mVersion >= SaveVersion::MeleeParalysis)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                    {
                        RuntimeMeleeParalysis effect;
                        effect.mCauseAction = reader.integer<std::uint64_t>();
                        effect.mState.mDuration = reader.float32();
                        effect.mState.mElapsed = reader.float32();
                        const auto flags = reader.integer<std::uint8_t>();
                        if (flags > 7)
                            throw std::runtime_error("Invalid TES4 melee paralysis flags");
                        effect.mState.mApplied = flags & 1;
                        effect.mState.mTerminated = flags & 2;
                        effect.mState.mRemoved = flags & 4;
                        actor.mMeleeParalysis.push_back(effect);
                    }
                }
                if (result.mVersion >= SaveVersion::IngredientRestoration)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                    {
                        RuntimeIngredientRestoration effect{nativeKey(), reader.float32()};
                        if (result.mVersion >= SaveVersion::IngredientPotency)
                        {
                            effect.mMagnitude = reader.float32();
                            effect.mDuration = reader.float32();
                        }
                        if (result.mVersion >= SaveVersion::IngredientTarget) effect.mActorValue = reader.integer<std::uint8_t>();
                        actor.mIngredientRestoration.push_back(effect);
                    }
                }
                if (result.mVersion >= SaveVersion::FireWeakness)
                {
                    const auto count = reader.count();
                    for (std::uint32_t j = 0; j < count; ++j)
                        actor.mFireWeakness.push_back({nativeKey(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= SaveVersion::ScrollChameleon)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                        actor.mScrollChameleon.push_back({nativeKey(), nativeKey(), reader.float32(), reader.float32(),
                            result.mVersion >= SaveVersion::ScrollChameleonDuration ? reader.float32() : ScrollChameleonDuration});
                }
                if (result.mVersion >= SaveVersion::PotionAttributes)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                    {
                        PotionAttributeState effect{nativeKey(), reader.float32(), reader.float32(), {}};
                        const auto modifierCount = reader.count();
                        if (modifierCount > ESM4::AV::AttributeCount)
                            throw std::runtime_error("TES4 potion attribute list exceeds the size limit");
                        for (std::uint32_t k = 0; k < modifierCount; ++k)
                            effect.mModifiers.push_back({reader.integer<std::uint8_t>(), reader.float32()});
                        actor.mPotionAttributeEffects.push_back(std::move(effect));
                    }
                }
                if (result.mVersion >= SaveVersion::UsedPowers)
                {
                    const auto powerCount = reader.count();
                    for (std::uint32_t j = 0; j < powerCount; ++j)
                        actor.mUsedPowers.push_back({nativeKey(), reader.float64()});
                }
                if (result.mVersion >= SaveVersion::PotionLight)
                {
                    const auto count = reader.count();
                    for (std::uint32_t j = 0; j < count; ++j)
                        actor.mPotionLightEffects.push_back(
                            {nativeKey(), nativeKey(), reader.float32(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= SaveVersion::TimedWeaponPoison)
                {
                    const auto count = reader.count();
                    for (std::uint32_t j = 0; j < count; ++j)
                        actor.mWeaponPoisonEffects.push_back(
                            {nativeKey(), nativeKey(), reader.float32(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= SaveVersion::TimedMagic)
                {
                    const auto magicCount = reader.count();
                    for (std::uint32_t j = 0; j < magicCount; ++j)
                        actor.mTimedMagic.push_back({ nativeKey(), static_cast<MagicOrigin>(reader.integer<std::uint8_t>()),
                            reader.integer<std::uint32_t>(), reader.integer<std::uint32_t>(),
                            reader.integer<std::uint32_t>(), reader.float32(), reader.float32(), reader.float32() });
                }
                if (result.mVersion >= SaveVersion::MeleeEnchantments)
                {
                    const auto modifierCount = reader.count();
                    for (std::uint32_t j = 0; j < modifierCount; ++j)
                        actor.mMeleeEnchantmentModifiers.push_back({nativeKey(), nativeKey(),
                            reader.integer<std::uint8_t>(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= SaveVersion::SpellChameleon)
                {
                    const auto chameleonCount = reader.count();
                    for (std::uint32_t j = 0; j < chameleonCount; ++j)
                        actor.mSpellChameleon.push_back({nativeKey(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= SaveVersion::Buoyancy)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid TES4 Buoyancy presence");
                    if (present)
                        actor.mBuoyancy = RuntimeTimedSpellMagnitude{nativeKey(), reader.float32(), reader.float32()};
                }
                if (result.mVersion >= SaveVersion::FrostShell)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid TES4 Frost Shell presence");
                    if (present)
                        actor.mFrostShell = RuntimeTimedSpellMagnitude{nativeKey(), reader.float32(), reader.float32()};
                }
                if (result.mVersion >= SaveVersion::FortifyEffects)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                        actor.mFortifyEffects.push_back(
                            { nativeKey(), reader.integer<std::uint8_t>(), reader.float32(), reader.float32() });
                }
                result.mNativeActorValues.push_back(std::move(actor));
            }
        }
        if (result.mVersion >= SaveVersion::ActorBases)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimeActorBaseOverride base;
                const auto key = reader.string();
                try
                {
                    base.mBase = ESM::FormKey::deserialize(key);
                }
                catch (const std::invalid_argument&)
                {
                    throw std::runtime_error("Invalid TES4 native actor base identity");
                }
                if (base.mBase.isNull() || base.mBase.serialize() != key)
                    throw std::runtime_error("Invalid or noncanonical TES4 native actor base identity");
                base.mKind = static_cast<ActorBaseKind>(reader.integer<std::uint8_t>());
                const auto size = reader.count();
                if ((size == 0 && result.mVersion < SaveVersion::EssentialOverrides) || size > AV::Count)
                    throw std::runtime_error("Invalid TES4 native actor base value count");
                for (std::uint32_t j = 0; j < size; ++j)
                {
                    ActorBaseValueSet value;
                    value.mActorValue = reader.integer<std::uint8_t>();
                    const auto type = reader.integer<std::uint8_t>();
                    if (type == 0)
                        value.mValue = reader.integer<std::int32_t>();
                    else if (type == 1)
                        value.mValue = reader.float32();
                    else
                        throw std::runtime_error("Invalid TES4 native actor base storage type");
                    base.mValues.push_back(value);
                }
                if (result.mVersion >= SaveVersion::EssentialOverrides)
                {
                    const auto essential = reader.integer<std::uint8_t>();
                    if (essential > 2)
                        throw std::runtime_error("Invalid TES4 essential base flag");
                    if (essential) base.mEssential = essential == 2;
                }
                if (result.mVersion >= SaveVersion::FactionOverrides)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid TES4 base faction presence");
                    if (present)
                    {
                        base.mFactions.emplace();
                        const auto factionCount = reader.count();
                        for (std::uint32_t j = 0; j < factionCount; ++j)
                        {
                            const auto text = reader.string();
                            const auto faction = ESM::FormKey::deserialize(text);
                            if (!faction.isContent() || faction.serialize() != text)
                                throw std::runtime_error("Invalid or noncanonical TES4 base faction identity");
                            base.mFactions->push_back({faction, reader.integer<std::int8_t>()});
                        }
                    }
                }
                if (result.mVersion >= SaveVersion::ActorNameAndLevel)
                {
                    const auto flag = [&]() {
                        const auto raw = reader.integer<std::uint8_t>();
                        if (raw > 1) throw std::runtime_error("Invalid actor base flag");
                        return raw != 0;
                    };
                    if (flag()) base.mFullName = reader.string();
                    if (flag()) base.mLevel = RuntimeActorLevel{reader.integer<std::int16_t>(), flag(),
                        reader.integer<std::uint16_t>(), reader.integer<std::uint16_t>()};
                    if (result.mVersion >= SaveVersion::CombatStyleOverrides && flag())
                    {
                        const auto text = reader.string();
                        base.mCombatStyle = ESM::FormKey::deserialize(text);
                        if (base.mCombatStyle->serialize() != text)
                            throw std::runtime_error("Noncanonical TES4 actor combat style identity");
                    }
                    if (result.mVersion >= SaveVersion::ClassOverrides && flag())
                    {
                        const auto text = reader.string();
                        base.mClass = ESM::FormKey::deserialize(text);
                        if (base.mClass->serialize() != text)
                            throw std::runtime_error("Noncanonical TES4 actor class identity");
                    }
                }
                result.mNativeActorBases.push_back(std::move(base));
            }
        }
        if (result.mVersion >= SaveVersion::ActorLife)
        {
            const auto nativeKey = [&reader](bool nullable = false) {
                const auto text = reader.string();
                try
                {
                    const auto key = ESM::FormKey::deserialize(text);
                    if ((nullable || !key.isNull()) && key.serialize() == text)
                        return key;
                }
                catch (const std::invalid_argument&) {}
                throw std::runtime_error("Invalid or noncanonical TES4 actor lifecycle identity");
            };
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimeActorLife life;
                life.mActor = nativeKey();
                life.mBase = nativeKey();
                life.mPhase = static_cast<ActorLifePhase>(reader.integer<std::uint8_t>());
                life.mRecoveryRemaining = reader.float32();
                life.mKiller = nativeKey(true);
                result.mNativeActorLife.push_back(std::move(life));
            }
            result.mNextDeathEvent = reader.integer<std::uint64_t>();
            const auto events = reader.count();
            for (std::uint32_t i = 0; i < events; ++i)
            {
                RuntimeActorDeathEvent event{reader.integer<std::uint64_t>(), nativeKey(), nativeKey(true)};
                if (result.mVersion >= SaveVersion::CapturedSouls)
                {
                    const auto trapped = reader.integer<std::uint8_t>();
                    if (trapped > 1) throw std::runtime_error("Invalid pending soul trap flag");
                    event.mSoulTrapped = trapped != 0;
                }
                result.mPendingDeathEvents.push_back(std::move(event));
            }
        }
        if (result.mVersion >= SaveVersion::DeathCounts)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                ESM::FormKey base;
                try { base = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&)
                { throw std::runtime_error("Invalid TES4 native death count base"); }
                if (base.isNull() || base.serialize() != text)
                    throw std::runtime_error("Invalid or noncanonical TES4 native death count base");
                const auto value = reader.integer<std::uint16_t>();
                if (!result.mNativeDeathCounts.emplace(std::move(base), value).second)
                    throw std::runtime_error("Duplicate TES4 native death count base");
            }
        }
        if (result.mVersion >= SaveVersion::ActorBreath)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                ESM::FormKey actor;
                try { actor = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&)
                { throw std::runtime_error("Invalid TES4 native breath actor"); }
                if (actor.isNull() || actor.serialize() != text)
                    throw std::runtime_error("Invalid or noncanonical TES4 native breath actor");
                const float remaining = reader.float32();
                if (!result.mNativeActorBreath.emplace(std::move(actor), remaining).second)
                    throw std::runtime_error("Duplicate TES4 native breath actor");
            }
        }
        if (result.mVersion >= SaveVersion::CombatEngagements)
        {
            const auto count = reader.count();
            const auto actorKey = [&]() {
                const auto text = reader.string();
                ESM::FormKey key;
                try { key = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&)
                { throw std::runtime_error("Invalid TES4 combat actor"); }
                if (key.isNull() || key.serialize() != text)
                    throw std::runtime_error("Invalid or noncanonical TES4 combat actor");
                return key;
            };
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto first = actorKey();
                auto second = actorKey();
                if (!result.mNativeCombatEngagements.emplace(std::move(first), std::move(second)).second)
                    throw std::runtime_error("Duplicate TES4 combat engagement");
            }
        }
        if (result.mVersion >= SaveVersion::ActorClocks)
        {
            result.mNativeActorManagerTime = reader.float32();
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                ESM::FormKey actor;
                try { actor = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&)
                { throw std::runtime_error("Invalid TES4 actor clock owner"); }
                if (actor.isNull() || actor.serialize() != text)
                    throw std::runtime_error("Invalid or noncanonical TES4 actor clock owner");
                const float time = reader.float32();
                if (!result.mNativeActorUpdateTimes.emplace(std::move(actor), time).second)
                    throw std::runtime_error("Duplicate TES4 actor clock owner");
            }
        }
        if (result.mVersion >= SaveVersion::PhysicalActionOwners)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto id = reader.integer<std::uint64_t>();
                const auto text = reader.string();
                ESM::FormKey actor;
                try { actor = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&)
                { throw std::runtime_error("Invalid TES4 physical action owner"); }
                if (actor.isNull() || actor.serialize() != text)
                    throw std::runtime_error("Invalid or noncanonical TES4 physical action owner");
                if (!result.mPhysicalActionOwners.emplace(id, std::move(actor)).second)
                    throw std::runtime_error("Duplicate TES4 physical action owner identity");
            }
        }
        if (result.mVersion >= SaveVersion::MeleeStates)
        {
            const auto boolean = [&reader]() {
                const auto value = reader.integer<std::uint8_t>();
                if (value > 1) throw std::runtime_error("Invalid TES4 melee boolean");
                return value != 0;
            };
            const auto key = [&reader]() {
                const auto text = reader.string();
                ESM::FormKey value;
                try { value = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&) { throw std::runtime_error("Invalid TES4 melee key"); }
                if (value.serialize() != text) throw std::runtime_error("Noncanonical TES4 melee key");
                return value;
            };
            for (std::uint32_t i = 0, count = reader.count(); i < count; ++i)
            {
                auto actor = key();
                RuntimeMeleeState melee;
                melee.mInput.mHeldSeconds = reader.float32();
                melee.mInput.mInputHeld = boolean();
                melee.mInput.mPreferLeft = boolean();
                melee.mInput.mQueued = static_cast<MeleeQueuedStrike>(reader.integer<std::uint8_t>());
                if (result.mVersion >= SaveVersion::MeleeReleaseLatch)
                    melee.mInput.mRequireRelease = boolean();
                const auto readStrike = [&]() {
                    RuntimeMeleeStrike strike;
                    strike.mActionId = reader.integer<std::uint64_t>();
                    strike.mKind = static_cast<MeleeStrikeKind>(reader.integer<std::uint8_t>());
                    strike.mWeaponBase = key();
                    strike.mAnimationGroup = reader.string();
                    strike.mPlaybackSpeed = reader.float32();
                    strike.mAnimationTime = reader.float32();
                    strike.mContactCommitted = boolean();
                    if (result.mVersion >= SaveVersion::OrdinaryMeleePhase)
                        strike.mOrdinaryPhase = static_cast<OrdinaryMeleePhase>(reader.integer<std::uint8_t>());
                    if (result.mVersion >= SaveVersion::AnimationClocks && boolean())
                    {
                        MeleeSequenceTiming timing;
                        timing.mEasing = boolean();
                        for (auto* value : {&timing.mOffset, &timing.mEaseStart, &timing.mLastInput})
                            if (boolean()) *value = reader.float32();
                        timing.mEaseEnd = reader.float32();
                        timing.mWeightedTime = reader.float32();
                        timing.mOutputTime = reader.float32();
                        strike.mSequenceTiming = timing;
                    }
                    if (result.mVersion >= SaveVersion::PowerAttackPhase && boolean())
                        strike.mPowerPhase = static_cast<PowerMeleePhase>(reader.integer<std::uint8_t>());
                    if (result.mVersion >= SaveVersion::StrikePoses && boolean()) strike.mPoseSnapshot = readMeleePose(reader);
                    if (result.mVersion >= SaveVersion::CounterAttacks && strike.mKind == MeleeStrikeKind::Counter)
                    {
                        if (boolean())
                        {
                            RuntimeReactionRetirement span{reader.float32(), {}};
                            if (boolean()) span.mStartClock = reader.float32();
                            strike.mRetirement = span;
                        }
                        strike.mInactive = boolean();
                    }
                    return strike;
                };
                if (boolean()) melee.mStrike = readStrike();
                if (result.mVersion >= SaveVersion::MeleeIntent && boolean())
                    melee.mAiIntent = RuntimeMeleeAiIntent{key(), key()};
                if (result.mVersion >= SaveVersion::MeleeReactions && boolean())
                    melee.mReaction = readMeleeReaction(reader, result.mVersion);
                const auto readRetiring = [&]() {
                    std::vector<RuntimeRetiringMeleeSequence> retiring;
                    const auto sequences = reader.count();
                    retiring.reserve(sequences);
                    for (std::uint32_t j = 0; j < sequences; ++j)
                    {
                        RuntimeRetiringMeleeSequence sequence;
                        sequence.mContactId = reader.integer<std::uint64_t>();
                        sequence.mAnimationGroup = reader.string();
                        sequence.mAnimationTime = reader.float32();
                        auto& timing = sequence.mSequenceTiming;
                        timing.mEasing = boolean();
                        for (auto* value : {&timing.mOffset, &timing.mEaseStart, &timing.mLastInput})
                            if (boolean()) *value = reader.float32();
                        timing.mEaseEnd = reader.float32();
                        timing.mWeightedTime = reader.float32();
                        timing.mOutputTime = reader.float32();
                        sequence.mRetirement.mDuration = reader.float32();
                        if (boolean()) sequence.mRetirement.mStartClock = reader.float32();
                        retiring.push_back(std::move(sequence));
                    }
                    return retiring;
                };
                if (result.mVersion >= SaveVersion::SequenceRetirement) melee.mRetiringSequences = readRetiring();
                if (result.mVersion >= SaveVersion::FirstPersonMelee && boolean())
                {
                    RuntimeFirstPersonMeleeState firstPerson;
                    firstPerson.mClock = reader.float32();
                    if (boolean()) firstPerson.mReaction = readMeleeReaction(reader, result.mVersion);
                    if (result.mVersion >= SaveVersion::StrikePoses && boolean()) firstPerson.mStrike = readStrike();
                    if (result.mVersion >= SaveVersion::StrikePoses) firstPerson.mRetiringSequences = readRetiring();
                    melee.mFirstPerson = std::move(firstPerson);
                }
                if (result.mVersion >= SaveVersion::PassiveSequences)
                {
                    const auto readPassive = [&]() -> std::optional<RuntimePassiveMeleeSequence> {
                        switch (reader.integer<std::uint8_t>())
                        {
                            case 0: return {};
                            case 1: return RuntimePassiveMeleeSequence{readStrike()};
                            case 2: return RuntimePassiveMeleeSequence{readMeleeReaction(reader, result.mVersion)};
                            default: throw std::runtime_error("Invalid TES4 passive sequence tag");
                        }
                    };
                    melee.mPassiveSequence = readPassive();
                    if (melee.mFirstPerson) melee.mFirstPerson->mPassiveSequence = readPassive();
                }
                if (result.mVersion >= SaveVersion::HeldBlocks)
                {
                    melee.mHeldBlocks = readHeldBlocks(reader);
                    if (melee.mFirstPerson) melee.mFirstPerson->mHeldBlocks = readHeldBlocks(reader);
                }
                if (result.mVersion >= SaveVersion::Dodge && boolean())
                {
                    RuntimeBlockingDodge dodge;
                    dodge.mActionId = reader.integer<std::uint64_t>();
                    dodge.mNativeGroup = reader.integer<std::uint16_t>();
                    const auto view = [&]() {
                        RuntimeDodgeView value;
                        value.mGroup = reader.string();
                        value.mTime = reader.float32(); value.mBegin = reader.float32();
                        value.mEnd = reader.float32(); value.mRate = reader.float32();
                        return value;
                    };
                    dodge.mBody = view();
                    if (boolean()) dodge.mFirstPerson = view();
                    melee.mDodge = std::move(dodge);
                }
                if (!result.mNativeMeleeStates.emplace(std::move(actor), std::move(melee)).second)
                    throw std::runtime_error("Duplicate TES4 melee state owner");
            }
        }
        if (result.mVersion >= SaveVersion::AnimationClocks)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                ESM::FormKey actor;
                try { actor = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&) { throw std::runtime_error("Invalid TES4 native animation clock actor"); }
                if (actor.serialize() != text)
                    throw std::runtime_error("Noncanonical TES4 native animation clock actor");
                const auto clock = reader.float32();
                if (!result.mNativeAnimationClocks.emplace(std::move(actor), clock).second)
                    throw std::runtime_error("Duplicate TES4 native animation clock");
            }
        }
        if (result.mVersion >= SaveVersion::CombatRandomState)
            result.mCombatRngState = reader.integer<std::uint32_t>();
        if (result.mVersion >= SaveVersion::ActorKnockback)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                ESM::FormKey actor;
                try { actor = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&) { throw std::runtime_error("Invalid TES4 native knockback actor"); }
                if (actor.serialize() != text)
                    throw std::runtime_error("Noncanonical TES4 native knockback actor");
                TimedKnockbackState pulse;
                for (float& component : pulse.mAcceleration)
                    component = reader.float32();
                pulse.mRemaining = reader.float32();
                if (!result.mNativeActorKnockback.emplace(std::move(actor), pulse).second)
                    throw std::runtime_error("Duplicate TES4 native actor knockback");
            }
        }
        if (result.mVersion >= SaveVersion::GetUpIdles)
        {
            const auto key = [&] {
                const auto text = reader.string();
                try
                {
                    auto value = ESM::FormKey::deserialize(text);
                    if (value.serialize() != text) throw std::runtime_error("Noncanonical GetUp wire key");
                    return value;
                }
                catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
            };
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto actor = key();
                RuntimeGetUpIdle idle;
                idle.mBase = key(); idle.mIdle = key();
                idle.mActorModel = reader.string(); idle.mModel = reader.string(); idle.mAssetHash = reader.string();
                if (!result.mNativeGetUpIdles.emplace(actor, std::move(idle)).second)
                    throw std::runtime_error("Duplicate native GetUp IDLE owner");
            }
        }
        if (result.mVersion >= SaveVersion::GetUpPlayback)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                ESM::FormKey actor;
                try { actor = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
                if (actor.serialize() != text) throw std::runtime_error("Noncanonical GetUp playback owner");
                auto graph = readGetUpPlayback(reader, result.mVersion);
                if (!result.mNativeGetUpPlayback.emplace(actor, std::move(graph)).second)
                    throw std::runtime_error("Duplicate GetUp playback owner");
            }
        }
        for (int collection = 0; result.mVersion >= SaveVersion::ActorRagdolls && collection < (result.mVersion >= SaveVersion::AnimatedReferences ? 2 : 1); ++collection)
        {
            auto& graphs = collection == 0 ? result.mNativeActorRagdolls : result.mNativeAnimatedReferences;
            const auto readRagdollKey = [&] {
                const auto text = reader.string();
                ESM::FormKey key;
                try { key = ESM::FormKey::deserialize(text); }
                catch (const std::invalid_argument&) { throw std::runtime_error("Invalid TES4 ragdoll identity"); }
                if (key.serialize() != text)
                    throw std::runtime_error("Noncanonical TES4 ragdoll identity");
                return key;
            };
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto actor = readRagdollKey();
                RuntimeActorRagdoll pose;
                pose.mBase = readRagdollKey();
                pose.mModel = reader.string();
                pose.mAssetHash = reader.string();
                const auto bodies = reader.count();
                for (std::uint32_t j = 0; j < bodies; ++j)
                {
                    RuntimeRagdollBody body;
                    body.mRecord = reader.integer<std::uint32_t>();
                    body.mNodeRecord = reader.integer<std::uint32_t>();
                    for (float& value : body.mRotation)
                        value = reader.float32();
                    for (auto* vector : {&body.mPosition, &body.mLinearVelocity, &body.mAngularVelocity})
                        for (float& value : *vector)
                            value = reader.float32();
                    if (result.mVersion >= SaveVersion::PackedVelocity)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1)
                            throw std::runtime_error("Invalid TES4 packed ragdoll presence flag");
                        if (present)
                        {
                            body.mNativePackedVelocity.emplace();
                            for (auto* vector : {&body.mNativePackedVelocity->mLinear, &body.mNativePackedVelocity->mAngular})
                                for (float& value : *vector)
                                    value = reader.float32();
                        }
                    }
                    if (result.mVersion >= SaveVersion::RagdollMotion)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1)
                            throw std::runtime_error("Invalid TES4 ragdoll motion presence flag");
                        if (present)
                            body.mNativeMotion = static_cast<RuntimeRagdollMotion>(reader.integer<std::uint8_t>());
                    }
                    pose.mBodies.push_back(body);
                }
                if (result.mVersion >= SaveVersion::BlendSnapshots)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 native blend presence flag");
                    if (present)
                    {
                        const auto blendCount = reader.count();
                        if (blendCount > pose.mBodies.size())
                            throw std::runtime_error("Excessive TES4 native blend count");
                        pose.mNativeBlends.emplace();
                        for (std::uint32_t j = 0; j < blendCount; ++j)
                        {
                            RuntimeRagdollBlendState blend;
                            blend.mBodyRecord = reader.integer<std::uint32_t>();
                            blend.mCollisionFlags = reader.integer<std::uint16_t>();
                            blend.mRequestedMotion = reader.integer<std::uint32_t>();
                            blend.mHierarchyGain = reader.float32();
                            blend.mVelocityGain = reader.float32();
                            if (result.mVersion >= SaveVersion::BlendRegistration)
                            {
                                const auto hasRegistration = reader.integer<std::uint8_t>();
                                if (hasRegistration > 1)
                                    throw std::runtime_error("Invalid TES4 blend registration presence flag");
                                if (hasRegistration)
                                {
                                    const auto counter = reader.integer<std::int32_t>();
                                    const auto owner = reader.integer<std::uint8_t>();
                                    if (owner > 1) throw std::runtime_error("Invalid TES4 remembered World owner flag");
                                    blend.mRegistration = RuntimeRagdollBlendRegistration{counter, owner != 0};
                                }
                            }
                            pose.mNativeBlends->push_back(blend);
                        }
                    }
                }
                if (result.mVersion >= SaveVersion::RagdollControllers)
                {
                    const auto boolean = [&]() {
                        const auto value = reader.integer<std::uint8_t>();
                        if (value > 1) throw std::runtime_error("Invalid TES4 ragdoll controller presence or boolean");
                        return value != 0;
                    };
                    const auto target = [&]() -> std::optional<std::uint32_t> {
                        if (!boolean()) return std::nullopt;
                        return reader.integer<std::uint32_t>();
                    };
                    const auto common = [&](PhysicalBlendTiming& timing, PhysicalBlendClock& clock) {
                        timing.mFlags = reader.integer<std::uint16_t>();
                        for (auto* value : {&timing.mFrequency, &timing.mPhase, &timing.mStartKey, &timing.mStopKey,
                                &clock.mStartTime, &clock.mPreviousTime, &clock.mElapsed}) *value = reader.float32();
                    };
                    if (boolean())
                    {
                        pose.mNativeControllers.emplace();
                        const auto blendControllerCount = reader.count();
                        if (blendControllerCount > pose.mBodies.size())
                            throw std::runtime_error("Excessive TES4 authored controller count");
                        for (std::uint32_t j = 0; j < blendControllerCount; ++j)
                        {
                            RuntimeRagdollBlendController controller;
                            controller.mRecord = reader.integer<std::uint32_t>(); controller.mAttachedNode = reader.integer<std::uint32_t>();
                            controller.mTargetNode = target(); auto& state = controller.mState;
                            common(state.mTiming, state.mClock); state.mCursor = reader.integer<std::uint32_t>();
                            state.mCachedGains = {reader.float32(), reader.float32()}; state.mSetupState = reader.integer<std::uint32_t>();
                            const auto keyCount = reader.count();
                            for (std::uint32_t k = 0; k < keyCount; ++k)
                                state.mKeys.push_back({reader.float32(), {reader.float32(), reader.float32()}});
                            pose.mNativeControllers->mBlends.push_back(std::move(controller));
                        }
                        const auto velocityControllerCount = reader.count();
                        if (velocityControllerCount > pose.mBodies.size())
                            throw std::runtime_error("Excessive TES4 generated controller count");
                        for (std::uint32_t j = 0; j < velocityControllerCount; ++j)
                        {
                            RuntimeRagdollVelocityController controller;
                            controller.mAttachedNode = reader.integer<std::uint32_t>(); controller.mTargetNode = target();
                            controller.mPrecedesBlend = boolean(); auto& state = controller.mState;
                            common(state.mTiming, state.mClock);
                            for (float& value : state.mForceVector) value = reader.float32();
                            state.mFrameDelta = reader.float32();
                            pose.mNativeControllers->mVelocities.push_back(std::move(controller));
                        }
                    }
                }
                if (result.mVersion >= SaveVersion::WorldRegistration)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid TES4 World registration presence flag");
                    if (present)
                    {
                        pose.mWorldRegistration.emplace();
                        for (auto* records : {&pose.mWorldRegistration->mBodies, &pose.mWorldRegistration->mConstraints})
                        {
                            const auto registrationCount = reader.count(); records->reserve(registrationCount);
                            for (std::uint32_t j = 0; j < registrationCount; ++j) records->push_back(reader.integer<std::uint32_t>());
                        }
                    }
                }
                if (result.mVersion >= SaveVersion::InternalFilters)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid TES4 internal filter presence flag");
                    if (present)
                    {
                        const auto filterCount = reader.count();
                        if (filterCount != pose.mBodies.size())
                            throw std::runtime_error("Incomplete TES4 internal filter count");
                        pose.mInternalFilters.emplace(); pose.mInternalFilters->reserve(filterCount);
                        for (std::uint32_t j = 0; j < filterCount; ++j)
                            pose.mInternalFilters->push_back({reader.integer<std::uint32_t>(), reader.integer<std::uint32_t>()});
                    }
                }
                if (!graphs.emplace(std::move(actor), std::move(pose)).second)
                    throw std::runtime_error("Duplicate TES4 ragdoll owner");
            }
        }
        if (result.mVersion >= SaveVersion::BlendTimeCache)
        {
            const auto present = reader.integer<std::uint8_t>();
            if (present > 1)
                throw std::runtime_error("Invalid native physical cache presence marker");
            if (present)
                result.mNativePhysicalBlendTimeCache = PhysicalBlendTimeCache{reader.integer<std::uint32_t>(),
                    reader.float32(), reader.float32(), reader.float32(), reader.float32()};
        }
        if (result.mVersion >= SaveVersion::PlayerBowTimer)
        {
            const auto present = reader.integer<std::uint8_t>();
            if (present > 1)
                throw std::runtime_error("Invalid native Player bow timer presence marker");
            if (present)
                result.mNativePlayerBowTimer = reader.float32();
        }
        if (result.mVersion >= SaveVersion::BowPlayback)
        {
            const auto key = [&reader]() {
                const auto text = reader.string();
                const auto value = ESM::FormKey::deserialize(text);
                if (value.isNull() || value.serialize() != text)
                    throw std::runtime_error("Invalid TES4 canonical bow identity");
                return value;
            };
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto actor = key();
                RuntimeBowState bow;
                bow.mActionId = reader.integer<std::uint64_t>();
                bow.mBowBase = key(); bow.mAmmoBase = key();
                bow.mAnimationGroup = reader.string();
                bow.mPlaybackRate = reader.float32();
                bow.mProgress.mPhase = static_cast<BowAnimationPhase>(reader.integer<std::uint8_t>());
                bow.mProgress.mSequenceOffset = reader.float32();
                for (float& time : bow.mKeyTimes) time = reader.float32();
                bow.mAction = reader.integer<std::int16_t>();
                const auto committed = reader.integer<std::uint8_t>();
                if (committed > 1)
                    throw std::runtime_error("Invalid TES4 bow release marker");
                bow.mReleaseCommitted = committed;
                if (result.mVersion >= SaveVersion::BowHoldLatch)
                {
                    const auto latched = reader.integer<std::uint8_t>();
                    if (latched > 1) throw std::runtime_error("Invalid native Player bow hold latch");
                    bow.mPlayerHoldLatched = latched;
                }
                if (!result.mNativeBowStates.emplace(std::move(actor), std::move(bow)).second)
                    throw std::runtime_error("Duplicate TES4 bow actor");
            }
        }
        if (result.mVersion >= SaveVersion::CrimeContracts)
            Detail::CrimeBinaryReader<BinaryReader>{reader, result.mVersion}.read(result.mNativeCrime);
        if (result.mVersion >= SaveVersion::LooseWeapons)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto reference = readKey(reader);
                RuntimeLooseWeapon weapon;
                weapon.mBase = readKey(reader);
                weapon.mModel = reader.string();
                weapon.mAssetHash = reader.string();
                weapon.mPhysicalScale = reader.float32();
                weapon.mSceneCollisionFlags = reader.integer<std::uint16_t>();
                const auto readBody = [&](RuntimeRagdollBody& body) {
                    body.mRecord = reader.integer<std::uint32_t>();
                    body.mNodeRecord = reader.integer<std::uint32_t>();
                    for (float& value : body.mRotation) value = reader.float32();
                    for (auto* vector : {&body.mPosition, &body.mLinearVelocity, &body.mAngularVelocity})
                        for (float& value : *vector) value = reader.float32();
                    body.mNativePackedVelocity.emplace();
                    for (auto* vector : {&body.mNativePackedVelocity->mLinear, &body.mNativePackedVelocity->mAngular})
                        for (float& value : *vector) value = reader.float32();
                    body.mNativeMotion = static_cast<RuntimeRagdollMotion>(reader.integer<std::uint8_t>());
                };
                readBody(weapon.mBody);
                const auto root = reader.integer<std::uint8_t>();
                if (root > 1) throw std::runtime_error("Invalid TES4 loose weapon root marker");
                if (root)
                {
                    weapon.mRootLocal.emplace();
                    for (float& value : weapon.mRootLocal->mRotation) value = reader.float32();
                    for (float& value : weapon.mRootLocal->mPosition) value = reader.float32();
                    weapon.mRootLocal->mScale = reader.float32();
                }
                if (result.mVersion >= SaveVersion::ExtraWeaponBodies)
                {
                    const auto extraCount = reader.count();
                    weapon.mAdditionalBodies.resize(extraCount);
                    for (auto& body : weapon.mAdditionalBodies) readBody(body);
                }
                if (!result.mNativeLooseWeapons.emplace(std::move(reference), std::move(weapon)).second)
                    throw std::runtime_error("Duplicate TES4 loose weapon reference");
            }
        }
        if (result.mVersion >= SaveVersion::ActorMovement)
        {
            const auto boolean = [&]() {
                const auto value = reader.integer<std::uint8_t>();
                if (value > 1) throw std::runtime_error("Invalid TES4 actor movement boolean");
                return value != 0;
            };
            const auto key = [&]() {
                const auto text = reader.string();
                const auto value = ESM::FormKey::deserialize(text);
                if (value.serialize() != text) throw std::runtime_error("Noncanonical TES4 actor movement key");
                return value;
            };
            if (boolean())
            {
                auto& movement = result.mNativeMovement.emplace();
                movement.mDiscardMovements = boolean();
                const auto count = reader.count();
                std::optional<ESM::FormKey> previous;
                for (std::uint32_t i = 0; i < count; ++i)
                {
                    const auto actor = key();
                    if (previous && !(*previous < actor))
                        throw std::runtime_error("Noncanonical TES4 actor movement order");
                    previous = actor;
                    RuntimeActorMovement state;
                    state.mBase = key();
                    state.mStandingOn = key();
                    for (auto* vector : {&state.mPosition, &state.mPreviousPosition})
                        for (double& value : *vector) value = reader.float64();
                    for (auto* vector : {&state.mSimulationPosition, &state.mVelocity,
                             &state.mPositionOffset, &state.mInertia, &state.mLastStuckPosition})
                        for (float& value : *vector) value = reader.float32();
                    state.mStuckFrames = reader.integer<std::uint32_t>();
                    for (bool* value : {&state.mOnGround, &state.mOnSlope, &state.mWalkingOnWater,
                             &state.mSkipSimulation, &state.mActive, &state.mCollisionMode,
                             &state.mCollisionBody, &state.mCanWaterWalk})
                        *value = boolean();
                    if (result.mVersion >= SaveVersion::AdjustedPosition && boolean()) state.mPositionAdjusted = boolean();
                    movement.mActors.emplace(actor, std::move(state));
                }
            }
        }
        if (result.mVersion >= SaveVersion::SpokenDialogue)
        {
            const auto count = reader.count();
            std::optional<ESM::FormKey> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                const auto info = ESM::FormKey::deserialize(text);
                if (info.isNull() || info.serialize() != text || (previous && !(*previous < info)))
                    throw std::runtime_error("Noncanonical spoken dialogue INFO history");
                result.mSpokenDialogueInfos.insert(info);
                previous = info;
            }
        }
        if (result.mVersion >= SaveVersion::IgnoreFriendlyHits)
        {
            const auto count = reader.count();
            std::optional<ESM::FormKey> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                const auto key = ESM::FormKey::deserialize(text);
                if (key.isNull() || key.serialize() != text || (previous && !(*previous < key)))
                    throw std::runtime_error("Noncanonical friendly-hit reference flags");
                const auto ignored = reader.integer<std::uint8_t>();
                if (ignored > 1)
                    throw std::runtime_error("Invalid friendly-hit reference boolean");
                result.mIgnoreFriendlyHits.emplace(key, ignored != 0);
                previous = key;
            }
        }
        if (result.mVersion >= SaveVersion::DispositionModifiers)
        {
            const auto count = reader.count();
            std::optional<std::pair<ESM::FormKey, ESM::FormKey>> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto actorText = reader.string();
                const auto targetText = reader.string();
                const auto pair = std::pair{ESM::FormKey::deserialize(actorText), ESM::FormKey::deserialize(targetText)};
                if (pair.first.isNull() || pair.second.isNull() || pair.first.serialize() != actorText
                    || pair.second.serialize() != targetText || (previous && !(*previous < pair)))
                    throw std::runtime_error("Noncanonical disposition modifier map");
                result.mDispositionModifiers.emplace(pair, reader.integer<std::int32_t>());
                previous = pair;
            }
        }
        if (result.mVersion >= SaveVersion::FriendHitCounters)
        {
            const auto count = reader.count();
            std::optional<ESM::FormKey> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                const auto owner = ESM::FormKey::deserialize(text);
                if (owner.isNull() || owner.serialize() != text || (previous && !(*previous < owner)))
                    throw std::runtime_error("Noncanonical friend-hit owner map");
                const auto size = reader.count();
                std::vector<FriendHitEntry> entries;
                entries.reserve(size);
                for (std::uint32_t j = 0; j < size; ++j)
                {
                    const auto targetText = reader.string();
                    const auto target = ESM::FormKey::deserialize(targetText);
                    if (target.isNull() || target.serialize() != targetText)
                        throw std::runtime_error("Noncanonical friend-hit target identity");
                    const auto hits = reader.integer<std::uint16_t>();
                    entries.push_back({target, hits, reader.float32()});
                }
                result.mFriendHitCounters.emplace(owner, std::move(entries));
                previous = owner;
            }
        }
        if (result.mVersion >= SaveVersion::CombatControllers)
        {
            const auto count = reader.count();
            std::optional<ESM::FormKey> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto text = reader.string();
                const auto owner = ESM::FormKey::deserialize(text);
                if (owner.isNull() || owner.serialize() != text || (previous && !(*previous < owner)))
                    throw std::runtime_error("Noncanonical combat-controller owner map");
                const auto size = reader.count();
                std::vector<CombatControllerTarget> entries;
                entries.reserve(size);
                for (std::uint32_t j = 0; j < size; ++j)
                {
                    const auto targetText = reader.string();
                    const auto target = ESM::FormKey::deserialize(targetText);
                    if (target.isNull() || target.serialize() != targetText)
                        throw std::runtime_error("Noncanonical combat-controller target identity");
                    const auto priority = reader.integer<std::int32_t>();
                    const auto marker = reader.integer<std::uint8_t>();
                    const auto value0C = reader.float32();
                    entries.push_back({target, priority, marker, value0C, reader.float32()});
                }
                result.mCombatControllers.emplace(owner, std::move(entries));
                previous = owner;
            }
        }
        if (result.mVersion >= SaveVersion::FactionReactions)
        {
            const auto count = reader.count();
            std::optional<std::pair<ESM::FormKey, ESM::FormKey>> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto from = reader.string();
                const auto to = reader.string();
                const auto pair = std::pair{ESM::FormKey::deserialize(from), ESM::FormKey::deserialize(to)};
                if (!pair.first.isContent() || !pair.second.isContent() || pair.first.serialize() != from
                    || pair.second.serialize() != to || (previous && !(*previous < pair)))
                    throw std::runtime_error("Noncanonical faction reaction map");
                result.mFactionReactions.emplace(pair, reader.integer<std::int32_t>());
                previous = pair;
            }
        }
        if (result.mVersion >= SaveVersion::BoundEquipment)
        {
            const auto count = reader.count();
            std::optional<ESM::FormKey> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto actor = readKey(reader);
                if (previous && !( *previous < actor)) throw std::runtime_error("Noncanonical bound ability owners");
                previous = actor;
                std::vector<RuntimeBoundAbility> abilities;
                const auto size = reader.count();
                for (std::uint32_t j = 0; j < size; ++j)
                {
                    const auto spell = readKey(reader);
                    abilities.push_back({spell, readInventory(reader, SaveVersion::displacedInventory(result.mVersion))});
                    if (result.mVersion >= SaveVersion::BoundAbilityDuration && actor == result.mPlayer.mReference)
                        abilities.back().mRemainingSeconds = reader.float64();
                }
                result.mNativeBoundAbilities.emplace(actor, std::move(abilities));
            }
        }
        if (result.mVersion >= SaveVersion::TrapContacts)
        {
            const auto count = reader.count();
            std::optional<RuntimeTrapContact> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimeTrapContact contact{readKey(reader), reader.integer<std::uint32_t>(), readKey(reader)};
                if (previous && !(*previous < contact))
                    throw std::runtime_error("Noncanonical trap contact list");
                previous = contact;
                result.mNativeTrapContacts.insert(std::move(contact));
            }
        }
        if (result.mVersion >= SaveVersion::SpellCasts)
        {
            const auto count = reader.count();
            std::optional<ESM::FormKey> previous;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto actor = readKey(reader);
                if (previous && !(*previous < actor))
                    throw std::runtime_error("Noncanonical native spell cast owners");
                previous = actor;
                SpellCastState cast;
                cast.mSpell = readKey(reader); cast.mAnimationGroup = reader.string();
                cast.mCost = reader.float32(); cast.mElapsed = reader.float32();
                cast.mReleaseTime = reader.float32(); cast.mDuration = reader.float32();
                const auto released = reader.integer<std::uint8_t>();
                if (released > 1) throw std::runtime_error("Invalid native spell release flag");
                cast.mReleased = released;
                result.mNativeSpellCasts.emplace(std::move(actor), std::move(cast));
            }
        }
        if (result.mVersion >= SaveVersion::MagicProjectiles)
        {
            result.mNextMagicProjectile = reader.integer<std::uint64_t>();
            const auto count = reader.count();
            std::uint64_t previous = 0;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto id = reader.integer<std::uint64_t>();
                if (id <= previous) throw std::runtime_error("Noncanonical native magic projectile serials");
                previous = id;
                MagicProjectileState projectile;
                projectile.mCaster = readKey(reader); projectile.mSource = readKey(reader); projectile.mCell = readKey(reader);
                projectile.mEffectCode = reader.integer<std::uint32_t>(); projectile.mMagnitude = reader.float32();
                for (float& value : projectile.mPosition) value = reader.float32();
                for (float& value : projectile.mVelocity) value = reader.float32();
                projectile.mDistance = reader.float32(); projectile.mMaximumDistance = reader.float32();
                projectile.mModel = reader.string();
                if (result.mVersion >= SaveVersion::ProjectileTargets) projectile.mTarget = readKey(reader);
                result.mNativeMagicProjectiles.emplace(id, std::move(projectile));
            }
        }
        if (result.mVersion >= SaveVersion::DailyPackageHistory)
        {
            std::pair<ESM::FormKey, ESM::FormKey> previous;
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto actor = readKey(reader);
                const auto package = readKey(reader);
                const auto pair = std::make_pair(actor, package);
                if (i && !(previous < pair))
                    throw std::runtime_error("Noncanonical daily package completion identities");
                previous = pair;
                result.mDailyPackageCompletions.emplace(pair, readCalendar(reader));
            }
        }
        if (result.mVersion >= SaveVersion::PackageWaiting)
        {
            ESM::FormKey previous;
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto key = readKey(reader);
                const auto waiting = reader.integer<std::uint8_t>();
                if ((i && !(previous < key)) || waiting > 1)
                    throw std::runtime_error("Noncanonical package waiting overrides");
                previous = key;
                result.mPackageWaiting.emplace(key, waiting != 0);
            }
        }
        if (result.mVersion >= SaveVersion::ArrowProjectiles)
        {
            result.mNextArrowProjectile = reader.integer<std::uint64_t>();
            const auto count = reader.count();
            std::uint64_t previous = 0;
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto id = reader.integer<std::uint64_t>();
                if (id <= previous) throw std::runtime_error("Noncanonical native arrow serials");
                previous = id;
                ArrowProjectileState arrow;
                arrow.mCaster = readKey(reader); arrow.mBow = readKey(reader);
                arrow.mAmmunition = readKey(reader); arrow.mCell = readKey(reader);
                for (float& value : arrow.mPosition) value = reader.float32();
                for (float& value : arrow.mVelocity) value = reader.float32();
                arrow.mDamage = reader.float32(); arrow.mGravityFactor = reader.float32();
                arrow.mDistance = reader.float32(); arrow.mMaximumDistance = reader.float32();
                arrow.mModel = reader.string();
                if (result.mVersion >= SaveVersion::EnchantedArrows)
                {
                    const auto charged = reader.integer<std::uint8_t>();
                    if (charged > 1) throw std::runtime_error("Invalid charged arrow flag");
                    arrow.mEnchanted = charged != 0;
                }
                if (result.mVersion >= SaveVersion::PoisonedArrows) arrow.mPoison = readKey(reader);
                result.mNativeArrowProjectiles.emplace(id, std::move(arrow));
            }
        }
        if (result.mVersion >= SaveVersion::PlayerFurniture)
        {
            const auto present = reader.integer<std::uint8_t>();
            if (present > 1) throw std::runtime_error("Invalid Player furniture presence flag");
            if (present)
            {
                auto& seat = result.mNativePlayerFurniture.emplace();
                seat.mReference = readKey(reader); seat.mBase = readKey(reader); seat.mCell = readKey(reader);
                seat.mPlacement = readPosition(reader);
                seat.mScale = reader.float32();
                seat.mMarker = reader.integer<std::uint8_t>(); seat.mPhase = reader.integer<std::uint8_t>();
                seat.mElapsed = reader.float32(); seat.mLookYaw = reader.float32(); seat.mActorModel = reader.string(); seat.mModelHash = reader.string();
                for (auto& hash : seat.mClipHashes) hash = reader.string();
            }
        }
        if (result.mVersion >= SaveVersion::QuestBookFlags)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto base = readKey(reader);
                const auto flag = reader.integer<std::uint8_t>();
                if (flag > 1 || (i && !(result.mQuestBookFlags.rbegin()->first < base)))
                    throw std::runtime_error("Noncanonical quest book override");
                result.mQuestBookFlags.emplace_hint(result.mQuestBookFlags.end(), std::move(base), flag != 0);
            }
        }
        if (result.mVersion >= SaveVersion::ItemValues)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto base = readKey(reader);
                if (i && !(result.mItemValues.rbegin()->first < base))
                    throw std::runtime_error("Noncanonical item value override");
                result.mItemValues.emplace_hint(result.mItemValues.end(), std::move(base), reader.integer<std::int32_t>());
            }
        }
        if (result.mVersion >= SaveVersion::ScriptedAbilities)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto spell = readKey(reader);
                if (i && !(*result.mPlayerScriptedAbilities.rbegin() < spell))
                    throw std::runtime_error("Noncanonical player scripted ability order");
                result.mPlayerScriptedAbilities.emplace_hint(result.mPlayerScriptedAbilities.end(), std::move(spell));
            }
        }
        if (result.mVersion >= SaveVersion::CellPublicFlags)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto cell = readKey(reader);
                const auto flag = reader.integer<std::uint8_t>();
                if (flag > 1 || (i && !(result.mCellPublicFlags.rbegin()->first < cell)))
                    throw std::runtime_error("Noncanonical cell public override");
                result.mCellPublicFlags.emplace_hint(result.mCellPublicFlags.end(), std::move(cell), flag != 0);
            }
        }
        if (result.mVersion >= SaveVersion::PlayerSpellOverrides)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto spell = readKey(reader);
                const auto known = reader.integer<std::uint8_t>();
                if (known > 1 || (i && !(result.mPlayerSpellOverrides.rbegin()->first < spell)))
                    throw std::runtime_error("Noncanonical player spell override");
                result.mPlayerSpellOverrides.emplace_hint(result.mPlayerSpellOverrides.end(), std::move(spell), known != 0);
            }
        }
        if (result.mVersion >= SaveVersion::PlayerFactionFlags)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto faction = readKey(reader);
                const auto flags = reader.integer<std::uint8_t>();
                if (i && !(result.mPlayerFactionFlags.rbegin()->first < faction))
                    throw std::runtime_error("Noncanonical player faction flag order");
                result.mPlayerFactionFlags.emplace_hint(result.mPlayerFactionFlags.end(), std::move(faction), flags);
            }
        }
        if (result.mVersion >= SaveVersion::CellOwners)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto cell = readKey(reader);
                auto owner = readKey(reader);
                if (i && !(result.mCellOwners.rbegin()->first < cell))
                    throw std::runtime_error("Noncanonical cell owner override order");
                result.mCellOwners.emplace_hint(result.mCellOwners.end(), std::move(cell), std::move(owner));
            }
        }
        if (result.mVersion >= SaveVersion::InteriorResets)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto cell = readKey(reader);
                if (i && !(*result.mPendingInteriorResets.rbegin() < cell))
                    throw std::runtime_error("Noncanonical pending interior reset order");
                result.mPendingInteriorResets.emplace_hint(result.mPendingInteriorResets.end(), std::move(cell));
            }
        }
        if (result.mVersion >= SaveVersion::HiddenQuestItems)
        {
            const auto hidden = reader.integer<std::uint8_t>();
            if (hidden > 1)
                throw std::runtime_error("Invalid hidden quest items flag");
            result.mHidePlayerQuestItems = hidden != 0;
        }
        if (result.mVersion >= SaveVersion::CellDisplayNames)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto cell = readKey(reader);
                auto name = reader.string();
                if (i && !(result.mCellDisplayNames.rbegin()->first < cell))
                    throw std::runtime_error("Noncanonical cell display name override order");
                result.mCellDisplayNames.emplace_hint(result.mCellDisplayNames.end(), std::move(cell), std::move(name));
            }
        }
        if (!reader.eof())
            throw std::runtime_error("TES4 runtime-state payload has trailing data");
        result.validate();
        return result;
    }

    void RuntimeState::save(ESM::ESMWriter& writer) const
    {
        const std::vector<std::uint8_t> payload = serializeBinary();
        writer.writeHNT("VERS", mVersion);
        for (std::size_t offset = 0; offset < payload.size(); offset += sChunkSize)
        {
            const std::size_t size = std::min(sChunkSize, payload.size() - offset);
            writer.startSubRecord("DATA");
            writer.write(reinterpret_cast<const char*>(payload.data() + offset), size);
            writer.endRecord("DATA");
        }
    }

    void RuntimeState::load(ESM::ESMReader& reader)
    {
        std::uint32_t version = 0;
        reader.getHNT(version, "VERS");
        std::vector<std::uint8_t> payload;
        while (reader.isNextSub("DATA"))
        {
            reader.getSubHeader();
            const std::size_t size = reader.getSubSize();
            if (size > sMaximumPayloadSize - payload.size())
                throw std::runtime_error("TES4 runtime-state payload exceeds the size limit");
            const std::size_t offset = payload.size();
            payload.resize(offset + size);
            reader.getExact(payload.data() + offset, size);
        }
        RuntimeState parsed = deserializeBinary(payload);
        if (parsed.mVersion != version)
            throw std::runtime_error("TES4 runtime-state record version does not match its payload");
        *this = std::move(parsed);
    }

    std::vector<std::string> RuntimeState::getMissingContentFiles(
        const std::vector<std::string>& currentContent) const
    {
        std::set<std::string> current;
        for (const std::string& value : currentContent)
            current.insert(ESM::normalizePluginName(value));
        std::vector<std::string> result;
        for (const RuntimeContentIdentity& content : mContent)
        {
            const std::string normalized = ESM::normalizePluginName(content.mPlugin);
            if (!current.contains(normalized))
                result.push_back(normalized);
        }
        return result;
    }

    void RuntimeState::validateContent(const std::vector<RuntimeContentIdentity>& currentContent) const
    {
        std::map<std::string, std::string, std::less<>> current;
        for (const RuntimeContentIdentity& content : currentContent)
        {
            const std::string plugin = ESM::normalizePluginName(content.mPlugin);
            if (!current.emplace(plugin, content.mFingerprint).second)
                throw std::runtime_error("Duplicate current TES4 content identity: " + plugin);
        }
        for (const RuntimeContentIdentity& saved : mContent)
        {
            const std::string plugin = ESM::normalizePluginName(saved.mPlugin);
            const auto found = current.find(plugin);
            if (found == current.end())
                throw std::runtime_error("TES4 runtime state requires missing content file " + plugin);
            if (found->second != saved.mFingerprint)
                throw std::runtime_error("TES4 runtime state content fingerprint mismatch for " + plugin
                    + ": saved " + saved.mFingerprint + ", current " + found->second);
        }
    }

    std::string RuntimeState::canonicalJson() const
    {
        validate();
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << "{\"schema_version\":" << mVersion << ",\"profile\":\"oblivion\",\"next_dynamic_serial\":"
               << mNextDynamicSerial << ",\"content\":[";
        for (std::size_t i = 0; i < mContent.size(); ++i)
        {
            if (i)
                stream << ',';
            stream << "{\"plugin\":\"" << escapeJson(ESM::normalizePluginName(mContent[i].mPlugin))
                   << "\",\"fingerprint\":\"" << escapeJson(mContent[i].mFingerprint) << "\"}";
        }
        stream << "],\"clock\":{\"year\":" << mClock.mYear << ",\"month\":" << mClock.mMonth
               << ",\"day\":" << mClock.mDay << ",\"hour\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << mClock.mHour
               << ",\"time_scale\":" << mClock.mTimeScale << "},\"player\":{\"reference\":\""
               << escapeJson(mPlayer.mReference.serialize()) << "\",\"cell\":\""
               << escapeJson(mPlayer.mCell.serialize()) << "\",\"position\":";
        writeJsonPosition(stream, mPlayer.mPosition);
        stream << ",\"actor_values\":{";
        std::size_t index = 0;
        for (const auto& [name, value] : mPlayer.mActorValues)
            stream << (index++ ? "," : "") << '"' << escapeJson(name) << "\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
        stream << "},\"inventory\":";
        writeJsonInventory(stream, mPlayer.mInventory, mVersion);
        if (mVersion >= SaveVersion::PlayerMetadata)
            stream << ",\"name\":\"" << escapeJson(mPlayer.mName) << "\",\"race\":\""
                   << escapeJson(mPlayer.mRace.serialize()) << "\",\"class\":\""
                   << escapeJson(mPlayer.mClass.serialize()) << "\",\"birthsign\":\""
                   << escapeJson(mPlayer.mBirthSign.serialize()) << "\",\"female\":"
                   << (mPlayer.mFemale ? "true" : "false") << ",\"character_generation_flags\":"
                   << static_cast<unsigned>(mPlayer.mCharacterGenerationFlags);
        if (mPlayer.mCharacterGeneration)
        {
            const auto& generation = *mPlayer.mCharacterGeneration;
            stream << ",\"character_generation\":{\"tracking\":" << (generation.mTracking ? "true" : "false")
                   << ",\"skill_uses\":";
            if (!generation.mSkillUses) stream << "null";
            else
            {
                stream << '[';
                for (std::size_t i = 0; i < generation.mSkillUses->size(); ++i)
                    stream << (i ? "," : "") << std::setprecision(std::numeric_limits<double>::max_digits10) << (*generation.mSkillUses)[i];
                stream << ']';
            }
            stream << ",\"recommended_class\":\"" << escapeJson(generation.mRecommendedClass.serialize()) << "\"}";
        }
        if (mPlayer.mAppearance)
        {
            const auto& face = *mPlayer.mAppearance;
            stream << ",\"appearance\":{\"hair\":\"" << escapeJson(face.mHair.serialize())
                   << "\",\"eyes\":\"" << escapeJson(face.mEyes.serialize()) << "\""
                   << std::setprecision(std::numeric_limits<double>::max_digits10)
                   << ",\"hair_length\":" << face.mHairLength;
            const auto array = [&](std::string_view key, const auto& values) {
                stream << ",\"" << key << "\":[";
                for (std::size_t i = 0; i < values.size(); ++i)
                    stream << (i ? "," : "") << +values[i];
                stream << ']';
            };
            array("hair_colour", face.mHairColour);
            array("shape", face.mShape);
            array("asymmetry", face.mAsymmetry);
            array("texture", face.mTexture);
            stream << '}';
        }
        if (!mPlayer.mAwardedSkillBooks.empty())
        {
            stream << ",\"awarded_skill_books\":[";
            bool first = true;
            for (const auto& book : mPlayer.mAwardedSkillBooks)
            {
                if (!first) stream << ',';
                first = false;
                stream << '"' << escapeJson(book.serialize()) << '"';
            }
            stream << ']';
        }
        stream << "},\"globals\":{";
        index = 0;
        for (const auto& [key, value] : mGlobals)
        {
            stream << (index++ ? "," : "") << '"' << escapeJson(key.serialize()) << "\":";
            writeJsonValue(stream, value);
        }
        stream << "},\"references\":[";
        for (std::size_t i = 0; i < mReferences.size(); ++i)
        {
            const RuntimeReferenceState& reference = mReferences[i];
            if (i)
                stream << ',';
            stream << "{\"key\":\"" << escapeJson(reference.mKey.serialize()) << "\",\"base\":\""
                   << escapeJson(reference.mBase.serialize()) << "\",\"cell\":\""
                   << escapeJson(reference.mCell.serialize()) << "\",\"enabled\":"
                   << (reference.mEnabled ? "true" : "false") << ",\"deleted\":"
                   << (reference.mDeleted ? "true" : "false") << ",\"position\":";
            writeJsonPosition(stream, reference.mPosition);
            stream << ",\"owner\":";
            if (reference.mOwner)
                stream << '"' << escapeJson(reference.mOwner->serialize()) << '"';
            else
                stream << "null";
            stream << ",\"lock_level\":" << reference.mLockLevel << ",\"inventory\":";
            writeJsonInventory(stream, reference.mInventory, mVersion);
            stream << ",\"custom_state\":{";
            index = 0;
            for (const auto& [name, value] : reference.mCustomState)
            {
                stream << (index++ ? "," : "") << '"' << escapeJson(name) << "\":";
                writeJsonValue(stream, value);
            }
            stream << '}';
            if (mVersion >= SaveVersion::DrawState)
            {
                stream << ",\"actor_draw_state\":";
                if (reference.mActorDrawState)
                    stream << static_cast<unsigned>(*reference.mActorDrawState);
                else
                    stream << "null";
            }

            if (mVersion >= SaveVersion::PlacedItemState)
            {
                stream << ",\"item_condition\":";
                if (reference.mItemCondition)
                {
                    if (*reference.mItemCondition == 0 && std::signbit(*reference.mItemCondition)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << *reference.mItemCondition;
                }
                else stream << "null";
                stream << ",\"item_charge\":";
                if (reference.mItemCharge)
                {
                    if (*reference.mItemCharge == 0 && std::signbit(*reference.mItemCharge)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << *reference.mItemCharge;
                }
                else stream << "null";
            }
            if (mVersion >= SaveVersion::WeaponPoison)
            {
                stream << ",\"weapon_poison\":";
                if (reference.mWeaponPoison.isNull()) stream << "null";
                else stream << '"' << escapeJson(reference.mWeaponPoison.serialize()) << '"';
            }
            if (reference.mSoulLevel) stream << ",\"soul_level\":" << unsigned(reference.mSoulLevel);
            if (mVersion >= SaveVersion::OwnershipExtras)
                writeJsonOwnershipExtras(stream, reference.mOwnershipRank, reference.mOwnershipGlobal);
            if (mVersion >= SaveVersion::DropRelations)
            {
                const auto& relations = reference.mDropRelations;
                stream << ",\"dropper\":";
                if (relations.mDropper) stream << '"' << escapeJson(relations.mDropper->serialize()) << '"';
                else stream << "null";
                stream << ",\"dropped_items\":";
                if (relations.mItems)
                {
                    stream << '[';
                    for (std::size_t j = 0; j < relations.mItems->size(); ++j)
                    {
                        if (j) stream << ',';
                        stream << '"' << escapeJson((*relations.mItems)[j].serialize()) << '"';
                    }
                    stream << ']';
                }
                else stream << "null";
            }
            stream << '}';
        }
        stream << "],\"script_event_sequence\":" << mScriptEventSequence << ",\"script_instances\":[";
        for (std::size_t i = 0; i < mScriptInstances.size(); ++i)
        {
            const RuntimeScriptInstance& script = mScriptInstances[i];
            if (i)
                stream << ',';
            stream << "{\"unit\":\"" << escapeJson(script.mUnit) << "\",\"context\":\""
                   << escapeJson(script.mContext.serialize()) << "\",\"on_load_fired\":"
                   << (script.mOnLoadFired ? "true" : "false") << ",\"locals\":[";
            for (std::size_t j = 0; j < script.mLocals.size(); ++j)
            {
                if (j)
                    stream << ',';
                writeJsonScriptValue(stream, script.mLocals[j]);
            }
            stream << ']';
            if (const auto& effect = script.mTimedEffect)
            {
                stream << ",\"timed_effect\":{\"source\":\"" << escapeJson(effect->mSource.serialize()) << "\"";
                if (!effect->mCaster.isNull())
                    stream << ",\"caster\":\"" << escapeJson(effect->mCaster.serialize()) << "\"";
                stream << ",\"remaining_seconds\":" << effect->mRemainingSeconds << '}';
            }
            stream << '}';
        }
        stream << "],\"quests\":[";
        for (std::size_t i = 0; i < mQuests.size(); ++i)
        {
            const RuntimeQuestState& quest = mQuests[i];
            if (i)
                stream << ',';
            stream << "{\"quest\":\"" << escapeJson(quest.mQuest.serialize()) << "\",\"stage\":"
                   << quest.mStage << ",\"running\":" << (quest.mRunning ? "true" : "false")
                   << ",\"completed_stages\":[";
            for (std::size_t j = 0; j < quest.mCompletedStages.size(); ++j)
                stream << (j ? "," : "") << quest.mCompletedStages[j];
            stream << ']';
            if (quest.mCompleted)
                stream << ",\"completed\":true";
            if (mVersion >= SaveVersion::QuestJournal && !quest.mJournal.empty())
            {
                stream << ",\"journal\":[";
                for (std::size_t j = 0; j < quest.mJournal.size(); ++j)
                {
                    const auto& update = quest.mJournal[j];
                    stream << (j ? "," : "") << "{\"stage\":" << update.mStage
                           << ",\"unresolved\":" << (update.mUnresolved ? "true" : "false") << ",\"entries\":[";
                    for (std::size_t k = 0; k < update.mEntries.size(); ++k)
                        stream << (k ? "," : "") << update.mEntries[k];
                    stream << "]}";
                }
                stream << ']';
            }
            stream << '}';
        }
        stream << "]";
        if (mVersion >= SaveVersion::ActorAI)
        {
            stream << ",\"ai_rng_state\":" << mAiRngState << ",\"actor_ai\":[";
            std::vector<RuntimeActorAiState> actors = mActorAi;
            std::sort(actors.begin(), actors.end(), [](const auto& left, const auto& right) {
                return left.mActor < right.mActor;
            });
            for (std::size_t i = 0; i < actors.size(); ++i)
            {
                const RuntimeActorAiState& actor = actors[i];
                if (i)
                    stream << ',';
                stream << "{\"actor\":\"" << escapeJson(actor.mActor.serialize()) << "\",\"base\":\""
                       << escapeJson(actor.mBase.serialize()) << "\",\"package\":\""
                       << escapeJson(actor.mPackage.serialize()) << "\",\"script_package\":\""
                       << escapeJson(actor.mScriptPackage.serialize())
                       << "\",\"target\":\""
                       << escapeJson(actor.mTarget.serialize()) << "\",\"target_base\":\""
                       << escapeJson(actor.mTargetBase.serialize()) << "\",\"cell\":\""
                       << escapeJson(actor.mCell.serialize()) << "\",\"pathgrid\":\""
                       << escapeJson(actor.mPathgrid.serialize()) << "\",\"door\":\""
                       << escapeJson(actor.mDoor.serialize()) << "\",\"destination_cell\":\""
                       << escapeJson(actor.mDestinationCell.serialize()) << "\",\"destination_position\":";
                writeJsonPosition(stream, actor.mDestinationPosition);
                stream << ",\"last_valid_cell\":\"" << escapeJson(actor.mLastValidCell.serialize())
                       << "\",\"last_valid_position\":";
                writeJsonPosition(stream, actor.mLastValidPosition);
                stream << ",\"action_item\":\"" << escapeJson(actor.mActionItem.serialize())
                       << "\",\"last_transition_door\":\""
                       << escapeJson(actor.mLastTransitionDoor.serialize()) << "\",\"companion_group\":\""
                       << escapeJson(actor.mCompanionGroup.serialize()) << "\",\"companion_side_with\":\""
                       << escapeJson(actor.mCompanionSideWith.serialize()) << "\",\"mount\":\""
                       << escapeJson(actor.mMount.serialize()) << "\",\"rider\":\""
                       << escapeJson(actor.mRider.serialize()) << "\",\"schedule_window\":";
                if (!actor.mScheduleWindow)
                    stream << "null";
                else
                {
                    const auto writeJsonCalendar = [&stream](const CalendarInstant& instant) {
                        stream << "[" << instant.mYear << "," << instant.mMonth << "," << instant.mDay << ","
                               << std::setprecision(std::numeric_limits<double>::max_digits10) << instant.mHour << "]";
                    };
                    stream << "{\"start\":";
                    writeJsonCalendar(actor.mScheduleWindow->mStart);
                    stream << ",\"end\":";
                    writeJsonCalendar(actor.mScheduleWindow->mEnd);
                    stream << ",\"duration_hours\":" << std::setprecision(std::numeric_limits<double>::max_digits10)
                           << actor.mScheduleWindow->mDurationHours << "}";
                }
                stream << ",\"condition_result\":" << static_cast<unsigned>(actor.mConditionResult)
                       << ",\"source\":"
                       << static_cast<unsigned>(actor.mSource) << ",\"package_type\":"
                       << static_cast<unsigned>(actor.mPackageType) << ",\"procedure\":"
                       << static_cast<unsigned>(actor.mProcedure) << ",\"phase\":"
                       << static_cast<unsigned>(actor.mPhase) << ",\"tier\":"
                       << static_cast<unsigned>(actor.mTier) << ",\"boundary\":"
                       << static_cast<unsigned>(actor.mBoundary) << ",\"list_index\":" << actor.mListIndex
                       << ",\"path_node\":" << actor.mPathNode << ",\"repath_attempts\":"
                       << actor.mRepathAttempts << ",\"formation_index\":" << actor.mFormationIndex
                       << ",\"selection_generation\":" << actor.mSelectionGeneration
                       << ",\"route_generation\":" << actor.mRouteGeneration
                       << ",\"transition_generation\":" << actor.mTransitionGeneration
                       << ",\"action_timer\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << actor.mActionTimer
                       << ",\"duration_remaining\":" << actor.mDurationRemaining
                       << ",\"no_progress_seconds\":" << actor.mNoProgressSeconds
                       << ",\"door_cooldown\":" << actor.mDoorCooldown
                       << ",\"low_process_timer\":" << actor.mLowProcessTimer
                       << ",\"next_low_process_tick\":" << actor.mNextLowProcessTick
                       << ",\"has_destination\":" << (actor.mHasDestination ? "true" : "false");
                if (mVersion >= SaveVersion::DoorAnimation)
                    stream << ",\"door_animation_started\":"
                           << (actor.mDoorAnimationStarted ? "true" : "false");
                stream << ",\"restrained\":"
                       << (actor.mRestrained ? "true" : "false") << ",\"action_reserved\":"
                       << (actor.mActionReserved ? "true" : "false") << ",\"interruption_reason\":\""
                       << escapeJson(actor.mInterruptionReason) << "\"}";
            }
            stream << "],\"path_points\":[";
            std::vector<RuntimePathPointState> points = mPathPoints;
            std::sort(points.begin(), points.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mPathgrid, left.mNode) < std::tie(right.mPathgrid, right.mNode);
            });
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                if (i)
                    stream << ',';
                stream << "{\"pathgrid\":\"" << escapeJson(points[i].mPathgrid.serialize())
                       << "\",\"node\":" << points[i].mNode << ",\"enabled\":"
                       << (points[i].mEnabled ? "true" : "false") << "}";
            }
            stream << "],\"companions\":[";
            std::vector<RuntimeCompanionRelation> companions = mCompanions;
            std::sort(companions.begin(), companions.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mLeader, left.mMember) < std::tie(right.mLeader, right.mMember);
            });
            for (std::size_t i = 0; i < companions.size(); ++i)
            {
                if (i)
                    stream << ',';
                stream << "{\"leader\":\"" << escapeJson(companions[i].mLeader.serialize())
                       << "\",\"member\":\"" << escapeJson(companions[i].mMember.serialize())
                       << "\",\"group\":\"" << escapeJson(companions[i].mGroup.serialize())
                       << "\",\"side_with\":\"" << escapeJson(companions[i].mSideWith.serialize())
                       << "\",\"formation_index\":" << companions[i].mFormationIndex << "}";
            }
            stream << "],\"mounts\":[";
            std::vector<RuntimeMountRelation> mounts = mMounts;
            std::sort(mounts.begin(), mounts.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mHorse, left.mRider) < std::tie(right.mHorse, right.mRider);
            });
            for (std::size_t i = 0; i < mounts.size(); ++i)
            {
                if (i)
                    stream << ',';
                stream << "{\"horse\":\"" << escapeJson(mounts[i].mHorse.serialize())
                       << "\",\"rider\":\"" << escapeJson(mounts[i].mRider.serialize())
                       << "\",\"owner\":\"" << escapeJson(mounts[i].mOwner.serialize())
                       << "\",\"last_ridden\":\"" << escapeJson(mounts[i].mLastRidden.serialize())
                       << "\",\"mounted\":" << (mounts[i].mMounted ? "true" : "false") << "}";
            }
            stream << "],\"detection_vectors\":[";
            std::vector<RuntimeDetectionVector> detectionVectors = mDetectionVectors;
            std::sort(detectionVectors.begin(), detectionVectors.end(), [](const auto& left, const auto& right) {
                return std::tie(left.mObserver, left.mTarget) < std::tie(right.mObserver, right.mTarget);
            });
            for (std::size_t i = 0; i < detectionVectors.size(); ++i)
            {
                if (i)
                    stream << ',';
                const RuntimeDetectionVector& vector = detectionVectors[i];
                stream << "{\"observer\":\"" << escapeJson(vector.mObserver.serialize())
                       << "\",\"target\":\"" << escapeJson(vector.mTarget.serialize())
                       << "\",\"score\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << vector.mScore
                       << ",\"detected\":" << (vector.mDetected ? "true" : "false")
                       << ",\"line_of_sight\":" << (vector.mLineOfSight ? "true" : "false") << "}";
            }
            stream << "]";
        }
        if (mVersion >= SaveVersion::PackageEvents)
        {
            stream << ",\"pending_package_done\":[";
            for (std::size_t i = 0; i < mPendingPackageDone.size(); ++i)
            {
                if (i)
                    stream << ',';
                const RuntimePackageDoneEvent& event = mPendingPackageDone[i];
                stream << "{\"actor\":\"" << escapeJson(event.mActor.serialize())
                       << "\",\"package\":\"" << escapeJson(event.mPackage.serialize()) << "\"";
                if (event.mKind != PackageEventKind::Done)
                    stream << ",\"kind\":" << static_cast<unsigned>(event.mKind);
                stream << "}";
            }
            stream << "]";
        }
        if (mVersion >= SaveVersion::PhysicalActions)
        {
            stream << ",\"physical_actions\":{\"next\":" << mPhysicalActions.mNext << ",\"pending\":[";
            auto pending = mPhysicalActions.mPending;
            std::sort(pending.begin(), pending.end());
            for (std::size_t i = 0; i < pending.size(); ++i)
            {
                if (i)
                    stream << ',';
                stream << pending[i];
            }
            stream << "]}";
        }
        if (mVersion >= SaveVersion::ActorValues)
        {
            stream << ",\"native_actor_values\":[";
            auto actors = mNativeActorValues;
            std::sort(actors.begin(), actors.end(), [](const auto& a, const auto& b) { return a.mActor < b.mActor; });
            for (std::size_t i = 0; i < actors.size(); ++i)
            {
                if (i)
                    stream << ',';
                const auto& actor = actors[i];
                stream << "{\"actor\":\"" << escapeJson(actor.mActor.serialize())
                       << "\",\"base\":\"" << escapeJson(actor.mBase.serialize())
                       << "\",\"owner\":" << static_cast<unsigned>(actor.mOwner)
                       << ",\"process\":" << static_cast<unsigned>(actor.mProcess) << ",\"values\":[";
                for (std::size_t j = 0; j < actor.mValues.size(); ++j)
                {
                    if (j)
                        stream << ',';
                    const auto& value = actor.mValues[j];
                    stream << '[' << value.mBase;
                    for (const auto& modifier : value.mModifiers)
                    {
                        stream << ',';
                        if (modifier)
                            stream << *modifier;
                        else
                            stream << "null";
                    }
                    stream << ']';
                }
                stream << ']';
                if (mVersion >= SaveVersion::KnockedState)
                {
                    stream << ",\"process_knocked_state\":";
                    if (actor.mProcessKnockedState)
                        stream << static_cast<int>(*actor.mProcessKnockedState);
                    else
                        stream << "null";
                }
                if (mVersion >= SaveVersion::ProcessAction)
                {
                    stream << ",\"process_action\":";
                    if (actor.mProcessAction)
                        stream << *actor.mProcessAction;
                    else
                        stream << "null";
                }
                if (mVersion >= SaveVersion::MeleeParalysis && !actor.mMeleeParalysis.empty())
                {
                    stream << ",\"melee_paralysis\":[";
                    bool firstEffect = true;
                    const auto number = [&](float value) {
                        if (value == 0 && std::signbit(value)) stream << "-0.0";
                        else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                    };
                    for (const auto& effect : actor.mMeleeParalysis)
                    {
                        if (!firstEffect) stream << ',';
                        firstEffect = false;
                        stream << "{\"cause\":" << effect.mCauseAction << ",\"duration\":";
                        number(effect.mState.mDuration);
                        stream << ",\"elapsed\":";
                        number(effect.mState.mElapsed);
                        stream << ",\"applied\":" << (effect.mState.mApplied ? "true" : "false")
                               << ",\"terminated\":" << (effect.mState.mTerminated ? "true" : "false")
                               << ",\"removed\":" << (effect.mState.mRemoved ? "true" : "false") << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::IngredientRestoration && !actor.mIngredientRestoration.empty())
                {
                    stream << ",\"ingredient_restoration\":[";
                    bool first = true;
                    for (const auto& effect : actor.mIngredientRestoration)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"ingredient\":";
                        stream << '"' << escapeJson(effect.mIngredient.serialize()) << '"';
                        stream << ",\"elapsed\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mElapsed;
                        if (mVersion >= SaveVersion::IngredientPotency && (effect.mMagnitude != IngredientFatigueMagnitude || effect.mDuration != IngredientFatigueDuration))
                            stream << ",\"magnitude\":" << effect.mMagnitude << ",\"duration\":" << effect.mDuration;
                        if (mVersion >= SaveVersion::IngredientTarget && effect.mActorValue != AV::Fatigue)
                            stream << ",\"actor_value\":" << unsigned(effect.mActorValue);
                        stream << '}';
                    }
                    stream << ']';
                }
                if (!actor.mFireWeakness.empty())
                {
                    stream << ",\"fire_weakness\":[";
                    bool first = true;
                    for (const auto& effect : actor.mFireWeakness)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"spell\":\"" << escapeJson(effect.mSpell.serialize())
                            << "\",\"magnitude\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mMagnitude
                            << ",\"remaining\":" << effect.mRemaining << '}';
                    }
                    stream << ']';
                }
                if (!actor.mSpellChameleon.empty())
                {
                    stream << ",\"spell_chameleon\":[";
                    for (std::size_t effectIndex = 0; effectIndex < actor.mSpellChameleon.size(); ++effectIndex)
                    {
                        const auto& effect = actor.mSpellChameleon[effectIndex];
                        if (effectIndex) stream << ',';
                        stream << "{\"spell\":\"" << escapeJson(effect.mSpell.serialize())
                               << "\",\"magnitude\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mMagnitude
                               << ",\"remaining\":" << effect.mRemaining << '}';
                    }
                    stream << ']';
                }
                if (const auto& effect = actor.mBuoyancy)
                    stream << ",\"buoyancy\":{\"spell\":\"" << escapeJson(effect->mSpell.serialize())
                           << "\",\"magnitude\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect->mMagnitude
                           << ",\"remaining\":" << effect->mRemaining << '}';
                if (const auto& effect = actor.mFrostShell)
                    stream << ",\"frost_shell\":{\"source\":\"" << escapeJson(effect->mSpell.serialize())
                           << "\",\"magnitude\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect->mMagnitude
                           << ",\"remaining\":" << effect->mRemaining << '}';
                if (!actor.mFortifyEffects.empty())
                {
                    stream << ",\"fortify_effects\":[";
                    for (std::size_t effectIndex = 0; effectIndex < actor.mFortifyEffects.size(); ++effectIndex)
                    {
                        const auto& effect = actor.mFortifyEffects[effectIndex];
                        if (effectIndex) stream << ',';
                        stream << "{\"spell\":\"" << escapeJson(effect.mSpell.serialize())
                            << "\",\"actor_value\":" << unsigned(effect.mActorValue)
                            << ",\"magnitude\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mMagnitude
                            << ",\"remaining\":" << effect.mRemaining << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::ScrollChameleon && !actor.mScrollChameleon.empty())
                {
                    stream << ",\"scroll_chameleon\":[";
                    bool first = true;
                    for (const auto& effect : actor.mScrollChameleon)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"scroll\":\"" << escapeJson(effect.mScroll.serialize())
                            << "\",\"enchantment\":\"" << escapeJson(effect.mEnchantment.serialize())
                            << "\",\"magnitude\":";
                        stream << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mMagnitude;
                        stream << ",\"elapsed\":";
                        stream << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mElapsed;
                        if (mVersion >= SaveVersion::ScrollChameleonDuration) stream << ",\"duration\":" << effect.mDuration;
                        stream << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::UsedPowers && !actor.mUsedPowers.empty())
                {
                    stream << ",\"used_powers\":[";
                    bool first = true;
                    for (const auto& power : actor.mUsedPowers)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"spell\":\"" << escapeJson(power.mSpell.serialize())
                            << "\",\"used_at\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << power.mUsedAt << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::PotionAttributes && !actor.mPotionAttributeEffects.empty())
                {
                    stream << ",\"potion_attribute_effects\":[";
                    bool first = true;
                    for (const auto& effect : actor.mPotionAttributeEffects)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"potion\":\"" << escapeJson(effect.mPotion.serialize())
                            << "\",\"duration\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mDuration
                            << ",\"elapsed\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mElapsed
                            << ",\"modifiers\":[";
                        bool firstModifier = true;
                        for (const auto& modifier : effect.mModifiers)
                        {
                            if (!firstModifier) stream << ',';
                            firstModifier = false;
                            stream << "{\"attribute\":" << static_cast<unsigned>(modifier.mAttribute)
                                << ",\"delta\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << modifier.mDelta << '}';
                        }
                        stream << "]}";
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::TimedWeaponPoison && !actor.mWeaponPoisonEffects.empty())
                {
                    stream << ",\"weapon_poison_effects\":[";
                    bool first = true;
                    for (const auto& effect : actor.mWeaponPoisonEffects)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"poison\":\"" << escapeJson(effect.mPoison.serialize())
                            << "\",\"attacker\":\"" << escapeJson(effect.mAttacker.serialize())
                            << "\",\"magnitude\":" << effect.mMagnitude
                            << ",\"duration\":" << effect.mDuration
                            << ",\"elapsed\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mElapsed << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::TimedMagic && !actor.mTimedMagic.empty())
                {
                    stream << ",\"timed_magic\":[";
                    bool first = true;
                    for (const auto& effect : actor.mTimedMagic)
                    {
                        if (!first)
                            stream << ',';
                        first = false;
                        stream << "{\"source\":\"" << escapeJson(effect.mSource.serialize())
                               << "\",\"origin\":" << static_cast<unsigned>(effect.mOrigin)
                               << ",\"application\":" << effect.mApplication << ",\"code\":" << effect.mCode
                               << ",\"actor_value\":" << effect.mActorValue
                               << std::setprecision(std::numeric_limits<double>::max_digits10)
                               << ",\"magnitude\":" << effect.mMagnitude << ",\"duration\":" << effect.mDuration
                               << ",\"elapsed\":" << effect.mElapsed << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::MeleeEnchantments && !actor.mMeleeEnchantmentModifiers.empty())
                {
                    stream << ",\"melee_enchantment_modifiers\":[";
                    bool first = true;
                    for (const auto& effect : actor.mMeleeEnchantmentModifiers)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"enchantment\":\"" << escapeJson(effect.mEnchantment.serialize())
                            << "\",\"other_actor\":\"" << escapeJson(effect.mOtherActor.serialize())
                            << "\",\"actor_value\":" << static_cast<unsigned>(effect.mActorValue)
                            << ",\"delta\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mDelta
                            << ",\"remaining\":" << effect.mRemaining << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::PotionLight && !actor.mPotionLightEffects.empty())
                {
                    stream << ",\"potion_light_effects\":[";
                    bool first = true;
                    for (const auto& effect : actor.mPotionLightEffects)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"potion\":\"" << escapeJson(effect.mPotion.serialize())
                            << "\",\"light\":\"" << escapeJson(effect.mLight.serialize())
                            << "\",\"magnitude\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << effect.mMagnitude
                            << ",\"duration\":" << effect.mDuration
                            << ",\"elapsed\":" << effect.mElapsed << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::AlertState)
                {
                    stream << ",\"process_alerted\":";
                    if (actor.mProcessAlerted) stream << (*actor.mProcessAlerted ? "true" : "false");
                    else stream << "null";
                }
                if (mVersion >= SaveVersion::Bounty)
                {
                    stream << ",\"bounty\":";
                    if (actor.mBounty)
                    {
                        const auto number = [&](float value) {
                            if (value == 0 && std::signbit(value))
                                stream << "-0.0";
                            else
                                stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                        };
                        stream << "{\"normal\":";
                        number(actor.mBounty->mNormal);
                        stream << ",\"shivering_isles\":";
                        number(actor.mBounty->mShiveringIsles);
                        stream << ",\"player_in_shivering_isles\":"
                            << (actor.mPlayerInShiveringIsles ? "true" : "false") << '}';
                    }
                    else
                        stream << "null";
                }
                if (mVersion >= SaveVersion::Reputation)
                {
                    stream << ",\"reputation\":";
                    if (actor.mReputation)
                    {
                        stream << "{\"fame\":" << actor.mReputation->mFame
                               << ",\"infamy\":" << actor.mReputation->mInfamy
                               << ",\"bounty_accumulator\":";
                        if (actor.mReputation->mBountyAccumulator)
                            stream << *actor.mReputation->mBountyAccumulator;
                        else
                            stream << "null";
                        stream << '}';
                    }
                    else
                        stream << "null";
                }
                if (mVersion >= SaveVersion::PlayerFormValues)
                {
                    stream << ",\"player_form_values\":";
                    if (actor.mPlayerFormValues)
                    {
                        stream << '[';
                        for (std::size_t j = 0; j < actor.mPlayerFormValues->size(); ++j)
                        {
                            if (j)
                                stream << ',';
                            stream << (*actor.mPlayerFormValues)[j];
                        }
                        stream << ']';
                    }
                    else
                        stream << "null";
                }
                if (mVersion >= SaveVersion::NonPlayerHealth)
                {
                    stream << ",\"nonplayer_form_health\":";
                    if (actor.mNonPlayerFormHealth)
                        stream << *actor.mNonPlayerFormHealth;
                    else
                        stream << "null";
                }
                if (mVersion >= SaveVersion::PassiveAbilities)
                {
                    stream << ",\"passive_abilities\":";
                    if (!actor.mPassiveAbilities)
                        stream << "null";
                    else
                    {
                        stream << '[';
                        for (std::size_t j = 0; j < actor.mPassiveAbilities->size(); ++j)
                        {
                            if (j)
                                stream << ',';
                            const auto& ability = (*actor.mPassiveAbilities)[j];
                            stream << "{\"spell\":";
                            stream << '"' << escapeJson(ability.mSpell.serialize()) << '"';
                            if (mVersion >= SaveVersion::PassiveSpellType)
                                stream << ",\"spell_type\":" << ability.mSpellType;
                            stream << ",\"effects\":[";
                            for (std::size_t k = 0; k < ability.mEffects.size(); ++k)
                            {
                                if (k)
                                    stream << ',';
                                const auto& effect = ability.mEffects[k];
                                stream << '[' << effect.mEffectIndex << ',' << effect.mCode << ','
                                    << effect.mActorValue << ',' << effect.mStoredMagnitude;
                                if (mVersion >= SaveVersion::InitialAbilityMagnitude)
                                {
                                    stream << ',';
                                    if (effect.mInitialMagnitude)
                                        stream << *effect.mInitialMagnitude;
                                    else
                                        stream << "null";
                                }
                                stream << ']';
                            }
                            stream << "]}";
                        }
                        stream << ']';
                    }
                }
                if (mVersion >= SaveVersion::LeveledContactSpells && actor.mLeveledContactSpells)
                {
                    stream << ",\"leveled_contact_spells\":[";
                    for (std::size_t j = 0; j < actor.mLeveledContactSpells->size(); ++j)
                    {
                        if (j) stream << ',';
                        stream << '"' << escapeJson((*actor.mLeveledContactSpells)[j].serialize()) << '"';
                    }
                    stream << ']';
                }
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::ActorBases)
        {
            stream << ",\"native_actor_bases\":[";
            auto bases = mNativeActorBases;
            std::sort(bases.begin(), bases.end(), [](const auto& a, const auto& b) { return a.mBase < b.mBase; });
            for (std::size_t i = 0; i < bases.size(); ++i)
            {
                if (i)
                    stream << ',';
                auto& base = bases[i];
                stream << "{\"base\":\"" << escapeJson(base.mBase.serialize()) << "\",\"kind\":"
                       << static_cast<unsigned>(base.mKind) << ",\"values\":[";
                std::sort(base.mValues.begin(), base.mValues.end(),
                    [](const auto& a, const auto& b) { return a.mActorValue < b.mActorValue; });
                for (std::size_t j = 0; j < base.mValues.size(); ++j)
                {
                    if (j)
                        stream << ',';
                    const auto& value = base.mValues[j];
                    stream << '[' << static_cast<unsigned>(value.mActorValue) << ',' << value.mValue.index() << ',';
                    std::visit([&](auto number) { stream << number; }, value.mValue);
                    stream << ']';
                }
                stream << ']';
                if (mVersion >= SaveVersion::EssentialOverrides)
                    stream << ",\"essential\":" << (base.mEssential ? (*base.mEssential ? "true" : "false") : "null");
                if (mVersion >= SaveVersion::FactionOverrides)
                {
                    stream << ",\"factions\":";
                    if (!base.mFactions) stream << "null";
                    else
                    {
                        stream << '[';
                        for (std::size_t j = 0; j < base.mFactions->size(); ++j)
                        {
                            if (j) stream << ',';
                            const auto& faction = (*base.mFactions)[j];
                            stream << "[\"" << escapeJson(faction.mFaction.serialize()) << "\","
                                   << static_cast<int>(faction.mRank) << ']';
                        }
                        stream << ']';
                    }
                }
                if (mVersion >= SaveVersion::ActorNameAndLevel && base.mFullName)
                    stream << ",\"full_name\":\"" << escapeJson(*base.mFullName) << '\"';
                if (mVersion >= SaveVersion::ActorNameAndLevel && base.mLevel)
                    stream << ",\"level\":[" << base.mLevel->mLevelOrOffset << ','
                           << (base.mLevel->mScaled ? "true" : "false") << ',' << base.mLevel->mMinimum
                           << ',' << base.mLevel->mMaximum << ']';
                if (base.mCombatStyle)
                    stream << ",\"combat_style\":\"" << escapeJson(base.mCombatStyle->serialize()) << '\"';
                if (base.mClass)
                    stream << ",\"class\":\"" << escapeJson(base.mClass->serialize()) << '\"';
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::ActorLife)
        {
            stream << ",\"native_actor_life\":[";
            auto lives = mNativeActorLife;
            std::sort(lives.begin(), lives.end(), [](const auto& a, const auto& b) { return a.mActor < b.mActor; });
            for (std::size_t i = 0; i < lives.size(); ++i)
            {
                const auto& life = lives[i];
                if (i) stream << ',';
                stream << "{\"actor\":\"" << escapeJson(life.mActor.serialize()) << "\",\"base\":\""
                       << escapeJson(life.mBase.serialize()) << "\",\"phase\":" << static_cast<unsigned>(life.mPhase)
                       << ",\"recovery_remaining\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << life.mRecoveryRemaining
                       << ",\"killer\":\"" << escapeJson(life.mKiller.serialize()) << "\"}";
            }
            stream << "],\"next_death_event\":" << mNextDeathEvent << ",\"pending_death_events\":[";
            for (std::size_t i = 0; i < mPendingDeathEvents.size(); ++i)
            {
                const auto& event = mPendingDeathEvents[i];
                if (i) stream << ',';
                stream << "{\"id\":" << event.mId << ",\"actor\":\"" << escapeJson(event.mActor.serialize())
                       << "\",\"killer\":\"" << escapeJson(event.mKiller.serialize()) << '"';
                if (event.mSoulTrapped) stream << ",\"soul_trapped\":true";
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::DeathCounts)
        {
            stream << ",\"native_death_counts\":[";
            bool first = true;
            for (const auto& [base, count] : mNativeDeathCounts)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"base\":\"" << escapeJson(base.serialize()) << "\",\"count\":" << count << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::ActorBreath)
        {
            stream << ",\"native_actor_breath\":[";
            bool first = true;
            for (const auto& [actor, remaining] : mNativeActorBreath)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize())
                       << "\",\"remaining\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << remaining << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::CombatEngagements)
        {
            stream << ",\"native_combat_engagements\":[";
            bool firstEntry = true;
            for (const auto& [first, second] : mNativeCombatEngagements)
            {
                if (!firstEntry) stream << ',';
                firstEntry = false;
                stream << "{\"first\":\"" << escapeJson(first.serialize())
                       << "\",\"second\":\"" << escapeJson(second.serialize()) << "\"}";
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::ActorClocks)
        {
            // JSON readers commonly parse "-0" as an integer and lose its
            // sign. Keep these binary32 clock values explicitly fractional.
            stream << ",\"native_actor_manager_time\":" << std::showpoint << std::setprecision(std::numeric_limits<double>::max_digits10) << mNativeActorManagerTime
                   << ",\"native_actor_update_times\":[";
            bool first = true;
            for (const auto& [actor, time] : mNativeActorUpdateTimes)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize())
                       << "\",\"time\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << time << '}';
            }
            stream << ']' << std::noshowpoint;
        }
        if (mVersion >= SaveVersion::PhysicalActionOwners)
        {
            stream << ",\"physical_action_owners\":[";
            bool first = true;
            for (const auto& [id, actor] : mPhysicalActionOwners)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"id\":" << id << ",\"actor\":\"" << escapeJson(actor.serialize()) << "\"}";
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::MeleeStates)
        {
            stream << ",\"native_melee_states\":[";
            bool first = true;
            for (const auto& [actor, melee] : mNativeMeleeStates)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize()) << '\"';
                if (mVersion >= SaveVersion::MeleeIntent)
                {
                    stream << ",\"ai_intent\":";
                    if (!melee.mAiIntent) stream << "null";
                    else stream << "{\"target\":\"" << escapeJson(melee.mAiIntent->mTarget.serialize())
                        << "\",\"style\":\"" << escapeJson(melee.mAiIntent->mStyle.serialize()) << "\"}";
                }
                stream << ",\"input\":{\"held_seconds\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << melee.mInput.mHeldSeconds
                    << ",\"input_held\":" << (melee.mInput.mInputHeld ? "true" : "false")
                    << ",\"prefer_left\":" << (melee.mInput.mPreferLeft ? "true" : "false")
                    << ",\"queued\":" << static_cast<unsigned>(melee.mInput.mQueued);
                if (mVersion >= SaveVersion::MeleeReleaseLatch)
                    stream << ",\"require_release\":" << (melee.mInput.mRequireRelease ? "true" : "false");
                stream << "},\"strike\":";
                const auto writeStrikeJson = [&](const std::optional<RuntimeMeleeStrike>& owned) {
                    if (!owned) stream << "null";
                    else
                    {
                        const auto& strike = *owned;
                        stream << "{\"id\":" << strike.mActionId << ",\"kind\":" << static_cast<unsigned>(strike.mKind)
                            << ",\"weapon_base\":\"" << escapeJson(strike.mWeaponBase.serialize())
                            << "\",\"animation_group\":\"" << escapeJson(strike.mAnimationGroup)
                            << "\",\"playback_speed\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << strike.mPlaybackSpeed
                            << ",\"animation_time\":" << std::setprecision(std::numeric_limits<double>::max_digits10) << strike.mAnimationTime
                            << ",\"contact_committed\":" << (strike.mContactCommitted ? "true" : "false");
                        if (mVersion >= SaveVersion::OrdinaryMeleePhase)
                            stream << ",\"ordinary_phase\":" << static_cast<unsigned>(strike.mOrdinaryPhase);
                        if (mVersion >= SaveVersion::PowerAttackPhase)
                        {
                            stream << ",\"power_phase\":";
                            if (strike.mPowerPhase) stream << static_cast<unsigned>(*strike.mPowerPhase);
                            else stream << "null";
                        }
                        if (mVersion >= SaveVersion::AnimationClocks)
                        {
                            const auto floating = [&](float value) {
                                if (value == 0 && std::signbit(value)) stream << "-0.0";
                                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                            };
                            stream << ",\"sequence_timing\":";
                            if (!strike.mSequenceTiming) stream << "null";
                            else
                            {
                                const auto& timing = *strike.mSequenceTiming;
                                stream << "{\"easing\":" << (timing.mEasing ? "true" : "false");
                                const auto optional = [&](std::string_view name, std::optional<float> value) {
                                    stream << ",\"" << name << "\":";
                                    if (value) floating(*value);
                                    else stream << "null";
                                };
                                optional("offset", timing.mOffset);
                                optional("ease_start", timing.mEaseStart);
                                optional("last_input", timing.mLastInput);
                                stream << ",\"ease_end\":"; floating(timing.mEaseEnd);
                                stream << ",\"weighted_time\":"; floating(timing.mWeightedTime);
                                stream << ",\"output_time\":"; floating(timing.mOutputTime);
                                stream << '}';
                            }
                        }
                        if (mVersion >= SaveVersion::StrikePoses)
                        {
                            stream << ",\"pose_snapshot\":";
                            if (strike.mPoseSnapshot) writeMeleePoseJson(stream, *strike.mPoseSnapshot);
                            else stream << "null";
                        }
                        if (mVersion >= SaveVersion::CounterAttacks && strike.mKind == MeleeStrikeKind::Counter)
                        {
                            const auto floating = [&](float value) {
                                if (value == 0 && std::signbit(value)) stream << "-0.0";
                                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                            };
                            stream << ",\"retirement\":";
                            if (!strike.mRetirement) stream << "null";
                            else
                            {
                                stream << "{\"duration\":"; floating(strike.mRetirement->mDuration);
                                stream << ",\"start_clock\":";
                                if (strike.mRetirement->mStartClock) floating(*strike.mRetirement->mStartClock);
                                else stream << "null";
                                stream << '}';
                            }
                            stream << ",\"inactive\":" << (strike.mInactive ? "true" : "false");
                        }
                        stream << '}';
                    }
                };
                writeStrikeJson(melee.mStrike);
                const auto writePassiveJson = [&](const std::optional<RuntimePassiveMeleeSequence>& passive) {
                    if (!passive) { stream << "null"; return; }
                    if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&passive->mSequence))
                    {
                        stream << "{\"strike\":";
                        writeStrikeJson(*strike);
                    }
                    else
                    {
                        stream << "{\"reaction\":";
                        writeMeleeReactionJson(stream, std::get<RuntimeMeleeReaction>(passive->mSequence), mVersion);
                    }
                    stream << '}';
                };
                if (mVersion >= SaveVersion::MeleeReactions)
                {
                    stream << ",\"reaction\":";
                    if (!melee.mReaction) stream << "null";
                    else writeMeleeReactionJson(stream, *melee.mReaction, mVersion);
                }
                const auto writeRetiringJson = [&](const std::vector<RuntimeRetiringMeleeSequence>& sequences) {
                    stream << '[';
                    bool firstSequence = true;
                    for (const auto& sequence : sequences)
                    {
                        if (!firstSequence) stream << ',';
                        firstSequence = false;
                        const auto floating = [&](float value) {
                            if (value == 0 && std::signbit(value)) stream << "-0.0";
                            else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                        };
                        const auto optional = [&](std::string_view name, std::optional<float> value) {
                            stream << ",\"" << name << "\":";
                            if (value) floating(*value);
                            else stream << "null";
                        };
                        stream << "{\"contact_id\":" << sequence.mContactId
                            << ",\"animation_group\":\"" << escapeJson(sequence.mAnimationGroup)
                            << "\",\"animation_time\":";
                        floating(sequence.mAnimationTime);
                        const auto& timing = sequence.mSequenceTiming;
                        stream << ",\"sequence_timing\":{\"easing\":" << (timing.mEasing ? "true" : "false");
                        optional("offset", timing.mOffset); optional("ease_start", timing.mEaseStart);
                        optional("last_input", timing.mLastInput);
                        stream << ",\"ease_end\":"; floating(timing.mEaseEnd);
                        stream << ",\"weighted_time\":"; floating(timing.mWeightedTime);
                        stream << ",\"output_time\":"; floating(timing.mOutputTime);
                        stream << "},\"retirement\":{\"duration\":"; floating(sequence.mRetirement.mDuration);
                        optional("start_clock", sequence.mRetirement.mStartClock);
                        stream << "}}";
                    }
                    stream << ']';
                };
                if (mVersion >= SaveVersion::SequenceRetirement)
                {
                    stream << ",\"retiring_sequences\":";
                    writeRetiringJson(melee.mRetiringSequences);
                }
                if (mVersion >= SaveVersion::FirstPersonMelee)
                {
                    stream << ",\"first_person\":";
                    if (!melee.mFirstPerson) stream << "null";
                    else
                    {
                        stream << "{\"clock\":";
                        const float clock = melee.mFirstPerson->mClock;
                        if (clock == 0 && std::signbit(clock)) stream << "-0.0";
                        else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << clock;
                        stream << ",\"reaction\":";
                        if (melee.mFirstPerson->mReaction)
                            writeMeleeReactionJson(stream, *melee.mFirstPerson->mReaction, mVersion);
                        else stream << "null";
                        if (mVersion >= SaveVersion::StrikePoses)
                        {
                            stream << ",\"strike\":";
                            writeStrikeJson(melee.mFirstPerson->mStrike);
                            stream << ",\"retiring_sequences\":";
                            writeRetiringJson(melee.mFirstPerson->mRetiringSequences);
                        }
                        if (mVersion >= SaveVersion::PassiveSequences)
                        {
                            stream << ",\"passive_sequence\":";
                            writePassiveJson(melee.mFirstPerson->mPassiveSequence);
                        }
                        if (mVersion >= SaveVersion::HeldBlocks)
                        {
                            stream << ",\"held_blocks\":";
                            writeHeldBlocksJson(stream, melee.mFirstPerson->mHeldBlocks);
                        }
                        stream << '}';
                    }
                }
                if (mVersion >= SaveVersion::PassiveSequences)
                {
                    stream << ",\"passive_sequence\":";
                    writePassiveJson(melee.mPassiveSequence);
                }
                if (mVersion >= SaveVersion::HeldBlocks)
                {
                    stream << ",\"held_blocks\":";
                    writeHeldBlocksJson(stream, melee.mHeldBlocks);
                }
                if (mVersion >= SaveVersion::Dodge && melee.mDodge)
                {
                    stream << ",\"dodge\":";
                    {
                        const auto& dodge = *melee.mDodge;
                        stream << "{\"action\":" << dodge.mActionId << ",\"group\":" << dodge.mNativeGroup
                               << ",\"body\":";
                        const auto view = [&](const RuntimeDodgeView& value) {
                            stream << "{\"group\":\"" << escapeJson(value.mGroup) << '"';
                            stream << ",\"time\":" << value.mTime << ",\"begin\":" << value.mBegin
                                   << ",\"end\":" << value.mEnd << ",\"rate\":" << value.mRate << '}';
                        };
                        view(dodge.mBody);
                        stream << ",\"first_person\":";
                        if (dodge.mFirstPerson) view(*dodge.mFirstPerson); else stream << "null";
                        stream << '}';
                    }
                }
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::AnimationClocks)
        {
            stream << ",\"native_animation_clocks\":[";
            bool first = true;
            for (const auto& [actor, clock] : mNativeAnimationClocks)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize()) << "\",\"clock\":";
                if (clock == 0 && std::signbit(clock)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << clock;
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::CombatRandomState)
            stream << ",\"combat_rng_state\":" << mCombatRngState;
        if (mVersion >= SaveVersion::ActorKnockback)
        {
            stream << ",\"native_actor_knockback\":[";
            bool first = true;
            for (const auto& [actor, pulse] : mNativeActorKnockback)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize()) << "\",\"acceleration\":[";
                const auto floating = [&](float value) {
                    if (value == 0 && std::signbit(value)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                };
                for (std::size_t i = 0; i < pulse.mAcceleration.size(); ++i)
                {
                    if (i) stream << ',';
                    floating(pulse.mAcceleration[i]);
                }
                stream << "],\"remaining\":";
                floating(pulse.mRemaining);
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::GetUpIdles)
        {
            stream << ",\"native_getup_idles\":[";
            bool first = true;
            for (const auto& [actor, idle] : mNativeGetUpIdles)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize())
                    << "\",\"base\":\"" << escapeJson(idle.mBase.serialize())
                    << "\",\"idle\":\"" << escapeJson(idle.mIdle.serialize())
                    << "\",\"actor_model\":\"" << escapeJson(idle.mActorModel)
                    << "\",\"model\":\"" << escapeJson(idle.mModel)
                    << "\",\"asset_hash\":\"" << idle.mAssetHash << "\"}";
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::GetUpPlayback)
        {
            stream << ",\"native_getup_playback\":[";
            bool first = true;
            const auto floating = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            const auto optional = [&](std::optional<float> value) {
                if (value) floating(*value); else stream << "null";
            };
            for (const auto& [actor, graph] : mNativeGetUpPlayback)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize()) << "\",\"next_identity\":" << graph.mNextIdentity
                    << ",\"cached_sequence\":" << graph.mCachedSequence << ",\"resident_sequence\":" << graph.mResidentSequence
                    << ",\"action_sequence\":" << graph.mActionSequence << ",\"requests\":[";
                bool firstSlot = true;
                for (const auto* slot : getUpSlots(graph.mRequests))
                {
                    if (!firstSlot) stream << ',';
                    firstSlot = false;
                    if (!*slot) { stream << "null"; continue; }
                    const auto& request = **slot;
                    stream << "{\"id\":" << request.mIdentity << ",\"resource\":" << request.mResource
                        << ",\"sequence\":" << request.mSequence << ",\"status\":" << request.mStatus
                        << ",\"actor_bound\":" << (request.mActorBound ? "true" : "false") << '}';
                }
                stream << "],\"resources\":["; bool firstResource = true;
                for (const auto& [id, resource] : graph.mResources)
                {
                    if (!firstResource) stream << ',';
                    firstResource = false;
                    stream << "{\"id\":" << id << ",\"base\":\"" << escapeJson(resource.mBase.serialize())
                        << "\",\"idle\":\"" << escapeJson(resource.mIdle.serialize())
                        << "\",\"actor_model\":\"" << escapeJson(resource.mActorModel)
                        << "\",\"model\":\"" << escapeJson(resource.mModel)
                        << "\",\"asset_hash\":\"" << resource.mAssetHash << "\"}";
                }
                stream << "],\"sequences\":["; bool firstSequence = true;
                for (const auto& [id, sequence] : graph.mSequences)
                {
                    if (!firstSequence) stream << ',';
                    firstSequence = false;
                    const auto& state = sequence.mState; const auto& timing = state.mTiming;
                    stream << "{\"id\":" << id << ",\"resource\":" << sequence.mResource
                        << ",\"managed\":" << (sequence.mManaged ? "true" : "false")
                        << ",\"started\":" << (state.mStarted ? "true" : "false")
                        << ",\"inactive\":" << (state.mInactive ? "true" : "false")
                        << ",\"timing\":{\"easing\":" << (timing.mEasing ? "true" : "false") << ",\"offset\":";
                    optional(timing.mOffset); stream << ",\"ease_start\":"; optional(timing.mEaseStart);
                    stream << ",\"last_input\":"; optional(timing.mLastInput);
                    stream << ",\"ease_end\":"; floating(timing.mEaseEnd);
                    stream << ",\"weighted_time\":"; floating(timing.mWeightedTime);
                    stream << ",\"output_time\":"; floating(timing.mOutputTime);
                    stream << "},\"transition_frame\":"; optional(sequence.mTransitionFrame);
                    stream << ",\"pose_snapshot\":";
                    if (sequence.mPoseSnapshot) writeMeleePoseJson(stream, *sequence.mPoseSnapshot); else stream << "null";
                    stream << ",\"retirement\":";
                    if (state.mRetirement) {
                        stream << "{\"duration\":"; floating(state.mRetirement->mDuration);
                        stream << ",\"start_clock\":"; optional(state.mRetirement->mStartClock); stream << '}';
                    } else stream << "null";
                    stream << '}';
                }
                stream << ']';
                if (mVersion >= SaveVersion::GetUpSelections)
                {
                    stream << ",\"request_selections\":[";
                    bool firstSelection = true;
                    for (const auto& [request, selection] : graph.mRequestSelections)
                    {
                        if (!firstSelection) stream << ',';
                        firstSelection = false;
                        stream << "{\"request\":" << request << ",\"base\":\"" << escapeJson(selection.mBase.serialize())
                            << "\",\"idle\":\"" << escapeJson(selection.mIdle.serialize())
                            << "\",\"actor_model\":\"" << escapeJson(selection.mActorModel)
                            << "\",\"model\":\"" << escapeJson(selection.mModel)
                            << "\",\"asset_hash\":\"" << selection.mAssetHash << "\"}";
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::PendingGetUpRequests)
                {
                    stream << ",\"pending_requests\":[";
                    bool firstPending = true;
                    for (const auto& [request, pending] : graph.mPendingRequests)
                    {
                        if (!firstPending) stream << ',';
                        firstPending = false;
                        stream << "{\"request\":" << request << ",\"base\":\"" << escapeJson(pending.mBase.serialize())
                            << "\",\"idle\":\"" << escapeJson(pending.mIdle.serialize())
                            << "\",\"actor_model\":\"" << escapeJson(pending.mActorModel)
                            << "\",\"model\":\"" << escapeJson(pending.mModel)
                            << "\",\"load_pending\":" << (pending.mLoadPending ? "true" : "false") << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= SaveVersion::PhysicalHit)
                {
                    stream << ",\"physical_hit\":";
                    if (!graph.mPhysicalHit) stream << "null";
                    else
                    {
                        const auto& hit = *graph.mPhysicalHit;
                        stream << "{\"cause\":" << hit.mCauseAction << ",\"source_position\":[";
                        for (unsigned i = 0; i < 3; ++i) { if (i) stream << ','; floating(hit.mSourcePosition[i]); }
                        stream << "],\"force\":"; floating(hit.mForce);
                        stream << ",\"started_hour\":"; floating(hit.mStartedHour);
                        stream << ",\"applied\":" << (hit.mApplied ? "true" : "false") << '}';
                    }
                }
                stream << '}';
            }
            stream << ']';
        }
        for (int collection = 0; mVersion >= SaveVersion::ActorRagdolls && collection < (mVersion >= SaveVersion::AnimatedReferences ? 2 : 1); ++collection)
        {
            const auto& graphs = collection == 0 ? mNativeActorRagdolls : mNativeAnimatedReferences;
            stream << (collection == 0 ? ",\"native_actor_ragdolls\":[" : ",\"native_animated_references\":[");
            bool first = true;
            const auto vector = [&](const auto& values) {
                stream << '[';
                for (std::size_t i = 0; i < values.size(); ++i)
                {
                    if (i) stream << ',';
                    const float value = values[i];
                    if (value == 0 && std::signbit(value)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                }
                stream << ']';
            };
            for (const auto& [actor, pose] : graphs)
            {
                if (!first) stream << ',';
                first = false;
                stream << (collection == 0 ? "{\"actor\":\"" : "{\"reference\":\"") << escapeJson(actor.serialize()) << "\",\"base\":\""
                       << escapeJson(pose.mBase.serialize()) << "\",\"model\":\"" << escapeJson(pose.mModel)
                       << "\",\"asset_hash\":\"" << pose.mAssetHash << "\",\"bodies\":[";
                for (std::size_t i = 0; i < pose.mBodies.size(); ++i)
                {
                    if (i) stream << ',';
                    const auto& body = pose.mBodies[i];
                    stream << "{\"record\":" << body.mRecord << ",\"node_record\":" << body.mNodeRecord
                           << ",\"rotation\":";
                    vector(body.mRotation);
                    stream << ",\"position\":";
                    vector(body.mPosition);
                    stream << ",\"linear_velocity\":";
                    vector(body.mLinearVelocity);
                    stream << ",\"angular_velocity\":";
                    vector(body.mAngularVelocity);
                    if (body.mNativePackedVelocity)
                    {
                        stream << ",\"native_packed_velocity\":{\"linear\":";
                        vector(body.mNativePackedVelocity->mLinear);
                        stream << ",\"angular\":";
                        vector(body.mNativePackedVelocity->mAngular);
                        stream << '}';
                    }
                    if (body.mNativeMotion)
                        stream << ",\"native_motion\":" << static_cast<unsigned>(*body.mNativeMotion);
                    stream << '}';
                }
                stream << ']';
                if (pose.mNativeBlends)
                {
                    stream << ",\"native_blends\":[";
                    for (std::size_t i = 0; i < pose.mNativeBlends->size(); ++i)
                    {
                        if (i) stream << ',';
                        const auto& blend = (*pose.mNativeBlends)[i];
                        const auto scalar = [&](float value) {
                            if (value == 0 && std::signbit(value)) stream << "-0.0";
                            else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                        };
                        stream << "{\"body_record\":" << blend.mBodyRecord
                            << ",\"collision_flags\":" << blend.mCollisionFlags
                            << ",\"requested_motion\":" << blend.mRequestedMotion
                            << ",\"hierarchy_gain\":";
                        scalar(blend.mHierarchyGain);
                        stream << ",\"velocity_gain\":"; scalar(blend.mVelocityGain);
                        if (blend.mRegistration)
                            stream << ",\"registration\":{\"counter\":" << blend.mRegistration->mCounter
                                << ",\"remembered_world_owner\":"
                                << (blend.mRegistration->mHasRememberedWorldOwner ? "true" : "false") << '}';
                        stream << '}';
                    }
                    stream << ']';
                }
                if (pose.mNativeControllers)
                {
                    const auto scalar = [&](float value) {
                        if (value == 0 && std::signbit(value)) stream << "-0.0";
                        else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                    };
                    const auto target = [&](std::optional<std::uint32_t> node) {
                        if (node) stream << *node; else stream << "null";
                    };
                    const auto common = [&](const PhysicalBlendTiming& timing, const PhysicalBlendClock& clock) {
                        stream << "\"timing\":{\"flags\":" << timing.mFlags << ",\"frequency\":"; scalar(timing.mFrequency);
                        stream << ",\"phase\":"; scalar(timing.mPhase); stream << ",\"start_key\":"; scalar(timing.mStartKey);
                        stream << ",\"stop_key\":"; scalar(timing.mStopKey);
                        stream << "},\"clock\":{\"start_time\":"; scalar(clock.mStartTime);
                        stream << ",\"previous_time\":"; scalar(clock.mPreviousTime); stream << ",\"elapsed\":"; scalar(clock.mElapsed);
                        stream << '}';
                    };
                    stream << ",\"native_controllers\":{\"blends\":[";
                    for (std::size_t i = 0; i < pose.mNativeControllers->mBlends.size(); ++i)
                    {
                        if (i) stream << ',';
                        const auto& controller = pose.mNativeControllers->mBlends[i]; const auto& state = controller.mState;
                        stream << "{\"record\":" << controller.mRecord << ",\"attached_node\":" << controller.mAttachedNode << ",\"target_node\":";
                        target(controller.mTargetNode); stream << ",\"state\":{"; common(state.mTiming, state.mClock);
                        stream << ",\"keys\":[";
                        for (std::size_t k = 0; k < state.mKeys.size(); ++k)
                        {
                            if (k) stream << ',';
                            const auto& key = state.mKeys[k];
                            stream << "{\"time\":"; scalar(key.mTime); stream << ",\"hierarchy_gain\":"; scalar(key.mGains.mHierarchy);
                            stream << ",\"velocity_gain\":"; scalar(key.mGains.mVelocity); stream << '}';
                        }
                        stream << "],\"cursor\":" << state.mCursor << ",\"cached_gains\":{\"hierarchy\":"; scalar(state.mCachedGains.mHierarchy);
                        stream << ",\"velocity\":"; scalar(state.mCachedGains.mVelocity);
                        stream << "},\"setup_state\":" << state.mSetupState << "}}";
                    }
                    stream << "],\"velocities\":[";
                    for (std::size_t i = 0; i < pose.mNativeControllers->mVelocities.size(); ++i)
                    {
                        if (i) stream << ',';
                        const auto& controller = pose.mNativeControllers->mVelocities[i]; const auto& state = controller.mState;
                        stream << "{\"attached_node\":" << controller.mAttachedNode << ",\"target_node\":"; target(controller.mTargetNode);
                        stream << ",\"precedes_blend\":" << (controller.mPrecedesBlend ? "true" : "false") << ",\"state\":{";
                        common(state.mTiming, state.mClock); stream << ",\"force_vector\":"; vector(state.mForceVector);
                        stream << ",\"frame_delta\":"; scalar(state.mFrameDelta); stream << "}}";
                    }
                    stream << "]}";
                }
                if (pose.mInternalFilters)
                {
                    stream << ",\"internal_filters\":[";
                    for (std::size_t i = 0; i < pose.mInternalFilters->size(); ++i)
                    {
                        if (i) stream << ',';
                        const auto& filter = (*pose.mInternalFilters)[i];
                        stream << "{\"body_record\":" << filter.mBodyRecord
                            << ",\"packed_filter\":" << filter.mPackedFilter << '}';
                    }
                    stream << ']';
                }
                if (pose.mWorldRegistration)
                {
                    stream << ",\"world_registration\":{\"bodies\":[";
                    for (std::size_t i = 0; i < pose.mWorldRegistration->mBodies.size(); ++i)
                    {
                        if (i) stream << ',';
                        stream << pose.mWorldRegistration->mBodies[i];
                    }
                    stream << "],\"constraints\":[";
                    for (std::size_t i = 0; i < pose.mWorldRegistration->mConstraints.size(); ++i)
                    {
                        if (i) stream << ',';
                        stream << pose.mWorldRegistration->mConstraints[i];
                    }
                    stream << "]}";
                }
                stream << '}';
            }
            stream << ']';
        }
        if (mNativePhysicalBlendTimeCache)
        {
            const auto& cache = *mNativePhysicalBlendTimeCache;
            const auto scalar = [&](float value) {
                if (value == 0.f && std::signbit(value)) stream << "-0.0";
                else stream << value;
            };
            stream << ",\"native_physical_blend_time_cache\":{\"cycle\":" << cache.mCycle;
            stream << ",\"stop_key\":"; scalar(cache.mStopKey);
            stream << ",\"start_key\":"; scalar(cache.mStartKey);
            stream << ",\"key_time\":"; scalar(cache.mKeyTime);
            stream << ",\"result\":"; scalar(cache.mResult); stream << '}';
        }
        if (mNativePlayerBowTimer)
        {
            stream << ",\"native_player_bow_timer\":";
            if (*mNativePlayerBowTimer == 0 && std::signbit(*mNativePlayerBowTimer))
                stream << "-0.0";
            else
                stream << *mNativePlayerBowTimer;
        }
        if (mVersion >= SaveVersion::BowPlayback)
        {
            const auto scalar = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << value;
            };
            const auto quote = [](std::string_view value) { return '"' + escapeJson(value) + '"'; };
            stream << ",\"native_bow_states\":[";
            bool first = true;
            for (const auto& [actor, bow] : mNativeBowStates)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":" << quote(actor.serialize())
                    << ",\"id\":" << bow.mActionId
                    << ",\"bow_base\":" << quote(bow.mBowBase.serialize())
                    << ",\"ammo_base\":" << quote(bow.mAmmoBase.serialize())
                    << ",\"animation_group\":" << quote(bow.mAnimationGroup)
                    << ",\"playback_rate\":"; scalar(bow.mPlaybackRate);
                stream << ",\"phase\":" << static_cast<unsigned>(bow.mProgress.mPhase)
                    << ",\"sequence_offset\":"; scalar(bow.mProgress.mSequenceOffset);
                stream << ",\"key_times\":[";
                for (std::size_t i = 0; i < bow.mKeyTimes.size(); ++i)
                { if (i) stream << ','; scalar(bow.mKeyTimes[i]); }
                stream << "],\"action\":" << bow.mAction
                    << ",\"release_committed\":" << (bow.mReleaseCommitted ? "true" : "false");
                if (mVersion >= SaveVersion::BowHoldLatch) stream << ",\"player_hold_latched\":" << (bow.mPlayerHoldLatched ? "true" : "false");
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::CrimeContracts)
        {
            stream << ",\"native_crime\":";
            const auto quote = [](std::string_view value) { return '"' + escapeJson(value) + '"'; };
            Detail::CrimeJsonWriter<decltype(quote)>{stream, quote}.write(mNativeCrime);
        }
        if (mVersion >= SaveVersion::LooseWeapons)
        {
            const auto scalar = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            const auto vector = [&](const auto& values) {
                stream << '[';
                for (std::size_t i = 0; i < values.size(); ++i)
                { if (i) stream << ','; scalar(values[i]); }
                stream << ']';
            };
            stream << ",\"native_loose_weapons\":[";
            bool first = true;
            for (const auto& [reference, weapon] : mNativeLooseWeapons)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"reference\":\"" << escapeJson(reference.serialize())
                    << "\",\"base\":\"" << escapeJson(weapon.mBase.serialize())
                    << "\",\"model\":\"" << escapeJson(weapon.mModel)
                    << "\",\"asset_hash\":\"" << weapon.mAssetHash << "\",\"physical_scale\":";
                scalar(weapon.mPhysicalScale);
                stream << ",\"scene_collision_flags\":" << weapon.mSceneCollisionFlags;
                const auto writeBody = [&](const RuntimeRagdollBody& body) {
                    stream << "{\"record\":" << body.mRecord << ",\"node_record\":" << body.mNodeRecord
                        << ",\"rotation\":"; vector(body.mRotation);
                    stream << ",\"position\":"; vector(body.mPosition);
                    stream << ",\"linear_velocity\":"; vector(body.mLinearVelocity);
                    stream << ",\"angular_velocity\":"; vector(body.mAngularVelocity);
                    stream << ",\"native_packed_velocity\":{\"linear\":"; vector(body.mNativePackedVelocity->mLinear);
                    stream << ",\"angular\":"; vector(body.mNativePackedVelocity->mAngular);
                    stream << "},\"native_motion\":" << static_cast<unsigned>(*body.mNativeMotion) << '}';
                };
                stream << ",\"body\":"; writeBody(weapon.mBody);
                if (mVersion >= SaveVersion::ExtraWeaponBodies && !weapon.mAdditionalBodies.empty())
                {
                    stream << ",\"additional_bodies\":[";
                    bool firstBody = true;
                    for (const auto& body : weapon.mAdditionalBodies)
                    { if (!firstBody) stream << ','; firstBody = false; writeBody(body); }
                    stream << ']';
                }
                if (weapon.mRootLocal)
                {
                    stream << ",\"root_local\":{\"rotation\":"; vector(weapon.mRootLocal->mRotation);
                    stream << ",\"position\":"; vector(weapon.mRootLocal->mPosition);
                    stream << ",\"scale\":"; scalar(weapon.mRootLocal->mScale);
                    stream << '}';
                }
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::ActorMovement)
        {
            stream << ",\"native_movement\":";
            if (!mNativeMovement) stream << "null";
            else
            {
                const auto vector = [&](const auto& values) {
                    stream << '[';
                    bool first = true;
                    for (const auto value : values)
                    {
                        if (!first) stream << ',';
                        first = false;
                        if (value == 0 && std::signbit(value)) stream << "-0.0";
                        else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                    }
                    stream << ']';
                };
                stream << "{\"discard_movements\":" << (mNativeMovement->mDiscardMovements ? "true" : "false")
                    << ",\"actors\":[";
                bool first = true;
                for (const auto& [actor, state] : mNativeMovement->mActors)
                {
                    if (!first) stream << ',';
                    first = false;
                    stream << "{\"actor\":\"" << escapeJson(actor.serialize())
                        << "\",\"base\":\"" << escapeJson(state.mBase.serialize())
                        << "\",\"standing_on\":\"" << escapeJson(state.mStandingOn.serialize()) << '"';
                    stream << ",\"position\":"; vector(state.mPosition);
                    stream << ",\"previous_position\":"; vector(state.mPreviousPosition);
                    stream << ",\"simulation_position\":"; vector(state.mSimulationPosition);
                    stream << ",\"velocity\":"; vector(state.mVelocity);
                    stream << ",\"position_offset\":"; vector(state.mPositionOffset);
                    stream << ",\"inertia\":"; vector(state.mInertia);
                    stream << ",\"last_stuck_position\":"; vector(state.mLastStuckPosition);
                    stream << ",\"stuck_frames\":" << state.mStuckFrames;
                    for (const auto& [name, value] : {std::pair{"on_ground", state.mOnGround},
                             {"on_slope", state.mOnSlope}, {"walking_on_water", state.mWalkingOnWater},
                             {"skip_simulation", state.mSkipSimulation}, {"active", state.mActive},
                             {"collision_mode", state.mCollisionMode}, {"collision_body", state.mCollisionBody},
                             {"can_water_walk", state.mCanWaterWalk}})
                        stream << ",\"" << name << "\":" << (value ? "true" : "false");
                    if (mVersion >= SaveVersion::AdjustedPosition)
                    {
                        stream << ",\"position_adjusted\":";
                        if (state.mPositionAdjusted) stream << (*state.mPositionAdjusted ? "true" : "false");
                        else stream << "null";
                    }
                    stream << '}';
                }
                stream << "]}";
            }
        }
        if (mVersion >= SaveVersion::SpokenDialogue)
        {
            stream << ",\"spoken_dialogue_infos\":[";
            bool first = true;
            for (const auto& info : mSpokenDialogueInfos)
            {
                if (!first) stream << ',';
                first = false;
                stream << '\"' << escapeJson(info.serialize()) << '\"';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::IgnoreFriendlyHits)
        {
            stream << ",\"ignore_friendly_hits\":{";
            bool first = true;
            for (const auto& [key, ignored] : mIgnoreFriendlyHits)
            {
                if (!first) stream << ',';
                first = false;
                stream << '\"' << escapeJson(key.serialize()) << "\":" << (ignored ? "true" : "false");
            }
            stream << '}';
        }
        if (mVersion >= SaveVersion::DispositionModifiers)
        {
            stream << ",\"disposition_modifiers\":[";
            bool first = true;
            for (const auto& [pair, value] : mDispositionModifiers)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(pair.first.serialize()) << "\",\"target\":\""
                    << escapeJson(pair.second.serialize()) << "\",\"value\":" << value << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::FactionReactions)
        {
            stream << ",\"faction_reactions\":[";
            bool first = true;
            for (const auto& [pair, value] : mFactionReactions)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"from\":\"" << escapeJson(pair.first.serialize()) << "\",\"to\":\""
                    << escapeJson(pair.second.serialize()) << "\",\"value\":" << value << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::BoundEquipment)
        {
            stream << ",\"native_bound_abilities\":[";
            bool first = true;
            for (const auto& [actor, abilities] : mNativeBoundAbilities)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize()) << "\",\"abilities\":[";
                for (std::size_t i = 0; i < abilities.size(); ++i)
                {
                    if (i) stream << ',';
                    stream << "{\"spell\":\"" << escapeJson(abilities[i].mSpell.serialize())
                        << "\",\"displaced_inventory\":";
                    writeJsonInventory(stream, abilities[i].mDisplacedEquipment, SaveVersion::displacedInventory(mVersion));
                    if (abilities[i].mRemainingSeconds > 0)
                    {
                        stream << ",\"remaining_seconds\":";
                        writeJsonDouble(stream, abilities[i].mRemainingSeconds);
                    }
                    stream << '}';
                }
                stream << "]}";
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::TrapContacts)
        {
            stream << ",\"native_trap_contacts\":[";
            bool first = true;
            for (const auto& contact : mNativeTrapContacts)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"reference\":\"" << escapeJson(contact.mReference.serialize())
                    << "\",\"body_record\":" << contact.mBodyRecord << ",\"actor\":\""
                    << escapeJson(contact.mActor.serialize()) << "\"}";
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::FriendHitCounters)
        {
            stream << ",\"friend_hit_counters\":{";
            bool firstOwner = true;
            for (const auto& [owner, entries] : mFriendHitCounters)
            {
                if (!firstOwner) stream << ',';
                firstOwner = false;
                stream << '\"' << escapeJson(owner.serialize()) << "\":[";
                bool firstEntry = true;
                for (const auto& entry : entries)
                {
                    if (!firstEntry) stream << ',';
                    firstEntry = false;
                    stream << "{\"target\":\"" << escapeJson(entry.mTarget.serialize())
                        << "\",\"count\":" << entry.mCount << ",\"elapsed\":";
                    if (entry.mElapsed == 0 && std::signbit(entry.mElapsed)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << entry.mElapsed;
                    stream << '}';
                }
                stream << ']';
            }
            stream << '}';
        }
        if (mVersion >= SaveVersion::CombatControllers)
        {
            stream << ",\"combat_controllers\":{";
            bool firstOwner = true;
            for (const auto& [owner, entries] : mCombatControllers)
            {
                if (!firstOwner) stream << ',';
                firstOwner = false;
                stream << '\"' << escapeJson(owner.serialize()) << "\":[";
                bool firstEntry = true;
                for (const auto& entry : entries)
                {
                    if (!firstEntry) stream << ',';
                    firstEntry = false;
                    stream << "{\"target\":\"" << escapeJson(entry.mTarget.serialize())
                        << "\",\"priority\":" << entry.mPriority << ",\"marker\":" << unsigned(entry.mMarker)
                        << ",\"value_0c\":";
                    if (entry.mValue0C == 0 && std::signbit(entry.mValue0C)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << entry.mValue0C;
                    stream << ",\"value_10\":";
                    if (entry.mValue10 == 0 && std::signbit(entry.mValue10)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << entry.mValue10;
                    stream << '}';
                }
                stream << ']';
            }
            stream << '}';
        }
        if (mVersion >= SaveVersion::SpellCasts)
        {
            stream << ",\"native_spell_casts\":[";
            bool first = true;
            for (const auto& [actor, cast] : mNativeSpellCasts)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize())
                    << "\",\"spell\":\"" << escapeJson(cast.mSpell.serialize())
                    << "\",\"animation_group\":\"" << escapeJson(cast.mAnimationGroup)
                    << "\",\"cost\":";
                const auto number = [&](float value) {
                    if (value == 0 && std::signbit(value)) stream << "-0.0";
                    else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
                };
                number(cast.mCost); stream << ",\"elapsed\":"; number(cast.mElapsed);
                stream << ",\"release_time\":"; number(cast.mReleaseTime);
                stream << ",\"duration\":"; number(cast.mDuration);
                stream << ",\"released\":" << (cast.mReleased ? "true" : "false") << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::MagicProjectiles)
        {
            stream << ",\"next_magic_projectile\":" << mNextMagicProjectile << ",\"native_magic_projectiles\":[";
            bool first = true;
            const auto number = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            for (const auto& [id, projectile] : mNativeMagicProjectiles)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"id\":" << id << ",\"caster\":\"" << escapeJson(projectile.mCaster.serialize())
                    << "\",\"source\":\"" << escapeJson(projectile.mSource.serialize())
                    << "\",\"cell\":\"" << escapeJson(projectile.mCell.serialize())
                    << "\",\"effect_code\":" << projectile.mEffectCode << ",\"magnitude\":";
                number(projectile.mMagnitude);
                stream << ",\"position\":[";
                for (std::size_t i = 0; i < 3; ++i) { if (i) stream << ','; number(projectile.mPosition[i]); }
                stream << "],\"velocity\":[";
                for (std::size_t i = 0; i < 3; ++i) { if (i) stream << ','; number(projectile.mVelocity[i]); }
                stream << "],\"distance\":"; number(projectile.mDistance);
                stream << ",\"maximum_distance\":"; number(projectile.mMaximumDistance);
                if (!projectile.mTarget.isNull()) stream << ",\"target\":\"" << escapeJson(projectile.mTarget.serialize()) << "\"";
                stream << ",\"model\":\"" << escapeJson(projectile.mModel) << "\"}";
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::ArrowProjectiles)
        {
            stream << ",\"next_arrow_projectile\":" << mNextArrowProjectile << ",\"native_arrow_projectiles\":[";
            bool first = true;
            const auto number = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
            };
            for (const auto& [id, arrow] : mNativeArrowProjectiles)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"id\":" << id << ",\"caster\":\"" << escapeJson(arrow.mCaster.serialize())
                    << "\",\"bow\":\"" << escapeJson(arrow.mBow.serialize())
                    << "\",\"ammunition\":\"" << escapeJson(arrow.mAmmunition.serialize())
                    << "\",\"cell\":\"" << escapeJson(arrow.mCell.serialize()) << "\",\"position\":[";
                for (std::size_t i = 0; i < 3; ++i) { if (i) stream << ','; number(arrow.mPosition[i]); }
                stream << "],\"velocity\":[";
                for (std::size_t i = 0; i < 3; ++i) { if (i) stream << ','; number(arrow.mVelocity[i]); }
                stream << "],\"damage\":"; number(arrow.mDamage);
                stream << ",\"gravity_factor\":"; number(arrow.mGravityFactor);
                stream << ",\"distance\":"; number(arrow.mDistance);
                stream << ",\"maximum_distance\":"; number(arrow.mMaximumDistance);
                stream << ",\"model\":\"" << escapeJson(arrow.mModel) << '\"';
                if (mVersion >= SaveVersion::EnchantedArrows) stream << ",\"enchanted\":" << (arrow.mEnchanted ? "true" : "false");
                if (mVersion >= SaveVersion::PoisonedArrows) stream << ",\"poison\":\"" << escapeJson(arrow.mPoison.serialize()) << '"';
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::DailyPackageHistory)
        {
            stream << ",\"daily_package_completions\":[";
            bool first = true;
            for (const auto& [pair, day] : mDailyPackageCompletions)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(pair.first.serialize())
                    << "\",\"package\":\"" << escapeJson(pair.second.serialize())
                    << "\",\"day\":[" << day.mYear << ',' << day.mMonth << ',' << day.mDay << ",0]}";
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::PackageWaiting)
        {
            stream << ",\"package_waiting\":[";
            bool first = true;
            for (const auto& [key, waiting] : mPackageWaiting)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"package\":\"" << escapeJson(key.serialize())
                    << "\",\"waiting\":" << (waiting ? "true" : "false") << '}';
            }
            stream << ']';
        }
        if (mVersion >= SaveVersion::PlayerFurniture)
        {
            stream << ",\"native_player_furniture\":";
            if (!mNativePlayerFurniture) stream << "null";
            else
            {
                const auto& seat = *mNativePlayerFurniture;
                stream << "{\"reference\":\"" << escapeJson(seat.mReference.serialize())
                    << "\",\"base\":\"" << escapeJson(seat.mBase.serialize())
                    << "\",\"cell\":\"" << escapeJson(seat.mCell.serialize()) << "\",\"placement\":";
                writeJsonPosition(stream, seat.mPlacement);
                stream << ",\"scale\":" << seat.mScale << ",\"marker\":" << unsigned(seat.mMarker)
                    << ",\"phase\":" << unsigned(seat.mPhase) << ",\"elapsed\":" << seat.mElapsed
                    << ",\"look_yaw\":" << seat.mLookYaw
                    << ",\"actor_model\":\"" << escapeJson(seat.mActorModel)
                    << "\",\"model_hash\":\"" << seat.mModelHash << "\",\"clip_hashes\":[";
                for (std::size_t i = 0; i < 3; ++i)
                    stream << (i ? ",\"" : "\"") << seat.mClipHashes[i] << '\"';
                stream << "]}";
            }
        }
        if (mVersion >= SaveVersion::QuestBookFlags)
        {
            stream << ",\"quest_book_flags\":{";
            for (auto it = mQuestBookFlags.begin(); it != mQuestBookFlags.end(); ++it)
                stream << (it == mQuestBookFlags.begin() ? "\"" : ",\"") << escapeJson(it->first.serialize())
                       << "\":" << (it->second ? "true" : "false");
            stream << '}';
        }
        if (mVersion >= SaveVersion::ItemValues)
        {
            stream << ",\"item_values\":{";
            for (auto it = mItemValues.begin(); it != mItemValues.end(); ++it)
                stream << (it == mItemValues.begin() ? "\"" : ",\"") << escapeJson(it->first.serialize())
                       << "\":" << it->second;
            stream << '}';
        }
        if (mVersion >= SaveVersion::ScriptedAbilities)
        {
            stream << ",\"player_scripted_abilities\":[";
            for (auto it = mPlayerScriptedAbilities.begin(); it != mPlayerScriptedAbilities.end(); ++it)
                stream << (it == mPlayerScriptedAbilities.begin() ? "\"" : ",\"") << escapeJson(it->serialize()) << '"';
            stream << ']';
        }
        if (mVersion >= SaveVersion::CellPublicFlags)
        {
            stream << ",\"cell_public_flags\":{";
            for (auto it = mCellPublicFlags.begin(); it != mCellPublicFlags.end(); ++it)
                stream << (it == mCellPublicFlags.begin() ? "\"" : ",\"") << escapeJson(it->first.serialize())
                       << "\":" << (it->second ? "true" : "false");
            stream << '}';
        }
        if (mVersion >= SaveVersion::PlayerSpellOverrides)
        {
            stream << ",\"player_spell_overrides\":{";
            for (auto it = mPlayerSpellOverrides.begin(); it != mPlayerSpellOverrides.end(); ++it)
                stream << (it == mPlayerSpellOverrides.begin() ? "\"" : ",\"")
                       << escapeJson(it->first.serialize()) << "\":" << (it->second ? "true" : "false");
            stream << '}';
        }
        if (mVersion >= SaveVersion::PlayerFactionFlags)
        {
            stream << ",\"player_faction_flags\":{";
            for (auto it = mPlayerFactionFlags.begin(); it != mPlayerFactionFlags.end(); ++it)
                stream << (it == mPlayerFactionFlags.begin() ? "\"" : ",\"")
                       << escapeJson(it->first.serialize()) << "\":" << static_cast<unsigned>(it->second);
            stream << '}';
        }
        if (mVersion >= SaveVersion::CellOwners)
        {
            stream << ",\"cell_owners\":{";
            for (auto it = mCellOwners.begin(); it != mCellOwners.end(); ++it)
                stream << (it == mCellOwners.begin() ? "\"" : ",\"") << escapeJson(it->first.serialize())
                       << "\":\"" << escapeJson(it->second.serialize()) << '"';
            stream << '}';
        }
        if (mVersion >= SaveVersion::InteriorResets)
        {
            stream << ",\"pending_interior_resets\":[";
            for (auto it = mPendingInteriorResets.begin(); it != mPendingInteriorResets.end(); ++it)
                stream << (it == mPendingInteriorResets.begin() ? "\"" : ",\"") << escapeJson(it->serialize()) << '"';
            stream << ']';
        }
        if (mVersion >= SaveVersion::HiddenQuestItems && mHidePlayerQuestItems)
            stream << ",\"hide_player_quest_items\":true";
        if (mVersion >= SaveVersion::CellDisplayNames && !mCellDisplayNames.empty())
        {
            stream << ",\"cell_display_names\":{";
            for (auto it = mCellDisplayNames.begin(); it != mCellDisplayNames.end(); ++it)
                stream << (it == mCellDisplayNames.begin() ? "\"" : ",\"")
                       << escapeJson(it->first.serialize()) << "\":\"" << escapeJson(it->second) << '"';
            stream << '}';
        }
        stream << "}";
        return stream.str();
    }
}
