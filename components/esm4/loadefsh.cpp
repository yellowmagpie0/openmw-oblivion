#include <components/esm4/tes4format.hpp>
#include "loadefsh.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"
#include "oblivionmagiclayout.hpp"

namespace ESM4
{
    namespace
    {
        std::string texture(const RawSubRecord& sub)
        {
            const auto& bytes = sub.mData;
            if (bytes.empty() || bytes.back() != 0
                || std::find(bytes.begin(), bytes.end() - 1, 0) != bytes.end() - 1)
                throw std::runtime_error("EFSH texture must be a terminated string");
            return std::string(bytes.begin(), bytes.end() - 1);
        }
    }

    EffectShaderData decodeEffectShaderData(std::span<const std::uint8_t> bytes)
    {
        if (bytes.size() != MagicLayout::ShaderMembraneSize && bytes.size() != MagicLayout::ShaderWithParticlesSize)
            throw std::runtime_error("EFSH DATA has invalid TES4 size " + std::to_string(bytes.size()));
        OblivionFields fields(bytes);
        const auto number = [&] {
            const auto start = fields.offset();
            const float value = fields.read<float>();
            if (!std::isfinite(value))
                throw std::runtime_error("EFSH nonfinite numeric field at byte " + std::to_string(start));
            return value;
        };
        const auto envelope = [&] {
            return EffectShaderEnvelope{ fields.bytes<4>(), number(), number(), number(), number(), number(), number() };
        };
        EffectShaderData value;
        value.mFlags = fields.byte();
        fields.skipPadding<3>(); // Reserved padding
        value.mSourceBlend = fields.integer();
        value.mBlendOperation = fields.integer();
        value.mZTest = fields.integer();
        value.mFill = envelope();
        value.mTextureSpeed = { number(), number() };
        value.mEdgeFalloff = number();
        value.mEdge = envelope();
        value.mFillFullAlpha = number();
        value.mEdgeFullAlpha = number();
        value.mDestinationBlend = fields.integer();
        if (!fields.empty())
        {
            auto& p = value.mParticles.emplace();
            p.mSourceBlend = fields.integer();
            p.mBlendOperation = fields.integer();
            p.mZTest = fields.integer();
            p.mDestinationBlend = fields.integer();
            p.mBirthRampUp = number();
            p.mBirthFullTime = number();
            p.mBirthRampDown = number();
            p.mBirthFullRatio = number();
            p.mBirthPersistentRatio = number();
            p.mLifetime = number();
            p.mLifetimeVariation = number();
            p.mNormalSpeed = number();
            p.mNormalAcceleration = number();
            for (auto& v : p.mVelocity) v = number();
            for (auto& v : p.mAcceleration) v = number();
            for (auto& v : p.mScale) v = number();
            for (auto& v : p.mScaleTime) v = number();
            for (auto& v : p.mColor) v = fields.bytes<4>();
            for (auto& v : p.mAlpha) v = number();
            for (auto& v : p.mColorTime) v = number();
        }
        fields.requireEnd();
        return value;
    }

    void EffectShader::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("EFSH semantic decoder supports TES4 only");
        *this = {};
        RawRecord::load(reader);
        bool fill = false, particles = false;
        for (const auto& sub : mSubRecords)
        {
            if (sub.mType == ESM::fourCC("DATA"))
            {
                if (mData)
                    reader.fail("EFSH has duplicate DATA");
                mData = decodeEffectShaderData(sub.mData);
            }
            else if (sub.mType == ESM::fourCC("ICON"))
            {
                if (fill)
                    reader.fail("EFSH has duplicate ICON");
                fill = true;
                mFillTexture = texture(sub);
            }
            else if (sub.mType == ESM::fourCC("ICO2"))
            {
                if (particles)
                    reader.fail("EFSH has duplicate ICO2");
                particles = true;
                mParticleTexture = texture(sub);
            }
        }
        if (!mData && !(mFlags & Rec_Deleted))
            reader.fail("EFSH is missing required DATA");
    }
}
