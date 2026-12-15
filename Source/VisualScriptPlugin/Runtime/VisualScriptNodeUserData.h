#pragma once

#include <Foundation/CodeUtils/Expression/ExpressionByteCode.h>
#include <Foundation/Reflection/ReflectionUtils.h>
#include <VisualScriptPlugin/Runtime/VisualScript.h>

using SerializeFunction = plResult (*)(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_Size, plUInt32& out_alignment);
using DeserializeFunction = plResult (*)(plVisualScriptGraphDescription::Node& node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData);
using ToStringFunction = void (*)(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult);

namespace
{
  template <typename T, typename U>
  static plUInt32 GetDynamicSize(plUInt32 uiCount)
  {
    plUInt32 uiSize = sizeof(T);
    if (uiCount > 1)
    {
      uiSize += sizeof(U) * (uiCount - 1);
    }
    return uiSize;
  }


  template <typename T>
  static constexpr plUInt32 GetUserDataAlignment()
  {
    return plVisualScriptGraphDescription::Node::GetUserDataAlignment<T>();
  }

  struct NodeUserData_Type
  {
    const plRTTI* m_pType = nullptr;

#if PL_ENABLED(PL_PLATFORM_32BIT)
    plUInt32 m_uiPadding;
#endif

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      inout_stream << nodeDesc.m_sTargetTypeName;

      out_uiSize = sizeof(NodeUserData_Type);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_Type>();
      return PL_SUCCESS;
    }

