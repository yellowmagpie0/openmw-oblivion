#include <apps/openmw/mwworld/contentsetup.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/oblivionprofileservices.hpp>
#include <apps/openmw/mwworld/oblivionscriptmanager.hpp>
#include <apps/openmw/mwmechanics/oblivionai.hpp>
#include <apps/openmw/mwmechanics/oblivioncombat.hpp>

#include <components/esm/formkey.hpp>
#include <components/esm4/observation.hpp>
#include <components/esm4/physicalblendsettings.hpp>
#include <components/files/collections.hpp>
#include <components/files/conversion.hpp>
#include <components/files/hash.hpp>
#include <components/files/openfile.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>

namespace MWWorld
{
    ContentSetup World::oblivionContentSetup()
    {
        ContentSetup setup;
        setup.mProfile = ESM::GameProfile::Oblivion;
        setup.mBegin = [](World& world) { world.mOblivionEnableChildren.reset(); };
        setup.mAfterContent = [](World& world, const Files::Collections& fileCollections) {
            world.mOblivionContentIdentities.clear();
            for (const std::string& contentFile : world.mContentFiles)
            {
                if (Misc::StringUtils::ciEqual(contentFile, "builtin.omwscripts"))
                    continue;
                const std::filesystem::path path = fileCollections.getPath(contentFile);
                const std::string pathName = Files::pathToUnicodeString(path);
                const auto stream = Files::openBinaryInputFileStream(path);
                world.mOblivionContentIdentities.emplace_back(
                    ESM::normalizePluginName(contentFile), "sha256:" + Files::getSha256(pathName, *stream));
            }
            std::sort(world.mOblivionContentIdentities.begin(), world.mOblivionContentIdentities.end());
        };
        setup.mBeforeGlobals = [](ESMStore& store) { OblivionProfileServices::install(store); };
        setup.mAfterValidation = [](World& world) {
            // The native configuration producers run even when VERSION blocks
            // file reads. Start from owned compiled settings; the OS/path
            // adapter supplies any separately resolved overrides later.
            world.mOblivionPhysicalBlendConfiguration
                = std::make_unique<ESM4::PhysicalBlendProfilesConfiguration>(
                    ESM4::loadPhysicalBlendProfiles({}, 0, {}));
            world.mOblivionAi = std::make_unique<MWMechanics::OblivionAiService>(world);
            world.mOblivionCombat = std::make_unique<MWMechanics::OblivionCombatService>();
            world.mOblivionObservation = ESM4::ObservationStream::fromEnvironment();
            world.mOblivionScriptManager = std::make_unique<OblivionScriptManager>(world, world.mStore, world.mContentFiles);
        };
        return setup;
    }
}
