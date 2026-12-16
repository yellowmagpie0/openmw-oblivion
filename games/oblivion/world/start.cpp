#include "start.hpp"

#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadrefr.hpp>

#include <charconv>
#include <cmath>
#include <optional>

namespace Oblivion
{
    bool startAtReference(MWWorld::World& world, std::string_view startCell)
    {
        using MWWorld::CellStore;
        using MWWorld::ConstPtr;
        using MWWorld::Ptr;
        osg::Vec2f startReferenceOffset(-40.f, 0.f);
        float startReferenceYaw = osg::PIf * 0.5f;
        constexpr std::string_view separator = "::ref=";
        const std::size_t offset = startCell.find(separator);
        if (offset == std::string_view::npos)
            return false;
        std::string_view referenceText = startCell.substr(offset + separator.size());
        startCell = startCell.substr(0, offset);
        const auto selectSide = [&](std::string_view suffix, const osg::Vec2f& sideOffset, float yaw) {
            if (!referenceText.ends_with(suffix))
                return false;
            referenceText.remove_suffix(suffix.size());
            startReferenceOffset = sideOffset;
            startReferenceYaw = yaw;
            return true;
        };
        if (!selectSide("::side=east", osg::Vec2f(40.f, 0.f), -osg::PIf * 0.5f)
            && !selectSide("::side=north", osg::Vec2f(0.f, 40.f), osg::PIf))
        {
            selectSide("::side=south", osg::Vec2f(0.f, -40.f), 0.f);
        }
        std::uint32_t value = 0;
        const char* begin = referenceText.data();
        if (referenceText.starts_with("0x"))
            begin += 2;
        const std::from_chars_result parsed
            = std::from_chars(begin, referenceText.data() + referenceText.size(), value, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != referenceText.data() + referenceText.size())
            throw std::runtime_error("Invalid TES4 start reference: " + std::string(referenceText));
        ESM::Position pos;
        ESM::RefId cellId = world.findExteriorPosition(startCell, pos);
        if (!cellId.empty())
        {
            const CellStore* cell = world.getWorldModel().findCell(cellId);
            std::optional<ESM::Position> target;
            if (cell)
                cell->forEachConst(
                    [&](const ConstPtr& ptr) {
                        // TES4 references in a loaded content file carry the runtime content-file
                        // index in RefNum::mIndex (for example 0x200000 + the on-disk FormID),
                        // while the deterministic start syntax intentionally uses the raw FormID.
                        // Compare the load-order-independent key as well so exterior ACHR/ACRE
                        // references remain addressable without changing the public start syntax.
                        if (ptr.getCellRef().getRefNum().mIndex == value
                            || (ptr.getCellRef().getFormKey().isContent()
                                && ptr.getCellRef().getFormKey().localId() == value))
                        {
                            target = ptr.getCellRef().getPosition();
                            return false;
                        }
                        return true;
                    },
                    true);
            if (!target)
            {
                // Persistent TES4 ACHR/ACRE references are stored under the world's
                // persistent-cell group rather than the exterior grid cell selected above.
                // The normal cell-local scan therefore cannot see a stable horse or rider
                // even though the reference is valid and its position belongs to that grid.
                // Resolve the native record first, then ask its post-processed owning cell
                // to materialize the live reference. WorldModel::getPtrByRefId is not a
                // suitable fallback here: its preloaded-cell fast path indexes base IDs,
                // while a start reference is a placed-reference ID.
                const auto findPersistentReference = [&](const auto& store, const ESM::FormKey& referenceKey) {
                    const auto* nativeReference = store.search(referenceKey);
                    if (nativeReference == nullptr)
                        return;
                    const CellStore* owningCell = world.getWorldModel().findCell(nativeReference->mParent);
                    if (owningCell == nullptr)
                        return;
                    owningCell->forEachConst(
                        [&](const ConstPtr& ptr) {
                            if (ptr.getCellRef().getFormKey() == referenceKey)
                            {
                                target = ptr.getCellRef().getPosition();
                                return false;
                            }
                            return true;
                        },
                        true);
                };
                // FormID 0 belongs to the master file in TES4. The runtime
                // content list also contains builtin.omwscripts, so using
                // FormKeyResolver::toFormKey on a raw master FormID would
                // incorrectly choose that synthetic file. Try every loaded
                // content identity and retain only an actually indexed ref.
                for (const std::string& contentFile : world.getContentFiles())
                {
                    const ESM::FormKey referenceKey = ESM::FormKey::content(contentFile, value);
                    findPersistentReference(world.getStore().get<ESM4::ActorCharacter>(), referenceKey);
                    if (!target)
                        findPersistentReference(world.getStore().get<ESM4::ActorCreature>(), referenceKey);
                    if (!target)
                        findPersistentReference(world.getStore().get<ESM4::Reference>(), referenceKey);
                    if (target)
                        break;
                }
            }
            if (!target)
                throw std::runtime_error("TES4 start reference is not present in exterior cell: 0x"
                    + std::to_string(value));
            const osg::Vec3f startLookTarget = target->asVec3();
            pos = *target;
            pos.pos[0] += startReferenceOffset.x();
            pos.pos[1] += startReferenceOffset.y();
            pos.pos[2] += 16.f;
            pos.rot[0] = pos.rot[1] = 0.f;
            pos.rot[2] = startReferenceYaw;
            Log(Debug::Info) << "M12 exterior start target: cell=" << startCell << " ref=0x" << std::hex
                             << value << std::dec << " position=" << pos.pos[0] << ','
                             << pos.pos[1] << ',' << pos.pos[2];
            // Exact reference-relative starts are used by deterministic movement courses, including starts
            // below a water surface. Change the cell without grounding first, then apply the exact global
            // position through the normal movement path so rendering, physics, and the player cell grid all
            // see the same coordinates.
            world.changeToCell(cellId, pos, true);
            world.moveObject(world.getPlayerPtr(), pos.asVec3(), true, false);
            // The camera is attached during changeToCell, before the exact position restore. Reapply the
            // reference-facing view explicitly so a persistent exterior start points at its target even
            // when no input frame has yet supplied a look delta.
            world.getRenderingManager()->getCamera()->setPitch(-pos.rot[0]);
            world.getRenderingManager()->getCamera()->setYaw(-pos.rot[2]);
            world.getRenderingManager()->getCamera()->update(0.001f, true);
            const osg::Vec3d cameraPosition = world.getRenderingManager()->getCamera()->getPosition();
            const osg::Vec3f lookDelta = startLookTarget - osg::Vec3f(
                static_cast<float>(cameraPosition.x()), static_cast<float>(cameraPosition.y()),
                static_cast<float>(cameraPosition.z()));
            const float horizontalDistance = std::hypot(lookDelta.x(), lookDelta.y());
            if (horizontalDistance > 0.001f)
            {
                world.getRenderingManager()->getCamera()->setYaw(std::atan2(-lookDelta.x(), lookDelta.y()));
                world.getRenderingManager()->getCamera()->setPitch(
                    std::atan2(lookDelta.z(), horizontalDistance));
            }
        }
        else
        {
            world.findInteriorPosition(startCell, pos);
            const CellStore* cell = world.getWorldModel().findInterior(startCell);
            std::optional<ESM::Position> target;
            if (cell)
                cell->forEachConst(
                    [&](const ConstPtr& ptr) {
                        if (ptr.getCellRef().getRefNum().mIndex == value
                            || (ptr.getCellRef().getFormKey().isContent()
                                && ptr.getCellRef().getFormKey().localId() == value))
                        {
                            target = ptr.getCellRef().getPosition();
                            return false;
                        }
                        return true;
                    },
                    true);
            if (!target)
                throw std::runtime_error("TES4 start reference is not present in cell: 0x"
                    + std::to_string(value));
            pos = *target;
            // Keep deterministic interaction probes close enough that an unrelated
            // piece of cell architecture cannot occlude the selected reference.
            // Forty units is outside the player capsule for the small prison props
            // used by M5 while still exercising the normal activation ray.
            pos.pos[0] += startReferenceOffset.x();
            pos.pos[1] += startReferenceOffset.y();
            pos.pos[2] += 16.f;
            pos.rot[0] = pos.rot[1] = 0.f;
            pos.rot[2] = startReferenceYaw;
            Log(Debug::Info) << "M5 start target: cell=" << startCell << " ref=0x" << std::hex
                             << value << std::dec << " position=" << pos.pos[0] << ','
                             << pos.pos[1] << ',' << pos.pos[2];
            world.changeToInteriorCell(startCell, pos, true);
            const Ptr player = world.getPlayerPtr();
            const ESM::Position& actual = player.getRefData().getPosition();
            Log(Debug::Info) << "M5 start target applied: player=" << actual.pos[0] << ',' << actual.pos[1]
                             << ',' << actual.pos[2];
        }
        return true;
    }
}