    static plResult ReadType(plStreamReader& inout_stream, const plRTTI*& out_pType)
    {
      plStringBuilder sTypeName;
      inout_stream >> sTypeName;

      out_pType = plRTTI::FindTypeByName(sTypeName);
      if (out_pType == nullptr)
      {
        plLog::Error("Unknown type '{}'", sTypeName);
        return PL_FAILURE;
      }

      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      auto& userData = ref_node.InitUserData<NodeUserData_Type>(inout_pAdditionalData);
      PL_SUCCEED_OR_RETURN(ReadType(inout_stream, userData.m_pType));
      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      if (nodeDesc.m_sTargetTypeName.IsEmpty() == false)
      {
        out_sResult.Append(nodeDesc.m_sTargetTypeName);
      }
    }
  };

  static_assert(sizeof(NodeUserData_Type) == 8);
  static_assert(GetUserDataAlignment<NodeUserData_Type>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct NodeUserData_TypeAndProperty : public NodeUserData_Type
  {
    const plAbstractProperty* m_pProperty = nullptr;

#if PL_ENABLED(PL_PLATFORM_32BIT)
    plUInt32 m_uiPadding;
#endif

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      PL_SUCCEED_OR_RETURN(NodeUserData_Type::Serialize(nodeDesc, inout_stream, out_uiSize, out_uiAlignment));

      const plVariantArray& propertiesVar = nodeDesc.m_Value.Get<plVariantArray>();
      PL_ASSERT_DEBUG(propertiesVar.GetCount() == 1, "Invalid number of properties");

      inout_stream << propertiesVar[0].Get<plHashedString>();

      out_uiSize = sizeof(NodeUserData_TypeAndProperty);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_TypeAndProperty>();
      return PL_SUCCESS;
    }

    template <typename T>
    static plResult ReadProperty(plStreamReader& inout_stream, const plRTTI* pType, plArrayPtr<T> properties, const plAbstractProperty*& out_pProp)
    {
      plStringBuilder sPropName;
      inout_stream >> sPropName;

      out_pProp = nullptr;
      for (auto& pProp : properties)
      {
        if (sPropName == pProp->GetPropertyName())
        {
          out_pProp = pProp;
          break;
        }
      }

      if (out_pProp == nullptr)
      {
        constexpr bool isFunction = std::is_same_v<T, const plAbstractFunctionProperty* const>;
        plLog::Error("{} '{}' not found on type '{}'", isFunction ? "Function" : "Property", sPropName, pType->GetTypeName());
        return PL_FAILURE;
      }

      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      auto& userData = ref_node.InitUserData<NodeUserData_TypeAndProperty>(inout_pAdditionalData);
      PL_SUCCEED_OR_RETURN(ReadType(inout_stream, userData.m_pType));
      PL_SUCCEED_OR_RETURN(ReadProperty(inout_stream, userData.m_pType, userData.m_pType->GetProperties(), userData.m_pProperty));

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      NodeUserData_Type::ToString(nodeDesc, out_sResult);

      if (nodeDesc.m_Value.IsA<plVariantArray>())
      {
        const plVariantArray& propertiesVar = nodeDesc.m_Value.Get<plVariantArray>();
        if (propertiesVar.IsEmpty() == false)
        {
          out_sResult.Append(".", propertiesVar[0].Get<plHashedString>());
        }
      }
    }
  };

  static_assert(sizeof(NodeUserData_TypeAndProperty) == 16);
  static_assert(GetUserDataAlignment<NodeUserData_TypeAndProperty>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct NodeUserData_TypeAndProperties : public NodeUserData_Type
  {
    plUInt32 m_uiNumProperties = 0;

#if PL_ENABLED(PL_PLATFORM_32BIT)
    plUInt32 m_uiPadding0;
#endif

    // This struct is allocated with enough space behind it to hold an array with m_uiNumProperties size.
    const plAbstractProperty* m_Properties[1];

#if PL_ENABLED(PL_PLATFORM_32BIT)
    plUInt32 m_uiPadding1;
#endif

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      PL_SUCCEED_OR_RETURN(NodeUserData_Type::Serialize(nodeDesc, inout_stream, out_uiSize, out_uiAlignment));

      const plVariantArray& propertiesVar = nodeDesc.m_Value.Get<plVariantArray>();

      plUInt32 uiCount = propertiesVar.GetCount();
      inout_stream << uiCount;

      for (auto& var : propertiesVar)
      {
        plHashedString sPropName = var.Get<plHashedString>();
        inout_stream << sPropName;
      }

      static_assert(sizeof(void*) <= sizeof(plUInt64));
      out_uiSize = GetDynamicSize<NodeUserData_TypeAndProperties, plUInt64>(uiCount);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_TypeAndProperties>();
      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      const plRTTI* pType = nullptr;
      PL_SUCCEED_OR_RETURN(ReadType(inout_stream, pType));

      plUInt32 uiCount = 0;
      inout_stream >> uiCount;

      const plUInt32 uiByteSize = GetDynamicSize<NodeUserData_TypeAndProperties, plUInt64>(uiCount);
      auto& userData = ref_node.InitUserData<NodeUserData_TypeAndProperties>(inout_pAdditionalData, uiByteSize);
      userData.m_pType = pType;
      userData.m_uiNumProperties = uiCount;

      const auto properties = userData.m_pType->GetAllProperties();

      for (plUInt32 i = 0; i < uiCount; ++i)
      {
        const plAbstractProperty* pProperty = nullptr;
        PL_SUCCEED_OR_RETURN(NodeUserData_TypeAndProperty::ReadProperty(inout_stream, userData.m_pType, properties, pProperty));
        userData.m_Properties[i] = pProperty;
      }

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      NodeUserData_TypeAndProperty::ToString(nodeDesc, out_sResult);
    }
  };

  static_assert(sizeof(NodeUserData_TypeAndProperties) == 24);
  static_assert(GetUserDataAlignment<NodeUserData_TypeAndProperties>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct NodeUserData_TypeAndFunction : public NodeUserData_TypeAndProperty
  {
    plUInt32 m_uiInputArgsMask = 0;
    plUInt32 m_uiOutputArgsMask = 0;

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      PL_SUCCEED_OR_RETURN(NodeUserData_Type::Serialize(nodeDesc, inout_stream, out_uiSize, out_uiAlignment));

      const plVariantArray& propertiesVar = nodeDesc.m_Value.Get<plVariantArray>();
      PL_ASSERT_DEBUG(propertiesVar.GetCount() == 1, "Invalid number of properties");

      plHashedString sFunctionName = propertiesVar[0].Get<plHashedString>();
      inout_stream << sFunctionName;

      const plRTTI* pType = plRTTI::FindTypeByName(nodeDesc.m_sTargetTypeName);
      if (pType == nullptr)
        return PL_FAILURE;

      const plAbstractFunctionProperty* pFunction = nullptr;
      for (auto pFunc : pType->GetFunctions())
      {
        if (pFunc->GetPropertyName() == sFunctionName)
        {
          pFunction = pFunc;
          break;
        }
      }

      if (pFunction == nullptr)
        return PL_FAILURE;

      auto pScriptableFunctionAttribute = pFunction->GetAttributeByType<plScriptableFunctionAttribute>();
      if (pScriptableFunctionAttribute == nullptr)
        return PL_FAILURE;

      plUInt32 uiInputArgsMask = 0;
      plUInt32 uiOutputArgsMask = 0;
      for (plUInt32 i = 0; i < pScriptableFunctionAttribute->GetArgumentCount(); ++i)
      {
        auto argType = pScriptableFunctionAttribute->GetArgumentType(i);
        if (argType == plScriptableFunctionAttribute::In || argType == plScriptableFunctionAttribute::Inout)
        {
          uiInputArgsMask |= PL_BIT(i);
        }

        if (argType == plScriptableFunctionAttribute::Out || argType == plScriptableFunctionAttribute::Inout)
        {
          uiOutputArgsMask |= PL_BIT(i);
        }
      }

      inout_stream << uiInputArgsMask;
      inout_stream << uiOutputArgsMask;

      out_uiSize = sizeof(NodeUserData_TypeAndFunction);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_TypeAndFunction>();
      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      auto& userData = ref_node.InitUserData<NodeUserData_TypeAndFunction>(inout_pAdditionalData);
      PL_SUCCEED_OR_RETURN(ReadType(inout_stream, userData.m_pType));
      PL_SUCCEED_OR_RETURN(ReadProperty(inout_stream, userData.m_pType, userData.m_pType->GetFunctions(), userData.m_pProperty));

      inout_stream >> userData.m_uiInputArgsMask;
      inout_stream >> userData.m_uiOutputArgsMask;

      if (static_cast<const plAbstractFunctionProperty*>(userData.m_pProperty)->GetArgumentCount() != plMath::CountBits(userData.m_uiInputArgsMask | userData.m_uiOutputArgsMask))
      {
        plLog::Error("Visual script {} '{}': Argument count mismatch. Script needs re-transform.", plVisualScriptNodeDescription::Type::GetName(ref_node.m_Type), userData.m_pProperty->GetPropertyName());
        return PL_FAILURE;
      }

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      NodeUserData_TypeAndProperty::ToString(nodeDesc, out_sResult);
    }
  };

  static_assert(sizeof(NodeUserData_TypeAndFunction) == 24);
  static_assert(GetUserDataAlignment<NodeUserData_TypeAndFunction>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct NodeUserData_Switch
  {
    plUInt32 m_uiNumCases = 0;

    // This struct is allocated with enough space behind it to hold an array with m_uiNumCases size.
    plInt64 m_Cases[1];

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      const plVariantArray& casesVar = nodeDesc.m_Value.Get<plVariantArray>();

      plUInt32 uiCount = casesVar.GetCount();
      inout_stream << uiCount;

      for (auto& var : casesVar)
      {
        plInt64 iCaseValue = var.ConvertTo<plInt64>();
        inout_stream << iCaseValue;
      }

      out_uiSize = GetDynamicSize<NodeUserData_Switch, plInt64>(uiCount);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_Switch>();
      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      plUInt32 uiCount = 0;
      inout_stream >> uiCount;

      const plUInt32 uiByteSize = GetDynamicSize<NodeUserData_Switch, plInt64>(uiCount);
      auto& userData = ref_node.InitUserData<NodeUserData_Switch>(inout_pAdditionalData, uiByteSize);
      userData.m_uiNumCases = uiCount;

      for (plUInt32 i = 0; i < uiCount; ++i)
      {
        inout_stream >> userData.m_Cases[i];
      }

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      // Nothing to add here
    }
  };

  static_assert(sizeof(NodeUserData_Switch) == 16);
  static_assert(GetUserDataAlignment<NodeUserData_Switch>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct NodeUserData_Comparison
  {
    plEnum<plComparisonOperator> m_ComparisonOperator;

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      plEnum<plComparisonOperator> compOp = static_cast<plComparisonOperator::Enum>(nodeDesc.m_Value.Get<plInt64>());
      inout_stream << compOp;

      out_uiSize = sizeof(NodeUserData_Comparison);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_Comparison>();
      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      auto& userData = ref_node.InitUserData<NodeUserData_Comparison>(inout_pAdditionalData);
      inout_stream >> userData.m_ComparisonOperator;

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      plStringBuilder sCompOp;
      plReflectionUtils::EnumerationToString(plGetStaticRTTI<plComparisonOperator>(), nodeDesc.m_Value.Get<plInt64>(), sCompOp, plReflectionUtils::EnumConversionMode::ValueNameOnly);

      out_sResult.Append(" ", sCompOp);
    }
  };

  static_assert(sizeof(NodeUserData_Comparison) == 1);
  static_assert(GetUserDataAlignment<NodeUserData_Comparison>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct NodeUserData_Expression
  {
    plExpressionByteCode m_ByteCode;

#if PL_ENABLED(PL_PLATFORM_32BIT)
    plUInt32 m_uiPadding[4];
#endif

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      const plExpressionByteCode& byteCode = nodeDesc.m_Value.Get<plExpressionByteCode>();

      plUInt32 uiDataSize = static_cast<plUInt32>(byteCode.GetDataBlob().GetCount());
      inout_stream << uiDataSize;

      PL_SUCCEED_OR_RETURN(byteCode.Save(inout_stream));

      out_uiSize = sizeof(NodeUserData_Expression) + uiDataSize;
      out_uiAlignment = GetUserDataAlignment<NodeUserData_Expression>();
      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      auto& userData = ref_node.InitUserData<NodeUserData_Expression>(inout_pAdditionalData);

      plUInt32 uiDataSize = 0;
      inout_stream >> uiDataSize;

      auto externalMemory = plMakeArrayPtr(inout_pAdditionalData, uiDataSize);
      inout_pAdditionalData += uiDataSize;

      PL_SUCCEED_OR_RETURN(userData.m_ByteCode.Load(inout_stream, externalMemory));

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      // Nothing to add here
    }
  };

  static_assert(sizeof(NodeUserData_Expression) == 64);
  static_assert(GetUserDataAlignment<NodeUserData_Expression>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct NodeUserData_StartCoroutine
  {
    plUInt64 m_uiTypeNameHash = 0;
    plEnum<plScriptCoroutineCreationMode> m_CreationMode;

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      PL_SUCCEED_OR_RETURN(NodeUserData_Type::Serialize(nodeDesc, inout_stream, out_uiSize, out_uiAlignment));

      plEnum<plScriptCoroutineCreationMode> creationMode = static_cast<plScriptCoroutineCreationMode::Enum>(nodeDesc.m_Value.Get<plInt64>());
      inout_stream << creationMode;

      out_uiSize = sizeof(NodeUserData_StartCoroutine);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_StartCoroutine>();
      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      auto& userData = ref_node.InitUserData<NodeUserData_StartCoroutine>(inout_pAdditionalData);
      // Script-defined coroutine types are registered only after all function graphs have been read.
      plStringBuilder sTypeName;
      inout_stream >> sTypeName;
      userData.m_uiTypeNameHash = plHashingUtils::StringHash(sTypeName);

      inout_stream >> userData.m_CreationMode;

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      NodeUserData_Type::ToString(nodeDesc, out_sResult);

      plStringBuilder sCreationMode;
      plReflectionUtils::EnumerationToString(plGetStaticRTTI<plScriptCoroutineCreationMode>(), nodeDesc.m_Value.Get<plInt64>(), sCreationMode, plReflectionUtils::EnumConversionMode::ValueNameOnly);

      out_sResult.Append(" ", sCreationMode);
    }
  };

  static_assert(sizeof(NodeUserData_StartCoroutine) == 16);
  static_assert(GetUserDataAlignment<NodeUserData_StartCoroutine>() == 8);

  //////////////////////////////////////////////////////////////////////////

  /// User data of Builtin_Call / Builtin_CallLibrary. The function and library names are serialized; the pointers are
  /// patched by the owning resource after all graphs of the module are loaded (see plVisualScriptGraphDescription::PatchCallSites).
  struct NodeUserData_Call
  {
    const plVisualScriptGraphDescription* m_pFunctionDesc = nullptr;
    plVisualScriptDataStorage* m_pConstantDataStorage = nullptr; // nullptr = same module as the caller
    const char* m_szFunctionName = nullptr;                      // points into the node's additional data
    const char* m_szLibraryId = nullptr;                         // empty for Builtin_Call

#if PL_ENABLED(PL_PLATFORM_32BIT)
    plUInt32 m_uiPadding[4];
#endif

    static void GetNames(const plVisualScriptNodeDescription& nodeDesc, plStringView& out_sLibrary, plStringView& out_sFunction)
    {
      out_sLibrary = {};
      out_sFunction = {};

      if (nodeDesc.m_Value.IsA<plVariantArray>())
      {
        const plVariantArray& names = nodeDesc.m_Value.Get<plVariantArray>();
        if (names.GetCount() > 0 && names[0].IsA<plString>())
          out_sLibrary = names[0].Get<plString>();
        if (names.GetCount() > 1 && names[1].IsA<plString>())
          out_sFunction = names[1].Get<plString>();
      }
    }

    static plResult Serialize(const plVisualScriptNodeDescription& nodeDesc, plStreamWriter& inout_stream, plUInt32& out_uiSize, plUInt32& out_uiAlignment)
    {
      plStringView sLibrary, sFunction;
      GetNames(nodeDesc, sLibrary, sFunction);

      inout_stream << sLibrary;
      inout_stream << sFunction;

      // The node stores user data in 32-bit units, so keep the size a multiple of four
      out_uiSize = plMemoryUtils::AlignSize<plUInt32>(sizeof(NodeUserData_Call) + sLibrary.GetElementCount() + 1 + sFunction.GetElementCount() + 1, 4);
      out_uiAlignment = GetUserDataAlignment<NodeUserData_Call>();
      return PL_SUCCESS;
    }

    static plResult Deserialize(plVisualScriptGraphDescription::Node& ref_node, plStreamReader& inout_stream, plUInt8*& inout_pAdditionalData)
    {
      plStringBuilder sLibrary, sFunction;
      inout_stream >> sLibrary;
      inout_stream >> sFunction;

      const plUInt32 uiLibrarySize = sLibrary.GetElementCount() + 1;
      const plUInt32 uiFunctionSize = sFunction.GetElementCount() + 1;

      const plUInt32 uiByteSize = plMemoryUtils::AlignSize<plUInt32>(sizeof(NodeUserData_Call) + uiLibrarySize + uiFunctionSize, 4);
      auto& userData = ref_node.InitUserData<NodeUserData_Call>(inout_pAdditionalData, uiByteSize);
      userData = NodeUserData_Call();

      // InitUserData reserved the string bytes right behind the struct (always in the additional data because the size exceeds the embedded storage)
      char* pStrings = reinterpret_cast<char*>(&userData) + sizeof(NodeUserData_Call);
      plMemoryUtils::Copy(pStrings, sLibrary.GetData(), uiLibrarySize);
      plMemoryUtils::Copy(pStrings + uiLibrarySize, sFunction.GetData(), uiFunctionSize);

      userData.m_szLibraryId = pStrings;
      userData.m_szFunctionName = pStrings + uiLibrarySize;

      return PL_SUCCESS;
    }

    static void ToString(const plVisualScriptNodeDescription& nodeDesc, plStringBuilder& out_sResult)
    {
      plStringView sLibrary, sFunction;
      GetNames(nodeDesc, sLibrary, sFunction);

      if (sLibrary.IsEmpty() == false)
      {
        out_sResult.Append(sLibrary, "::");
      }
      out_sResult.Append(sFunction);
    }
  };

  static_assert(sizeof(NodeUserData_Call) == 32);
  static_assert(GetUserDataAlignment<NodeUserData_Call>() == 8);

  //////////////////////////////////////////////////////////////////////////

  struct UserDataContext
  {
    SerializeFunction m_SerializeFunc = nullptr;
    DeserializeFunction m_DeserializeFunc = nullptr;
    ToStringFunction m_ToStringFunc = nullptr;
  };

  inline UserDataContext s_TypeToUserDataContexts[] = {
    {},                                           // Invalid,
    {},                                           // EntryCall,
    {},                                           // EntryCall_Coroutine,
    {&NodeUserData_TypeAndProperties::Serialize,
      &NodeUserData_TypeAndProperties::Deserialize,
      &NodeUserData_TypeAndProperties::ToString}, // MessageHandler,
    {&NodeUserData_TypeAndProperties::Serialize,
      &NodeUserData_TypeAndProperties::Deserialize,
      &NodeUserData_TypeAndProperties::ToString}, // MessageHandler_Coroutine,
    {},                                           // FunctionEntry,
    {},                                           // FunctionEntry_Coroutine,
    {&NodeUserData_TypeAndFunction::Serialize,
      &NodeUserData_TypeAndFunction::Deserialize,
      &NodeUserData_TypeAndFunction::ToString},   // ReflectedFunction,
    {&NodeUserData_TypeAndProperty::Serialize,
      &NodeUserData_TypeAndProperty::Deserialize,
      &NodeUserData_TypeAndProperty::ToString},   // GetReflectedProperty,
    {&NodeUserData_TypeAndProperty::Serialize,
      &NodeUserData_TypeAndProperty::Deserialize,
      &NodeUserData_TypeAndProperty::ToString},   // SetReflectedProperty,
    {&NodeUserData_TypeAndFunction::Serialize,
      &NodeUserData_TypeAndFunction::Deserialize,
      &NodeUserData_TypeAndFunction::ToString},   // InplaceCoroutine,
    {},                                           // GetScriptOwner,
    {&NodeUserData_TypeAndProperties::Serialize,
      &NodeUserData_TypeAndProperties::Deserialize,
      &NodeUserData_TypeAndProperties::ToString}, // SendMessage,

    {},                                           // FirstBuiltin,

    {},                                           // Builtin_Constant,
    {},                                           // Builtin_GetVariable,
    {},                                           // Builtin_SetVariable,
    {},                                           // Builtin_IncVariable,
    {},                                           // Builtin_DecVariable,
    {},                                           // Builtin_TempVariable,

    {},                                           // Builtin_Branch,
    {&NodeUserData_Switch::Serialize,
      &NodeUserData_Switch::Deserialize,
      &NodeUserData_Switch::ToString},            // Builtin_Switch,
    {},                                           // Builtin_WhileLoop,
    {},                                           // Builtin_ForLoop,
    {},                                           // Builtin_ForEachLoop,
    {},                                           // Builtin_ReverseForEachLoop,
    {},                                           // Builtin_Break,
    {},                                           // Builtin_Jump,

    {},                                           // Builtin_And,
    {},                                           // Builtin_Or,
    {},                                           // Builtin_Not,
    {&NodeUserData_Comparison::Serialize,
      &NodeUserData_Comparison::Deserialize,
      &NodeUserData_Comparison::ToString},        // Builtin_Compare,
    {},                                           // Builtin_CompareExec,
    {},                                           // Builtin_IsValid,
    {},                                           // Builtin_Select,

    {},                                           // Builtin_Add,
    {},                                           // Builtin_Subtract,
    {},                                           // Builtin_Multiply,
    {},                                           // Builtin_Divide,
    {&NodeUserData_Expression::Serialize,
      &NodeUserData_Expression::Deserialize,
      &NodeUserData_Expression::ToString},        // Builtin_Expression,

    {},                                           // Builtin_ToBool,
    {},                                           // Builtin_ToByte,
    {},                                           // Builtin_ToInt,
    {},                                           // Builtin_ToInt64,
    {},                                           // Builtin_ToFloat,
    {},                                           // Builtin_ToDouble,
    {},                                           // Builtin_ToString,
    {},                                           // Builtin_String_Format,
    {},                                           // Builtin_ToHashedString,
    {},                                           // Builtin_ToVariant,
    {},                                           // Builtin_Variant_ConvertTo,

    {},                                           // Builtin_MakeArray
    {},                                           // Builtin_Array_GetElement,
    {},                                           // Builtin_Array_SetElement,
    {},                                           // Builtin_Array_GetCount,
    {},                                           // Builtin_Array_IsEmpty,
    {},                                           // Builtin_Array_Clear,
    {},                                           // Builtin_Array_Contains,
    {},                                           // Builtin_Array_IndexOf,
    {},                                           // Builtin_Array_Insert,
    {},                                           // Builtin_Array_PushBack,
    {},                                           // Builtin_Array_PushBackRange,
    {},                                           // Builtin_Array_Remove,
    {},                                           // Builtin_Array_RemoveAt,

    {&NodeUserData_Type::Serialize,
      &NodeUserData_Type::Deserialize,
      &NodeUserData_Type::ToString}, // Builtin_TryGetComponentOfBaseType

    {&NodeUserData_StartCoroutine::Serialize,
      &NodeUserData_StartCoroutine::Deserialize,
      &NodeUserData_StartCoroutine::ToString}, // Builtin_StartCoroutine,
    {},                                        // Builtin_StopCoroutine,
    {},                                        // Builtin_StopAllCoroutines,
    {},                                        // Builtin_WaitForAll,
    {},                                        // Builtin_WaitForAny,
    {},                                        // Builtin_Yield,

    {&NodeUserData_Call::Serialize,
      &NodeUserData_Call::Deserialize,
      &NodeUserData_Call::ToString},           // Builtin_Call,
    {&NodeUserData_Call::Serialize,
      &NodeUserData_Call::Deserialize,
      &NodeUserData_Call::ToString},           // Builtin_CallLibrary,
    {},                                        // Builtin_Return,

    {},                                        // Builtin_Sequence,
    {},                                        // Builtin_ReturnImplicit,

    {},                                        // Builtin_Reroute,
    {},                                        // Builtin_PortalIn,
    {},                                        // Builtin_PortalOut,
    {},                                        // Builtin_SubGraph,
    {},                                        // Builtin_SubGraphInputs,
    {},                                        // Builtin_SubGraphOutputs,

    {},                                        // LastBuiltin,
  };

  static_assert(PL_ARRAY_SIZE(s_TypeToUserDataContexts) == plVisualScriptNodeDescription::Type::Count);
} // namespace

const UserDataContext& GetUserDataContext(plVisualScriptNodeDescription::Type::Enum nodeType)
{
  PL_ASSERT_DEBUG(nodeType >= 0 && static_cast<plUInt32>(nodeType) < PL_ARRAY_SIZE(s_TypeToUserDataContexts), "Out of bounds access");
  return s_TypeToUserDataContexts[nodeType];
}
