#include "racedata.hpp"
#include "characterdata.hpp"

#include <games/oblivion/world/playerstate.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadeyes.hpp>
#include <components/esm4/loadhair.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace Oblivion::Ui
{
    namespace
    {
        template <class T>
        void copyCoefficients(T& target, const std::vector<float>& source)
        {
            target.fill(0.f);
            for (std::size_t i = 0; i < std::min(target.size(), source.size()); ++i)
                if (std::isfinite(source[i]))
                    target[i] = std::clamp(source[i], -32.f, 32.f);
        }

        template <class Face, class Visitor>
        auto coefficients(Face& face, int group, Visitor visit)
        {
            if (group == 0)
                return visit(face.mShape);
            if (group == 1)
                return visit(face.mAsymmetry);
            return visit(face.mTexture);
        }

        ESM::FormKey contentId(MWWorld::World& world, ESM::FormId id)
        {
            if (id.isZeroOrUnset())
                return {};
            return ESM::FormKeyResolver(world.getContentFiles()).toFormKey(id);
        }
    }

    void RaceData::copyTraits(const ESM4::Npc& npc, MWWorld::World& world)
    {
        auto& face = mDraft.mFace;
        copyCoefficients(face.mShape, npc.mSymShapeModeCoefficients);
        copyCoefficients(face.mAsymmetry, npc.mAsymShapeModeCoefficients);
        copyCoefficients(face.mTexture, npc.mSymTextureModeCoefficients);
        face.mHairColour = { npc.mHairColour.red, npc.mHairColour.green, npc.mHairColour.blue };
        face.mHairLength = std::isfinite(npc.mHairLength) ? std::clamp(npc.mHairLength, 0.f, 1.f) : 0.5f;
        face.mHair = contentId(world, npc.mHair);
        face.mEyes = contentId(world, npc.mEyes);
    }

    void RaceData::start(MWWorld::World& world)
    {
        const auto& store = world.getStore();
        // CNAM indexes the named sHairColor settings. The RGB triples
        // live in NPC_ HCLR records. Read a matching example per slot so
        // overrides of either source also reach the editor.
        static constexpr std::array examples{ 0x34df, 0x2e99, 0x2e96, 0x1fc54, 0x34d6, 0x2e94, 0x55c6, 0x34c8,
            0x2e95, 0x91f5, 0x55c3, 0x1144, 0xfcd, 0x34c2, 0x97a5, 0x34db };
        mColours.clear();
        for (unsigned i = 0; i < examples.size(); ++i)
        {
            const auto* npc = store.search<ESM4::Npc>(ESM::FormKey::content("Oblivion.esm", examples[i]));
            if (!npc || (npc->mFlags & ESM4::Rec_Deleted))
                continue;
            auto name = textSetting(store, "sHairColor" + std::to_string(i));
            const auto& colour = npc->mHairColour;
            if (!name.empty())
                mColours.push_back({ i, std::move(name), { colour.red, colour.green, colour.blue } });
        }
        const auto& player = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
        mRaces.clear();
        const auto& races = store.get<ESM4::Race>();
        for (const auto& race : races)
            if ((race.mRaceFlags & 1) && !race.mFullName.empty() && race.mTES4SkillBonuses
                && races.search(race.mId) == &race)
                mRaces.push_back(&race);
        if (mRaces.empty())
            throw std::runtime_error("No playable Oblivion races in loaded content");
        std::ranges::sort(mRaces, {}, &ESM4::Race::mFullName);
        mDraft = {};
        mDraft.mRace = races.search(player.mRace);
        if (std::ranges::find(mRaces, mDraft.mRace) == mRaces.end())
            mDraft.mRace = mRaces.front();
        mDraft.mName = player.mName;
        mDraft.mFemale = !player.isMale();
        const auto& saved = playerState(world.getPlayer()).appearance();
        if (saved)
            mDraft.mFace = *saved;
        else
        {
            for (const auto& npc : store.get<ESM4::Npc>())
                if (Misc::StringUtils::ciEqual(npc.mEditorId, "Player")
                    && store.get<ESM4::Npc>().search(npc.mId) == &npc)
                {
                    copyTraits(npc, world);
                    break;
                }
            if (mDraft.mFace.mHair.isNull())
                mDraft.mFace.mHair = contentId(world, mDraft.mRace->mDefaultHair[mDraft.mFemale]);
            defaultColour();
        }
        refresh(world);
    }

    void RaceData::defaultColour()
    {
        if (const auto index = mDraft.mRace->mDefaultHairColour)
        {
            const auto it = std::ranges::find(mColours, *index, &HairColour::mIndex);
            if (it != mColours.end())
                mDraft.mFace.mHairColour = it->mRgb;
        }
    }

    void RaceData::refresh(MWWorld::World& world)
    {
        mHair.clear();
        mEyes.clear();
        const auto& store = world.getStore();
        const auto& race = *mDraft.mRace;
        for (const auto id : race.mHairChoices)
        {
            const auto* record = store.get<ESM4::Hair>().search(id);
            // Bits 1/2 exclude male/female. Bit 3 fixes colour, not length.
            if (record && (record->mData.flags & 1) && !(record->mData.flags & (mDraft.mFemale ? 4 : 2))
                && !record->mFullName.empty())
                mHair.push_back({ contentId(world, id), record->mFullName, (record->mData.flags & 8) != 0 });
        }
        for (const auto id : race.mEyeChoices)
        {
            const auto* record = store.get<ESM4::Eyes>().search(id);
            if (record && (record->mData.flags & 1) && !record->mFullName.empty())
                mEyes.push_back({ contentId(world, id), record->mFullName });
        }
        auto& face = mDraft.mFace;
        if (!face.mHair.isNull() && std::ranges::find(mHair, face.mHair, &RaceChoice::mId) == mHair.end())
        {
            face.mHair = contentId(world, race.mDefaultHair[mDraft.mFemale]);
            if (std::ranges::find(mHair, face.mHair, &RaceChoice::mId) == mHair.end())
                face.mHair = mHair.empty() ? ESM::FormKey{} : mHair.front().mId;
        }
        if (std::ranges::find(mEyes, face.mEyes, &RaceChoice::mId) == mEyes.end())
            face.mEyes = mEyes.empty() ? ESM::FormKey{} : mEyes.front().mId;
    }

    void RaceData::select(MWWorld::World& world, int step, bool gender)
    {
        if (gender)
            mDraft.mFemale = !mDraft.mFemale;
        else
        {
            const int count = static_cast<int>(mRaces.size());
            const auto pos = std::ranges::find(mRaces, mDraft.mRace) - mRaces.begin();
            mDraft.mRace = mRaces.at((pos + count + step) % count);
            defaultColour();
        }
        mDraft.mFace.mHair = contentId(world, mDraft.mRace->mDefaultHair[mDraft.mFemale]);
        mDraft.mFace.mEyes = {};
        refresh(world);
    }

    void RaceData::randomize(MWWorld::World& world)
    {
        // Sample authored faces of the selected race and gender. The winning
        // HAIR/EYES filters still apply to non-playable NPC appearances.
        const auto& npcs = world.getStore().get<ESM4::Npc>();
        std::vector<const ESM4::Npc*> candidates;
        for (const auto& npc : npcs)
            if (npc.mRace == mDraft.mRace->mId && npc.mSymShapeModeCoefficients.size() == mDraft.mFace.mShape.size()
                && ((npc.mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female) != 0) == mDraft.mFemale
                && npcs.search(npc.mId) == &npc)
                candidates.push_back(&npc);
        if (candidates.empty())
            return;
        static std::mt19937 random(std::random_device{}());
        copyTraits(*candidates[std::uniform_int_distribution<std::size_t>(0, candidates.size() - 1)(random)], world);
        refresh(world);
    }

    std::string RaceData::genderName() const
    {
        // The desktop XML supplies the label but not its two values. The
        // shipped RACE body texture paths contain the corresponding names.
        const auto& parts = mDraft.mFemale ? mDraft.mRace->mBodyPartsFemale : mDraft.mRace->mBodyPartsMale;
        for (const auto& part : parts)
        {
            const auto slash = part.texture.find_last_of("/\\");
            if (slash == std::string::npos || slash == 0)
                continue;
            const auto first = part.texture.find_last_of("/\\", slash - 1) + 1;
            const auto folder = part.texture.substr(first, slash - first);
            if (Misc::StringUtils::ciEqual(folder, mDraft.mFemale ? "female" : "male"))
                return folder;
        }
        return std::to_string(1 + mDraft.mFemale);
    }

    float RaceData::age(const ESM4::FaceGenAgeControl& age) const
    {
        const auto& race = *mDraft.mRace;
        const auto& shape = mDraft.mFemale && !race.mSymShapeModeCoeffFemale.empty()
            ? race.mSymShapeModeCoeffFemale : race.mSymShapeModeCoefficients;
        return age.evaluate(shape) + ESM4::FaceGenControl{ {}, age.mShapeWeights }.evaluate(
            { mDraft.mFace.mShape.begin(), mDraft.mFace.mShape.end() });
    }

    void RaceData::setAge(const ESM4::FaceGenControls& controls, float target)
    {
        auto& face = mDraft.mFace;
        const float delta = target - age(controls.mAge);
        std::vector<float> shape(face.mShape.begin(), face.mShape.end());
        std::vector<float> texture(face.mTexture.begin(), face.mTexture.end());
        controls.mAge.adjust(shape, delta, controls.mGender);
        controls.mTextureAge.adjust(texture, delta, controls.mTextureGender);
        copyCoefficients(face.mShape, shape);
        copyCoefficients(face.mTexture, texture);
    }

    void RaceData::flipGender(const ESM4::FaceGenControls& controls)
    {
        // The NPC_ projections encode a signed displacement from neutral.
        // Race-specific face geometry remains a separate render-time offset.
        auto& face = mDraft.mFace;
        std::vector<float> shape(face.mShape.begin(), face.mShape.end());
        std::vector<float> texture(face.mTexture.begin(), face.mTexture.end());
        controls.mGender.adjust(shape, -2.f * controls.mGender.evaluate(shape), controls.mAge);
        controls.mTextureGender.adjust(texture, -2.f * controls.mTextureGender.evaluate(texture), controls.mTextureAge);
        copyCoefficients(face.mShape, shape);
        copyCoefficients(face.mTexture, texture);
    }

    std::string RaceData::description(MWWorld::World& world) const
    {
        const auto& race = *mDraft.mRace;
        auto result = race.mDesc;
        const auto skills = characterSkills(world);
        std::string bonuses;
        for (auto bonus : *race.mTES4SkillBonuses)
        {
            const auto it = std::ranges::find(skills, static_cast<unsigned>(bonus.mSkill), &CharacterSkill::mId);
            if (it == skills.end() || bonus.mBonus == 0)
                continue;
            if (!bonuses.empty())
                bonuses += ", ";
            bonuses += it->mName + (bonus.mBonus > 0 ? " +" : " ") + std::to_string(bonus.mBonus);
        }
        if (!bonuses.empty())
            result += "\n\n" + bonuses;
        std::string powers;
        for (auto id : race.mBonusSpells)
        {
            const auto* spell = world.getStore().get<ESM4::Spell>().search(id);
            if (!spell || spell->mFullName.empty())
                continue;
            if (!powers.empty())
                powers += ", ";
            powers += spell->mFullName;
        }
        if (!powers.empty())
            result += "\n\n" + powers;
        return result;
    }

    float RaceData::value(int group, const ESM4::FaceGenControl& control) const
    {
        return coefficients(mDraft.mFace, group, [&](const auto& values) {
            return control.evaluate({ values.begin(), values.end() });
        });
    }

    void RaceData::setValue(int group, const ESM4::FaceGenControl& control, float target)
    {
        coefficients(mDraft.mFace, group, [&](auto& values) {
            std::vector<float> vector(values.begin(), values.end());
            control.adjust(vector, target - control.evaluate(vector));
            copyCoefficients(values, vector);
        });
    }

    ESM::NPC RaceData::prototype(MWWorld::World& world) const
    {
        auto npc = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
        npc.mName = mDraft.mName;
        npc.mRace = ESM::RefId(mDraft.mRace->mId);
        npc.setIsMale(!mDraft.mFemale);
        return npc;
    }

    void RaceData::commit(MWWorld::World& world) const
    {
        const auto npc = prototype(world);
        const auto& current = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
        const bool render = current.mRace == npc.mRace && current.isMale() == npc.isMale();
        auto& session = playerState(world.getPlayer());
        mDraft.mFace.validate();
        std::optional updated(mDraft.mFace);
        session.swapAppearance(updated);
        const auto mechanics = MWBase::Environment::get().getMechanicsManager();
        try
        {
            mechanics->setPlayerRace(npc.mRace, npc.isMale(), npc.mHead, npc.mHair);
        }
        catch (...)
        {
            session.swapAppearance(updated);
            throw;
        }
        mechanics->setPlayerName(npc.mName);
        if (render)
            world.renderPlayer();
    }
}
