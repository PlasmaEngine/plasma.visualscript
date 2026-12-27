// Standalone regression. Link against VisualScriptPlugin, Core and Foundation with the package's build settings.
#include <Foundation/Configuration/Startup.h>
#include <VisualScriptPlugin/Resources/VisualScriptModuleReader.h>

namespace
{
  using Type = plVisualScriptNodeDescription::Type;

  plSharedPtr<const plVisualScriptGraphDescription> AddGraph(plVisualScriptModuleData& module, Type::Enum type, const char* szName)
  {
    auto& function = module.m_Functions.ExpandAndGetRef();
    function.m_Type = type;
    function.m_sName = szName;
    function.m_pDesc = PL_SCRIPT_NEW(plVisualScriptGraphDescription);
    module.RegisterFunction(function);
    return function.m_pDesc;
  }

  bool CheckLifetime(Type::Enum entryType)
  {
    plVisualScriptModuleData script, library, nested;
    auto pEntry = AddGraph(script, entryType, "Entry");
    auto pLocal = AddGraph(script, Type::FunctionEntry, "Local");
    const bool bCoroutine = entryType == Type::EntryCall_Coroutine || entryType == Type::MessageHandler_Coroutine;
    auto pImported = AddGraph(library, bCoroutine ? Type::FunctionEntry_Coroutine : Type::FunctionEntry, "Imported");
    auto pNested = AddGraph(nested, Type::FunctionEntry, "Nested");

    plSharedPtr<plVisualScriptDataDescription> pData = PL_SCRIPT_NEW(plVisualScriptDataDescription);
    plSharedPtr<plVisualScriptDataStorage> pConstants = PL_SCRIPT_NEW(plVisualScriptDataStorage, pData);
    library.m_pCallTargets->m_Libraries.PushBack({nested.m_pCallTargets, pConstants});
    script.m_pCallTargets->m_Libraries.PushBack({library.m_pCallTargets, nullptr});

    // An old RTTI property or a suspended execution context still owns the entry.
    nested.Clear();
    library.Clear();
    script.Clear();
    if (script.GetFunctionDesc("Local") != nullptr)
      return false;

    auto pReplacement = AddGraph(script, Type::FunctionEntry, "Local");
    if (pLocal->GetRefCount() != 2 || pImported->GetRefCount() != 2 ||
        pNested->GetRefCount() != 2 || pConstants->GetRefCount() != 2)
      return false;

    // The last entry releases all old targets. Internal function graphs must not form a cycle.
    pEntry.Clear();
    auto pCurrent = script.GetFunctionDesc("Local");
    return pLocal->GetRefCount() == 1 && pImported->GetRefCount() == 1 &&
           pNested->GetRefCount() == 1 && pConstants->GetRefCount() == 1 &&
           pCurrent != nullptr && *pCurrent == pReplacement;
  }
} // namespace

int main()
{
  plStartup::StartupBaseSystems();
  const bool bPassed = CheckLifetime(Type::EntryCall) && CheckLifetime(Type::EntryCall_Coroutine) &&
                       CheckLifetime(Type::MessageHandler) && CheckLifetime(Type::MessageHandler_Coroutine);
  return bPassed ? 0 : 1;
}
