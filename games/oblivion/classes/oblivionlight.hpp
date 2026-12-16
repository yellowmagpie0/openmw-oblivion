#ifndef OPENMW_OBLIVION_LIGHT_H
#define OPENMW_OBLIVION_LIGHT_H

#include <apps/openmw/mwworld/registeredclass.hpp>

#include <apps/openmw/mwclass/esm4base.hpp>

namespace MWWorld { class CustomData; }

namespace MWClass
{
    class OblivionLight : public MWWorld::RegisteredClass<OblivionLight, ESM4Base<ESM4::Light>>
    {
        friend MWWorld::RegisteredClass<OblivionLight, ESM4Base<ESM4::Light>>;

        OblivionLight();

    public:
        std::string_view getName(const MWWorld::ConstPtr& ptr) const override;
        bool isItem(const MWWorld::ConstPtr& ptr) const override;
        float getRemainingUsageTime(const MWWorld::ConstPtr& ptr) const override;
        void setRemainingUsageTime(const MWWorld::Ptr& ptr, float duration) const override;
        static std::unique_ptr<MWWorld::CustomData> prepareRemainingUsageTime(float duration);
        bool hasToolTip(const MWWorld::ConstPtr& ptr) const override;
        MWGui::ToolTipInfo getToolTipInfo(const MWWorld::ConstPtr& ptr, int count) const override;
        std::unique_ptr<MWWorld::Action> activate(
            const MWWorld::Ptr& ptr, const MWWorld::Ptr& actor) const override;
        void insertObjectRendering(const MWWorld::Ptr& ptr, const std::string& model,
            MWRender::RenderingInterface& renderingInterface) const override;
        ///< Add reference into a cell for rendering
    };
}
#endif
