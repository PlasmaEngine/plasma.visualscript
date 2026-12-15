#include <VisualScriptPlugin/VisualScriptPluginPCH.h>

#include <VisualScriptPlugin/Runtime/VisualScriptInstance.h>

plVisualScriptInstance::plVisualScriptInstance(plReflectedClass& inout_owner, plWorld* pWorld, const plSharedPtr<plVisualScriptDataStorage>& pConstantDataStorage, const plSharedPtr<const plVisualScriptDataDescription>& pInstanceDataDesc, const plSharedPtr<plVisualScriptInstanceDataMapping>& pInstanceDataMapping)
  : plScriptInstance(inout_owner, pWorld)
  , m_pConstantDataStorage(pConstantDataStorage)
  , m_pInstanceDataMapping(pInstanceDataMapping)
  , m_InstanceDataStorage(pInstanceDataDesc)
{
  if (pInstanceDataDesc != nullptr)
  {
    m_InstanceDataStorage.AllocateStorage(plScriptAllocator::GetAllocator());

    for (auto& it : m_pInstanceDataMapping->m_Content)
    {
      auto& instanceData = it.Value();
      m_InstanceDataStorage.SetDataFromVariant(instanceData.m_DataOffset, instanceData.m_DefaultValue, 0);
    }
  }
}

void plVisualScriptInstance::SetInstanceVariable(const plHashedString& sName, const plVariant& value)
{
  if (m_pInstanceDataMapping == nullptr)
    return;

  plVisualScriptInstanceData* pInstanceData = nullptr;
  if (m_pInstanceDataMapping->m_Content.TryGetValue(sName, pInstanceData) == false)
    return;

  const auto scriptType = pInstanceData->m_DataOffset.GetType();
  if (scriptType == plVisualScriptDataType::Variant)
  {
    m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, value, 0);
    return;
  }

  if (scriptType == plVisualScriptDataType::GameObject)
  {
    if (!value.IsValid())
    {
      m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, plGameObjectHandle(), 0);
      return;
    }
    if (value.IsA<plGameObjectHandle>())
    {
      m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, value, 0);
      return;
    }
    if (value.IsA<plGameObject*>())
    {
      plGameObject* pObj = value.Get<plGameObject*>();
      m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, pObj != nullptr ? pObj->GetHandle() : plGameObjectHandle(), 0);
      return;
    }
  }

  if (scriptType == plVisualScriptDataType::Component)
  {
    if (!value.IsValid())
    {
      m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, plComponentHandle(), 0);
      return;
    }
    if (value.IsA<plComponentHandle>())
    {
      m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, value, 0);
      return;
    }
    if (value.IsA<plComponent*>())
    {
      plComponent* pComp = value.Get<plComponent*>();
      m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, pComp != nullptr ? pComp->GetHandle() : plComponentHandle(), 0);
      return;
    }
  }

  plResult conversionStatus = PL_FAILURE;
  plVariantType::Enum targetType = plVisualScriptDataType::GetVariantType(scriptType);

  plVariant convertedValue = value.ConvertTo(targetType, &conversionStatus);
  if (conversionStatus.Failed())
  {
    plLog::Error("Can't apply instance variable '{}' because the given value of type '{}' can't be converted the expected target type '{}'", sName, value.GetType(), targetType);
    return;
  }

  m_InstanceDataStorage.SetDataFromVariant(pInstanceData->m_DataOffset, convertedValue, 0);
}

void plVisualScriptInstance::GetInstanceVariables(plArrayMap<plHashedString, plVariant>& out_variables) const
{
  out_variables.Clear();
  if (m_pInstanceDataMapping == nullptr)
    return;

  for (auto& it : m_pInstanceDataMapping->m_Content)
  {
    out_variables.Insert(it.Key(), m_InstanceDataStorage.GetDataAsVariant(it.Value().m_DataOffset, nullptr, 0));
  }
}

plVariant plVisualScriptInstance::GetInstanceVariable(const plHashedString& sName)
{
  if (m_pInstanceDataMapping == nullptr)
    return plVariant();

  plVisualScriptInstanceData* pInstanceData = nullptr;
  if (m_pInstanceDataMapping->m_Content.TryGetValue(sName, pInstanceData) == false)
    return plVariant();

  return m_InstanceDataStorage.GetDataAsVariant(pInstanceData->m_DataOffset, nullptr, 0);
}
