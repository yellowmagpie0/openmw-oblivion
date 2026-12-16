#include "runtimestate.hpp"
#include "ingredientuse.hpp"

#include "ability.hpp"
#include "nativeidle.hpp"
#include "nativesequencedeactivation.hpp"
#include "crimecontractsio.hpp"
#include "runtimereferences.hpp"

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
#include "loadfact.hpp"

namespace ESM4
{
    namespace
    {
        constexpr std::string_view sMagic = "OMW4STATE";
        constexpr std::uint32_t sMaximumCollectionSize = 1'000'000;
        constexpr std::uint32_t sMaximumStringSize = 16 * 1024 * 1024;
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
            for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                     &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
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
            if (version >= 73)
            {
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(graph.mRequestSelections.size()));
                for (const auto& [request, selection] : graph.mRequestSelections)
                {
                    writer.integer(request);
                    for (const auto& text : {selection.mBase.serialize(), selection.mIdle.serialize(),
                             selection.mActorModel, selection.mModel, selection.mAssetHash}) writer.string(text);
                }
            }
            if (version >= 74)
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
            if (version >= 75)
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
            for (auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                     &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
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
            if (version >= 73)
            {
                count = reader.count();
                if (count > 4) throw std::runtime_error("Too many GetUp request selections");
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
            if (version >= 74)
            {
                count = reader.count();
                if (count > 4) throw std::runtime_error("Too many pending GetUp requests");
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
            if (version >= 75 && boolean())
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
            if (version >= 55) writer.integer<std::uint8_t>(reaction.mInactive);
            if (version >= 56)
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
            if (version >= 55) reaction.mInactive = boolean();
            if (version >= 56 && boolean())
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

        bool validCalendar(const CalendarInstant& instant)
        {
            return isValidCalendarInstant(instant);
        }

        void writeValue(BinaryWriter& writer, const RuntimeValue& value)
        {
            std::visit(
                [&writer](const auto& item) {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, bool>)
                    {
                        writer.integer<std::uint8_t>(1);
                        writer.integer<std::uint8_t>(item ? 1 : 0);
                    }
                    else if constexpr (std::is_same_v<T, std::int64_t>)
                    {
                        writer.integer<std::uint8_t>(2);
                        writer.integer(item);
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        writer.integer<std::uint8_t>(3);
                        writer.floating(item);
                    }
                    else
                    {
                        writer.integer<std::uint8_t>(4);
                        writer.string(item);
                    }
                },
                value);
        }

        RuntimeValue readValue(BinaryReader& reader)
        {
            switch (reader.integer<std::uint8_t>())
            {
                case 1:
                {
                    const std::uint8_t value = reader.integer<std::uint8_t>();
                    if (value > 1)
                        throw std::runtime_error("Invalid TES4 runtime-state boolean");
                    return value != 0;
                }
                case 2:
                    return reader.integer<std::int64_t>();
                case 3:
                    return reader.float64();
                case 4:
                    return reader.string();
                default:
                    throw std::runtime_error("Unknown TES4 runtime-state value type");
            }
        }

        void writeScriptValue(BinaryWriter& writer, const RuntimeScriptValue& value)
        {
            std::visit(
                [&writer](const auto& item) {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, std::monostate>)
                        writer.integer<std::uint8_t>(0);
                    else if constexpr (std::is_same_v<T, std::int64_t>)
                    {
                        writer.integer<std::uint8_t>(1);
                        writer.integer(item);
                    }
                    else if constexpr (std::is_same_v<T, double>)
                    {
                        writer.integer<std::uint8_t>(2);
                        writer.floating(item);
                    }
                    else if constexpr (std::is_same_v<T, std::string>)
                    {
                        writer.integer<std::uint8_t>(3);
                        writer.string(item);
                    }
                    else
                    {
                        writer.integer<std::uint8_t>(4);
                        writeKey(writer, item);
                    }
                },
                value);
        }

        RuntimeScriptValue readScriptValue(BinaryReader& reader)
        {
            switch (reader.integer<std::uint8_t>())
            {
                case 0:
                    return std::monostate{};
                case 1:
                    return reader.integer<std::int64_t>();
                case 2:
                    return reader.float64();
                case 3:
                    return reader.string();
                case 4:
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
                else stream << std::setprecision(17) << value;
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
                else stream << std::setprecision(17) << value;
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
            if (version >= 55) stream << ",\"inactive\":" << (reaction.mInactive ? "true" : "false");
            if (version >= 56)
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
                else stream << std::setprecision(17) << value;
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

        void validateOwnershipExtras(std::optional<std::int32_t> rank,
            const ESM::FormKey& global, std::uint32_t version)
        {
            if (version < 41 && (rank || !global.isNull()))
                throw std::runtime_error("Native ownership extras require runtime-state version41");
            if ((!global.isNull() && !global.isContent())
                || ESM::FormKey::deserialize(global.serialize()) != global)
                throw std::runtime_error("Native ownership global requires a canonical content FormKey");
        }

        void writeInventory(BinaryWriter& writer, const std::vector<RuntimeInventoryItem>& inventory,
            std::uint32_t version)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(inventory.size()));
            for (const RuntimeInventoryItem& item : inventory)
            {
                writeKey(writer, item.mBase);
                writer.integer(item.mNegativeCount ? -item.mCount : item.mCount);
                if (version >= 4)
                {
                    if (version >= 24) writer.floating(static_cast<float>(item.mCondition));
                    else writer.integer(static_cast<std::int32_t>(item.mCondition));
                    writer.floating(item.mCharge);
                    writer.integer(item.mEquippedSlots);
                    writer.integer(item.mHotkey);
                    writeKey(writer, item.mOwner);
                    writer.floating(item.mRemainingUsageTime);
                    if (version >= 41) writeOwnershipExtras(writer, item.mOwnershipRank, item.mOwnershipGlobal);
                    if (version >= 48)
                    {
                        writer.integer<std::uint8_t>(item.mExtraScale.has_value());
                        if (item.mExtraScale) writer.floating(*item.mExtraScale);
                    }
                    if (version >= 83)
                    {
                        writer.integer<std::uint8_t>(item.mBoundSource.has_value());
                        if (item.mBoundSource)
                        {
                            writeKey(writer, item.mBoundSource->mSpell);
                            writer.integer(item.mBoundSource->mEffectIndex);
                        }
                    }
                    if (version >= 97)
                    {
                        writer.integer<std::uint8_t>(!item.mScriptOwner.isNull());
                        if (!item.mScriptOwner.isNull()) writeKey(writer, item.mScriptOwner);
                    }
                    if (version >= 104) writeKey(writer, item.mWeaponPoison);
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
                if (version >= 109 && item.mCount < 0)
                {
                    if (item.mCount == std::numeric_limits<std::int32_t>::min())
                        throw std::runtime_error("Native inventory quantity exceeds int32 range");
                    item.mCount = -item.mCount;
                    item.mNegativeCount = true;
                }
                if (version >= 4)
                {
                    item.mCondition = version >= 24 ? reader.float32()
                        : static_cast<double>(reader.integer<std::int32_t>());
                    item.mCharge = reader.float32();
                    item.mEquippedSlots = reader.integer<std::uint32_t>();
                    item.mHotkey = reader.integer<std::int8_t>();
                    item.mOwner = readKey(reader);
                    item.mRemainingUsageTime = reader.float32();
                    if (version >= 41) readOwnershipExtras(reader, item.mOwnershipRank, item.mOwnershipGlobal);
                    if (version >= 48)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1) throw std::runtime_error("Invalid inventory scale presence flag");
                        if (present) item.mExtraScale = reader.float32();
                    }
                    if (version >= 83)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1) throw std::runtime_error("Invalid bound item source presence");
                        if (present) item.mBoundSource = BoundItemSource{readKey(reader), reader.integer<std::uint32_t>()};
                    }
                    if (version >= 97)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1) throw std::runtime_error("Invalid inventory script identity presence");
                        if (present) item.mScriptOwner = readKey(reader);
                    }
                    if (version >= 104) item.mWeaponPoison = readKey(reader);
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
                if (version >= 4)
                {
                    const double condition = version >= 24 ? static_cast<float>(item.mCondition) : item.mCondition;
                    stream << ",\"condition\":" << std::setprecision(17);
                    if (condition == 0 && std::signbit(condition)) stream << "-0.0";
                    else stream << condition;
                    stream << ",\"charge\":"
                           << std::setprecision(17) << item.mCharge << ",\"equipped_slots\":"
                           << item.mEquippedSlots << ",\"hotkey\":" << static_cast<int>(item.mHotkey)
                           << ",\"owner\":\"" << escapeJson(item.mOwner.serialize())
                           << "\",\"remaining_usage_time\":" << std::setprecision(17)
                           << item.mRemainingUsageTime;
                    if (version >= 41) writeJsonOwnershipExtras(stream, item.mOwnershipRank, item.mOwnershipGlobal);
                    if (version >= 48)
                    {
                        stream << ",\"extra_scale\":";
                        if (!item.mExtraScale) stream << "null";
                        else if (*item.mExtraScale == 0 && std::signbit(*item.mExtraScale)) stream << "-0.0";
                        else stream << std::setprecision(17) << *item.mExtraScale;
                    }
                    if (version >= 83)
                    {
                        stream << ",\"bound_source\":";
                        if (!item.mBoundSource) stream << "null";
                        else stream << "{\"spell\":\"" << escapeJson(item.mBoundSource->mSpell.serialize())
                            << "\",\"effect_index\":" << item.mBoundSource->mEffectIndex << '}';
                    }
                    if (version >= 97)
                    {
                        stream << ",\"script_owner\":";
                        if (item.mScriptOwner.isNull()) stream << "null";
                        else stream << '"' << escapeJson(item.mScriptOwner.serialize()) << '"';
                    }
                    if (version >= 104)
                    {
                        stream << ",\"weapon_poison\":";
                        if (item.mWeaponPoison.isNull()) stream << "null";
                        else stream << '"' << escapeJson(item.mWeaponPoison.serialize()) << '"';
                    }
                }
                stream << '}';
            }
            stream << ']';
        }

        void validatePosition(const ESM::Position& position)
        {
            for (float value : position.pos)
                if (!std::isfinite(value))
                    throw std::runtime_error("TES4 runtime-state position is not finite");
            for (float value : position.rot)
                if (!std::isfinite(value))
                    throw std::runtime_error("TES4 runtime-state rotation is not finite");
        }

        void validateValue(const RuntimeValue& value)
        {
            if (const double* number = std::get_if<double>(&value); number != nullptr && !std::isfinite(*number))
                throw std::runtime_error("TES4 runtime-state value is not finite");
        }

        void validateScriptValue(const RuntimeScriptValue& value)
        {
            if (const double* number = std::get_if<double>(&value); number != nullptr && !std::isfinite(*number))
                throw std::runtime_error("TES4 runtime-state script value is not finite");
            if (const ESM::FormKey* key = std::get_if<ESM::FormKey>(&value); key != nullptr && key->isNull())
                throw std::runtime_error("TES4 runtime-state script reference value is null");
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
            number << std::setprecision(17) << value;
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
                        stream << std::setprecision(17) << item;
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
                        stream << "{\"type\":\"number\",\"value\":" << std::setprecision(17) << item << '}';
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
                else stream << std::setprecision(17) << value;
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

    void RuntimePassiveAbility::validate() const
    {
        if (mSpell.isNull() || mEffects.empty() || (mSpellType != 1 && mSpellType != 4))
            throw std::runtime_error("Invalid TES4 passive ability identity or empty effects");
        if (mEffects.size() > sMaximumCollectionSize)
            throw std::runtime_error("TES4 passive ability effect list exceeds the size limit");
        std::set<std::uint32_t> indices;
        for (const auto& effect : mEffects)
            if (!indices.insert(effect.mEffectIndex).second
                || !compiledPassiveValueModifierDefinition(effect.mCode)
                || effect.mActorValue >= 72 || !std::isfinite(effect.mStoredMagnitude)
                || (effect.mInitialMagnitude && !std::isfinite(*effect.mInitialMagnitude)))
                throw std::runtime_error("Invalid TES4 passive value-modifier ownership");
    }

    void RuntimeMeleeEnchantmentModifier::validate() const
    {
        if (!mEnchantment.isContent() || mOtherActor.isNull()
            || ESM::FormKey::deserialize(mEnchantment.serialize()) != mEnchantment
            || ESM::FormKey::deserialize(mOtherActor.serialize()) != mOtherActor
            || !std::isfinite(mDelta) || mDelta == 0
            || (mActorValue != 8 && mActorValue != 26 && mActorValue != 32 && mActorValue != 49
                && mActorValue != 64 && mActorValue != TurnUndead)
            || ((isDamageOverTime() || mActorValue == 64) && mDelta >= 0)
            || ((mActorValue == 49 || mActorValue == TurnUndead) && mDelta != 1)
            || !std::isfinite(mRemaining) || mRemaining <= 0)
            throw std::runtime_error("Invalid TES4 timed melee enchantment modifier");
    }

    void RuntimeActorValues::validate() const
    {
        if (mLeveledContactSpells)
        {
            if (mOwner != ActorValueOwner::NonPlayer || mLeveledContactSpells->size() > sMaximumCollectionSize)
                throw std::runtime_error("Invalid TES4 leveled contact spell ownership");
            std::set<ESM::FormKey> spells;
            for (const auto& spell : *mLeveledContactSpells)
                if (spell.isNull() || !spells.insert(spell).second)
                    throw std::runtime_error("Invalid or duplicate TES4 leveled contact spell");
        }
        if (mReputation && (mOwner != ActorValueOwner::Player
                || mValues[38].mBase != 0 || mValues[39].mBase != 0))
            throw std::runtime_error("Player reputation has foreign ownership or duplicate AV38/39 base authority");
        if (mBounty)
        {
            if (!std::isfinite(mBounty->mNormal) || mBounty->mNormal < 0
                || !std::isfinite(mBounty->mShiveringIsles))
                throw std::runtime_error("Invalid TES4 crime gold storage");
            if (mOwner != ActorValueOwner::Player && (mPlayerInShiveringIsles || mBounty->mShiveringIsles != 0))
                throw std::runtime_error("Nonplayer crime gold cannot own alternate Player storage");
            if (mValues[37].mBase != 0)
                throw std::runtime_error("Crime gold has duplicate scalar AV37 base authority");
        }
        else if (mPlayerInShiveringIsles)
            throw std::runtime_error("Player realm flag requires owned crime gold");
        if (mActor.isNull() || mBase.isNull())
            throw std::runtime_error("Invalid TES4 native actor-value identity");
        if (mProcessAction && mProcess != ActorValueProcess::Active)
            throw std::runtime_error("TES4 native action code requires an Active process");
        if (mProcessKnockedState && mProcess != ActorValueProcess::Active)
            throw std::runtime_error("TES4 native knocked byte requires an Active process");
        if (mPlayerFormValues && mOwner != ActorValueOwner::Player)
            throw std::runtime_error("TES4 player form values require player ownership");
        if (mNonPlayerFormHealth && (mOwner != ActorValueOwner::NonPlayer
            || mValues[8].mBase != static_cast<float>(*mNonPlayerFormHealth)))
            throw std::runtime_error("TES4 nonplayer form Health conflicts with owner or resolved float base");
        if (mPassiveAbilities)
        {
            if (mPassiveAbilities->size() > sMaximumCollectionSize)
                throw std::runtime_error("TES4 passive ability ownership list exceeds the size limit");
            std::set<ESM::FormKey> spells;
            for (const auto& ability : *mPassiveAbilities)
            {
                ability.validate();
                if (!spells.insert(ability.mSpell).second)
                    throw std::runtime_error("Duplicate TES4 passive ability ownership");
            }
        }
        if (mIngredientRestoration.size() > sMaximumCollectionSize
            || (!mIngredientRestoration.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 ingredient restoration ownership");
        for (const auto& effect : mIngredientRestoration)
        {
            if (!effect.mIngredient.isContent()
                || ESM::FormKey::deserialize(effect.mIngredient.serialize()) != effect.mIngredient)
                throw std::runtime_error("Invalid TES4 consumed ingredient identity");
            if (effect.mActorValue == 8)
            {
                if (effect.mMagnitude > 0)
                    advanceIngredientHealthRestoration(effect.mElapsed, 0.f, {effect.mMagnitude, effect.mDuration});
                else if (effect.mMagnitude != -5.f || effect.mDuration != 1.f
                    || !std::isfinite(effect.mElapsed) || effect.mElapsed < 0 || effect.mElapsed >= 1.f)
                    throw std::runtime_error("Invalid TES4 ingredient Health drain");
            }
            else if (effect.mActorValue == 10 || (effect.mActorValue == 5
                && effect.mMagnitude == 5.f && effect.mDuration == 1.f))
                advanceIngredientFatigue(effect.mElapsed, 0.f, {effect.mMagnitude, effect.mDuration});
            else throw std::runtime_error("Unsupported TES4 ingredient actor value");
        }
        if (mScrollChameleon.size() > sMaximumCollectionSize
            || (!mScrollChameleon.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 scroll Chameleon ownership");
        if (mFireWeakness.size() > sMaximumCollectionSize || (!mFireWeakness.empty() && mOwner != ActorValueOwner::NonPlayer))
            throw std::runtime_error("Invalid TES4 fire weakness ownership");
        std::set<ESM::FormKey> weaknessSources;
        for (const auto& effect : mFireWeakness)
            if (!effect.mSpell.isContent() || !weaknessSources.insert(effect.mSpell).second
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mRemaining) || effect.mRemaining <= 0)
                throw std::runtime_error("Invalid TES4 fire weakness effect");
        if (mSpellChameleon.size() > sMaximumCollectionSize
            || (!mSpellChameleon.empty() && mOwner != ActorValueOwner::NonPlayer))
            throw std::runtime_error("Invalid TES4 spell Chameleon ownership");
        std::set<ESM::FormKey> spellChameleonSources;
        for (const auto& effect : mSpellChameleon)
            if (!effect.mSpell.isContent() || !spellChameleonSources.insert(effect.mSpell).second
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mRemaining) || effect.mRemaining <= 0)
                throw std::runtime_error("Invalid TES4 spell Chameleon effect");
        if (mBuoyancy && (mOwner != ActorValueOwner::Player || !mBuoyancy->mSpell.isContent()
                || !std::isfinite(mBuoyancy->mMagnitude) || mBuoyancy->mMagnitude < 0
                || !std::isfinite(mBuoyancy->mRemaining) || mBuoyancy->mRemaining <= 0))
            throw std::runtime_error("Invalid TES4 Buoyancy effect");
        if (mFrostShell && (mOwner != ActorValueOwner::Player
                || !mFrostShell->mSpell.isContent() || !std::isfinite(mFrostShell->mMagnitude)
                || mFrostShell->mMagnitude <= 0 || !std::isfinite(mFrostShell->mRemaining)
                || mFrostShell->mRemaining <= 0))
            throw std::runtime_error("Invalid TES4 Frost Shell effect");
        if (mFortifyEffects.size() > sMaximumCollectionSize)
            throw std::runtime_error("Invalid TES4 Fortify effect ownership");
        std::set<std::pair<ESM::FormKey, std::uint8_t>> fortifyEffects;
        for (const auto& effect : mFortifyEffects)
        {
            if (mOwner != ActorValueOwner::Player
                && effect.mActorValue != 8)
                throw std::runtime_error("Invalid TES4 Fortify effect ownership");
            if (!effect.mSpell.isContent() || effect.mActorValue > 9
                || !fortifyEffects.emplace(effect.mSpell, effect.mActorValue).second
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude == 0
                || (effect.mMagnitude < 0 && effect.mActorValue >= 8)
                || !std::isfinite(effect.mRemaining) || effect.mRemaining <= 0)
                throw std::runtime_error("Invalid TES4 Fortify effect");
        }
        std::set<ESM::FormKey> chameleonSources;
        for (const auto& effect : mScrollChameleon)
        {
            effect.validate();
            if (!chameleonSources.insert(effect.mEnchantment).second)
                throw std::runtime_error("Duplicate TES4 Chameleon enchantment source");
        }
        if (mUsedPowers.size() > sMaximumCollectionSize
            || (!mUsedPowers.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 greater-power ownership");
        std::set<ESM::FormKey> powers;
        for (const auto& power : mUsedPowers)
        {
            power.validate();
            if (!powers.insert(power.mSpell).second)
                throw std::runtime_error("Duplicate TES4 greater-power use history");
        }
        if (mPotionAttributeEffects.size() > sMaximumCollectionSize
            || (!mPotionAttributeEffects.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 potion attribute ownership");
        for (const auto& effect : mPotionAttributeEffects)
            effect.validate();
        if (mWeaponPoisonEffects.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many weapon poison applications");
        for (const auto& effect : mWeaponPoisonEffects) effect.validate();
        if (mMeleeEnchantmentModifiers.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many melee enchantment modifiers");
        std::set<std::tuple<ESM::FormKey, ESM::FormKey, std::uint8_t>> meleeModifiers;
        for (const auto& effect : mMeleeEnchantmentModifiers)
        {
            effect.validate();
            if (effect.mOtherActor == mActor
                || !meleeModifiers.emplace(effect.mEnchantment, effect.mOtherActor, effect.mActorValue).second)
                throw std::runtime_error("Invalid or duplicate melee enchantment modifier owner");
        }
        if (mPotionLightEffects.size() > sMaximumCollectionSize
            || (!mPotionLightEffects.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 potion Light ownership");
        for (const auto& effect : mPotionLightEffects)
            if (!effect.mPotion.isContent() || !effect.mLight.isContent()
                || ESM::FormKey::deserialize(effect.mPotion.serialize()) != effect.mPotion
                || ESM::FormKey::deserialize(effect.mLight.serialize()) != effect.mLight
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mDuration) || effect.mDuration <= 0
                || !std::isfinite(effect.mElapsed) || effect.mElapsed < 0 || effect.mElapsed >= effect.mDuration)
                throw std::runtime_error("Invalid TES4 potion Light source or lifetime");
        if (mMeleeParalysis.size() > sMaximumCollectionSize)
            throw std::runtime_error("TES4 melee paralysis list exceeds the size limit");
        std::set<std::uint64_t> paralysisCauses;
        for (const auto& effect : mMeleeParalysis)
        {
            if (effect.mCauseAction == 0 || !paralysisCauses.insert(effect.mCauseAction).second)
                throw std::runtime_error("Invalid or duplicate TES4 melee paralysis cause");
        }
        try
        {
            for (const auto& effect : mMeleeParalysis)
                effect.mState.validate();
            for (const auto& value : mValues)
                composeActorValue(value, mOwner, mProcess);
            if (mBounty && mOwner == ActorValueOwner::Player)
            {
                auto current = mValues[37];
                current.mBase = mBounty->mNormal;
                composeActorValue(current, mOwner, mProcess);
            }
            if (mReputation)
            {
                composePlayerReferenceCounter(mReputation->mFame, mValues[38].mModifiers);
                composePlayerReferenceCounter(mReputation->mInfamy, mValues[39].mModifiers);
            }
        }
        catch (const std::invalid_argument& error)
        {
            throw std::runtime_error(std::string("Invalid TES4 native actor values: ") + error.what());
        }
    }

    void RuntimeActorBaseOverride::validate() const
    {
        if (mBase.isNull()
            || (mValues.empty() && !mEssential && !mFactions && !mFullName && !mLevel && !mCombatStyle && !mClass)
            || mValues.size() > 72 || (mCombatStyle && !mCombatStyle->isNull() && !mCombatStyle->isContent())
            || (mClass && (mKind != ActorBaseKind::Npc || !mBase.isContent() || !mClass->isContent()))
            || (mKind != ActorBaseKind::Npc && mKind != ActorBaseKind::Creature))
            throw std::runtime_error("Invalid TES4 native actor base override");
        std::set<std::uint8_t> seen;
        if (mFactions)
        {
            if (mFactions->size() > sMaximumCollectionSize)
                throw std::runtime_error("TES4 actor base faction list exceeds limit");
            std::set<ESM::FormKey> factions;
            for (const auto& faction : *mFactions)
                if (!faction.mFaction.isContent() || !factions.insert(faction.mFaction).second)
                    throw std::runtime_error("Invalid or duplicate TES4 actor base faction");
        }
        try
        {
            for (const auto& value : mValues)
            {
                const auto shape = prepareActorBaseValueSet(mKind, value.mActorValue, 0);
                if (!shape || shape->mActorValue != value.mActorValue || shape->mValue.index() != value.mValue.index()
                    || !seen.insert(value.mActorValue).second)
                    throw std::invalid_argument("invalid or duplicate base value storage");
                if (const auto* integer = std::get_if<std::int32_t>(&value.mValue))
                {
                    if (prepareActorBaseValueSet(mKind, value.mActorValue, *integer) != value)
                        throw std::invalid_argument("base value exceeds its native storage width");
                }
                else if (!std::isfinite(std::get<float>(value.mValue)))
                    throw std::invalid_argument("nonfinite base value");
            }
        }
        catch (const std::invalid_argument& error)
        {
            throw std::runtime_error(std::string("Invalid TES4 native actor base override: ") + error.what());
        }
    }

    namespace
    {
        std::set<std::uint32_t> validatePhysicalBodies(const ESM::FormKey& base, const std::string& model,
            const std::string& assetHash, const std::vector<RuntimeRagdollBody>& bodies)
        {
            if (base.isNull() || model.empty() || model.size() > 4096
                || model.front() == '/' || model.back() == '/'
                || model.find("//") != std::string::npos
                || std::any_of(model.begin(), model.end(), [](unsigned char c) {
                    return c < 32 || c >= 127 || c == '\\' || c == ':' || (c >= 'A' && c <= 'Z');
                }))
                throw std::runtime_error("Invalid TES4 ragdoll model identity");
            for (std::size_t start = 0; start < model.size();)
            {
                const auto end = model.find('/', start);
                const auto component = std::string_view(model).substr(start,
                    end == std::string::npos ? model.size() - start : end - start);
                if (component == "." || component == "..")
                    throw std::runtime_error("Noncanonical TES4 ragdoll model path");
                if (end == std::string::npos)
                    break;
                start = end + 1;
            }
            if (assetHash.size() != 32 || std::any_of(assetHash.begin(), assetHash.end(), [](char c) {
                    return !(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f');
                }) || bodies.empty() || bodies.size() > sMaximumCollectionSize)
                throw std::runtime_error("Invalid TES4 ragdoll asset hash or body count");
            std::optional<std::uint32_t> previous;
            std::set<std::uint32_t> nodes;
            for (const auto& body : bodies)
            {
                if (body.mNativePackedVelocity.has_value() != bodies.front().mNativePackedVelocity.has_value())
                    throw std::runtime_error("Incomplete TES4 packed ragdoll snapshot");
                if (body.mNativeMotion.has_value() != bodies.front().mNativeMotion.has_value())
                    throw std::runtime_error("Incomplete TES4 ragdoll motion snapshot");
                if (body.mNativeMotion && (!body.mNativePackedVelocity
                    || (*body.mNativeMotion != RuntimeRagdollMotion::Dynamic
                        && *body.mNativeMotion != RuntimeRagdollMotion::Keyframed
                        && *body.mNativeMotion != RuntimeRagdollMotion::Fixed)))
                    throw std::runtime_error("Invalid TES4 logical ragdoll motion snapshot");
                if (body.mNativePackedVelocity)
                    for (const auto& vector : {body.mNativePackedVelocity->mLinear, body.mNativePackedVelocity->mAngular})
                        for (float value : vector)
                            if (!std::isfinite(value))
                                throw std::runtime_error("Nonfinite TES4 packed ragdoll velocity");
                if ((previous && body.mRecord <= *previous)
                    || body.mRecord > std::numeric_limits<std::int32_t>::max()
                    || body.mNodeRecord > std::numeric_limits<std::int32_t>::max()
                    || !nodes.insert(body.mNodeRecord).second)
                    throw std::runtime_error("Invalid TES4 ragdoll body identity or order");
                previous = body.mRecord;
                for (float component : body.mRotation)
                    if (!std::isfinite(component))
                        throw std::runtime_error("Nonfinite TES4 ragdoll rotation");
                for (const auto& vector : {body.mPosition, body.mLinearVelocity, body.mAngularVelocity})
                    for (float component : vector)
                        if (!std::isfinite(component))
                            throw std::runtime_error("Nonfinite TES4 ragdoll position or velocity");
                const auto& r = body.mRotation;
                for (unsigned row = 0; row < 3; ++row)
                    for (unsigned other = row; other < 3; ++other)
                    {
                        double dot = 0;
                        for (unsigned column = 0; column < 3; ++column)
                            dot += double(r[row * 3 + column]) * r[other * 3 + column];
                        if (std::abs(dot - (row == other ? 1.0 : 0.0)) > 1e-4)
                            throw std::runtime_error("Nonrigid TES4 ragdoll rotation");
                    }
                const double determinant = double(r[0]) * (double(r[4]) * r[8] - double(r[5]) * r[7])
                    - double(r[1]) * (double(r[3]) * r[8] - double(r[5]) * r[6])
                    + double(r[2]) * (double(r[3]) * r[7] - double(r[4]) * r[6]);
                if (std::abs(determinant - 1.0) > 1e-4)
                    throw std::runtime_error("Improper TES4 ragdoll rotation");
            }
            return nodes;
        }
    }

    void RuntimeLooseWeapon::validate() const
    {
        std::vector<RuntimeRagdollBody> bodies{mBody};
        bodies.insert(bodies.end(), mAdditionalBodies.begin(), mAdditionalBodies.end());
        validatePhysicalBodies(mBase, mModel, mAssetHash, bodies);
        for (const auto& body : bodies)
            if (!body.mNativePackedVelocity || body.mNativeMotion != RuntimeRagdollMotion::Dynamic)
                throw std::runtime_error("Incomplete or invalid TES4 loose item body physics");
        if (!std::isfinite(mPhysicalScale) || mPhysicalScale <= 0)
            throw std::runtime_error("Invalid TES4 loose item physical scale");
        if (mRootLocal)
        {
            RuntimeRagdollBody root;
            root.mRotation = mRootLocal->mRotation;
            root.mPosition = mRootLocal->mPosition;
            validatePhysicalBodies(mBase, mModel, mAssetHash, {root});
            if (!std::isfinite(mRootLocal->mScale) || mRootLocal->mScale <= 0)
                throw std::runtime_error("Invalid TES4 loose weapon root scale");
        }
    }

    void RuntimeActorMovement::validate() const
    {
        if (mBase.isNull())
            throw std::runtime_error("Missing TES4 movement actor base");
        const auto finite = [](const auto& vector) {
            for (const auto value : vector)
                if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                    throw std::runtime_error("Invalid TES4 actor movement vector");
        };
        finite(mPosition);
        finite(mPreviousPosition);
        for (const auto* vector : {&mSimulationPosition, &mVelocity, &mPositionOffset, &mInertia, &mLastStuckPosition})
            finite(*vector);
    }

    void RuntimeActorRagdoll::validate() const
    {
        const auto nodes = validatePhysicalBodies(mBase, mModel, mAssetHash, mBodies);
        if (mWorldRegistration)
        {
            const auto canonical = [](const std::vector<std::uint32_t>& records) {
                return records.size() <= sMaximumCollectionSize
                    && std::all_of(records.begin(), records.end(), [](auto record) {
                        return record <= std::numeric_limits<std::int32_t>::max();
                    }) && std::adjacent_find(records.begin(), records.end(), std::greater_equal<>()) == records.end();
            };
            if (!canonical(mWorldRegistration->mBodies) || !canonical(mWorldRegistration->mConstraints)
                || (!mWorldRegistration->mConstraints.empty() && mWorldRegistration->mBodies.size() < 2))
                throw std::runtime_error("Invalid TES4 World registration order, identity or count");
            for (auto record : mWorldRegistration->mBodies)
            {
                const auto found = std::lower_bound(mBodies.begin(), mBodies.end(), record,
                    [](const auto& body, auto value) { return body.mRecord < value; });
                if (found == mBodies.end() || found->mRecord != record)
                    throw std::runtime_error("Unknown TES4 World registration body");
            }
            for (auto record : mWorldRegistration->mConstraints)
                if (std::any_of(mBodies.begin(), mBodies.end(),
                        [&](const auto& body) { return body.mRecord == record; }))
                    throw std::runtime_error("TES4 World constraint reuses a body record");
        }
        if (mInternalFilters)
        {
            if (mInternalFilters->size() != mBodies.size())
                throw std::runtime_error("Incomplete TES4 internal filter snapshot");
            for (std::size_t i = 0; i < mBodies.size(); ++i)
                if ((*mInternalFilters)[i].mBodyRecord != mBodies[i].mRecord
                    || ((*mInternalFilters)[i].mPackedFilter & 63u) >= 32)
                    throw std::runtime_error("Invalid TES4 internal filter record order or layer");
        }
        if (mNativeBlends)
        {
            if (!mBodies.front().mNativePackedVelocity || !mBodies.front().mNativeMotion
                || mNativeBlends->size() > mBodies.size())
                throw std::runtime_error("Incomplete TES4 native blend snapshot");
            std::optional<std::uint32_t> previousBlend;
            for (const auto& blend : *mNativeBlends)
            {
                if (blend.mRegistration.has_value() != mNativeBlends->front().mRegistration.has_value())
                    throw std::runtime_error("Incomplete TES4 blend registration state");
                const auto body = std::lower_bound(mBodies.begin(), mBodies.end(), blend.mBodyRecord,
                    [](const RuntimeRagdollBody& value, std::uint32_t record) { return value.mRecord < record; });
                if ((previousBlend && blend.mBodyRecord <= *previousBlend)
                    || body == mBodies.end() || body->mRecord != blend.mBodyRecord
                    || !std::isfinite(blend.mHierarchyGain) || !std::isfinite(blend.mVelocityGain))
                    throw std::runtime_error("Invalid TES4 native blend identity, order or gain");
                previousBlend = blend.mBodyRecord;
            }
        }
        if (mNativeControllers)
        {
            if (!mNativeBlends || !mBodies.front().mNativePackedVelocity || !mBodies.front().mNativeMotion
                || mNativeControllers->mBlends.size() > mBodies.size()
                || mNativeControllers->mVelocities.size() > mBodies.size())
                throw std::runtime_error("Incomplete TES4 ragdoll controller snapshot");
            const auto common = [](const PhysicalBlendTiming& timing, const PhysicalBlendClock& clock) {
                for (float value : {timing.mFrequency, timing.mPhase, timing.mStartKey, timing.mStopKey,
                        clock.mStartTime, clock.mPreviousTime, clock.mElapsed})
                    if (!std::isfinite(value))
                        throw std::runtime_error("Nonfinite TES4 ragdoll controller timing or clock");
            };
            std::optional<std::uint32_t> previousController;
            std::set<std::uint32_t> attachments;
            for (const auto& controller : mNativeControllers->mBlends)
            {
                if ((previousController && controller.mRecord <= *previousController)
                    || controller.mRecord > std::numeric_limits<std::int32_t>::max()
                    || !nodes.contains(controller.mAttachedNode) || !attachments.insert(controller.mAttachedNode).second
                    || (controller.mTargetNode && !nodes.contains(*controller.mTargetNode)))
                    throw std::runtime_error("Invalid TES4 authored controller identity or order");
                previousController = controller.mRecord;
                const auto& state = controller.mState;
                common(state.mTiming, state.mClock);
                if (!std::isfinite(state.mCachedGains.mHierarchy) || !std::isfinite(state.mCachedGains.mVelocity)
                    || state.mKeys.size() > sMaximumCollectionSize
                    || (state.mKeys.size() >= 2 && state.mCursor >= state.mKeys.size()))
                    throw std::runtime_error("Invalid TES4 authored controller cache or cursor");
                for (std::size_t i = 0; i < state.mKeys.size(); ++i)
                {
                    const auto& key = state.mKeys[i];
                    if (!std::isfinite(key.mTime) || !std::isfinite(key.mGains.mHierarchy)
                        || !std::isfinite(key.mGains.mVelocity) || (i != 0 && state.mKeys[i - 1].mTime > key.mTime))
                        throw std::runtime_error("Invalid TES4 authored controller key or order");
                }
            }
            previousController.reset();
            for (const auto& controller : mNativeControllers->mVelocities)
            {
                if ((previousController && controller.mAttachedNode <= *previousController)
                    || !nodes.contains(controller.mAttachedNode)
                    || (controller.mTargetNode && !nodes.contains(*controller.mTargetNode)))
                    throw std::runtime_error("Invalid TES4 generated controller identity or order");
                previousController = controller.mAttachedNode;
                const auto& state = controller.mState;
                common(state.mTiming, state.mClock);
                if (state.mTiming.mStartKey > state.mTiming.mStopKey
                    || !std::isfinite(state.mFrameDelta) || state.mFrameDelta < 0
                    || std::any_of(state.mForceVector.begin(), state.mForceVector.end(),
                        [](float value) { return !std::isfinite(value); }))
                    throw std::runtime_error("Invalid TES4 generated controller timing, delta or force");
            }
        }
    }

    void RuntimeActorLife::validate() const
    {
        if (mActor.isNull() || mBase.isNull()
            || (mPhase != ActorLifePhase::Alive && mPhase != ActorLifePhase::Dead
                && mPhase != ActorLifePhase::EssentialUnconscious)
            || !std::isfinite(mRecoveryRemaining) || mRecoveryRemaining < 0
            || (mPhase != ActorLifePhase::EssentialUnconscious && mRecoveryRemaining != 0)
            || (mPhase == ActorLifePhase::Alive && !mKiller.isNull()))
            throw std::runtime_error("Invalid TES4 native actor life state");
    }

    void RuntimeBowState::validate() const
    {
        const auto phase = mProgress.mPhase;
        if (!mActionId || mBowBase.isNull() || mAmmoBase.isNull()
            || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mPlaybackRate) || !std::isfinite(mProgress.mSequenceOffset)
            || phase > BowAnimationPhase::End)
            throw std::runtime_error("Invalid TES4 owned bow playback");
        for (std::size_t i = 0; i < mKeyTimes.size(); ++i)
            if (!std::isfinite(mKeyTimes[i]) || mKeyTimes[i] < 0
                || (i && mKeyTimes[i] < mKeyTimes[i - 1]))
                throw std::runtime_error("Invalid TES4 supported bow key sequence");
        if (mKeyTimes.back() <= mKeyTimes.front()
            || (mReleaseCommitted ? (mAction != 3 || phase < BowAnimationPhase::Release)
                : (mAction == 4 ? phase > BowAnimationPhase::Attach
                    : mAction != 5 || phase < BowAnimationPhase::Attach || phase > BowAnimationPhase::Release)))
            throw std::runtime_error("Incoherent TES4 bow action and phase");
    }

    void RuntimeMeleeInput::validate() const
    {
        if (!std::isfinite(mHeldSeconds) || mHeldSeconds < 0
            || static_cast<unsigned>(mQueued) > static_cast<unsigned>(MeleeQueuedStrike::Power)
            || (mRequireRelease && (!mInputHeld || mHeldSeconds != 0 || mQueued != MeleeQueuedStrike::None)))
            throw std::runtime_error("Invalid TES4 melee input state");
    }

    static void validateMeleeTiming(const MeleeSequenceTiming& timing, bool capturedPose = false,
        bool cachedHistory = false, bool inactiveUnupdated = false, bool unanchoredRetirement = false,
        bool cancelledPose = false)
    {
        const bool freshCapture = capturedPose && timing.mEasing && timing.mOffset
            && !timing.mEaseStart && !timing.mLastInput;
        // Native cached activation resets offset, and an easing activation also
        // resets easeStart, while retaining prior input/output history until
        // the first manager update. These masks are specific to held caches.
        const bool pendingCache = (cachedHistory
            && (timing.mEasing ? !timing.mEaseStart && (!capturedPose || timing.mOffset)
                : !timing.mOffset))
            || (inactiveUnupdated && timing.mOffset && timing.mEaseStart && !timing.mLastInput)
            || (unanchoredRetirement && !timing.mEasing && !timing.mEaseStart)
            || (cancelledPose && !timing.mEasing && timing.mOffset && !timing.mEaseStart);
        if (!std::isfinite(timing.mEaseEnd) || !std::isfinite(timing.mWeightedTime)
            || !std::isfinite(timing.mOutputTime)
            || (!freshCapture && !pendingCache && (timing.mOffset.has_value() != timing.mEaseStart.has_value()
                || timing.mOffset.has_value() != timing.mLastInput.has_value())))
            throw std::runtime_error("Invalid TES4 melee sequence timing");
        for (const auto value : {timing.mOffset, timing.mEaseStart, timing.mLastInput})
            if (value && !std::isfinite(*value))
                throw std::runtime_error("Nonfinite TES4 melee sequence timing");
    }

    std::int16_t RuntimeMeleeStrike::processAction() const
    {
        if (mKind > MeleeStrikeKind::Counter)
            throw std::runtime_error("Invalid TES4 melee strike kind");
        return mContactCommitted ? (mKind == MeleeStrikeKind::Counter ? 6 : 3) : 2;
    }

    static void validateMeleeRetirement(const RuntimeReactionRetirement& retirement);

    void RuntimeMeleeStrike::validate() const
    {
        if (mActionId == 0 || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos || !std::isfinite(mPlaybackSpeed) || mPlaybackSpeed <= 0
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0
            || static_cast<unsigned>(mKind) > static_cast<unsigned>(MeleeStrikeKind::Counter)
            || static_cast<unsigned>(mOrdinaryPhase) > static_cast<unsigned>(OrdinaryMeleePhase::End))
            throw std::runtime_error("Invalid TES4 melee strike state");
        if (mPowerPhase && (mKind < MeleeStrikeKind::StandingPower
                || static_cast<unsigned>(*mPowerPhase) > static_cast<unsigned>(PowerMeleePhase::End)
                || mOrdinaryPhase != OrdinaryMeleePhase::Start))
            throw std::runtime_error("Invalid TES4 power melee phase");
        // BlockAttack29 shares the three-key phase branch with powers, but
        // lies outside the17..26 weapon-speed correction range.
        if (mKind == MeleeStrikeKind::Counter && (mPlaybackSpeed != 1 || !mPowerPhase || !mSequenceTiming))
            throw std::runtime_error("Invalid TES4 counter protocol or speed");
        if (mKind != MeleeStrikeKind::Counter && (mRetirement || mInactive))
            throw std::runtime_error("Only TES4 counters carry owned strike retirement");
        if (mKind == MeleeStrikeKind::Counter)
        {
            if ((*mPowerPhase == PowerMeleePhase::End) != bool(mRetirement || mInactive)
                || ((mRetirement || mInactive) && (!mSequenceTiming->mOffset || mSequenceTiming->mEasing || mPoseSnapshot)))
                throw std::runtime_error("Invalid TES4 counter retirement ownership");
            if (mRetirement) validateMeleeRetirement(*mRetirement);
        }
        if (mSequenceTiming) validateMeleeTiming(*mSequenceTiming, mPoseSnapshot.has_value());
        if (mPoseSnapshot)
        {
            mPoseSnapshot->validate();
            if (!mSequenceTiming || !mSequenceTiming->mEasing
                || (mSequenceTiming->mEaseStart ? mSequenceTiming->mEaseEnd <= *mSequenceTiming->mEaseStart
                                               : mSequenceTiming->mEaseEnd <= 0))
                throw std::runtime_error("Invalid TES4 strike pose transition");
        }
    }

    void RuntimeMeleeAiIntent::validate() const
    {
        // A null CSTY selects the native default style; it is not a missing
        // combat policy. The content-aware restore checks the winning binding.
        if (mTarget.isNull())
            throw std::runtime_error("Null TES4 melee AI target");
    }

    std::int16_t RuntimeMeleeReaction::processAction() const
    {
        switch (mKind)
        {
            case MeleeReactionKind::BlockHit: return 6;
            case MeleeReactionKind::Recoil: return 7;
            case MeleeReactionKind::Stagger: return 8;
        }
        throw std::runtime_error("Invalid TES4 melee reaction kind");
    }

    static void validateMeleeRetirement(const RuntimeReactionRetirement& retirement)
    {
        if (!std::isfinite(retirement.mDuration) || retirement.mDuration <= 0
            || (retirement.mStartClock && (!std::isfinite(*retirement.mStartClock)
                || *retirement.mStartClock < 0
                || !std::isfinite(static_cast<float>(double(*retirement.mStartClock) + retirement.mDuration)))))
            throw std::runtime_error("Invalid TES4 melee sequence retirement interval");
    }

    void RuntimeMeleePoseTrack::validate() const
    {
        if (mBone.empty() || mBone.size() > sMaximumStringSize || mBone.find('\0') != std::string::npos
            || !std::isfinite(mScale))
            throw std::runtime_error("Invalid TES4 captured melee pose track");
        for (float value : mTranslation)
            if (!std::isfinite(value)) throw std::runtime_error("Nonfinite TES4 captured pose translation");
        bool rotation = false;
        for (float value : mRotation)
        {
            if (!std::isfinite(value)) throw std::runtime_error("Nonfinite TES4 captured pose rotation");
            rotation |= value != 0;
        }
        if (!rotation) throw std::runtime_error("Zero TES4 captured pose quaternion");
    }

    void RuntimeMeleePoseSnapshot::validate() const
    {
        if (!std::isfinite(mDestinationFrame) || mTracks.size() > sMaximumCollectionSize)
            throw std::runtime_error("Invalid TES4 melee pose snapshot");
        std::set<std::string> bones;
        for (const auto& track : mTracks)
        {
            track.validate();
            auto bone = track.mBone;
            for (char& value : bone)
                if (value >= 'A' && value <= 'Z') value += 'a' - 'A';
            if (!bones.insert(std::move(bone)).second)
                throw std::runtime_error("Duplicate TES4 captured pose bone");
        }
    }

    void RuntimeMeleeReaction::validate() const
    {
        (void)processAction();
        if (mContactId == 0 || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0)
            throw std::runtime_error("Invalid TES4 melee reaction identity or animation");
        validateMeleeTiming(mSequenceTiming, mPoseSnapshot.has_value());
        if (mPoseSnapshot)
        {
            mPoseSnapshot->validate();
            if (!mSequenceTiming.mEasing || mRetirement || mInactive
                || (mSequenceTiming.mEaseStart ? mSequenceTiming.mEaseEnd <= *mSequenceTiming.mEaseStart
                                              : mSequenceTiming.mEaseEnd <= 0))
                throw std::runtime_error("Invalid TES4 reaction pose transition");
        }
        if (mInactive && (mSequenceTiming.mEasing || !mSequenceTiming.mOffset
                || (mRetirement && !mRetirement->mStartClock)))
            throw std::runtime_error("Invalid inactive TES4 melee reaction");
        if (mRetirement)
        {
            validateMeleeRetirement(*mRetirement);
            if (mSequenceTiming.mEasing || !mSequenceTiming.mOffset)
                throw std::runtime_error("Invalid TES4 melee reaction retirement");
        }
    }

    void RuntimeRetiringMeleeSequence::validate() const
    {
        if (mContactId == 0 || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0 || mSequenceTiming.mEasing)
            throw std::runtime_error("Invalid TES4 retiring melee sequence");
        validateMeleeTiming(mSequenceTiming);
        validateMeleeRetirement(mRetirement);
        if (mRetirement.mStartClock && !mSequenceTiming.mOffset)
            throw std::runtime_error("Uninitialized TES4 retiring sequence with anchored retirement");
    }

    std::uint64_t RuntimePassiveMeleeSequence::cause() const
    {
        if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&mSequence)) return strike->mActionId;
        return std::get<RuntimeMeleeReaction>(mSequence).mContactId;
    }

    std::string_view RuntimePassiveMeleeSequence::group() const
    {
        return std::visit([](const auto& sequence) -> std::string_view { return sequence.mAnimationGroup; }, mSequence);
    }

    void RuntimePassiveMeleeSequence::validate() const
    {
        std::visit([](const auto& sequence) { sequence.validate(); }, mSequence);
        if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&mSequence))
        {
            if (!strike->mSequenceTiming || strike->mRetirement || strike->mInactive)
                throw std::runtime_error("Passive TES4 strike requires a resident native sequence");
        }
        else if (std::get<RuntimeMeleeReaction>(mSequence).mKind == MeleeReactionKind::Stagger)
            throw std::runtime_error("Passive TES4 slot3 cannot contain Stagger slot0");
    }

    void RuntimeHeldBlockSequence::validate() const
    {
        if (mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0)
            throw std::runtime_error("Invalid TES4 held-block resource or sample");
        const bool pendingHistory = !mRetirement || (!mInactive && !mRetirement->mStartClock);
        // A state3 span can expire before the sequence ever assigns lastInput.
        const bool expiredUnupdated = mInactive && mRetirement && mRetirement->mStartClock
            && mSequenceTiming.mOffset && mSequenceTiming.mEaseStart && !mSequenceTiming.mLastInput;
        validateMeleeTiming(mSequenceTiming, mPoseSnapshot.has_value(), pendingHistory, expiredUnupdated,
            !mInactive && mRetirement && !mRetirement->mStartClock, mInactive && !mRetirement);
        if (mSequenceTiming.mEasing && mSequenceTiming.mEaseEnd <= mSequenceTiming.mEaseStart.value_or(0.f))
            throw std::runtime_error("Invalid TES4 held-block activation interval");
        if (mPoseSnapshot)
        {
            mPoseSnapshot->validate();
            if (mInactive || (!mSequenceTiming.mEasing && !mRetirement)
                || (!mRetirement && mSequenceTiming.mEaseEnd <= mSequenceTiming.mEaseStart.value_or(0.f)))
                throw std::runtime_error("Invalid TES4 held-block pose transition");
        }
        if (mInactive && (mSequenceTiming.mEasing || (mRetirement && !mRetirement->mStartClock)))
            throw std::runtime_error("Invalid inactive TES4 held-block sequence");
        if (mRetirement)
        {
            validateMeleeRetirement(*mRetirement);
            if (mSequenceTiming.mEasing || (mRetirement->mStartClock && !mSequenceTiming.mOffset))
                throw std::runtime_error("Invalid TES4 held-block retirement");
        }
    }

    static void validateHeldBlocks(const std::vector<RuntimeHeldBlockSequence>& sequences,
        const std::vector<RuntimeRetiringMeleeSequence>& legacyRetiring)
    {
        if (sequences.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many TES4 held-block cache entries");
        const auto canonical = [](std::string text) {
            for (char& c : text) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            return text;
        };
        std::set<std::string> groups;
        unsigned residents = 0;
        for (const auto& sequence : sequences)
        {
            sequence.validate();
            if (!groups.insert(canonical(sequence.mAnimationGroup)).second || (sequence.resident() && ++residents > 1))
                throw std::runtime_error("Conflicting TES4 held-block cache entries");
        }
        for (const auto& sequence : legacyRetiring)
            if (groups.contains(canonical(sequence.mAnimationGroup)))
                throw std::runtime_error("Duplicated TES4 legacy and held-block cache history");
    }

    void RuntimeFirstPersonMeleeState::validate() const
    {
        validateHeldBlocks(mHeldBlocks, mRetiringSequences);
        if (!std::isfinite(mClock) || mClock < 0)
            throw std::runtime_error("Invalid TES4 first-person melee clock");
        if (mRetiringSequences.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many TES4 first-person retiring sequences");
        for (const auto& sequence : mRetiringSequences) sequence.validate();
        if (mPassiveSequence)
        {
            mPassiveSequence->validate();
            if (mStrike || (mReaction && mReaction->mKind != MeleeReactionKind::Stagger))
                throw std::runtime_error("Conflicting TES4 first-person slot3 ownership");
        }
        if (mStrike)
        {
            mStrike->validate();
            if (!mStrike->mSequenceTiming || mReaction)
                throw std::runtime_error("Invalid TES4 first-person strike ownership");
        }
        if (mReaction)
        {
            mReaction->validate();
            if (mReaction->mInactive && mReaction->mRetirement
                && mClock < static_cast<float>(double(*mReaction->mRetirement->mStartClock)
                    + mReaction->mRetirement->mDuration))
                throw std::runtime_error("Premature TES4 first-person reaction deactivation");
        }
    }

    void RuntimeDodgeView::validate(std::uint16_t group) const
    {
        static constexpr std::array<std::string_view, 4> groups
            = {"dodgeforward", "dodgeback", "dodgeleft", "dodgeright"};
        if (group < 11 || group > 14 || mGroup != groups[group - 11]
            || !std::isfinite(mTime) || !std::isfinite(mBegin) || !std::isfinite(mEnd)
            || !std::isfinite(mRate) || mRate <= 0 || mBegin < 0 || mEnd <= mBegin
            || mTime < mBegin || mTime > mEnd)
            throw std::runtime_error("Invalid TES4 blocking dodge view");
    }

    void RuntimeBlockingDodge::validate() const
    {
        if (!mActionId) throw std::runtime_error("Missing TES4 dodge action owner");
        mBody.validate(mNativeGroup);
        if (mFirstPerson) mFirstPerson->validate(mNativeGroup);
    }

    void RuntimeMeleeState::validate() const
    {
        if (mDodge)
        {
            mDodge->validate();
            if (mDodge->mFirstPerson && !mFirstPerson)
                throw std::runtime_error("Missing TES4 dodge first-person clock owner");
            const auto occupied = [](const auto& view) {
                return view.mStrike || view.mReaction || view.mPassiveSequence
                    || std::any_of(view.mHeldBlocks.begin(), view.mHeldBlocks.end(),
                        [](const auto& held) { return held.resident(); });
            };
            if (occupied(*this) || (mFirstPerson && occupied(*mFirstPerson)))
                throw std::runtime_error("Conflicting TES4 dodge/action ownership");
        }
        validateHeldBlocks(mHeldBlocks, mRetiringSequences);
        mInput.validate();
        if (mInput.mRequireRelease
            && ((mStrike && mStrike->mKind != MeleeStrikeKind::Counter)
                || (mFirstPerson && mFirstPerson->mStrike && mFirstPerson->mStrike->mKind != MeleeStrikeKind::Counter)))
            throw std::runtime_error("Release-required TES4 melee input owns a Use strike");
        if (mStrike) mStrike->validate();
        if (mAiIntent) mAiIntent->validate();
        if (mReaction) mReaction->validate();
        if (mFirstPerson) mFirstPerson->validate();
        if (mPassiveSequence)
        {
            mPassiveSequence->validate();
            if (mStrike || (mReaction && mReaction->mKind != MeleeReactionKind::Stagger))
                throw std::runtime_error("Conflicting TES4 slot3 ownership");
        }
        if (mRetiringSequences.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many TES4 retiring melee sequences");
        for (const auto& sequence : mRetiringSequences) sequence.validate();
        if (mStrike && mReaction)
            throw std::runtime_error("TES4 melee strike and reaction cannot own playback together");
        if (mFirstPerson && mFirstPerson->mReaction)
        {
            if (mStrike)
                throw std::runtime_error("TES4 melee strike cannot replace an owned first-person reaction");
            if (mReaction && (mReaction->mContactId != mFirstPerson->mReaction->mContactId
                    || mReaction->mKind != mFirstPerson->mReaction->mKind))
                throw std::runtime_error("Mismatched TES4 body and first-person reaction causes");
        }
        if (mStrike && mFirstPerson && mFirstPerson->mStrike)
        {
            const auto& first = *mFirstPerson->mStrike;
            if (mStrike->mActionId != first.mActionId || mStrike->mKind != first.mKind
                || mStrike->mWeaponBase != first.mWeaponBase || mStrike->mPlaybackSpeed != first.mPlaybackSpeed
                || mStrike->mContactCommitted != first.mContactCommitted)
                throw std::runtime_error("Mismatched TES4 body and first-person strike identity");
        }
    }

    static void validateGetUpBinding(const ESM::FormKey& base, const ESM::FormKey& idle,
        const std::string& actorModel, const std::string& model)
    {
        try
        {
            if (base.isNull() || !idle.isContent()
                || ESM::FormKey::deserialize(base.serialize()) != base
                || ESM::FormKey::deserialize(idle.serialize()) != idle)
                throw std::runtime_error("Invalid native GetUp identity");
            for (const auto* path : {&actorModel, &model})
                if (path->empty() || path->find('\0') != std::string::npos
                    || path->size() >= 260 || std::any_of(path->begin(), path->end(),
                        [](unsigned char c) { return c >= 128; }))
                    throw std::runtime_error("Invalid native GetUp authored C-string path");
            if (!nativeIdleHasFile(model)) throw std::runtime_error("Invalid native GetUp KF model");
        }
        catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
    }

    void RuntimeGetUpPendingRequest::validate() const
    {
        validateGetUpBinding(mBase, mIdle, mActorModel, mModel);
    }

    void RuntimeGetUpIdle::validate() const
    {
        validateGetUpBinding(mBase, mIdle, mActorModel, mModel);
        if (mAssetHash.size() != 32 || std::any_of(mAssetHash.begin(), mAssetHash.end(), [](char c) {
                return !(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f'); }))
            throw std::runtime_error("Invalid native GetUp KF identity");
    }

    const RuntimeGetUpIdle& RuntimeGetUpPlayback::requestSelection(std::uint64_t request) const
    {
        for (const auto* slot : {&mRequests.mPrimary, &mRequests.mSecondary,
                 &mRequests.mRetired[0], &mRequests.mRetired[1]})
            if (*slot && (*slot)->mIdentity == request)
            {
                if ((*slot)->mStatus == 0) throw std::invalid_argument("Pending GetUp request has no loaded selection");
                const auto found = mRequestSelections.find(request);
                return found != mRequestSelections.end() ? found->second : mResources.at((*slot)->mResource);
            }
        throw std::invalid_argument("Unknown GetUp request selection");
    }

    void RuntimePhysicalHit::validate() const
    {
        if (!mCauseAction || !std::isfinite(mForce) || !std::isfinite(mStartedHour)
            || mStartedHour < 0 || mStartedHour >= 24
            || std::any_of(mSourcePosition.begin(), mSourcePosition.end(), [](float v) { return !std::isfinite(v); }))
            throw std::runtime_error("Invalid owned physical hit");
    }

    void RuntimeGetUpPlayback::validate(std::optional<float> clock) const
    {
        if (mPhysicalHit) mPhysicalHit->validate();
        if (mResources.size() > sMaximumCollectionSize || mSequences.size() > sMaximumCollectionSize
            || mPendingRequests.size() > 4)
            throw std::runtime_error("GetUp graph exceeds collection size limit");
        if (!mNextIdentity || (clock && (!std::isfinite(*clock) || *clock < 0)))
            throw std::runtime_error("Invalid GetUp graph allocation frontier or clock");
        std::set<std::uint64_t> identities, resources, sequences;
        std::map<std::uint64_t, const NativeIdleRequest*> requests;
        const auto identity = [&](std::uint64_t id) {
            if (!id || id >= mNextIdentity || !identities.insert(id).second)
                throw std::runtime_error("Duplicate, null or future GetUp graph identity");
        };
        for (const auto& [id, resource] : mResources) { identity(id); resource.validate(); }
        for (const auto& [id, sequence] : mSequences)
        {
            identity(id);
            if (!clock || !mResources.contains(sequence.mResource))
                throw std::runtime_error("GetUp sequence lacks its resource or actor clock");
            resources.insert(sequence.mResource);
            const auto& state = sequence.mState;
            // Static supported-profile validation. Do not advance a restored
            // sequence or evaluate keys while admitting its stored timing.
            try { validateNativeClampSequenceState(state, sequence.mTransitionFrame, clock); }
            catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
            if (sequence.mTransitionFrame.has_value() != sequence.mPoseSnapshot.has_value())
                throw std::runtime_error("GetUp pose transition lacks its captured pose");
            if (sequence.mPoseSnapshot)
            {
                sequence.mPoseSnapshot->validate();
                if (sequence.mPoseSnapshot->mDestinationFrame != *sequence.mTransitionFrame)
                    throw std::runtime_error("Invalid GetUp captured pose destination");
            }
            if (!sequence.mManaged && !state.mInactive)
                throw std::runtime_error("Detached GetUp sequence is still active");
        }
        const auto reference = [&](std::uint64_t id) {
            if (id && !mSequences.contains(id)) throw std::runtime_error("Dangling GetUp sequence reference");
            if (id) sequences.insert(id);
        };
        for (const auto* slot : {&mRequests.mPrimary, &mRequests.mSecondary,
                 &mRequests.mRetired[0], &mRequests.mRetired[1]})
        {
            if (!*slot) continue;
            const auto& request = **slot;
            identity(request.mIdentity);
            requests.emplace(request.mIdentity, &request);
            if (request.mStatus == 0)
            {
                if (request.mResource || request.mSequence || request.mActorBound
                    || !mPendingRequests.contains(request.mIdentity))
                    throw std::runtime_error("Pending GetUp request lacks its unbound source ownership");
                continue;
            }
            if (request.mStatus < 1 || request.mStatus > 3 || !mResources.contains(request.mResource)
                || (request.mStatus == 1 && (request.mSequence || request.mActorBound))
                || (request.mStatus == 2 && (!request.mSequence || !request.mActorBound))
                || (request.mSequence != 0) != request.mActorBound)
                throw std::runtime_error("Unsupported GetUp request lifecycle");
            resources.insert(request.mResource);
            reference(request.mSequence);
            if (request.mSequence && mSequences.at(request.mSequence).mResource != request.mResource)
                throw std::runtime_error("GetUp request and sequence resource differ");
        }
        for (const auto& [id, pending] : mPendingRequests)
        {
            const auto found = requests.find(id);
            if (found == requests.end() || found->second->mStatus != 0)
                throw std::runtime_error("Dangling or loaded pending GetUp request");
            pending.validate();
        }
        for (const auto& [id, selection] : mRequestSelections)
        {
            const auto found = requests.find(id);
            if (found == requests.end() || found->second->mStatus == 0)
                throw std::runtime_error("Dangling or pending loaded GetUp request selection");
            selection.validate();
            const auto& resource = mResources.at(found->second->mResource);
            if (selection.mBase != resource.mBase || selection.mAssetHash != resource.mAssetHash
                || nativeIdleResourceKey(selection.mModel) != nativeIdleResourceKey(resource.mModel))
                throw std::runtime_error("GetUp request selection differs from its loaded resource");
        }
        for (auto id : {mCachedSequence, mResidentSequence, mActionSequence}) reference(id);
        if (mCachedSequence && !mSequences.at(mCachedSequence).mManaged)
            throw std::runtime_error("GetUp cache references detached sequence");
        if (mResidentSequence)
        {
            const auto& sequence = mSequences.at(mResidentSequence);
            if (!sequence.mManaged || sequence.mState.mInactive || sequence.mState.mRetirement)
                throw std::runtime_error("Invalid resident GetUp sequence");
        }
        if (resources.size() != mResources.size()) throw std::runtime_error("Unowned GetUp resource");
        for (const auto& [id, sequence] : mSequences)
            if (!sequence.mManaged && !sequences.contains(id))
                throw std::runtime_error("Unowned detached GetUp sequence");
    }

    void RuntimeState::validate() const
    {
        try { mNativeCrime.validate(); }
        catch (const std::invalid_argument& error)
        { throw std::runtime_error(std::string("Invalid native crime contracts: ") + error.what()); }
        if (mVersion < 42 && mNativeCrime != CrimeStateContracts{})
            throw std::runtime_error("Native crime contracts require runtime schema42");
        if (mVersion == 42)
            for (const auto& incident : mNativeCrime.mIncidents)
            {
                const double delta = incident.mOutcome.mBountyDelta;
                if (std::trunc(delta) != delta || (delta == 0 && std::signbit(delta))
                    || delta < std::numeric_limits<std::int32_t>::min()
                    || delta > std::numeric_limits<std::int32_t>::max())
                    throw std::runtime_error("Fractional or unrepresentable crime bounty delta requires schema43");
            }
        if (mNativeCrime.mActionRetentionFloor > mPhysicalActions.mNext)
            throw std::runtime_error("Crime retention floor exceeds the issued action domain");
        for (const auto& incident : mNativeCrime.mIncidents)
        {
            const auto action = incident.mRequest.mAction;
            if (action >= mPhysicalActions.mNext)
                throw std::runtime_error("Crime incident has an unissued causal action");
            if (incident.mOutcome.mConsequencesCommitted
                && std::find(mPhysicalActions.mPending.begin(), mPhysicalActions.mPending.end(), action)
                    != mPhysicalActions.mPending.end())
                throw std::runtime_error("Committed crime retains a pending causal action");
        }
        if (mVersion < 1 || mVersion > CurrentRuntimeStateVersion)
            throw std::runtime_error("Unsupported TES4 runtime-state version " + std::to_string(mVersion));
        if (mProfile != ESM::GameProfile::Oblivion)
            throw std::runtime_error("TES4 runtime state requires the Oblivion game profile");
        if (mNativePlayerBowTimer)
        {
            if (mVersion < 37 || !std::isfinite(*mNativePlayerBowTimer))
                throw std::runtime_error("Invalid native Player bow timer version or value");
        }
        if (mNativePhysicalBlendTimeCache)
        {
            if (mVersion < 36)
                throw std::runtime_error("Native physical cache requires runtime schema36");
            const auto& cache = *mNativePhysicalBlendTimeCache;
            for (float value : {cache.mStopKey, cache.mStartKey, cache.mKeyTime, cache.mResult})
                if (!std::isfinite(value))
                    throw std::runtime_error("Nonfinite native physical cache state");
        }
        if (mVersion < 27 && mCombatRngState != 1)
            throw std::runtime_error("Native combat random state requires runtime schema27");
        if (mNextDynamicSerial == 0)
            throw std::runtime_error("TES4 runtime-state dynamic serial must be non-zero");
        if (!validCalendar(CalendarInstant{ mClock.mYear, mClock.mMonth, mClock.mDay, mClock.mHour })
            || !std::isfinite(mClock.mTimeScale))
            throw std::runtime_error("TES4 runtime-state clock is not finite");
        const auto checkSize = [](std::size_t size, std::string_view name) {
            if (size > sMaximumCollectionSize)
                throw std::runtime_error("TES4 runtime-state " + std::string(name) + " exceeds the size limit");
        };
        checkSize(mContent.size(), "content list");
        checkSize(mPlayer.mActorValues.size(), "player actor-value list");
        checkSize(mPlayer.mInventory.size(), "player inventory");
        checkSize(mGlobals.size(), "global list");
        checkSize(mReferences.size(), "reference list");
        checkSize(mScriptInstances.size(), "script instance list");
        checkSize(mQuests.size(), "quest list");
        checkSize(mSpokenDialogueInfos.size(), "spoken dialogue INFO list");
        if (mVersion < 64 && !mSpokenDialogueInfos.empty())
            throw std::runtime_error("Spoken dialogue history requires runtime schema64");
        for (const auto& info : mSpokenDialogueInfos)
            if (info.isNull() || ESM::FormKey::deserialize(info.serialize()) != info)
                throw std::runtime_error("Invalid spoken dialogue INFO identity");
        checkSize(mPlayerScriptedAbilities.size(), "player scripted abilities");
        if (mVersion < 114 && !mPlayerScriptedAbilities.empty())
            throw std::runtime_error("Player scripted abilities require runtime schema 114");
        for (const auto& spell : mPlayerScriptedAbilities)
            if (!spell.isContent() || ESM::FormKey::deserialize(spell.serialize()) != spell)
                throw std::runtime_error("Invalid player scripted ability identity");
        checkSize(mPlayerSpellOverrides.size(), "player spell overrides");
        if (mVersion < 118 && !mPlayerSpellOverrides.empty())
            throw std::runtime_error("Player spell overrides require runtime schema 118");
        for (const auto& [spell, known] : mPlayerSpellOverrides)
            if (!spell.isContent() || ESM::FormKey::deserialize(spell.serialize()) != spell)
                throw std::runtime_error("Invalid player spell override identity");
        checkSize(mQuestBookFlags.size(), "quest book overrides");
        if (mVersion < 110 && !mQuestBookFlags.empty())
            throw std::runtime_error("Quest book overrides require runtime schema 110");
        for (const auto& [base, flag] : mQuestBookFlags)
            if (!base.isContent() || ESM::FormKey::deserialize(base.serialize()) != base)
                throw std::runtime_error("Invalid quest book identity");
        checkSize(mCellPublicFlags.size(), "cell public overrides");
        if (mVersion < 116 && !mCellPublicFlags.empty())
            throw std::runtime_error("Cell public overrides require runtime schema 116");
        for (const auto& [cell, flag] : mCellPublicFlags)
            if (!cell.isContent() || ESM::FormKey::deserialize(cell.serialize()) != cell)
                throw std::runtime_error("Invalid cell public override identity");
        checkSize(mCellOwners.size(), "cell owner overrides");
        if (mVersion < 127 && !mCellOwners.empty())
            throw std::runtime_error("Cell owner overrides require runtime schema 127");
        for (const auto& [cell, owner] : mCellOwners)
            if (!cell.isContent() || ESM::FormKey::deserialize(cell.serialize()) != cell
                || !owner.isContent() || ESM::FormKey::deserialize(owner.serialize()) != owner)
                throw std::runtime_error("Invalid cell owner override identity");
        checkSize(mPendingInteriorResets.size(), "pending interior resets");
        if (mVersion < 128 && !mPendingInteriorResets.empty())
            throw std::runtime_error("Pending interior resets require runtime schema 128");
        for (const auto& cell : mPendingInteriorResets)
            if (!cell.isContent() || ESM::FormKey::deserialize(cell.serialize()) != cell)
                throw std::runtime_error("Invalid pending interior reset identity");
        checkSize(mPlayerFactionFlags.size(), "player faction flags");
        if (mVersion < 123 && !mPlayerFactionFlags.empty())
            throw std::runtime_error("Player faction flags require runtime schema 123");
        for (const auto& [faction, flags] : mPlayerFactionFlags)
            if (!faction.isContent() || ESM::FormKey::deserialize(faction.serialize()) != faction
                || (flags & ~PlayerFactionFlagMask))
                throw std::runtime_error("Invalid player faction flags");
        checkSize(mPackageWaiting.size(), "package waiting overrides");
        if (mVersion < 91 && !mPackageWaiting.empty())
            throw std::runtime_error("Package waiting overrides require runtime schema91");
        for (const auto& [key, waiting] : mPackageWaiting)
            if (!key.isContent() || ESM::FormKey::deserialize(key.serialize()) != key)
                throw std::runtime_error("Invalid package waiting identity");
        checkSize(mActorAi.size(), "actor AI list");
        checkSize(mDailyPackageCompletions.size(), "daily package completion list");
        if (mVersion < 89 && !mDailyPackageCompletions.empty())
            throw std::runtime_error("Daily package completions require runtime schema89");
        checkSize(mPathPoints.size(), "path-point overlay list");
        checkSize(mCompanions.size(), "companion relation list");
        checkSize(mMounts.size(), "mount relation list");
        checkSize(mDetectionVectors.size(), "detection vector list");
        checkSize(mPendingPackageDone.size(), "pending package completion list");
        checkSize(mPhysicalActions.mPending.size(), "pending physical action list");
        checkSize(mPhysicalActionOwners.size(), "physical action owner list");
        checkSize(mNativeMeleeStates.size(), "native melee state list");
        checkSize(mNativeBowStates.size(), "native bow state list");
        checkSize(mNativeAnimationClocks.size(), "native animation clock list");
        checkSize(mNativeActorValues.size(), "native actor-value list");
        checkSize(mNativeActorBases.size(), "native actor-base list");
        if (mVersion < 11 && !mNativeActorBases.empty())
            throw std::runtime_error("TES4 native actor base overrides require runtime-state version 11");
        std::set<ESM::FormKey> overriddenBases;
        for (const auto& base : mNativeActorBases)
        {
            base.validate();
            if (mVersion < 84 && base.mEssential)
                throw std::runtime_error("Essential base overrides require runtime-state version84");
            if (mVersion < 108 && (base.mFullName || base.mLevel))
                throw std::runtime_error("Actor name and level overrides require runtime-state version 108");
            if (mVersion < 129 && base.mCombatStyle)
                throw std::runtime_error("Actor combat style overrides require runtime-state version 129");
            if (mVersion < 131 && base.mClass)
                throw std::runtime_error("Actor class overrides require runtime-state version 131");
            if (mVersion < 90 && base.mFactions)
                throw std::runtime_error("Faction base overrides require runtime-state version90");
            if (!overriddenBases.insert(base.mBase).second)
                throw std::runtime_error("Duplicate TES4 native actor base override");
        }
        if (mVersion < 9 && !mNativeActorValues.empty())
            throw std::runtime_error("TES4 runtime-state versions before 9 cannot contain native actor values");
        std::map<ESM::FormKey, ESM::FormKey> actorBases;
        std::set<ESM::FormKey> phantomTrapOwners;
        for (const auto& reference : mReferences)
        {
            actorBases.emplace(reference.mKey, reference.mBase);
            if (!mNativeTrapContacts.empty() && reference.mEnabled && !reference.mDeleted)
            {
                const auto type = reference.mCustomState.find("record_type");
                const auto* value = type == reference.mCustomState.end()
                    ? nullptr : std::get_if<std::int64_t>(&type->second);
                const auto marker = reference.mCustomState.find("native.trap.phantom");
                const auto* phantom = marker == reference.mCustomState.end() ? nullptr : std::get_if<bool>(&marker->second);
                if (value && (*value == ESM::REC_FLOR4 || (*value == ESM::REC_ACTI4 && phantom && *phantom)))
                    phantomTrapOwners.insert(reference.mKey);
            }
        }
        checkSize(mIgnoreFriendlyHits.size(), "ignore-friendly-hits map");
        if (mVersion < 65 && !mIgnoreFriendlyHits.empty())
            throw std::runtime_error("Reference friendly-hit flags require runtime schema65");
        for (const auto& [key, ignored] : mIgnoreFriendlyHits)
        {
            if (key.isNull() || ESM::FormKey::deserialize(key.serialize()) != key || runtimeReferenceKey(key) != key
                || (key.isDynamic() && key != mPlayer.mReference
                    && !actorBases.contains(key)))
                throw std::runtime_error("Invalid or dangling friendly-hit reference identity");
        }

        std::map<ESM::FormKey, ESM::FormKey> nativeActors;
        for (const auto& actor : mNativeActorValues)
        {
            actor.validate();
            if (mVersion < 113 && !actor.mFireWeakness.empty())
                throw std::runtime_error("Timed fire weakness requires schema113");
            if (mVersion < 119 && !actor.mSpellChameleon.empty())
                throw std::runtime_error("Timed spell Chameleon requires schema119");
            if (mVersion < 120 && actor.mBuoyancy)
                throw std::runtime_error("Buoyancy requires schema120");
            if (mVersion < 121 && actor.mFrostShell)
                throw std::runtime_error("Frost Shell requires schema121");
            if (mVersion < 124 && !actor.mFortifyEffects.empty())
                throw std::runtime_error("Timed Fortify effects require schema124");
            if (mVersion < 117 && !actor.mMeleeEnchantmentModifiers.empty())
                throw std::runtime_error("Timed melee enchantments require TES4 runtime v117");
            if (mVersion < 105 && !actor.mWeaponPoisonEffects.empty())
                throw std::runtime_error("Timed weapon poison requires schema105");
            if (mVersion < 99 && !actor.mPotionLightEffects.empty())
                throw std::runtime_error("TES4 potion Light requires schema99");
            if (mVersion < 95 && !actor.mUsedPowers.empty())
                throw std::runtime_error("TES4 greater-power history requires runtime-state version95");
            if (mVersion < 94 && !actor.mPotionAttributeEffects.empty())
                throw std::runtime_error("TES4 potion attributes require schema94");
            if (mVersion < 93 && !actor.mScrollChameleon.empty())
                throw std::runtime_error("TES4 scroll Chameleon requires schema93");
            if (mVersion < 102)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue == 5)
                        throw std::runtime_error("TES4 ingredient Endurance restoration requires schema102");
            if (mVersion < 100)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue != 10)
                        throw std::runtime_error("TES4 ingredient Health drain requires schema100");
            if (mVersion < 98)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mMagnitude != 5.f || effect.mDuration != 1.f)
                        throw std::runtime_error("TES4 resolved ingredient potency requires schema98");
            if (mVersion < 92 && !actor.mIngredientRestoration.empty())
                throw std::runtime_error("TES4 ingredient restoration requires schema92");
            if (mVersion < 70 && !actor.mMeleeParalysis.empty())
                throw std::runtime_error("TES4 melee paralysis ownership requires schema70");
            for (const auto& effect : actor.mMeleeParalysis)
                if (effect.mCauseAction >= mPhysicalActions.mNext
                    || std::find(mPhysicalActions.mPending.begin(), mPhysicalActions.mPending.end(),
                        effect.mCauseAction) != mPhysicalActions.mPending.end())
                    throw std::runtime_error("TES4 melee paralysis requires a committed contact cause");
            if (actor.mReputation && (mVersion < 46 || mPlayer.mActorValues.contains("infamy")))
                throw std::runtime_error("Owned Player reputation requires schema46 and no legacy Infamy authority");
            if (mVersion < 44 && (actor.mBounty || actor.mPlayerInShiveringIsles))
                throw std::runtime_error("Owned crime gold requires schema44");
            if (mVersion < 82 && actor.mProcessAlerted)
                throw std::runtime_error("Native process alert requires runtime schema82");
            if (mVersion < 26 && actor.mProcessAction)
                throw std::runtime_error("TES4 native action code requires runtime-state version 26");
            if (mVersion < 25 && actor.mProcessKnockedState)
                throw std::runtime_error("TES4 native knocked byte requires runtime-state version 25");
            if (mVersion < 10 && actor.mPlayerFormValues)
                throw std::runtime_error("TES4 player form values require runtime-state version 10");
            if (mVersion < 18 && actor.mPassiveAbilities)
                throw std::runtime_error("TES4 passive ability ownership requires runtime-state version 18");
            if (mVersion < 79 && actor.mLeveledContactSpells)
                throw std::runtime_error("TES4 leveled contact spell ownership requires runtime-state version 79");
            if (mVersion < 78 && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    if (ability.mSpellType != 4)
                        throw std::runtime_error("TES4 disease ownership requires runtime-state version 78");
            if (mVersion < 19 && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    for (const auto& effect : ability.mEffects)
                        if (effect.mInitialMagnitude)
                            throw std::runtime_error("TES4 passive initial magnitude requires runtime-state version 19");
            if (mVersion < 17 && actor.mNonPlayerFormHealth)
                throw std::runtime_error("TES4 nonplayer form Health requires runtime-state version 17");
            if (!nativeActors.emplace(actor.mActor, actor.mBase).second)
                throw std::runtime_error("Duplicate TES4 native actor-value identity");
            const bool player = actor.mActor == mPlayer.mReference;
            if ((actor.mOwner == ActorValueOwner::Player) != player)
                throw std::runtime_error("TES4 native actor-value player identity mismatch");
            if (!player)
            {
                const auto reference = actorBases.find(actor.mActor);
                if (reference == actorBases.end() || reference->second != actor.mBase)
                    throw std::runtime_error("Dangling or mismatched TES4 native actor-value reference");
            }
        }
        checkSize(mFactionReactions.size(), "faction reaction map");
        if (mVersion < 81 && !mFactionReactions.empty())
            throw std::runtime_error("Faction reactions require runtime schema81");
        for (const auto& [pair, value] : mFactionReactions)
            for (const auto& faction : {pair.first, pair.second})
                if (!faction.isContent() || ESM::FormKey::deserialize(faction.serialize()) != faction)
                    throw std::runtime_error("Invalid faction reaction identity");
        checkSize(mDispositionModifiers.size(), "disposition modifier map");
        if (mVersion < 66 && !mDispositionModifiers.empty())
            throw std::runtime_error("Disposition modifiers require runtime schema66");
        for (const auto& [pair, value] : mDispositionModifiers)
            for (const auto& actor : {pair.first, pair.second})
                if (!nativeActors.contains(actor) || runtimeReferenceKey(actor) != actor
                    || ESM::FormKey::deserialize(actor.serialize()) != actor)
                    throw std::runtime_error("Invalid or dangling disposition actor identity");
        checkSize(mFriendHitCounters.size(), "friend-hit owner map");
        if (mVersion < 67 && !mFriendHitCounters.empty())
            throw std::runtime_error("Friend-hit counters require runtime schema67");
        for (const auto& [owner, entries] : mFriendHitCounters)
        {
            if (!nativeActors.contains(owner) || runtimeReferenceKey(owner) != owner
                || ESM::FormKey::deserialize(owner.serialize()) != owner)
                throw std::runtime_error("Invalid or dangling friend-hit owner identity");
            checkSize(entries.size(), "friend-hit entry list");
            for (const auto& entry : entries)
                if (!nativeActors.contains(entry.mTarget) || runtimeReferenceKey(entry.mTarget) != entry.mTarget
                    || ESM::FormKey::deserialize(entry.mTarget.serialize()) != entry.mTarget
                    || !std::isfinite(entry.mElapsed))
                    throw std::runtime_error("Invalid friend-hit target or timer");
        }
        checkSize(mCombatControllers.size(), "combat-controller owner map");
        if (mVersion < 68 && !mCombatControllers.empty())
            throw std::runtime_error("Combat controllers require runtime schema68");
        for (const auto& [owner, entries] : mCombatControllers)
        {
            if (!nativeActors.contains(owner) || runtimeReferenceKey(owner) != owner
                || (mVersion < 69 && owner == mPlayer.mReference)
                || ESM::FormKey::deserialize(owner.serialize()) != owner)
                throw std::runtime_error("Invalid or dangling combat-controller owner identity");
            checkSize(entries.size(), "combat-controller target list");
            for (const auto& entry : entries)
                if (!nativeActors.contains(entry.mTarget) || entry.mTarget == owner
                    || runtimeReferenceKey(entry.mTarget) != entry.mTarget
                    || ESM::FormKey::deserialize(entry.mTarget.serialize()) != entry.mTarget)
                    throw std::runtime_error("Invalid combat-controller target identity");
            try { (void)CombatControllerTargets(entries); }
            catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
        }
        checkSize(mNativeActorUpdateTimes.size(), "native actor update time map");
        if (mVersion < 16 && (mNativeActorManagerTime != 0.f || !mNativeActorUpdateTimes.empty()))
            throw std::runtime_error("TES4 native actor clocks require runtime-state version 16");
        if (!std::isfinite(mNativeActorManagerTime) || mNativeActorManagerTime > 100000.f)
            throw std::runtime_error("Invalid TES4 native actor manager time");
        for (const auto& [actor, time] : mNativeActorUpdateTimes)
            if (!nativeActors.contains(actor) || !std::isfinite(time) || time > 100000.f)
                throw std::runtime_error("Invalid or dangling TES4 native actor update time");
        checkSize(mNativeActorBreath.size(), "native actor breath map");
        if (mVersion < 14 && !mNativeActorBreath.empty())
            throw std::runtime_error("TES4 native actor breath requires runtime-state version 14");
        for (const auto& [actor, remaining] : mNativeActorBreath)
            if (!nativeActors.contains(actor) || !std::isfinite(remaining))
                throw std::runtime_error("Invalid or dangling TES4 native actor breath");
        checkSize(mNativeDeathCounts.size(), "native death count map");
        if (mVersion < 13 && !mNativeDeathCounts.empty())
            throw std::runtime_error("TES4 native death counts require runtime-state version 13");
        for (const auto& [base, count] : mNativeDeathCounts)
            if (base.isNull())
                throw std::runtime_error("Invalid TES4 native death count base");
        checkSize(mNativeActorLife.size(), "native actor life list");
        checkSize(mPendingDeathEvents.size(), "pending death event list");
        if (mVersion < 12 && (!mNativeActorLife.empty() || !mPendingDeathEvents.empty() || mNextDeathEvent != 1))
            throw std::runtime_error("TES4 native actor lifecycle requires runtime-state version 12");
        if (mNextDeathEvent == 0)
            throw std::runtime_error("Invalid TES4 next death event identity");
        const auto knownSource = [&](const ESM::FormKey& source) {
            return source.isNull() || source == mPlayer.mReference || actorBases.contains(source);
        };
        std::map<ESM::FormKey, const RuntimeActorLife*> lives;
        for (const auto& life : mNativeActorLife)
        {
            life.validate();
            if (!lives.emplace(life.mActor, &life).second)
                throw std::runtime_error("Duplicate TES4 native actor life identity");
            const auto reference = actorBases.find(life.mActor);
            if ((life.mActor != mPlayer.mReference && (reference == actorBases.end() || reference->second != life.mBase))
                || !knownSource(life.mKiller))
                throw std::runtime_error("Dangling or mismatched TES4 native actor life reference");
            const auto values = nativeActors.find(life.mActor);
            if (values != nativeActors.end() && values->second != life.mBase)
                throw std::runtime_error("TES4 native actor life and value base conflict");
        }
        checkSize(mNativeCombatEngagements.size(), "native combat engagement set");
        for (const auto& reference : mReferences)
            if (reference.mActorDrawState)
            {
                if (mVersion < 29)
                    throw std::runtime_error("TES4 native actor draw state requires runtime-state version 29");
                if (static_cast<std::uint8_t>(*reference.mActorDrawState)
                    > static_cast<std::uint8_t>(ActorDrawState::Spell))
                    throw std::runtime_error("Invalid TES4 native actor draw state");
                const auto values = nativeActors.find(reference.mKey);
                const auto life = lives.find(reference.mKey);
                if (reference.mKey == mPlayer.mReference || values == nativeActors.end()
                    || values->second != reference.mBase || life == lives.end()
                    || life->second->mBase != reference.mBase)
                    throw std::runtime_error("Dangling or mismatched TES4 native actor draw state owner");
            }
        if (mVersion < 15 && !mNativeCombatEngagements.empty())
            throw std::runtime_error("TES4 native combat engagements require runtime-state version 15");
        for (const auto& [first, second] : mNativeCombatEngagements)
        {
            const auto activeActor = [&](const ESM::FormKey& actor) {
                const auto life = lives.find(actor);
                return nativeActors.contains(actor) && life != lives.end()
                    && life->second->mPhase != ActorLifePhase::Dead;
            };
            if (!(first < second) || !activeActor(first) || !activeActor(second))
                throw std::runtime_error("Invalid, dangling or terminal TES4 combat engagement");
        }
        for (const auto& reference : mReferences)
            if (const auto life = lives.find(reference.mKey); life != lives.end())
                if (const auto old = reference.mCustomState.find("obscript.dead"); old != reference.mCustomState.end())
                {
                    const auto* dead = std::get_if<bool>(&old->second);
                    if (!dead || *dead != (life->second->mPhase == ActorLifePhase::Dead))
                        throw std::runtime_error("TES4 native actor life conflicts with legacy obscript.dead");
                }
        std::uint64_t previousEvent = 0;
        for (const auto& event : mPendingDeathEvents)
        {
            if (event.mId <= previousEvent || event.mId >= mNextDeathEvent || !lives.contains(event.mActor)
                || !knownSource(event.mKiller))
                throw std::runtime_error("Invalid TES4 pending death event identity, order or reference");
            previousEvent = event.mId;
        }
        if (mVersion < 8 && mPhysicalActions != ActionLedgerState{})
            throw std::runtime_error("TES4 runtime-state versions before 8 cannot contain physical actions");
        try
        {
            ActionLedger{}.restore(mPhysicalActions);
        }
        catch (const std::invalid_argument& error)
        {
            throw std::runtime_error(std::string("Invalid TES4 physical actions: ") + error.what());
        }
        if (mVersion < 20 && !mPhysicalActionOwners.empty())
            throw std::runtime_error("TES4 physical action owners require runtime-state version 20");
        const std::set<std::uint64_t> pendingActions(mPhysicalActions.mPending.begin(), mPhysicalActions.mPending.end());
        for (const auto& [id, actor] : mPhysicalActionOwners)
        {
            const auto life = lives.find(actor);
            if (!pendingActions.contains(id) || !nativeActors.contains(actor) || life == lives.end()
                || life->second->mPhase != ActorLifePhase::Alive)
                throw std::runtime_error("Invalid, dangling or incapacitated TES4 physical action owner");
        }
        if (mVersion < 21 && !mNativeMeleeStates.empty())
            throw std::runtime_error("TES4 melee state requires runtime-state version 21");
        if (mVersion < 23 && !mNativeAnimationClocks.empty())
            throw std::runtime_error("TES4 animation clocks require runtime-state version23");
        if (mNativeMovement)
        {
            if (mVersion < 62)
                throw std::runtime_error("TES4 actor movement requires runtime-state version62");
            checkSize(mNativeMovement->mActors.size(), "native actor movement list");
            for (const auto& [actor, movement] : mNativeMovement->mActors)
            {
                movement.validate();
                if (mVersion < 63 && movement.mPositionAdjusted)
                    throw std::runtime_error("TES4 mechanics position adjustment requires version63");
                const auto owner = nativeActors.find(actor);
                if (owner == nativeActors.end() || owner->second != movement.mBase
                    || !knownSource(movement.mStandingOn) || movement.mStandingOn == actor)
                    throw std::runtime_error("Dangling or mismatched TES4 actor movement binding");
            }
        }
        checkSize(mNativeActorKnockback.size(), "native actor knockback list");
        if (mNativePlayerFurniture)
        {
            const auto& seat = *mNativePlayerFurniture;
            const auto reference = std::find_if(mReferences.begin(), mReferences.end(), [&](const auto& ref) {
                return ref.mKey == seat.mReference;
            });
            const auto validHash = [](const std::string& hash) {
                return hash.size() == 32 && std::all_of(hash.begin(), hash.end(), [](char c) {
                    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
                });
            };
            if (mVersion < 106 || !seat.mReference.isContent() || !seat.mBase.isContent()
                || seat.mCell != mPlayer.mCell || reference == mReferences.end()
                || reference->mBase != seat.mBase || reference->mCell != seat.mCell
                || !reference->mEnabled || reference->mDeleted || seat.mMarker >= 30
                || seat.mPhase < 2 || seat.mPhase > 4 || !std::isfinite(seat.mElapsed) || seat.mElapsed < 0
                || seat.mElapsed > 120 || !std::isfinite(seat.mLookYaw) || !std::isfinite(seat.mScale) || seat.mScale <= 0
                || seat.mActorModel.empty() || !validHash(seat.mModelHash)
                || !std::all_of(seat.mClipHashes.begin(), seat.mClipHashes.end(), validHash))
                throw std::runtime_error("Invalid Player furniture owner or lifecycle");
            for (unsigned i = 0; i < 3; ++i)
                if (!std::isfinite(seat.mPlacement.pos[i]) || !std::isfinite(seat.mPlacement.rot[i])
                    || seat.mPlacement.pos[i] != reference->mPosition.pos[i]
                    || seat.mPlacement.rot[i] != reference->mPosition.rot[i])
                    throw std::runtime_error("Player furniture placement changed");
        }
        checkSize(mNativeLooseWeapons.size(), "native loose weapon list");
        if (mVersion < 53 && !mNativeLooseWeapons.empty())
            throw std::runtime_error("TES4 loose weapon physics requires runtime-state version53");
        for (const auto& [reference, weapon] : mNativeLooseWeapons)
        {
            weapon.validate();
            if (mVersion < 103 && !weapon.mAdditionalBodies.empty())
                throw std::runtime_error("Articulated loose item physics requires runtime-state version103");
            const auto owner = actorBases.find(reference);
            if (reference.isNull() || owner == actorBases.end() || owner->second != weapon.mBase
                || nativeActors.contains(reference) || reference == mPlayer.mReference)
                throw std::runtime_error("Dangling, actor or mismatched TES4 loose weapon owner");
        }
        checkSize(mNativeGetUpIdles.size(), "native GetUp IDLE list");
        if (mVersion < 71 && !mNativeGetUpIdles.empty())
            throw std::runtime_error("Native GetUp IDLE ownership requires schema71");
        for (const auto& [actor, idle] : mNativeGetUpIdles)
        {
            idle.validate();
            const auto values = nativeActors.find(actor);
            const auto life = lives.find(actor);
            if (values == nativeActors.end() || values->second != idle.mBase
                || life == lives.end() || life->second->mBase != idle.mBase
                || runtimeReferenceKey(actor) != actor
                || ESM::FormKey::deserialize(actor.serialize()) != actor)
                throw std::runtime_error("Dangling or mismatched native GetUp IDLE owner");
        }
        checkSize(mNativeGetUpPlayback.size(), "native GetUp playback list");
        if (mVersion < 72 && !mNativeGetUpPlayback.empty())
            throw std::runtime_error("Native GetUp playback requires schema72");
        for (const auto& [actor, playback] : mNativeGetUpPlayback)
        {
            if (mVersion < 73 && !playback.mRequestSelections.empty())
                throw std::runtime_error("GetUp request selections require schema73");
            if (mVersion < 74 && !playback.mPendingRequests.empty())
                throw std::runtime_error("Pending GetUp requests require schema74");
            if (mVersion < 75 && playback.mPhysicalHit)
                throw std::runtime_error("Owned physical hit requires schema75");
            if (!nativeActors.contains(actor) || !lives.contains(actor)
                || runtimeReferenceKey(actor) != actor || ESM::FormKey::deserialize(actor.serialize()) != actor)
                throw std::runtime_error("Dangling native GetUp playback owner");
            const auto clock = mNativeAnimationClocks.find(actor);
            playback.validate(clock == mNativeAnimationClocks.end() ? std::nullopt : std::optional(clock->second));
            if (playback.mPhysicalHit)
            {
                const auto& hit = *playback.mPhysicalHit;
                const auto values = std::find_if(mNativeActorValues.begin(), mNativeActorValues.end(),
                    [&](const auto& value) { return value.mActor == actor; });
                const auto knocked = values->mProcessKnockedState;
                if (values->mProcess == ActorValueProcess::Low || !knocked
                    || (*knocked != 1 && *knocked != 2 && *knocked != 3 && *knocked != 5 && *knocked != 6)
                    || (!hit.mApplied && *knocked != 2)
                    || (hit.mApplied && !mNativeActorRagdolls.contains(actor))
                    || hit.mCauseAction >= mPhysicalActions.mNext || pendingActions.contains(hit.mCauseAction))
                    throw std::runtime_error("Physical hit lost its consumed contact, process or body ownership");
            }
            for (const auto& [id, resource] : playback.mResources)
                if (resource.mBase != nativeActors.at(actor) || resource.mBase != lives.at(actor)->mBase)
                    throw std::runtime_error("GetUp graph resource belongs to another actor base");
            for (const auto& [id, pending] : playback.mPendingRequests)
                if (pending.mBase != nativeActors.at(actor) || pending.mBase != lives.at(actor)->mBase)
                    throw std::runtime_error("Pending GetUp request belongs to another actor base");
        }
        checkSize(mNativeAnimatedReferences.size(), "animated reference body list");
        if (mVersion < 85 && !mNativeAnimatedReferences.empty())
            throw std::runtime_error("Animated reference bodies require runtime-state version85");
        for (const auto& [reference, pose] : mNativeAnimatedReferences)
        {
            pose.validate();
            const auto owner = actorBases.find(reference);
            if (reference.isNull() || owner == actorBases.end() || owner->second != pose.mBase
                || nativeActors.contains(reference) || reference == mPlayer.mReference
                || mNativeLooseWeapons.contains(reference))
                throw std::runtime_error("Dangling, conflicting or mismatched animated reference owner");
        }
        checkSize(mNativeActorRagdolls.size(), "native actor ragdoll list");
        checkSize(mNativeTrapContacts.size(), "native trap contact list");
        if (mVersion < 86 && !mNativeTrapContacts.empty())
            throw std::runtime_error("Trap contacts require runtime-state version86");
        for (const auto& contact : mNativeTrapContacts)
        {
            const auto graph = mNativeAnimatedReferences.find(contact.mReference);
            const bool phantom = phantomTrapOwners.contains(contact.mReference)
                && contact.mReference != mPlayer.mReference && !nativeActors.contains(contact.mReference);
            if ((graph == mNativeAnimatedReferences.end() && !phantom)
                || contact.mActor.isNull()
                || (contact.mActor != mPlayer.mReference && !nativeActors.contains(contact.mActor)))
                throw std::runtime_error("Dangling trap contact owner or actor");
            // The world admission layer verifies the winning phantom model and body record.
            if (graph == mNativeAnimatedReferences.end()) continue;
            const auto& bodies = graph->second.mBodies;
            const auto body = std::find_if(bodies.begin(), bodies.end(), [&](const auto& candidate) {
                return candidate.mRecord == contact.mBodyRecord;
            });
            if (body == bodies.end() || body->mNativeMotion == RuntimeRagdollMotion::Fixed)
                throw std::runtime_error("Trap contact has no movable body");
        }
        if (mVersion < 31 && !mNativeActorRagdolls.empty())
            throw std::runtime_error("TES4 actor ragdolls require runtime-state version31");
        for (const auto& [actor, pose] : mNativeActorRagdolls)
        {
            pose.validate();
            if (std::any_of(pose.mBodies.begin(), pose.mBodies.end(), [](const auto& body) {
                    return body.mNativeMotion == RuntimeRagdollMotion::Fixed;
                }))
                throw std::runtime_error("Fixed anchors are only supported for animated scenery");
            if (mVersion < 32 && pose.mBodies.front().mNativePackedVelocity)
                throw std::runtime_error("TES4 packed ragdoll velocities require runtime-state version32");
            if (mVersion < 33 && pose.mBodies.front().mNativeMotion)
                throw std::runtime_error("TES4 logical ragdoll motion requires runtime-state version33");
            if (mVersion < 34 && pose.mNativeBlends)
                throw std::runtime_error("TES4 native blend snapshots require runtime-state version34");
            if (mVersion < 51 && pose.mNativeBlends
                && std::any_of(pose.mNativeBlends->begin(), pose.mNativeBlends->end(),
                    [](const auto& blend) { return blend.mRegistration.has_value(); }))
                throw std::runtime_error("TES4 blend registration state requires runtime-state version51");
            if (mVersion < 35 && pose.mNativeControllers)
                throw std::runtime_error("TES4 ragdoll controllers require runtime-state version35");
            if (mVersion < 52 && pose.mInternalFilters)
                throw std::runtime_error("TES4 internal filters require runtime-state version52");
            if (mVersion < 50 && pose.mWorldRegistration)
                throw std::runtime_error("TES4 World registrations require runtime-state version50");
            const auto values = nativeActors.find(actor);
            if (values == nativeActors.end() || !lives.contains(actor) || values->second != pose.mBase)
                throw std::runtime_error("Dangling or mismatched TES4 ragdoll owner");
        }
        if (mVersion < 30 && !mNativeActorKnockback.empty())
            throw std::runtime_error("TES4 actor knockback requires runtime-state version30");
        for (const auto& [actor, pulse] : mNativeActorKnockback)
        {
            if (!nativeActors.contains(actor) || !lives.contains(actor)
                || !std::isfinite(pulse.mRemaining) || pulse.mRemaining < 0)
                throw std::runtime_error("Invalid or dangling TES4 native actor knockback");
            for (float component : pulse.mAcceleration)
                if (!std::isfinite(component))
                    throw std::runtime_error("Nonfinite TES4 native actor knockback");
        }
        for (const auto& [actor, clock] : mNativeAnimationClocks)
            if (!nativeActors.contains(actor) || !lives.contains(actor) || !std::isfinite(clock) || clock < 0)
                throw std::runtime_error("Invalid or dangling TES4 native animation clock");
        std::map<ESM::FormKey, const RuntimeActorValues*> reactionValues;
        if (std::any_of(mNativeMeleeStates.begin(), mNativeMeleeStates.end(),
                [](const auto& entry) { return entry.second.mDodge || entry.second.mReaction || entry.second.mFirstPerson
                    || entry.second.mPassiveSequence || !entry.second.mRetiringSequences.empty()
                    || !entry.second.mHeldBlocks.empty()
                    || (entry.second.mStrike && entry.second.mStrike->mKind == MeleeStrikeKind::Counter); }))
            for (const auto& values : mNativeActorValues) reactionValues.emplace(values.mActor, &values);
        std::set<std::uint64_t> meleeIds;
        for (const auto& [actor, melee] : mNativeMeleeStates)
        {
            melee.validate();
            if (melee.mDodge)
            {
                const auto values = reactionValues.find(actor);
                const auto& dodge = *melee.mDodge;
                if (mVersion < 77 || !meleeIds.insert(dodge.mActionId).second
                    || !mNativeAnimationClocks.contains(actor) || dodge.mActionId >= mPhysicalActions.mNext
                    || pendingActions.contains(dodge.mActionId) || values == reactionValues.end()
                    || values->second->mOwner != ActorValueOwner::Player
                    || values->second->mProcess != ActorValueProcess::Active
                    || values->second->mProcessKnockedState != 0 || values->second->mProcessAction != 9)
                    throw std::runtime_error("Lost TES4 blocking dodge process/action ownership");
            }
            if (mVersion < 76 && melee.mInput.mRequireRelease)
                throw std::runtime_error("Release-required TES4 melee input requires schema76");
            const auto life = lives.find(actor);
            if (!nativeActors.contains(actor) || life == lives.end() || life->second->mPhase != ActorLifePhase::Alive)
                throw std::runtime_error("Dangling or incapacitated TES4 melee state owner");
            const auto validateCounter = [&](const RuntimeMeleeStrike& strike, bool primary, float counterClock) {
                if (strike.mKind != MeleeStrikeKind::Counter) return;
                const auto values = reactionValues.find(actor);
                if (mVersion < 60 || (primary && (values == reactionValues.end()
                        || values->second->mProcess != ActorValueProcess::Active
                        || values->second->mProcessAction != strike.processAction())))
                    throw std::runtime_error("Unsupported or mismatched TES4 counter action");
                if (strike.mInactive && strike.mRetirement && (!strike.mRetirement->mStartClock
                        || counterClock < static_cast<float>(double(*strike.mRetirement->mStartClock)
                            + strike.mRetirement->mDuration)))
                    throw std::runtime_error("Premature TES4 counter deactivation");
            };
            if (melee.mStrike) validateCounter(*melee.mStrike, true,
                mNativeAnimationClocks.contains(actor) ? mNativeAnimationClocks.at(actor) : 0.f);
            if (melee.mFirstPerson && melee.mFirstPerson->mStrike)
                validateCounter(*melee.mFirstPerson->mStrike, false, melee.mFirstPerson->mClock);
            const auto validatePassive = [&](const std::optional<RuntimePassiveMeleeSequence>& passive, float clock) {
                if (!passive) return;
                if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&passive->mSequence))
                    validateCounter(*strike, false, clock);
                const auto values = reactionValues.find(actor);
                if (mVersion < 59 || !mNativeAnimationClocks.contains(actor)
                    || passive->cause() >= mPhysicalActions.mNext || pendingActions.contains(passive->cause())
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned, replaying or unsupported TES4 passive sequence");
                if (const auto* reaction = std::get_if<RuntimeMeleeReaction>(&passive->mSequence);
                    reaction && reaction->mInactive && reaction->mRetirement
                    && clock < static_cast<float>(double(*reaction->mRetirement->mStartClock)
                        + reaction->mRetirement->mDuration))
                    throw std::runtime_error("Premature TES4 passive reaction deactivation");
            };
            const auto clock = mNativeAnimationClocks.find(actor);
            validatePassive(melee.mPassiveSequence, clock == mNativeAnimationClocks.end() ? 0.f : clock->second);
            if (melee.mFirstPerson)
                validatePassive(melee.mFirstPerson->mPassiveSequence, melee.mFirstPerson->mClock);
            const auto validateHeld = [&](const auto& sequences, float viewClock) {
                if (sequences.empty()) return;
                const auto values = reactionValues.find(actor);
                if (mVersion < 61 || clock == mNativeAnimationClocks.end()
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned or unsupported TES4 held-block cache");
                for (const auto& sequence : sequences)
                    if (sequence.mRetirement && sequence.mRetirement->mStartClock)
                    {
                        const float start = *sequence.mRetirement->mStartClock;
                        if (start > viewClock || (sequence.mInactive && viewClock
                                < static_cast<float>(double(start) + sequence.mRetirement->mDuration)))
                            throw std::runtime_error("Invalid TES4 held-block retirement clock");
                    }
            };
            validateHeld(melee.mHeldBlocks, clock == mNativeAnimationClocks.end() ? 0.f : clock->second);
            if (melee.mFirstPerson) validateHeld(melee.mFirstPerson->mHeldBlocks, melee.mFirstPerson->mClock);
            if (melee.mAiIntent)
            {
                const auto& target = melee.mAiIntent->mTarget;
                const auto targetLife = lives.find(target);
                const auto pair = actor < target ? std::make_pair(actor, target) : std::make_pair(target, actor);
                if (mVersion < 28 || actor == mPlayer.mReference || target == actor
                    || !nativeActors.contains(target) || targetLife == lives.end()
                    || targetLife->second->mPhase != ActorLifePhase::Alive
                    || !mNativeCombatEngagements.contains(pair))
                    throw std::runtime_error("Invalid, dangling or unsupported TES4 melee AI intent");
            }
            if (melee.mReaction)
            {
                const auto& reaction = *melee.mReaction;
                const auto values = reactionValues.find(actor);
                if (mVersion < 54 || (mVersion < 56 && reaction.mPoseSnapshot)
                    || !mNativeAnimationClocks.contains(actor)
                    || reaction.mContactId >= mPhysicalActions.mNext || pendingActions.contains(reaction.mContactId)
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active
                    || values->second->mProcessAction != reaction.processAction())
                    throw std::runtime_error("Unowned, replaying or mismatched TES4 melee reaction");
                if (reaction.mInactive && (mVersion < 55
                        || (reaction.mRetirement && mNativeAnimationClocks.at(actor)
                            < static_cast<float>(double(*reaction.mRetirement->mStartClock)
                                + reaction.mRetirement->mDuration))))
                    throw std::runtime_error("Premature or unsupported TES4 melee reaction deactivation");
            }
            if (melee.mFirstPerson)
            {
                const auto values = reactionValues.find(actor);
                if (mVersion < 57 || actor != mPlayer.mReference || !mNativeAnimationClocks.contains(actor)
                    || values == reactionValues.end() || values->second->mOwner != ActorValueOwner::Player
                    || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned or unsupported TES4 first-person melee state");
                if (const auto& reaction = melee.mFirstPerson->mReaction;
                    reaction && (reaction->mContactId >= mPhysicalActions.mNext
                        || pendingActions.contains(reaction->mContactId)))
                    throw std::runtime_error("Unowned or replaying TES4 first-person melee reaction");
                if (const auto& strike = melee.mFirstPerson->mStrike; strike)
                {
                    if (mVersion < 58 || strike->mActionId >= mPhysicalActions.mNext
                        || (!melee.mStrike && (!strike->mContactCommitted
                            || pendingActions.contains(strike->mActionId))))
                        throw std::runtime_error("Unowned or replaying TES4 first-person melee strike");
                }
                for (const auto& sequence : melee.mFirstPerson->mRetiringSequences)
                    if (mVersion < 58 || sequence.mContactId >= mPhysicalActions.mNext
                        || pendingActions.contains(sequence.mContactId))
                        throw std::runtime_error("Unowned or replaying TES4 first-person retiring sequence");
            }
            for (const auto& sequence : melee.mRetiringSequences)
            {
                const auto values = reactionValues.find(actor);
                if (mVersion < 55 || !mNativeAnimationClocks.contains(actor)
                    || sequence.mContactId >= mPhysicalActions.mNext || pendingActions.contains(sequence.mContactId)
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned or replaying TES4 retiring melee sequence");
            }
            if (melee.mStrike)
            {
                const auto& strike = *melee.mStrike;
                if (mVersion < 58 && strike.mPoseSnapshot)
                    throw std::runtime_error("TES4 captured strike pose requires version58");
                if (mVersion < 22 && strike.mOrdinaryPhase != OrdinaryMeleePhase::Start)
                    throw std::runtime_error("TES4 ordinary melee phase requires runtime-state version 22");
                if (mVersion < 49 && strike.mPowerPhase)
                    throw std::runtime_error("TES4 power melee phase requires runtime-state version49");
                if (strike.mSequenceTiming && (mVersion < 23 || !mNativeAnimationClocks.contains(actor)))
                    throw std::runtime_error("TES4 sequence timing requires version23 and an actor clock");
                const auto owner = mPhysicalActionOwners.find(strike.mActionId);
                const bool pending = pendingActions.contains(strike.mActionId);
                if (!meleeIds.insert(strike.mActionId).second || strike.mActionId >= mPhysicalActions.mNext
                    || (strike.mContactCommitted ? pending
                        : !pending || owner == mPhysicalActionOwners.end() || owner->second != actor))
                    throw std::runtime_error("Invalid, duplicate or replaying TES4 melee action identity");
            }
        }
        checkSize(mNativeMagicProjectiles.size(), "native magic projectile list");
        checkSize(mNativeArrowProjectiles.size(), "native arrow projectile list");
        if (!mNextArrowProjectile || (mVersion < 96 && (!mNativeArrowProjectiles.empty() || mNextArrowProjectile != 1)))
            throw std::runtime_error("Native arrow flight requires runtime-state version96");
        for (const auto& [id, projectile] : mNativeArrowProjectiles)
        {
            projectile.validate();
            if (projectile.mEnchanted && mVersion < 115)
                throw std::runtime_error("Charged arrow flight requires runtime-state version 115");
            if (!projectile.mPoison.isNull() && mVersion < 125)
                throw std::runtime_error("Poisoned arrow flight requires runtime-state version 125");
            if (!projectile.mPoison.isNull() && projectile.mCaster != mPlayer.mReference)
                throw std::runtime_error("Poisoned arrow flight requires its Player owner");
            if (!id || id >= mNextArrowProjectile || !nativeActors.contains(projectile.mCaster))
                throw std::runtime_error("Dangling native arrow caster or serial");
        }
        if (!mNextMagicProjectile || (mVersion < 88 && (!mNativeMagicProjectiles.empty() || mNextMagicProjectile != 1)))
            throw std::runtime_error("Invalid native magic projectile serial or state version");
        for (const auto& [id, projectile] : mNativeMagicProjectiles)
        {
            projectile.validate();
            if (!projectile.mTarget.isNull() && (mVersion < 132 || !nativeActors.contains(projectile.mTarget)
                    || nativeActors.contains(projectile.mCaster)))
                throw std::runtime_error("Invalid native marker projectile recipient");
            if (mVersion < 119 && (projectile.mEffectCode == ESM::fourCC("CHML")
                || projectile.mEffectCode == ESM::fourCC("DSPL")))
                throw std::runtime_error("Scripted utility projectiles require TES4 runtime v119");
            const bool placedDamageSource = (projectile.mEffectCode == ESM::fourCC("FIDG")
                    || projectile.mEffectCode == ESM::fourCC("SHDG") || projectile.mEffectCode == ESM::fourCC("DGHE")
                    || (mVersion >= 132 && projectile.mEffectCode == ESM::fourCC("REHE")))
                && projectile.mCaster.isContent() && actorBases.contains(projectile.mCaster);
            if (!id || id >= mNextMagicProjectile || (!nativeActors.contains(projectile.mCaster) && !placedDamageSource))
                throw std::runtime_error("Dangling native magic projectile caster or serial");
        }
        checkSize(mNativeSpellCasts.size(), "native spell cast list");
        if (mVersion < 87 && !mNativeSpellCasts.empty())
            throw std::runtime_error("Native spell casts require runtime-state version87");
        for (const auto& [actor, cast] : mNativeSpellCasts)
        {
            cast.validate();
            const auto life = lives.find(actor);
            const auto melee = mNativeMeleeStates.find(actor);
            if (!nativeActors.contains(actor) || life == lives.end() || life->second->mPhase != ActorLifePhase::Alive
                || mNativeBowStates.contains(actor)
                || (melee != mNativeMeleeStates.end() && (melee->second.mStrike || melee->second.mReaction
                    || melee->second.mDodge || melee->second.mPassiveSequence
                    || (melee->second.mFirstPerson && (melee->second.mFirstPerson->mStrike
                        || melee->second.mFirstPerson->mReaction || melee->second.mFirstPerson->mPassiveSequence)))))
                throw std::runtime_error("Dangling, dead or conflicting native spell caster");
        }
        if (mVersion < 38 && !mNativeBowStates.empty())
            throw std::runtime_error("TES4 owned bow playback requires runtime-state version38");
        for (const auto& [actor, bow] : mNativeBowStates)
        {
            bow.validate();
            if (bow.mPlayerHoldLatched && (mVersion < 39 || actor != mPlayer.mReference))
                throw std::runtime_error("Native Player bow hold latch requires Player ownership and version39");
            const auto life = lives.find(actor);
            const auto melee = mNativeMeleeStates.find(actor);
            const auto owner = mPhysicalActionOwners.find(bow.mActionId);
            const bool pending = pendingActions.contains(bow.mActionId);
            if (!nativeActors.contains(actor) || life == lives.end()
                || life->second->mPhase != ActorLifePhase::Alive || !mNativeAnimationClocks.contains(actor)
                || (melee != mNativeMeleeStates.end() && (melee->second.mStrike || melee->second.mReaction
                    || melee->second.mPassiveSequence
                    || (melee->second.mFirstPerson && (melee->second.mFirstPerson->mReaction
                        || melee->second.mFirstPerson->mStrike || melee->second.mFirstPerson->mPassiveSequence))))
                || !meleeIds.insert(bow.mActionId).second || bow.mActionId >= mPhysicalActions.mNext
                || (bow.mReleaseCommitted ? pending
                    : !pending || owner == mPhysicalActionOwners.end() || owner->second != actor))
                throw std::runtime_error("Dangling, duplicate or replaying TES4 bow ownership");
        }
        if (mVersion < 6 && !mPendingPackageDone.empty())
            throw std::runtime_error("TES4 runtime-state versions before 6 cannot contain pending package events");
        for (const RuntimePackageDoneEvent& event : mPendingPackageDone)
            if (event.mActor.isNull() || event.mPackage.isNull() || event.mKind > PackageEventKind::Start
                || (mVersion < 112 && event.mKind != PackageEventKind::Done))
                throw std::runtime_error("Invalid TES4 pending package completion identity");
        if (mVersion < 2 && (mScriptEventSequence != 0 || !mScriptInstances.empty() || !mQuests.empty()))
            throw std::runtime_error("TES4 runtime-state version 1 cannot contain ObScript state");
        if (mVersion < 5 && !mDetectionVectors.empty())
            throw std::runtime_error("TES4 runtime-state version 1/2/3/4 cannot contain detection vectors");
        if (mVersion < 3 && (!mPlayer.mName.empty() || !mPlayer.mRace.isNull() || !mPlayer.mClass.isNull()
                || !mPlayer.mBirthSign.isNull() || mPlayer.mFemale || mPlayer.mCharacterGenerationFlags != 0))
            throw std::runtime_error("TES4 runtime-state version 1/2 cannot contain character-generation state");
        if (mVersion >= 3
            && (mPlayer.mName.size() > 1024 || mPlayer.mRace.isNull() || mPlayer.mClass.isNull()))
            throw std::runtime_error("Invalid TES4 runtime-state character-generation state");
        if (mPlayer.mAwardedSkillBooks.size() > sMaximumCollectionSize
            || (mVersion < 101 && !mPlayer.mAwardedSkillBooks.empty()))
            throw std::runtime_error("Invalid TES4 awarded skill-book history/version");
        for (const auto& book : mPlayer.mAwardedSkillBooks)
            if (!book.isContent() || ESM::FormKey::deserialize(book.serialize()) != book)
                throw std::runtime_error("Invalid TES4 awarded skill-book base");
        if (mPlayer.mCharacterGeneration)
        {
            if (mVersion < 80)
                throw std::runtime_error("native chargen history requires version80");
            mPlayer.mCharacterGeneration->validate();
        }
        if (mVersion >= 3 && mPlayer.mCharacterGenerationFlags > 0x1f)
            throw std::runtime_error("Invalid TES4 runtime-state character-generation flags");

        if (mPlayer.mReference.isNull() || mPlayer.mCell.isNull())
            throw std::runtime_error("TES4 runtime-state player has a null required FormKey");

        std::set<std::string> plugins;
        for (const RuntimeContentIdentity& content : mContent)
        {
            const std::string plugin = ESM::normalizePluginName(content.mPlugin);
            if (!plugins.insert(plugin).second)
                throw std::runtime_error("Duplicate TES4 runtime-state content identity: " + plugin);
            if (content.mFingerprint.empty())
                throw std::runtime_error("TES4 runtime-state content fingerprint is empty");
        }

        validatePosition(mPlayer.mPosition);
        for (const auto& [name, value] : mPlayer.mActorValues)
        {
            if (name.empty() || !std::isfinite(value))
                throw std::runtime_error("Invalid TES4 runtime-state player actor value");
        }
        std::set<ESM::FormKey> inventoryScriptOwners;
        const auto validateInventory = [&](const std::vector<RuntimeInventoryItem>& inventory,
                                           std::string_view label, bool actorInventory) {
            std::uint32_t occupiedSlots = 0;
            std::uint8_t occupiedHotkeys = 0;
            for (const RuntimeInventoryItem& item : inventory)
            {
                validateOwnershipExtras(item.mOwnershipRank, item.mOwnershipGlobal, mVersion);
                if (item.mNegativeCount && (mVersion < 109 || item.mCount <= 0))
                    throw std::runtime_error("Invalid signed native inventory stack");
                if (!item.mWeaponPoison.isNull() && (mVersion < 104 || !weaponPoisonIdentity(item.mWeaponPoison)
                    || (mVersion < 105 && item.mWeaponPoison.isDynamic())
                    || ESM::FormKey::deserialize(item.mWeaponPoison.serialize()) != item.mWeaponPoison
                    || item.mCount != 1 || item.mBoundSource))
                    throw std::runtime_error("Invalid native weapon coating");
                if (!item.mScriptOwner.isNull())
                {
                    const auto& key = item.mScriptOwner;
                    if (mVersion < 97 || !key.isDynamic() || key.mNamespace != "inventory-script"
                        || !key.mValue || key.mValue >= mNextDynamicSerial || item.mCount != 1
                        || ESM::FormKey::deserialize(key.serialize()) != key
                        || !inventoryScriptOwners.insert(key).second)
                        throw std::runtime_error("Invalid or duplicate inventory script identity");
                }
                if (item.mBoundSource && (mVersion < 83 || !item.mBoundSource->mSpell.isContent()
                    || ESM::FormKey::deserialize(item.mBoundSource->mSpell.serialize()) != item.mBoundSource->mSpell
                    || item.mCount != 1 || item.mHotkey != -1))
                    throw std::runtime_error("Invalid or unsupported native bound item source");
                if (item.mExtraScale && (mVersion < 48 || !std::isfinite(*item.mExtraScale)))
                    throw std::runtime_error("Invalid or unsupported native inventory scale");
                if (item.mBase.isNull() || item.mCount == 0 || (mVersion >= 4 && item.mCount < 0))
                    throw std::runtime_error("Invalid TES4 runtime-state " + std::string(label) + " entry");
                if (mVersion < 4)
                {
                    if (item.mCondition != -1 || item.mCharge != -1.f || item.mEquippedSlots != 0
                        || item.mHotkey != -1 || !item.mOwner.isNull() || item.mRemainingUsageTime != -1.f)
                        throw std::runtime_error("TES4 runtime-state version 1/2/3 cannot contain M13 item state");
                    continue;
                }
                if (!std::isfinite(item.mCondition) || (item.mCondition < 0 && item.mCondition != -1.f)
                    || item.mCondition > std::numeric_limits<float>::max()
                    || !std::isfinite(item.mCharge) || item.mCharge < -1.f
                    || !std::isfinite(item.mRemainingUsageTime) || item.mRemainingUsageTime < -1.f
                    || (item.mEquippedSlots & ~0x7ffffu) != 0 || item.mHotkey < -1 || item.mHotkey > 7)
                    throw std::runtime_error("Invalid TES4 runtime-state " + std::string(label) + " metadata");
                if (mVersion < 24 && (double(item.mCondition) > std::numeric_limits<std::int32_t>::max()
                    || std::trunc(item.mCondition) != item.mCondition
                    || (item.mCondition == 0 && std::signbit(item.mCondition))))
                    throw std::runtime_error("Fractional TES4 condition requires runtime-state version24");
                if (!actorInventory && item.mHotkey != -1)
                    throw std::runtime_error("TES4 reference inventory cannot contain player hotkeys");
                if ((occupiedSlots & item.mEquippedSlots) != 0)
                    throw std::runtime_error("Conflicting TES4 runtime-state equipped slots");
                occupiedSlots |= item.mEquippedSlots;
                if (item.mHotkey >= 0)
                {
                    const std::uint8_t bit = static_cast<std::uint8_t>(1u << item.mHotkey);
                    if ((occupiedHotkeys & bit) != 0)
                        throw std::runtime_error("Duplicate TES4 runtime-state inventory hotkey");
                    occupiedHotkeys |= bit;
                }
            }
        };
        validateInventory(mPlayer.mInventory, "player inventory", true);
        checkSize(mNativeBoundAbilities.size(), "bound ability owner map");
        if (mVersion < 83 && !mNativeBoundAbilities.empty())
            throw std::runtime_error("Bound abilities require runtime-state version83");
        for (const auto& [actor, abilities] : mNativeBoundAbilities)
        {
            if (actor.isNull() || abilities.empty()) throw std::runtime_error("Invalid bound ability owner");
            checkSize(abilities.size(), "bound ability list");
            std::set<ESM::FormKey> spells;
            for (const auto& ability : abilities)
            {
                if (!ability.mSpell.isContent()
                    || ESM::FormKey::deserialize(ability.mSpell.serialize()) != ability.mSpell
                    || !spells.insert(ability.mSpell).second)
                    throw std::runtime_error("Invalid or duplicate bound ability spell");
                validateInventory(ability.mDisplacedEquipment, "displaced bound equipment", false);
                if (!std::isfinite(ability.mRemainingSeconds) || ability.mRemainingSeconds < 0
                    || (ability.mRemainingSeconds > 0 && (mVersion < 111 || actor != mPlayer.mReference)))
                    throw std::runtime_error("Invalid bound spell timer");
                for (const auto& item : ability.mDisplacedEquipment)
                    if (item.mBoundSource || item.mCount != 1 || !item.mEquippedSlots)
                        throw std::runtime_error("Invalid displaced bound equipment instance");
            }
        }
        const auto validateBoundInstances = [&](const ESM::FormKey& actor,
                                                const std::vector<RuntimeInventoryItem>& inventory) {
            std::set<BoundItemSource> sources;
            const auto owner = mNativeBoundAbilities.find(actor);
            for (const auto& item : inventory)
                if (item.mBoundSource)
                {
                    if (owner == mNativeBoundAbilities.end() || !sources.insert(*item.mBoundSource).second
                        || std::none_of(owner->second.begin(), owner->second.end(), [&](const auto& ability) {
                            return ability.mSpell == item.mBoundSource->mSpell;
                        })) throw std::runtime_error("Orphan or duplicate bound item instance for "
                            + actor.serialize() + " from " + item.mBoundSource->mSpell.serialize());
                }
            if (owner != mNativeBoundAbilities.end())
                for (const auto& ability : owner->second)
                    if (std::none_of(sources.begin(), sources.end(), [&](const auto& source) {
                        return source.mSpell == ability.mSpell;
                    })) throw std::runtime_error("Bound ability has no owned inventory instance for "
                        + actor.serialize() + " from " + ability.mSpell.serialize());
        };
        validateBoundInstances(mPlayer.mReference, mPlayer.mInventory);
        for (const auto& reference : mReferences)
        {
            if (reference.mKey != mPlayer.mReference)
                validateBoundInstances(reference.mKey, reference.mInventory);
            // The auxiliary player reference holds world metadata such as drop relations.
            else if (std::ranges::any_of(reference.mInventory, [](const auto& item) { return item.mBoundSource.has_value(); }))
                throw std::runtime_error("Bound player items must be in the player inventory");
        }
        for (const auto& [actor, abilities] : mNativeBoundAbilities)
            if (actor != mPlayer.mReference && std::none_of(mReferences.begin(), mReferences.end(),
                [&](const auto& ref) { return ref.mKey == actor; }))
                throw std::runtime_error("Bound ability has no saved actor reference");

        for (const auto& [key, value] : mGlobals)
        {
            if (key.isNull())
                throw std::runtime_error("TES4 runtime-state global has a null FormKey");
            validateValue(value);
        }

        std::set<ESM::FormKey> referenceKeys;
        for (const RuntimeReferenceState& reference : mReferences)
        {
            validateOwnershipExtras(reference.mOwnershipRank, reference.mOwnershipGlobal, mVersion);
            reference.mDropRelations.validate();
            if (mVersion < 47 && !reference.mDropRelations.empty())
                throw std::runtime_error("Native drop relations require runtime-state version47");
            if (reference.mKey.isNull() || reference.mBase.isNull() || reference.mCell.isNull())
                throw std::runtime_error("TES4 runtime-state reference has a null required FormKey");
            if (!referenceKeys.insert(reference.mKey).second)
                throw std::runtime_error("Duplicate TES4 runtime-state reference: " + reference.mKey.serialize());
            if (reference.mOwner && reference.mOwner->isNull())
                throw std::runtime_error("TES4 runtime-state reference has a null owner");
            if (!reference.mWeaponPoison.isNull() && (mVersion < 104 || !weaponPoisonIdentity(reference.mWeaponPoison)
                || (mVersion < 105 && reference.mWeaponPoison.isDynamic())
                || ESM::FormKey::deserialize(reference.mWeaponPoison.serialize()) != reference.mWeaponPoison))
                throw std::runtime_error("Invalid loose weapon coating");
            for (const auto extra : {reference.mItemCondition, reference.mItemCharge})
                if (extra && (mVersion < 40 || !std::isfinite(*extra) || *extra < 0))
                    throw std::runtime_error("Invalid TES4 loose item extra or runtime-state version");
            if ((reference.mItemCondition || reference.mItemCharge || !reference.mWeaponPoison.isNull())
                && (reference.mActorDrawState || nativeActors.contains(reference.mKey)
                    || lives.contains(reference.mKey) || reference.mKey == mPlayer.mReference))
                throw std::runtime_error("TES4 actor reference cannot own loose item extras");
            validatePosition(reference.mPosition);
            checkSize(reference.mInventory.size(), "reference inventory");
            checkSize(reference.mCustomState.size(), "reference custom state");
            validateInventory(reference.mInventory, "reference inventory", false);
            for (const auto& [name, value] : reference.mCustomState)
            {
                if (name.empty())
                    throw std::runtime_error("TES4 runtime-state custom-state key is empty");
                validateValue(value);
                if (name == "obscript.look_target" || name == "obscript.last_activator")
                {
                    const auto* saved = std::get_if<std::string>(&value);
                    try
                    {
                        if (saved == nullptr || *saved == "null"
                            || ESM::FormKey::deserialize(*saved).serialize() != *saved)
                            throw std::invalid_argument("expected a canonical non-null FormKey");
                    }
                    catch (const std::invalid_argument&)
                    {
                        throw std::runtime_error("Invalid TES4 scripted reference in " + name);
                    }
                }
            }
        }

        std::set<std::pair<std::string, ESM::FormKey>> scriptKeys;
        for (const RuntimeScriptInstance& script : mScriptInstances)
        {
            if (script.mContext.isDynamic() && script.mContext.mNamespace == "inventory-script"
                && !inventoryScriptOwners.contains(script.mContext))
                throw std::runtime_error("Dangling inventory script instance");
            if (script.mUnit.empty() || script.mContext.isNull())
                throw std::runtime_error("TES4 runtime-state script instance has a null identity");
            if (!scriptKeys.emplace(script.mUnit, script.mContext).second)
                throw std::runtime_error("Duplicate TES4 runtime-state script instance: " + script.mUnit);
            checkSize(script.mLocals.size(), "script local list");
            for (const RuntimeScriptValue& value : script.mLocals)
                validateScriptValue(value);
            if (const auto& effect = script.mTimedEffect;
                effect && (mVersion < 126
                    || (script.mContext != mPlayer.mReference && !referenceKeys.contains(script.mContext))
                    || !effect->mSource.isContent()
                    || (!effect->mCaster.isNull() && (mVersion < 132 || (effect->mCaster != mPlayer.mReference
                        && !referenceKeys.contains(effect->mCaster))))
                    || !std::isfinite(effect->mRemainingSeconds) || effect->mRemainingSeconds < 0))
                throw std::runtime_error("Invalid timed TES4 script effect");
        }

        std::set<ESM::FormKey> questKeys;
        for (const RuntimeQuestState& quest : mQuests)
        {
            if (quest.mQuest.isNull() || !questKeys.insert(quest.mQuest).second)
                throw std::runtime_error("Invalid or duplicate TES4 runtime-state quest");
            if (mVersion < 122 && quest.mCompleted)
                throw std::runtime_error("TES4 runtime-state quest completion requires version 122");
            checkSize(quest.mCompletedStages.size(), "completed quest stage list");
            if (!std::is_sorted(quest.mCompletedStages.begin(), quest.mCompletedStages.end())
                || std::adjacent_find(quest.mCompletedStages.begin(), quest.mCompletedStages.end())
                    != quest.mCompletedStages.end())
                throw std::runtime_error("TES4 runtime-state completed quest stages are not sorted and unique");
            checkSize(quest.mJournal.size(), "quest journal");
            if (mVersion < 107 && !quest.mJournal.empty())
                throw std::runtime_error("TES4 runtime-state quest journal requires version 107");
            for (const auto& update : quest.mJournal)
            {
                checkSize(update.mEntries.size(), "quest journal entries");
                if (!std::ranges::binary_search(quest.mCompletedStages, update.mStage)
                    || !std::ranges::is_sorted(update.mEntries)
                    || std::ranges::adjacent_find(update.mEntries) != update.mEntries.end())
                    throw std::runtime_error("Invalid TES4 runtime-state quest journal update");
            }
        }

        if (mVersion >= 5)
        {
            if (mAiRngState == 0)
                throw std::runtime_error("TES4 runtime-state AI RNG state must be non-zero");

            std::set<ESM::FormKey> actorKeys;
            std::map<ESM::FormKey, const RuntimeActorAiState*> actorAiByKey;
            for (const RuntimeActorAiState& actor : mActorAi)
            {
                if (actor.mActor.isNull() || actor.mBase.isNull() || actor.mCell.isNull()
                    || !actorKeys.insert(actor.mActor).second)
                    throw std::runtime_error("Invalid or duplicate TES4 runtime-state actor AI identity");
                actorAiByKey.emplace(actor.mActor, &actor);
                if (!actor.mCompanionSideWith.isNull() && actor.mCompanionSideWith == actor.mActor)
                    throw std::runtime_error("TES4 actor companion side-with points to itself");
                if (actor.mSource == PackageSource::None)
                {
                    if (!actor.mPackage.isNull() || actor.mPackageType != AIPackageType::Unknown
                        || actor.mProcedure != PackageProcedure::None)
                        throw std::runtime_error("TES4 idle actor AI state contains a package");
                }
                else if (actor.mPackage.isNull() || actor.mPackageType == AIPackageType::Unknown
                    || actor.mProcedure != packageProcedure(actor.mPackageType))
                    throw std::runtime_error("TES4 active actor AI state has an invalid package identity");
                if (actor.mSource == PackageSource::Script && actor.mScriptPackage.isNull())
                    throw std::runtime_error("TES4 script-owned actor AI state has no script package");
                if (actor.mPathgrid.isNull() && actor.mPathNode != 0)
                    throw std::runtime_error("TES4 actor AI state has a node without a pathgrid");
                if (actor.mFormationIndex < -1 || actor.mRepathAttempts > 8
                    || actor.mInterruptionReason.size() > 1024)
                    throw std::runtime_error("Invalid TES4 actor AI counters: " + actor.mActor.serialize()
                        + " repath=" + std::to_string(actor.mRepathAttempts)
                        + " formation=" + std::to_string(actor.mFormationIndex)
                        + " interruption_size=" + std::to_string(actor.mInterruptionReason.size()));
                if (actor.mDoorAnimationStarted
                    && (mVersion < 7 || actor.mPhase != PackagePhase::Door || actor.mDoor.isNull()))
                    throw std::runtime_error(
                        "Invalid TES4 actor AI door-animation state: " + actor.mActor.serialize());
                const auto validTimer = [&](float value, std::string_view name) {
                    if (!std::isfinite(value) || value < 0.f)
                        throw std::runtime_error("Invalid TES4 actor AI " + std::string(name) + ": "
                            + std::to_string(value) + " for " + actor.mActor.serialize());
                };
                validTimer(actor.mActionTimer, "action timer");
                validTimer(actor.mDurationRemaining, "duration");
                validTimer(actor.mNoProgressSeconds, "no-progress timer");
                validTimer(actor.mDoorCooldown, "door cooldown");
                validTimer(actor.mLowProcessTimer, "low-process timer");
                validTimer(actor.mNextLowProcessTick, "next low-process tick");
                validatePosition(actor.mDestinationPosition);
                validatePosition(actor.mLastValidPosition);
                if (actor.mHasDestination && actor.mDestinationCell.isNull())
                    throw std::runtime_error("TES4 actor AI destination has no destination cell");
                if (static_cast<std::uint8_t>(actor.mConditionResult)
                    > static_cast<std::uint8_t>(ConditionResult::Unsupported))
                    throw std::runtime_error("Invalid TES4 actor AI condition result");
                if (actor.mScheduleWindow
                    && (!validCalendar(actor.mScheduleWindow->mStart)
                        || !validCalendar(actor.mScheduleWindow->mEnd)
                        || !std::isfinite(actor.mScheduleWindow->mDurationHours)
                        || actor.mScheduleWindow->mDurationHours < 0.0))
                    throw std::runtime_error("Invalid TES4 actor AI schedule window");
                if (static_cast<std::uint8_t>(actor.mSource) > static_cast<std::uint8_t>(PackageSource::Script)
                    || (actor.mSource != PackageSource::None
                        && static_cast<std::uint8_t>(actor.mPackageType)
                        > static_cast<std::uint8_t>(AIPackageType::Pursue))
                    || static_cast<std::uint16_t>(actor.mProcedure) > static_cast<std::uint16_t>(PackageProcedure::Pursue)
                    || static_cast<std::uint8_t>(actor.mPhase) > static_cast<std::uint8_t>(PackagePhase::Stalled)
                    || static_cast<std::uint8_t>(actor.mTier) > static_cast<std::uint8_t>(ProcessTier::Low)
                    || static_cast<std::uint8_t>(actor.mBoundary) > static_cast<std::uint8_t>(PhaseBoundary::ReadyForDialogue))
                    throw std::runtime_error("Invalid TES4 actor AI enum value");
            }

            for (const auto& [pair, day] : mDailyPackageCompletions)
                if (!actorKeys.contains(pair.first) || !pair.second.isContent()
                    || ESM::FormKey::deserialize(pair.second.serialize()) != pair.second
                    || !validCalendar(day) || day.mHour != 0.0)
                    throw std::runtime_error("Invalid daily package completion identity or day");

            std::set<std::pair<ESM::FormKey, std::uint32_t>> pathPoints;
            for (const RuntimePathPointState& point : mPathPoints)
            {
                if (point.mPathgrid.isNull() || !pathPoints.emplace(point.mPathgrid, point.mNode).second)
                    throw std::runtime_error("Invalid or duplicate TES4 path-point overlay");
            }

            std::set<std::pair<ESM::FormKey, ESM::FormKey>> companionPairs;
            std::map<ESM::FormKey, std::vector<ESM::FormKey>> companionEdges;
            for (const RuntimeCompanionRelation& relation : mCompanions)
            {
                if (relation.mLeader.isNull() || relation.mMember.isNull() || relation.mGroup.isNull()
                    || relation.mLeader == relation.mMember
                    || (relation.mFormationIndex < -1)
                    || (!relation.mSideWith.isNull() && relation.mSideWith == relation.mLeader)
                    || !companionPairs.emplace(relation.mLeader, relation.mMember).second)
                    throw std::runtime_error("Invalid or duplicate TES4 companion relation");
                if (const auto member = actorAiByKey.find(relation.mMember); member != actorAiByKey.end())
                {
                    if ((!member->second->mTarget.isNull() && member->second->mTarget != relation.mLeader)
                        || (!member->second->mCompanionGroup.isNull()
                            && member->second->mCompanionGroup != relation.mGroup)
                        || member->second->mCompanionSideWith != relation.mSideWith)
                        throw std::runtime_error("TES4 companion relation is not reciprocal in actor AI state");
                }
                companionEdges[relation.mLeader].push_back(relation.mMember);
            }
            std::map<ESM::FormKey, std::uint8_t> visit;
            std::function<bool(const ESM::FormKey&)> hasCycle = [&](const ESM::FormKey& key) -> bool {
                auto& mark = visit[key];
                if (mark == 1)
                    return true;
                if (mark == 2)
                    return false;
                mark = 1;
                const auto found = companionEdges.find(key);
                if (found != companionEdges.end())
                    for (const ESM::FormKey& member : found->second)
                        if (hasCycle(member))
                            return true;
                mark = 2;
                return false;
            };
            for (const auto& [leader, members] : companionEdges)
                if (hasCycle(leader))
                    throw std::runtime_error("TES4 companion relations contain a cycle");

            std::set<std::pair<ESM::FormKey, ESM::FormKey>> mountPairs;
            std::set<ESM::FormKey> horses;
            std::set<ESM::FormKey> riders;
            for (const RuntimeMountRelation& relation : mMounts)
            {
                if (relation.mHorse.isNull() || relation.mRider.isNull() || relation.mHorse == relation.mRider
                    || !mountPairs.emplace(relation.mHorse, relation.mRider).second
                    || !horses.insert(relation.mHorse).second || !riders.insert(relation.mRider).second)
                    throw std::runtime_error("Invalid or duplicate TES4 mount relation");

                const auto horse = actorAiByKey.find(relation.mHorse);
                const auto rider = actorAiByKey.find(relation.mRider);
                if (relation.mMounted)
                {
                    if ((horse != actorAiByKey.end() && horse->second->mRider != relation.mRider)
                        || (rider != actorAiByKey.end() && rider->second->mMount != relation.mHorse))
                        throw std::runtime_error("TES4 mounted relation is not reciprocal in actor AI state");
                }
                else if ((horse != actorAiByKey.end() && horse->second->mRider == relation.mRider)
                    || (rider != actorAiByKey.end() && rider->second->mMount == relation.mHorse))
                    throw std::runtime_error("TES4 inactive mount relation has active actor AI state");
            }

            // Actor state is authoritative while an actor is loaded.  A
            // relation may refer to an unloaded actor, so only validate the
            // reciprocal side when that side is present in this save chunk.
            for (const auto& [key, actor] : actorAiByKey)
            {
                if (!actor->mMount.isNull())
                {
                    const auto horse = actorAiByKey.find(actor->mMount);
                    if (horse != actorAiByKey.end() && horse->second->mRider != key)
                        throw std::runtime_error("TES4 actor mount state is not reciprocal");
                }
                if (!actor->mRider.isNull())
                {
                    const auto rider = actorAiByKey.find(actor->mRider);
                    if (rider != actorAiByKey.end() && rider->second->mMount != key)
                        throw std::runtime_error("TES4 actor rider state is not reciprocal");
                }
            }

            std::set<std::pair<ESM::FormKey, ESM::FormKey>> detectionPairs;
            for (const RuntimeDetectionVector& vector : mDetectionVectors)
            {
                if (vector.mObserver.isNull() || vector.mTarget.isNull() || vector.mObserver == vector.mTarget
                    || !detectionPairs.emplace(vector.mObserver, vector.mTarget).second
                    || !std::isfinite(vector.mScore) || vector.mScore < 0.0 || vector.mScore > 100.0
                    || (vector.mDetected && !vector.mLineOfSight))
                    throw std::runtime_error("Invalid or duplicate TES4 detection vector");
            }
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
        if (mVersion >= 3)
        {
            writer.string(mPlayer.mName);
            writeKey(writer, mPlayer.mRace);
            writeKey(writer, mPlayer.mClass);
            writeKey(writer, mPlayer.mBirthSign);
            writer.integer<std::uint8_t>(mPlayer.mFemale ? 1 : 0);
            writer.integer(mPlayer.mCharacterGenerationFlags);
        }

        if (mVersion >= 80)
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

        if (mVersion >= 101)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayer.mAwardedSkillBooks.size()));
            for (const auto& book : mPlayer.mAwardedSkillBooks) writeKey(writer, book);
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
            if (mVersion >= 29)
            {
                writer.integer<std::uint8_t>(reference.mActorDrawState.has_value() ? 1 : 0);
                if (reference.mActorDrawState)
                    writer.integer<std::uint8_t>(static_cast<std::uint8_t>(*reference.mActorDrawState));
            }
            if (mVersion >= 40)
                for (const auto extra : {reference.mItemCondition, reference.mItemCharge})
                {
                    writer.integer<std::uint8_t>(extra.has_value() ? 1 : 0);
                    if (extra) writer.floating(*extra);
                }
            if (mVersion >= 104) writeKey(writer, reference.mWeaponPoison);
            if (mVersion >= 41)
                writeOwnershipExtras(writer, reference.mOwnershipRank, reference.mOwnershipGlobal);
            if (mVersion >= 47)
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

        if (mVersion >= 2)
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
                if (mVersion >= 126)
                {
                    const auto& effect = script.mTimedEffect;
                    writer.integer<std::uint8_t>(effect.has_value());
                    if (effect)
                    {
                        writeKey(writer, effect->mSource);
                        writer.floating(effect->mRemainingSeconds);
                        if (mVersion >= 132) writeKey(writer, effect->mCaster);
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
                if (mVersion >= 107)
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

        if (mVersion >= 5)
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
                if (mVersion >= 7)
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

        if (mVersion >= 6)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPendingPackageDone.size()));
            for (const RuntimePackageDoneEvent& event : mPendingPackageDone)
            {
                writeKey(writer, event.mActor);
                writeKey(writer, event.mPackage);
                if (mVersion >= 112) writer.integer(static_cast<std::uint8_t>(event.mKind));
            }
        }
        if (mVersion >= 8)
        {
            writer.integer(mPhysicalActions.mNext);
            auto pending = mPhysicalActions.mPending;
            std::sort(pending.begin(), pending.end());
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(pending.size()));
            for (const auto id : pending)
                writer.integer(id);
        }
        if (mVersion >= 9)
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
                if (mVersion >= 25)
                {
                    writer.integer<std::uint8_t>(actor.mProcessKnockedState.has_value());
                    if (actor.mProcessKnockedState)
                        writer.integer<std::int8_t>(*actor.mProcessKnockedState);
                }
                if (mVersion >= 26)
                {
                    writer.integer<std::uint8_t>(actor.mProcessAction.has_value());
                    if (actor.mProcessAction)
                        writer.integer<std::int16_t>(*actor.mProcessAction);
                }
                if (mVersion >= 82)
                {
                    writer.integer<std::uint8_t>(actor.mProcessAlerted.has_value());
                    if (actor.mProcessAlerted) writer.integer<std::uint8_t>(*actor.mProcessAlerted);
                }
                if (mVersion >= 44)
                {
                    writer.integer<std::uint8_t>(actor.mBounty.has_value());
                    if (actor.mBounty)
                    {
                        writer.floating(actor.mBounty->mNormal);
                        writer.floating(actor.mBounty->mShiveringIsles);
                        writer.integer<std::uint8_t>(actor.mPlayerInShiveringIsles);
                    }
                }
                if (mVersion >= 46)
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
                if (mVersion >= 10)
                {
                    writer.integer<std::uint8_t>(actor.mPlayerFormValues.has_value());
                    if (actor.mPlayerFormValues)
                        for (const auto value : *actor.mPlayerFormValues)
                            writer.integer(value);
                }
                if (mVersion >= 17)
                {
                    writer.integer<std::uint8_t>(actor.mNonPlayerFormHealth.has_value());
                    if (actor.mNonPlayerFormHealth)
                        writer.integer(*actor.mNonPlayerFormHealth);
                }
                if (mVersion >= 18)
                {
                    writer.integer<std::uint8_t>(actor.mPassiveAbilities.has_value());
                    if (actor.mPassiveAbilities)
                    {
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mPassiveAbilities->size()));
                        for (const auto& ability : *actor.mPassiveAbilities)
                        {
                            writeKey(writer, ability.mSpell);
                            if (mVersion >= 78)
                                writer.integer(ability.mSpellType);
                            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(ability.mEffects.size()));
                            for (const auto& effect : ability.mEffects)
                            {
                                writer.integer(effect.mEffectIndex);
                                writer.integer(effect.mCode);
                                writer.integer(effect.mActorValue);
                                writer.floating(effect.mStoredMagnitude);
                                if (mVersion >= 19)
                                {
                                    writer.integer<std::uint8_t>(effect.mInitialMagnitude.has_value());
                                    if (effect.mInitialMagnitude)
                                        writer.floating(*effect.mInitialMagnitude);
                                }
                            }
                        }
                    }
                }
                if (mVersion >= 79)
                {
                    writer.integer<std::uint8_t>(actor.mLeveledContactSpells.has_value());
                    if (actor.mLeveledContactSpells)
                    {
                        writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mLeveledContactSpells->size()));
                        for (const auto& spell : *actor.mLeveledContactSpells)
                            writeKey(writer, spell);
                    }
                }
                if (mVersion >= 70)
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
                if (mVersion >= 92)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mIngredientRestoration.size()));
                    for (const auto& effect : actor.mIngredientRestoration)
                    {
                        writeKey(writer, effect.mIngredient);
                        writer.floating(effect.mElapsed);
                        if (mVersion >= 98)
                        {
                            writer.floating(effect.mMagnitude);
                            writer.floating(effect.mDuration);
                        }
                        if (mVersion >= 100) writer.integer(effect.mActorValue);
                    }
                }
                if (mVersion >= 113)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mFireWeakness.size()));
                    for (const auto& effect : actor.mFireWeakness)
                    {
                        writeKey(writer, effect.mSpell);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mRemaining);
                    }
                }
                if (mVersion >= 93)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mScrollChameleon.size()));
                    for (const auto& effect : actor.mScrollChameleon)
                    {
                        writeKey(writer, effect.mScroll);
                        writeKey(writer, effect.mEnchantment);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mElapsed);
                        if (mVersion >= 132) writer.floating(effect.mDuration);
                    }
                }
                if (mVersion >= 94)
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
                if (mVersion >= 95)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mUsedPowers.size()));
                    for (const auto& power : actor.mUsedPowers)
                    {
                        writeKey(writer, power.mSpell);
                        writer.floating(power.mUsedAt);
                    }
                }
                if (mVersion >= 99)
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
                if (mVersion >= 105)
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
                if (mVersion >= 117)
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
                if (mVersion >= 119)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(actor.mSpellChameleon.size()));
                    for (const auto& effect : actor.mSpellChameleon)
                    {
                        writeKey(writer, effect.mSpell);
                        writer.floating(effect.mMagnitude);
                        writer.floating(effect.mRemaining);
                    }
                }
                if (mVersion >= 120)
                {
                    writer.integer<std::uint8_t>(actor.mBuoyancy.has_value());
                    if (const auto& effect = actor.mBuoyancy)
                    {
                        writeKey(writer, effect->mSpell);
                        writer.floating(effect->mMagnitude);
                        writer.floating(effect->mRemaining);
                    }
                }
                if (mVersion >= 121)
                {
                    writer.integer<std::uint8_t>(actor.mFrostShell.has_value());
                    if (const auto& effect = actor.mFrostShell)
                    {
                        writeKey(writer, effect->mSpell);
                        writer.floating(effect->mMagnitude);
                        writer.floating(effect->mRemaining);
                    }
                }
                if (mVersion >= 124)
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
        if (mVersion >= 11)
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
                if (mVersion >= 84)
                    writer.integer<std::uint8_t>(base.mEssential ? (*base.mEssential ? 2 : 1) : 0);
                if (mVersion >= 90)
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
                if (mVersion >= 108)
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
                if (mVersion >= 129)
                {
                    writer.integer<std::uint8_t>(base.mCombatStyle.has_value());
                    if (base.mCombatStyle)
                        writeKey(writer, *base.mCombatStyle);
                }
                if (mVersion >= 131)
                {
                    writer.integer<std::uint8_t>(base.mClass.has_value());
                    if (base.mClass)
                        writeKey(writer, *base.mClass);
                }
            }
        }
        if (mVersion >= 12)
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
            }
        }
        if (mVersion >= 13)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeDeathCounts.size()));
            for (const auto& [base, count] : mNativeDeathCounts)
            {
                writeKey(writer, base);
                writer.integer(count);
            }
        }
        if (mVersion >= 14)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeActorBreath.size()));
            for (const auto& [actor, remaining] : mNativeActorBreath)
            {
                writeKey(writer, actor);
                writer.floating(remaining);
            }
        }
        if (mVersion >= 15)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeCombatEngagements.size()));
            for (const auto& [first, second] : mNativeCombatEngagements)
            {
                writeKey(writer, first);
                writeKey(writer, second);
            }
        }
        if (mVersion >= 16)
        {
            writer.floating(mNativeActorManagerTime);
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeActorUpdateTimes.size()));
            for (const auto& [actor, time] : mNativeActorUpdateTimes)
            {
                writeKey(writer, actor);
                writer.floating(time);
            }
        }
        if (mVersion >= 20)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPhysicalActionOwners.size()));
            for (const auto& [id, actor] : mPhysicalActionOwners)
            {
                writer.integer(id);
                writeKey(writer, actor);
            }
        }
        if (mVersion >= 21)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeMeleeStates.size()));
            for (const auto& [actor, melee] : mNativeMeleeStates)
            {
                writeKey(writer, actor);
                writer.floating(melee.mInput.mHeldSeconds);
                writer.integer<std::uint8_t>(melee.mInput.mInputHeld);
                writer.integer<std::uint8_t>(melee.mInput.mPreferLeft);
                writer.integer<std::uint8_t>(static_cast<std::uint8_t>(melee.mInput.mQueued));
                if (mVersion >= 76)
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
                    if (mVersion >= 22)
                        writer.integer<std::uint8_t>(static_cast<std::uint8_t>(strike.mOrdinaryPhase));
                    if (mVersion >= 23)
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
                    if (mVersion >= 49)
                    {
                        writer.integer<std::uint8_t>(strike.mPowerPhase.has_value());
                        if (strike.mPowerPhase)
                            writer.integer<std::uint8_t>(static_cast<std::uint8_t>(*strike.mPowerPhase));
                    }
                    if (mVersion >= 58)
                    {
                        writer.integer<std::uint8_t>(strike.mPoseSnapshot.has_value());
                        if (strike.mPoseSnapshot) writeMeleePose(writer, *strike.mPoseSnapshot);
                    }
                    if (mVersion >= 60 && strike.mKind == MeleeStrikeKind::Counter)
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
                if (mVersion >= 28)
                {
                    writer.integer<std::uint8_t>(melee.mAiIntent.has_value());
                    if (melee.mAiIntent)
                    {
                        writeKey(writer, melee.mAiIntent->mTarget);
                        writeKey(writer, melee.mAiIntent->mStyle);
                    }
                }
                if (mVersion >= 54)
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
                if (mVersion >= 55) writeRetiring(melee.mRetiringSequences);
                if (mVersion >= 57)
                {
                    writer.integer<std::uint8_t>(melee.mFirstPerson.has_value());
                    if (melee.mFirstPerson)
                    {
                        writer.floating(melee.mFirstPerson->mClock);
                        writer.integer<std::uint8_t>(melee.mFirstPerson->mReaction.has_value());
                        if (melee.mFirstPerson->mReaction)
                            writeMeleeReaction(writer, *melee.mFirstPerson->mReaction, mVersion);
                        if (mVersion >= 58)
                        {
                            writer.integer<std::uint8_t>(melee.mFirstPerson->mStrike.has_value());
                            if (melee.mFirstPerson->mStrike) writeStrike(*melee.mFirstPerson->mStrike);
                            writeRetiring(melee.mFirstPerson->mRetiringSequences);
                        }
                    }
                }
                if (mVersion >= 59)
                {
                    writePassive(melee.mPassiveSequence);
                    if (melee.mFirstPerson) writePassive(melee.mFirstPerson->mPassiveSequence);
                }
                if (mVersion >= 61)
                {
                    writeHeldBlocks(writer, melee.mHeldBlocks);
                    if (melee.mFirstPerson) writeHeldBlocks(writer, melee.mFirstPerson->mHeldBlocks);
                }
                if (mVersion >= 77)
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
        if (mVersion >= 23)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeAnimationClocks.size()));
            for (const auto& [actor, clock] : mNativeAnimationClocks)
            {
                writeKey(writer, actor);
                writer.floating(clock);
            }
        }
        if (mVersion >= 27)
            writer.integer(mCombatRngState);
        if (mVersion >= 30)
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
        if (mVersion >= 71)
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
        if (mVersion >= 72)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeGetUpPlayback.size()));
            for (const auto& [actor, graph] : mNativeGetUpPlayback) { writeKey(writer, actor); writeGetUpPlayback(writer, graph, mVersion); }
        }
        for (int collection = 0; mVersion >= 31 && collection < (mVersion >= 85 ? 2 : 1); ++collection)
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
                    if (mVersion >= 32)
                    {
                        writer.integer<std::uint8_t>(body.mNativePackedVelocity.has_value());
                        if (body.mNativePackedVelocity)
                            for (const auto& vector : {body.mNativePackedVelocity->mLinear, body.mNativePackedVelocity->mAngular})
                                for (float value : vector)
                                    writer.floating(value);
                    }
                    if (mVersion >= 33)
                    {
                        writer.integer<std::uint8_t>(body.mNativeMotion.has_value());
                        if (body.mNativeMotion)
                            writer.integer<std::uint8_t>(static_cast<std::uint8_t>(*body.mNativeMotion));
                    }
                }
                if (mVersion >= 34)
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
                            if (mVersion >= 51)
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
                if (mVersion >= 35)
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
                if (mVersion >= 50)
                {
                    writer.integer<std::uint8_t>(pose.mWorldRegistration.has_value());
                    if (pose.mWorldRegistration)
                        for (const auto* records : {&pose.mWorldRegistration->mBodies, &pose.mWorldRegistration->mConstraints})
                        {
                            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(records->size()));
                            for (auto record : *records) writer.integer(record);
                        }
                }
                if (mVersion >= 52)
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
        if (mVersion >= 36)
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
        if (mVersion >= 37)
        {
            writer.integer<std::uint8_t>(mNativePlayerBowTimer.has_value());
            if (mNativePlayerBowTimer)
                writer.floating(*mNativePlayerBowTimer);
        }
        if (mVersion >= 38)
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
                if (mVersion >= 39) writer.integer<std::uint8_t>(bow.mPlayerHoldLatched);
            }
        }
        if (mVersion >= 42)
            Detail::CrimeBinaryWriter<BinaryWriter>{writer, mVersion}.write(mNativeCrime);
        if (mVersion >= 53)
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
                if (mVersion >= 103)
                {
                    writer.integer<std::uint32_t>(static_cast<std::uint32_t>(weapon.mAdditionalBodies.size()));
                    for (const auto& body : weapon.mAdditionalBodies) writeBody(body);
                }
            }
        }
        if (mVersion >= 62)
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
                    if (mVersion >= 63)
                    {
                        writer.integer<std::uint8_t>(movement.mPositionAdjusted.has_value());
                        if (movement.mPositionAdjusted)
                            writer.integer<std::uint8_t>(*movement.mPositionAdjusted);
                    }
                }
            }
        }
        if (mVersion >= 64)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mSpokenDialogueInfos.size()));
            for (const auto& info : mSpokenDialogueInfos)
                writeKey(writer, info);
        }
        if (mVersion >= 65)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mIgnoreFriendlyHits.size()));
            for (const auto& [key, ignored] : mIgnoreFriendlyHits)
            {
                writeKey(writer, key);
                writer.integer<std::uint8_t>(ignored);
            }
        }
        if (mVersion >= 66)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mDispositionModifiers.size()));
            for (const auto& [pair, value] : mDispositionModifiers)
            {
                writeKey(writer, pair.first);
                writeKey(writer, pair.second);
                writer.integer<std::int32_t>(value);
            }
        }
        if (mVersion >= 67)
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
        if (mVersion >= 68)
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
        if (mVersion >= 81)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mFactionReactions.size()));
            for (const auto& [pair, value] : mFactionReactions)
            {
                writeKey(writer, pair.first);
                writeKey(writer, pair.second);
                writer.integer<std::int32_t>(value);
            }
        }
        if (mVersion >= 83)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeBoundAbilities.size()));
            for (const auto& [actor, abilities] : mNativeBoundAbilities)
            {
                writeKey(writer, actor);
                writer.integer<std::uint32_t>(static_cast<std::uint32_t>(abilities.size()));
                for (const auto& ability : abilities)
                {
                    writeKey(writer, ability.mSpell);
                    writeInventory(writer, ability.mDisplacedEquipment, mVersion >= 97 ? mVersion : 82);
                    if (mVersion >= 111 && actor == mPlayer.mReference)
                        writer.floating(ability.mRemainingSeconds);
                }
            }
        }
        if (mVersion >= 86)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mNativeTrapContacts.size()));
            for (const auto& contact : mNativeTrapContacts)
            {
                writeKey(writer, contact.mReference);
                writer.integer(contact.mBodyRecord);
                writeKey(writer, contact.mActor);
            }
        }
        if (mVersion >= 87)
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
        if (mVersion >= 88)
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
                if (mVersion >= 132) writeKey(writer, projectile.mTarget);
            }
        }
        if (mVersion >= 89)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mDailyPackageCompletions.size()));
            for (const auto& [pair, day] : mDailyPackageCompletions)
            {
                writeKey(writer, pair.first); writeKey(writer, pair.second);
                writeCalendar(writer, day);
            }
        }
        if (mVersion >= 91)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPackageWaiting.size()));
            for (const auto& [key, waiting] : mPackageWaiting)
            {
                writeKey(writer, key);
                writer.integer<std::uint8_t>(waiting ? 1 : 0);
            }
        }
        if (mVersion >= 96)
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
                if (mVersion >= 115) writer.integer<std::uint8_t>(arrow.mEnchanted);
                if (mVersion >= 125) writeKey(writer, arrow.mPoison);
            }
        }
        if (mVersion >= 106)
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
        if (mVersion >= 110)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mQuestBookFlags.size()));
            for (const auto& [base, flag] : mQuestBookFlags)
            {
                writeKey(writer, base);
                writer.integer<std::uint8_t>(flag);
            }
        }
        if (mVersion >= 114)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayerScriptedAbilities.size()));
            for (const auto& spell : mPlayerScriptedAbilities)
                writeKey(writer, spell);
        }
        if (mVersion >= 116)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mCellPublicFlags.size()));
            for (const auto& [cell, flag] : mCellPublicFlags)
            {
                writeKey(writer, cell);
                writer.integer<std::uint8_t>(flag);
            }
        }
        if (mVersion >= 118)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayerSpellOverrides.size()));
            for (const auto& [spell, known] : mPlayerSpellOverrides)
            {
                writeKey(writer, spell);
                writer.integer<std::uint8_t>(known);
            }
        }
        if (mVersion >= 123)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPlayerFactionFlags.size()));
            for (const auto& [faction, flags] : mPlayerFactionFlags)
            {
                writeKey(writer, faction);
                writer.integer(flags);
            }
        }
        if (mVersion >= 127)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mCellOwners.size()));
            for (const auto& [cell, owner] : mCellOwners)
            {
                writeKey(writer, cell);
                writeKey(writer, owner);
            }
        }
        if (mVersion >= 128)
        {
            writer.integer<std::uint32_t>(static_cast<std::uint32_t>(mPendingInteriorResets.size()));
            for (const auto& cell : mPendingInteriorResets)
                writeKey(writer, cell);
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
        if (result.mVersion >= 3)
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

        if (result.mVersion >= 80)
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

        if (result.mVersion >= 101)
        {
            const auto count = reader.count();
            for (std::uint32_t i = 0; i < count; ++i)
                if (!result.mPlayer.mAwardedSkillBooks.insert(readKey(reader)).second)
                    throw std::runtime_error("Duplicate TES4 awarded skill-book base");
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
            if (result.mVersion >= 29)
            {
                const auto hasDrawState = reader.integer<std::uint8_t>();
                if (hasDrawState > 1)
                    throw std::runtime_error("Invalid TES4 native actor draw state flag");
                if (hasDrawState)
                    reference.mActorDrawState = static_cast<ActorDrawState>(reader.integer<std::uint8_t>());
            }

            if (result.mVersion >= 40)
                for (auto* extra : {&reference.mItemCondition, &reference.mItemCharge})
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 loose item extra flag");
                    if (present) *extra = reader.float32();
                }
            if (result.mVersion >= 104) reference.mWeaponPoison = readKey(reader);
            if (result.mVersion >= 41)
                readOwnershipExtras(reader, reference.mOwnershipRank, reference.mOwnershipGlobal);
            if (result.mVersion >= 47)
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

        if (result.mVersion >= 2)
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
                if (result.mVersion >= 126)
                {
                    const auto timed = reader.integer<std::uint8_t>();
                    if (timed > 1)
                        throw std::runtime_error("Invalid TES4 timed script effect flag");
                    if (timed)
                        script.mTimedEffect = RuntimeTimedScriptEffect{ readKey(reader), reader.float64(),
                            result.mVersion >= 132 ? readKey(reader) : ESM::FormKey{} };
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
                if (flags > (result.mVersion >= 122 ? 3 : 1))
                    throw std::runtime_error("Invalid TES4 runtime-state quest flags");
                quest.mRunning = (flags & 1) != 0;
                quest.mCompleted = (flags & 2) != 0;
                const std::uint32_t completedCount = reader.count();
                quest.mCompletedStages.reserve(completedCount);
                for (std::uint32_t j = 0; j < completedCount; ++j)
                    quest.mCompletedStages.push_back(reader.integer<std::int32_t>());
                if (result.mVersion >= 107)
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

        if (result.mVersion >= 5)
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
                if (result.mVersion >= 7)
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

        if (result.mVersion >= 6)
        {
            const std::uint32_t count = reader.count();
            result.mPendingPackageDone.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i)
            {
                RuntimePackageDoneEvent event{ readKey(reader), readKey(reader) };
                if (result.mVersion >= 112) event.mKind = static_cast<PackageEventKind>(reader.integer<std::uint8_t>());
                result.mPendingPackageDone.push_back(std::move(event));
            }
        }
        if (result.mVersion >= 8)
        {
            result.mPhysicalActions.mNext = reader.integer<std::uint64_t>();
            const auto count = reader.count();
            result.mPhysicalActions.mPending.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i)
                result.mPhysicalActions.mPending.push_back(reader.integer<std::uint64_t>());
        }
        if (result.mVersion >= 9)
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
                if (result.mVersion >= 25)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 native knocked byte presence");
                    if (present)
                        actor.mProcessKnockedState = reader.integer<std::int8_t>();
                }
                if (result.mVersion >= 26)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 native action-code presence");
                    if (present)
                        actor.mProcessAction = reader.integer<std::int16_t>();
                }
                if (result.mVersion >= 82)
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
                if (result.mVersion >= 44)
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
                if (result.mVersion >= 46)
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
                if (result.mVersion >= 10)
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
                if (result.mVersion >= 17)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1)
                        throw std::runtime_error("Invalid TES4 nonplayer form Health presence");
                    if (present)
                        actor.mNonPlayerFormHealth = reader.integer<std::int32_t>();
                }
                if (result.mVersion >= 18)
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
                            if (result.mVersion >= 78)
                                ability.mSpellType = reader.integer<std::uint32_t>();
                            const auto effectCount = reader.count();
                            for (std::uint32_t k = 0; k < effectCount; ++k)
                            {
                                RuntimePassiveValueModifier effect{reader.integer<std::uint32_t>(),
                                    reader.integer<std::uint32_t>(), reader.integer<std::uint32_t>(), reader.float32()};
                                if (result.mVersion >= 19)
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
                if (result.mVersion >= 79)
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
                if (result.mVersion >= 70)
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
                if (result.mVersion >= 92)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                    {
                        RuntimeIngredientRestoration effect{nativeKey(), reader.float32()};
                        if (result.mVersion >= 98)
                        {
                            effect.mMagnitude = reader.float32();
                            effect.mDuration = reader.float32();
                        }
                        if (result.mVersion >= 100) effect.mActorValue = reader.integer<std::uint8_t>();
                        actor.mIngredientRestoration.push_back(effect);
                    }
                }
                if (result.mVersion >= 113)
                {
                    const auto count = reader.count();
                    for (std::uint32_t j = 0; j < count; ++j)
                        actor.mFireWeakness.push_back({nativeKey(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= 93)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                        actor.mScrollChameleon.push_back({nativeKey(), nativeKey(), reader.float32(), reader.float32(),
                            result.mVersion >= 132 ? reader.float32() : ScrollChameleonDuration});
                }
                if (result.mVersion >= 94)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                    {
                        PotionAttributeState effect{nativeKey(), reader.float32(), reader.float32(), {}};
                        const auto modifierCount = reader.count();
                        if (modifierCount > 8)
                            throw std::runtime_error("TES4 potion attribute list exceeds the size limit");
                        for (std::uint32_t k = 0; k < modifierCount; ++k)
                            effect.mModifiers.push_back({reader.integer<std::uint8_t>(), reader.float32()});
                        actor.mPotionAttributeEffects.push_back(std::move(effect));
                    }
                }
                if (result.mVersion >= 95)
                {
                    const auto powerCount = reader.count();
                    for (std::uint32_t j = 0; j < powerCount; ++j)
                        actor.mUsedPowers.push_back({nativeKey(), reader.float64()});
                }
                if (result.mVersion >= 99)
                {
                    const auto count = reader.count();
                    for (std::uint32_t j = 0; j < count; ++j)
                        actor.mPotionLightEffects.push_back(
                            {nativeKey(), nativeKey(), reader.float32(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= 105)
                {
                    const auto count = reader.count();
                    for (std::uint32_t j = 0; j < count; ++j)
                        actor.mWeaponPoisonEffects.push_back(
                            {nativeKey(), nativeKey(), reader.float32(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= 117)
                {
                    const auto modifierCount = reader.count();
                    for (std::uint32_t j = 0; j < modifierCount; ++j)
                        actor.mMeleeEnchantmentModifiers.push_back({nativeKey(), nativeKey(),
                            reader.integer<std::uint8_t>(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= 119)
                {
                    const auto chameleonCount = reader.count();
                    for (std::uint32_t j = 0; j < chameleonCount; ++j)
                        actor.mSpellChameleon.push_back({nativeKey(), reader.float32(), reader.float32()});
                }
                if (result.mVersion >= 120)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid TES4 Buoyancy presence");
                    if (present)
                        actor.mBuoyancy = RuntimeTimedSpellMagnitude{nativeKey(), reader.float32(), reader.float32()};
                }
                if (result.mVersion >= 121)
                {
                    const auto present = reader.integer<std::uint8_t>();
                    if (present > 1) throw std::runtime_error("Invalid TES4 Frost Shell presence");
                    if (present)
                        actor.mFrostShell = RuntimeTimedSpellMagnitude{nativeKey(), reader.float32(), reader.float32()};
                }
                if (result.mVersion >= 124)
                {
                    const auto effectCount = reader.count();
                    for (std::uint32_t j = 0; j < effectCount; ++j)
                        actor.mFortifyEffects.push_back(
                            { nativeKey(), reader.integer<std::uint8_t>(), reader.float32(), reader.float32() });
                }
                result.mNativeActorValues.push_back(std::move(actor));
            }
        }
        if (result.mVersion >= 11)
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
                if ((size == 0 && result.mVersion < 84) || size > 72)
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
                if (result.mVersion >= 84)
                {
                    const auto essential = reader.integer<std::uint8_t>();
                    if (essential > 2)
                        throw std::runtime_error("Invalid TES4 essential base flag");
                    if (essential) base.mEssential = essential == 2;
                }
                if (result.mVersion >= 90)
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
                if (result.mVersion >= 108)
                {
                    const auto flag = [&]() {
                        const auto raw = reader.integer<std::uint8_t>();
                        if (raw > 1) throw std::runtime_error("Invalid actor base flag");
                        return raw != 0;
                    };
                    if (flag()) base.mFullName = reader.string();
                    if (flag()) base.mLevel = RuntimeActorLevel{reader.integer<std::int16_t>(), flag(),
                        reader.integer<std::uint16_t>(), reader.integer<std::uint16_t>()};
                    if (result.mVersion >= 129 && flag())
                    {
                        const auto text = reader.string();
                        base.mCombatStyle = ESM::FormKey::deserialize(text);
                        if (base.mCombatStyle->serialize() != text)
                            throw std::runtime_error("Noncanonical TES4 actor combat style identity");
                    }
                    if (result.mVersion >= 131 && flag())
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
        if (result.mVersion >= 12)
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
                result.mPendingDeathEvents.push_back({reader.integer<std::uint64_t>(), nativeKey(), nativeKey(true)});
        }
        if (result.mVersion >= 13)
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
        if (result.mVersion >= 14)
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
        if (result.mVersion >= 15)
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
        if (result.mVersion >= 16)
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
        if (result.mVersion >= 20)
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
        if (result.mVersion >= 21)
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
                if (result.mVersion >= 76)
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
                    if (result.mVersion >= 22)
                        strike.mOrdinaryPhase = static_cast<OrdinaryMeleePhase>(reader.integer<std::uint8_t>());
                    if (result.mVersion >= 23 && boolean())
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
                    if (result.mVersion >= 49 && boolean())
                        strike.mPowerPhase = static_cast<PowerMeleePhase>(reader.integer<std::uint8_t>());
                    if (result.mVersion >= 58 && boolean()) strike.mPoseSnapshot = readMeleePose(reader);
                    if (result.mVersion >= 60 && strike.mKind == MeleeStrikeKind::Counter)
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
                if (result.mVersion >= 28 && boolean())
                    melee.mAiIntent = RuntimeMeleeAiIntent{key(), key()};
                if (result.mVersion >= 54 && boolean())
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
                if (result.mVersion >= 55) melee.mRetiringSequences = readRetiring();
                if (result.mVersion >= 57 && boolean())
                {
                    RuntimeFirstPersonMeleeState firstPerson;
                    firstPerson.mClock = reader.float32();
                    if (boolean()) firstPerson.mReaction = readMeleeReaction(reader, result.mVersion);
                    if (result.mVersion >= 58 && boolean()) firstPerson.mStrike = readStrike();
                    if (result.mVersion >= 58) firstPerson.mRetiringSequences = readRetiring();
                    melee.mFirstPerson = std::move(firstPerson);
                }
                if (result.mVersion >= 59)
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
                if (result.mVersion >= 61)
                {
                    melee.mHeldBlocks = readHeldBlocks(reader);
                    if (melee.mFirstPerson) melee.mFirstPerson->mHeldBlocks = readHeldBlocks(reader);
                }
                if (result.mVersion >= 77 && boolean())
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
        if (result.mVersion >= 23)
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
        if (result.mVersion >= 27)
            result.mCombatRngState = reader.integer<std::uint32_t>();
        if (result.mVersion >= 30)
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
        if (result.mVersion >= 71)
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
        if (result.mVersion >= 72)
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
        for (int collection = 0; result.mVersion >= 31 && collection < (result.mVersion >= 85 ? 2 : 1); ++collection)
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
                    if (result.mVersion >= 32)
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
                    if (result.mVersion >= 33)
                    {
                        const auto present = reader.integer<std::uint8_t>();
                        if (present > 1)
                            throw std::runtime_error("Invalid TES4 ragdoll motion presence flag");
                        if (present)
                            body.mNativeMotion = static_cast<RuntimeRagdollMotion>(reader.integer<std::uint8_t>());
                    }
                    pose.mBodies.push_back(body);
                }
                if (result.mVersion >= 34)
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
                            if (result.mVersion >= 51)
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
                if (result.mVersion >= 35)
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
                if (result.mVersion >= 50)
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
                if (result.mVersion >= 52)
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
        if (result.mVersion >= 36)
        {
            const auto present = reader.integer<std::uint8_t>();
            if (present > 1)
                throw std::runtime_error("Invalid native physical cache presence marker");
            if (present)
                result.mNativePhysicalBlendTimeCache = PhysicalBlendTimeCache{reader.integer<std::uint32_t>(),
                    reader.float32(), reader.float32(), reader.float32(), reader.float32()};
        }
        if (result.mVersion >= 37)
        {
            const auto present = reader.integer<std::uint8_t>();
            if (present > 1)
                throw std::runtime_error("Invalid native Player bow timer presence marker");
            if (present)
                result.mNativePlayerBowTimer = reader.float32();
        }
        if (result.mVersion >= 38)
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
                if (result.mVersion >= 39)
                {
                    const auto latched = reader.integer<std::uint8_t>();
                    if (latched > 1) throw std::runtime_error("Invalid native Player bow hold latch");
                    bow.mPlayerHoldLatched = latched;
                }
                if (!result.mNativeBowStates.emplace(std::move(actor), std::move(bow)).second)
                    throw std::runtime_error("Duplicate TES4 bow actor");
            }
        }
        if (result.mVersion >= 42)
            Detail::CrimeBinaryReader<BinaryReader>{reader, result.mVersion}.read(result.mNativeCrime);
        if (result.mVersion >= 53)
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
                if (result.mVersion >= 103)
                {
                    const auto extraCount = reader.count();
                    weapon.mAdditionalBodies.resize(extraCount);
                    for (auto& body : weapon.mAdditionalBodies) readBody(body);
                }
                if (!result.mNativeLooseWeapons.emplace(std::move(reference), std::move(weapon)).second)
                    throw std::runtime_error("Duplicate TES4 loose weapon reference");
            }
        }
        if (result.mVersion >= 62)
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
                    if (result.mVersion >= 63 && boolean()) state.mPositionAdjusted = boolean();
                    movement.mActors.emplace(actor, std::move(state));
                }
            }
        }
        if (result.mVersion >= 64)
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
        if (result.mVersion >= 65)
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
        if (result.mVersion >= 66)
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
        if (result.mVersion >= 67)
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
        if (result.mVersion >= 68)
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
        if (result.mVersion >= 81)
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
        if (result.mVersion >= 83)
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
                    abilities.push_back({spell, readInventory(reader, result.mVersion >= 97 ? result.mVersion : 82)});
                    if (result.mVersion >= 111 && actor == result.mPlayer.mReference)
                        abilities.back().mRemainingSeconds = reader.float64();
                }
                result.mNativeBoundAbilities.emplace(actor, std::move(abilities));
            }
        }
        if (result.mVersion >= 86)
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
        if (result.mVersion >= 87)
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
        if (result.mVersion >= 88)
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
                if (result.mVersion >= 132) projectile.mTarget = readKey(reader);
                result.mNativeMagicProjectiles.emplace(id, std::move(projectile));
            }
        }
        if (result.mVersion >= 89)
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
        if (result.mVersion >= 91)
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
        if (result.mVersion >= 96)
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
                if (result.mVersion >= 115)
                {
                    const auto charged = reader.integer<std::uint8_t>();
                    if (charged > 1) throw std::runtime_error("Invalid charged arrow flag");
                    arrow.mEnchanted = charged != 0;
                }
                if (result.mVersion >= 125) arrow.mPoison = readKey(reader);
                result.mNativeArrowProjectiles.emplace(id, std::move(arrow));
            }
        }
        if (result.mVersion >= 106)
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
        if (result.mVersion >= 110)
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
        if (result.mVersion >= 114)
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
        if (result.mVersion >= 116)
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
        if (result.mVersion >= 118)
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
        if (result.mVersion >= 123)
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
        if (result.mVersion >= 127)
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
        if (result.mVersion >= 128)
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
               << ",\"day\":" << mClock.mDay << ",\"hour\":" << std::setprecision(17) << mClock.mHour
               << ",\"time_scale\":" << mClock.mTimeScale << "},\"player\":{\"reference\":\""
               << escapeJson(mPlayer.mReference.serialize()) << "\",\"cell\":\""
               << escapeJson(mPlayer.mCell.serialize()) << "\",\"position\":";
        writeJsonPosition(stream, mPlayer.mPosition);
        stream << ",\"actor_values\":{";
        std::size_t index = 0;
        for (const auto& [name, value] : mPlayer.mActorValues)
            stream << (index++ ? "," : "") << '"' << escapeJson(name) << "\":" << std::setprecision(17) << value;
        stream << "},\"inventory\":";
        writeJsonInventory(stream, mPlayer.mInventory, mVersion);
        if (mVersion >= 3)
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
                    stream << (i ? "," : "") << std::setprecision(17) << (*generation.mSkillUses)[i];
                stream << ']';
            }
            stream << ",\"recommended_class\":\"" << escapeJson(generation.mRecommendedClass.serialize()) << "\"}";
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
            if (mVersion >= 29)
            {
                stream << ",\"actor_draw_state\":";
                if (reference.mActorDrawState)
                    stream << static_cast<unsigned>(*reference.mActorDrawState);
                else
                    stream << "null";
            }

            if (mVersion >= 40)
            {
                stream << ",\"item_condition\":";
                if (reference.mItemCondition)
                {
                    if (*reference.mItemCondition == 0 && std::signbit(*reference.mItemCondition)) stream << "-0.0";
                    else stream << std::setprecision(17) << *reference.mItemCondition;
                }
                else stream << "null";
                stream << ",\"item_charge\":";
                if (reference.mItemCharge)
                {
                    if (*reference.mItemCharge == 0 && std::signbit(*reference.mItemCharge)) stream << "-0.0";
                    else stream << std::setprecision(17) << *reference.mItemCharge;
                }
                else stream << "null";
            }
            if (mVersion >= 104)
            {
                stream << ",\"weapon_poison\":";
                if (reference.mWeaponPoison.isNull()) stream << "null";
                else stream << '"' << escapeJson(reference.mWeaponPoison.serialize()) << '"';
            }
            if (mVersion >= 41)
                writeJsonOwnershipExtras(stream, reference.mOwnershipRank, reference.mOwnershipGlobal);
            if (mVersion >= 47)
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
            if (mVersion >= 107 && !quest.mJournal.empty())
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
        if (mVersion >= 5)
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
                               << std::setprecision(17) << instant.mHour << "]";
                    };
                    stream << "{\"start\":";
                    writeJsonCalendar(actor.mScheduleWindow->mStart);
                    stream << ",\"end\":";
                    writeJsonCalendar(actor.mScheduleWindow->mEnd);
                    stream << ",\"duration_hours\":" << std::setprecision(17)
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
                       << ",\"action_timer\":" << std::setprecision(17) << actor.mActionTimer
                       << ",\"duration_remaining\":" << actor.mDurationRemaining
                       << ",\"no_progress_seconds\":" << actor.mNoProgressSeconds
                       << ",\"door_cooldown\":" << actor.mDoorCooldown
                       << ",\"low_process_timer\":" << actor.mLowProcessTimer
                       << ",\"next_low_process_tick\":" << actor.mNextLowProcessTick
                       << ",\"has_destination\":" << (actor.mHasDestination ? "true" : "false");
                if (mVersion >= 7)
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
                       << "\",\"score\":" << std::setprecision(17) << vector.mScore
                       << ",\"detected\":" << (vector.mDetected ? "true" : "false")
                       << ",\"line_of_sight\":" << (vector.mLineOfSight ? "true" : "false") << "}";
            }
            stream << "]";
        }
        if (mVersion >= 6)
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
        if (mVersion >= 8)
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
        if (mVersion >= 9)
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
                if (mVersion >= 25)
                {
                    stream << ",\"process_knocked_state\":";
                    if (actor.mProcessKnockedState)
                        stream << static_cast<int>(*actor.mProcessKnockedState);
                    else
                        stream << "null";
                }
                if (mVersion >= 26)
                {
                    stream << ",\"process_action\":";
                    if (actor.mProcessAction)
                        stream << *actor.mProcessAction;
                    else
                        stream << "null";
                }
                if (mVersion >= 70 && !actor.mMeleeParalysis.empty())
                {
                    stream << ",\"melee_paralysis\":[";
                    bool firstEffect = true;
                    const auto number = [&](float value) {
                        if (value == 0 && std::signbit(value)) stream << "-0.0";
                        else stream << std::setprecision(17) << value;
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
                if (mVersion >= 92 && !actor.mIngredientRestoration.empty())
                {
                    stream << ",\"ingredient_restoration\":[";
                    bool first = true;
                    for (const auto& effect : actor.mIngredientRestoration)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"ingredient\":";
                        stream << '"' << escapeJson(effect.mIngredient.serialize()) << '"';
                        stream << ",\"elapsed\":" << std::setprecision(17) << effect.mElapsed;
                        if (mVersion >= 98 && (effect.mMagnitude != 5.f || effect.mDuration != 1.f))
                            stream << ",\"magnitude\":" << effect.mMagnitude << ",\"duration\":" << effect.mDuration;
                        if (mVersion >= 100 && effect.mActorValue != 10)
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
                            << "\",\"magnitude\":" << std::setprecision(17) << effect.mMagnitude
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
                               << "\",\"magnitude\":" << std::setprecision(17) << effect.mMagnitude
                               << ",\"remaining\":" << effect.mRemaining << '}';
                    }
                    stream << ']';
                }
                if (const auto& effect = actor.mBuoyancy)
                    stream << ",\"buoyancy\":{\"spell\":\"" << escapeJson(effect->mSpell.serialize())
                           << "\",\"magnitude\":" << std::setprecision(17) << effect->mMagnitude
                           << ",\"remaining\":" << effect->mRemaining << '}';
                if (const auto& effect = actor.mFrostShell)
                    stream << ",\"frost_shell\":{\"source\":\"" << escapeJson(effect->mSpell.serialize())
                           << "\",\"magnitude\":" << std::setprecision(17) << effect->mMagnitude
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
                            << ",\"magnitude\":" << std::setprecision(17) << effect.mMagnitude
                            << ",\"remaining\":" << effect.mRemaining << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= 93 && !actor.mScrollChameleon.empty())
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
                        stream << std::setprecision(17) << effect.mMagnitude;
                        stream << ",\"elapsed\":";
                        stream << std::setprecision(17) << effect.mElapsed;
                        if (mVersion >= 132) stream << ",\"duration\":" << effect.mDuration;
                        stream << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= 95 && !actor.mUsedPowers.empty())
                {
                    stream << ",\"used_powers\":[";
                    bool first = true;
                    for (const auto& power : actor.mUsedPowers)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"spell\":\"" << escapeJson(power.mSpell.serialize())
                            << "\",\"used_at\":" << std::setprecision(17) << power.mUsedAt << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= 94 && !actor.mPotionAttributeEffects.empty())
                {
                    stream << ",\"potion_attribute_effects\":[";
                    bool first = true;
                    for (const auto& effect : actor.mPotionAttributeEffects)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"potion\":\"" << escapeJson(effect.mPotion.serialize())
                            << "\",\"duration\":" << std::setprecision(17) << effect.mDuration
                            << ",\"elapsed\":" << std::setprecision(17) << effect.mElapsed
                            << ",\"modifiers\":[";
                        bool firstModifier = true;
                        for (const auto& modifier : effect.mModifiers)
                        {
                            if (!firstModifier) stream << ',';
                            firstModifier = false;
                            stream << "{\"attribute\":" << static_cast<unsigned>(modifier.mAttribute)
                                << ",\"delta\":" << std::setprecision(17) << modifier.mDelta << '}';
                        }
                        stream << "]}";
                    }
                    stream << ']';
                }
                if (mVersion >= 105 && !actor.mWeaponPoisonEffects.empty())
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
                            << ",\"elapsed\":" << std::setprecision(17) << effect.mElapsed << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= 117 && !actor.mMeleeEnchantmentModifiers.empty())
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
                            << ",\"delta\":" << std::setprecision(17) << effect.mDelta
                            << ",\"remaining\":" << effect.mRemaining << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= 99 && !actor.mPotionLightEffects.empty())
                {
                    stream << ",\"potion_light_effects\":[";
                    bool first = true;
                    for (const auto& effect : actor.mPotionLightEffects)
                    {
                        if (!first) stream << ',';
                        first = false;
                        stream << "{\"potion\":\"" << escapeJson(effect.mPotion.serialize())
                            << "\",\"light\":\"" << escapeJson(effect.mLight.serialize())
                            << "\",\"magnitude\":" << std::setprecision(17) << effect.mMagnitude
                            << ",\"duration\":" << effect.mDuration
                            << ",\"elapsed\":" << effect.mElapsed << '}';
                    }
                    stream << ']';
                }
                if (mVersion >= 82)
                {
                    stream << ",\"process_alerted\":";
                    if (actor.mProcessAlerted) stream << (*actor.mProcessAlerted ? "true" : "false");
                    else stream << "null";
                }
                if (mVersion >= 44)
                {
                    stream << ",\"bounty\":";
                    if (actor.mBounty)
                    {
                        const auto number = [&](float value) {
                            if (value == 0 && std::signbit(value))
                                stream << "-0.0";
                            else
                                stream << std::setprecision(17) << value;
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
                if (mVersion >= 46)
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
                if (mVersion >= 10)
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
                if (mVersion >= 17)
                {
                    stream << ",\"nonplayer_form_health\":";
                    if (actor.mNonPlayerFormHealth)
                        stream << *actor.mNonPlayerFormHealth;
                    else
                        stream << "null";
                }
                if (mVersion >= 18)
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
                            if (mVersion >= 78)
                                stream << ",\"spell_type\":" << ability.mSpellType;
                            stream << ",\"effects\":[";
                            for (std::size_t k = 0; k < ability.mEffects.size(); ++k)
                            {
                                if (k)
                                    stream << ',';
                                const auto& effect = ability.mEffects[k];
                                stream << '[' << effect.mEffectIndex << ',' << effect.mCode << ','
                                    << effect.mActorValue << ',' << effect.mStoredMagnitude;
                                if (mVersion >= 19)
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
                if (mVersion >= 79 && actor.mLeveledContactSpells)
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
        if (mVersion >= 11)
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
                if (mVersion >= 84)
                    stream << ",\"essential\":" << (base.mEssential ? (*base.mEssential ? "true" : "false") : "null");
                if (mVersion >= 90)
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
                if (mVersion >= 108 && base.mFullName)
                    stream << ",\"full_name\":\"" << escapeJson(*base.mFullName) << '\"';
                if (mVersion >= 108 && base.mLevel)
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
        if (mVersion >= 12)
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
                       << ",\"recovery_remaining\":" << std::setprecision(17) << life.mRecoveryRemaining
                       << ",\"killer\":\"" << escapeJson(life.mKiller.serialize()) << "\"}";
            }
            stream << "],\"next_death_event\":" << mNextDeathEvent << ",\"pending_death_events\":[";
            for (std::size_t i = 0; i < mPendingDeathEvents.size(); ++i)
            {
                const auto& event = mPendingDeathEvents[i];
                if (i) stream << ',';
                stream << "{\"id\":" << event.mId << ",\"actor\":\"" << escapeJson(event.mActor.serialize())
                       << "\",\"killer\":\"" << escapeJson(event.mKiller.serialize()) << "\"}";
            }
            stream << ']';
        }
        if (mVersion >= 13)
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
        if (mVersion >= 14)
        {
            stream << ",\"native_actor_breath\":[";
            bool first = true;
            for (const auto& [actor, remaining] : mNativeActorBreath)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize())
                       << "\",\"remaining\":" << std::setprecision(17) << remaining << '}';
            }
            stream << ']';
        }
        if (mVersion >= 15)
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
        if (mVersion >= 16)
        {
            // JSON readers commonly parse "-0" as an integer and lose its
            // sign. Keep these binary32 clock values explicitly fractional.
            stream << ",\"native_actor_manager_time\":" << std::showpoint << std::setprecision(17) << mNativeActorManagerTime
                   << ",\"native_actor_update_times\":[";
            bool first = true;
            for (const auto& [actor, time] : mNativeActorUpdateTimes)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize())
                       << "\",\"time\":" << std::setprecision(17) << time << '}';
            }
            stream << ']' << std::noshowpoint;
        }
        if (mVersion >= 20)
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
        if (mVersion >= 21)
        {
            stream << ",\"native_melee_states\":[";
            bool first = true;
            for (const auto& [actor, melee] : mNativeMeleeStates)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize()) << '\"';
                if (mVersion >= 28)
                {
                    stream << ",\"ai_intent\":";
                    if (!melee.mAiIntent) stream << "null";
                    else stream << "{\"target\":\"" << escapeJson(melee.mAiIntent->mTarget.serialize())
                        << "\",\"style\":\"" << escapeJson(melee.mAiIntent->mStyle.serialize()) << "\"}";
                }
                stream << ",\"input\":{\"held_seconds\":" << std::setprecision(17) << melee.mInput.mHeldSeconds
                    << ",\"input_held\":" << (melee.mInput.mInputHeld ? "true" : "false")
                    << ",\"prefer_left\":" << (melee.mInput.mPreferLeft ? "true" : "false")
                    << ",\"queued\":" << static_cast<unsigned>(melee.mInput.mQueued);
                if (mVersion >= 76)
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
                            << "\",\"playback_speed\":" << std::setprecision(17) << strike.mPlaybackSpeed
                            << ",\"animation_time\":" << std::setprecision(17) << strike.mAnimationTime
                            << ",\"contact_committed\":" << (strike.mContactCommitted ? "true" : "false");
                        if (mVersion >= 22)
                            stream << ",\"ordinary_phase\":" << static_cast<unsigned>(strike.mOrdinaryPhase);
                        if (mVersion >= 49)
                        {
                            stream << ",\"power_phase\":";
                            if (strike.mPowerPhase) stream << static_cast<unsigned>(*strike.mPowerPhase);
                            else stream << "null";
                        }
                        if (mVersion >= 23)
                        {
                            const auto floating = [&](float value) {
                                if (value == 0 && std::signbit(value)) stream << "-0.0";
                                else stream << std::setprecision(17) << value;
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
                        if (mVersion >= 58)
                        {
                            stream << ",\"pose_snapshot\":";
                            if (strike.mPoseSnapshot) writeMeleePoseJson(stream, *strike.mPoseSnapshot);
                            else stream << "null";
                        }
                        if (mVersion >= 60 && strike.mKind == MeleeStrikeKind::Counter)
                        {
                            const auto floating = [&](float value) {
                                if (value == 0 && std::signbit(value)) stream << "-0.0";
                                else stream << std::setprecision(17) << value;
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
                if (mVersion >= 54)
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
                            else stream << std::setprecision(17) << value;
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
                if (mVersion >= 55)
                {
                    stream << ",\"retiring_sequences\":";
                    writeRetiringJson(melee.mRetiringSequences);
                }
                if (mVersion >= 57)
                {
                    stream << ",\"first_person\":";
                    if (!melee.mFirstPerson) stream << "null";
                    else
                    {
                        stream << "{\"clock\":";
                        const float clock = melee.mFirstPerson->mClock;
                        if (clock == 0 && std::signbit(clock)) stream << "-0.0";
                        else stream << std::setprecision(17) << clock;
                        stream << ",\"reaction\":";
                        if (melee.mFirstPerson->mReaction)
                            writeMeleeReactionJson(stream, *melee.mFirstPerson->mReaction, mVersion);
                        else stream << "null";
                        if (mVersion >= 58)
                        {
                            stream << ",\"strike\":";
                            writeStrikeJson(melee.mFirstPerson->mStrike);
                            stream << ",\"retiring_sequences\":";
                            writeRetiringJson(melee.mFirstPerson->mRetiringSequences);
                        }
                        if (mVersion >= 59)
                        {
                            stream << ",\"passive_sequence\":";
                            writePassiveJson(melee.mFirstPerson->mPassiveSequence);
                        }
                        if (mVersion >= 61)
                        {
                            stream << ",\"held_blocks\":";
                            writeHeldBlocksJson(stream, melee.mFirstPerson->mHeldBlocks);
                        }
                        stream << '}';
                    }
                }
                if (mVersion >= 59)
                {
                    stream << ",\"passive_sequence\":";
                    writePassiveJson(melee.mPassiveSequence);
                }
                if (mVersion >= 61)
                {
                    stream << ",\"held_blocks\":";
                    writeHeldBlocksJson(stream, melee.mHeldBlocks);
                }
                if (mVersion >= 77 && melee.mDodge)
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
        if (mVersion >= 23)
        {
            stream << ",\"native_animation_clocks\":[";
            bool first = true;
            for (const auto& [actor, clock] : mNativeAnimationClocks)
            {
                if (!first) stream << ',';
                first = false;
                stream << "{\"actor\":\"" << escapeJson(actor.serialize()) << "\",\"clock\":";
                if (clock == 0 && std::signbit(clock)) stream << "-0.0";
                else stream << std::setprecision(17) << clock;
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= 27)
            stream << ",\"combat_rng_state\":" << mCombatRngState;
        if (mVersion >= 30)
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
                    else stream << std::setprecision(17) << value;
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
        if (mVersion >= 71)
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
        if (mVersion >= 72)
        {
            stream << ",\"native_getup_playback\":[";
            bool first = true;
            const auto floating = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(17) << value;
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
                for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                         &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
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
                if (mVersion >= 73)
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
                if (mVersion >= 74)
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
                if (mVersion >= 75)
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
        for (int collection = 0; mVersion >= 31 && collection < (mVersion >= 85 ? 2 : 1); ++collection)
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
                    else stream << std::setprecision(17) << value;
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
                            else stream << std::setprecision(17) << value;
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
                        else stream << std::setprecision(17) << value;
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
        if (mVersion >= 38)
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
                if (mVersion >= 39) stream << ",\"player_hold_latched\":" << (bow.mPlayerHoldLatched ? "true" : "false");
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= 42)
        {
            stream << ",\"native_crime\":";
            const auto quote = [](std::string_view value) { return '"' + escapeJson(value) + '"'; };
            Detail::CrimeJsonWriter<decltype(quote)>{stream, quote}.write(mNativeCrime);
        }
        if (mVersion >= 53)
        {
            const auto scalar = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(17) << value;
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
                if (mVersion >= 103 && !weapon.mAdditionalBodies.empty())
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
        if (mVersion >= 62)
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
                        else stream << std::setprecision(17) << value;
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
                    if (mVersion >= 63)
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
        if (mVersion >= 64)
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
        if (mVersion >= 65)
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
        if (mVersion >= 66)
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
        if (mVersion >= 81)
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
        if (mVersion >= 83)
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
                    writeJsonInventory(stream, abilities[i].mDisplacedEquipment, mVersion >= 97 ? mVersion : 82);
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
        if (mVersion >= 86)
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
        if (mVersion >= 67)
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
                    else stream << std::setprecision(17) << entry.mElapsed;
                    stream << '}';
                }
                stream << ']';
            }
            stream << '}';
        }
        if (mVersion >= 68)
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
                    else stream << std::setprecision(17) << entry.mValue0C;
                    stream << ",\"value_10\":";
                    if (entry.mValue10 == 0 && std::signbit(entry.mValue10)) stream << "-0.0";
                    else stream << std::setprecision(17) << entry.mValue10;
                    stream << '}';
                }
                stream << ']';
            }
            stream << '}';
        }
        if (mVersion >= 87)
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
                    else stream << std::setprecision(17) << value;
                };
                number(cast.mCost); stream << ",\"elapsed\":"; number(cast.mElapsed);
                stream << ",\"release_time\":"; number(cast.mReleaseTime);
                stream << ",\"duration\":"; number(cast.mDuration);
                stream << ",\"released\":" << (cast.mReleased ? "true" : "false") << '}';
            }
            stream << ']';
        }
        if (mVersion >= 88)
        {
            stream << ",\"next_magic_projectile\":" << mNextMagicProjectile << ",\"native_magic_projectiles\":[";
            bool first = true;
            const auto number = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(17) << value;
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
        if (mVersion >= 96)
        {
            stream << ",\"next_arrow_projectile\":" << mNextArrowProjectile << ",\"native_arrow_projectiles\":[";
            bool first = true;
            const auto number = [&](float value) {
                if (value == 0 && std::signbit(value)) stream << "-0.0";
                else stream << std::setprecision(17) << value;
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
                if (mVersion >= 115) stream << ",\"enchanted\":" << (arrow.mEnchanted ? "true" : "false");
                if (mVersion >= 125) stream << ",\"poison\":\"" << escapeJson(arrow.mPoison.serialize()) << '"';
                stream << '}';
            }
            stream << ']';
        }
        if (mVersion >= 89)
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
        if (mVersion >= 91)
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
        if (mVersion >= 106)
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
        if (mVersion >= 110)
        {
            stream << ",\"quest_book_flags\":{";
            for (auto it = mQuestBookFlags.begin(); it != mQuestBookFlags.end(); ++it)
                stream << (it == mQuestBookFlags.begin() ? "\"" : ",\"") << escapeJson(it->first.serialize())
                       << "\":" << (it->second ? "true" : "false");
            stream << '}';
        }
        if (mVersion >= 114)
        {
            stream << ",\"player_scripted_abilities\":[";
            for (auto it = mPlayerScriptedAbilities.begin(); it != mPlayerScriptedAbilities.end(); ++it)
                stream << (it == mPlayerScriptedAbilities.begin() ? "\"" : ",\"") << escapeJson(it->serialize()) << '"';
            stream << ']';
        }
        if (mVersion >= 116)
        {
            stream << ",\"cell_public_flags\":{";
            for (auto it = mCellPublicFlags.begin(); it != mCellPublicFlags.end(); ++it)
                stream << (it == mCellPublicFlags.begin() ? "\"" : ",\"") << escapeJson(it->first.serialize())
                       << "\":" << (it->second ? "true" : "false");
            stream << '}';
        }
        if (mVersion >= 118)
        {
            stream << ",\"player_spell_overrides\":{";
            for (auto it = mPlayerSpellOverrides.begin(); it != mPlayerSpellOverrides.end(); ++it)
                stream << (it == mPlayerSpellOverrides.begin() ? "\"" : ",\"")
                       << escapeJson(it->first.serialize()) << "\":" << (it->second ? "true" : "false");
            stream << '}';
        }
        if (mVersion >= 123)
        {
            stream << ",\"player_faction_flags\":{";
            for (auto it = mPlayerFactionFlags.begin(); it != mPlayerFactionFlags.end(); ++it)
                stream << (it == mPlayerFactionFlags.begin() ? "\"" : ",\"")
                       << escapeJson(it->first.serialize()) << "\":" << static_cast<unsigned>(it->second);
            stream << '}';
        }
        if (mVersion >= 127)
        {
            stream << ",\"cell_owners\":{";
            for (auto it = mCellOwners.begin(); it != mCellOwners.end(); ++it)
                stream << (it == mCellOwners.begin() ? "\"" : ",\"") << escapeJson(it->first.serialize())
                       << "\":\"" << escapeJson(it->second.serialize()) << '"';
            stream << '}';
        }
        if (mVersion >= 128)
        {
            stream << ",\"pending_interior_resets\":[";
            for (auto it = mPendingInteriorResets.begin(); it != mPendingInteriorResets.end(); ++it)
                stream << (it == mPendingInteriorResets.begin() ? "\"" : ",\"") << escapeJson(it->serialize()) << '"';
            stream << ']';
        }
        stream << "}";
        return stream.str();
    }
}
