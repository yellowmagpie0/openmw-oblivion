#ifndef MWLUA_USERDATASERIALIZER_H
#define MWLUA_USERDATASERIALIZER_H

#include <map>
#include <memory>

#include "luarules.hpp"

namespace LuaUtil
{
    class UserdataSerializer;
    class ScriptsConfiguration;
}

namespace MWLua
{
    // UserdataSerializer is an extension for components/lua/serialization.hpp
    // Needed to serialize references to objects.
    // If local=true, then during deserialization creates LObject, otherwise creates GObject.
    // contentFileMapping is used only for deserialization. Needed to fix references if the order
    // of content files was changed.
    std::unique_ptr<LuaUtil::UserdataSerializer> createUserdataSerializer(
        bool local, std::map<int, int>* contentFileMapping = nullptr);

    // Both live restore and admission must consume the entire LUAM record.
    LocalScriptMap readLocalScriptRecord(ESM::ESMReader& reader, ReadLocalScripts readLocal);

    // Decode saved Lua state in an isolated VM, without running scripts or
    // touching the live manager. The caller validates the returned owners.
    LocalScriptMap validateSavedLuaRecord(ESM::ESMReader& reader, const ESM::LuaScriptsCfg& scripts,
        ReadLocalScripts readLocal, LuaUtil::ScriptsConfiguration* savedConfiguration = nullptr);
    void validateSavedLocalLuaScripts(const std::vector<ESM::LuaScripts>& scripts,
        const LuaUtil::ScriptsConfiguration& configuration, std::uint32_t formatVersion);
}

#endif // MWLUA_USERDATASERIALIZER_H
