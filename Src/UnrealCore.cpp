#include "UnrealCore.hpp"

namespace UnrealCore
{
    std::string FName::ToString()
    {
        static auto StringLib = UObject::FindObject(L"/Script/Engine.Default__KismetStringLibrary");
        static auto Func = UObject::FindFunction(L"/Script/Engine.KismetStringLibrary.Conv_NameToString");
        struct {
            FName InName;
            FString ReturnValue;
        } args{ *this };
        StringLib->ProcessEvent(Func, &args);
        auto ret = args.ReturnValue.ToString();
        args.ReturnValue.Free();
        return ret;
    }

    std::wstring FName::ToWString()
    {
        static auto StringLib = UObject::FindObject(L"/Script/Engine.Default__KismetStringLibrary");
        static auto Func = UObject::FindFunction(L"/Script/Engine.KismetStringLibrary.Conv_NameToString");
        struct {
            FName InName;
            FString ReturnValue;
        } args{ *this };
        StringLib->ProcessEvent(Func, &args);
        auto ret = args.ReturnValue.ToWString();
        args.ReturnValue.Free();
        return ret;
    }

    std::string UObject::GetPathName()
    {
        if (!this)
            return "None";

        static auto StringLib = UObject::FindObject(L"/Script/Engine.Default__KismetSystemLibrary");
        static auto Func = UObject::FindFunction(L"/Script/Engine.KismetSystemLibrary.GetPathName");
        struct {
            UObject* Object;
            FString ReturnValue;
        } args{ this };
        StringLib->ProcessEvent(Func, &args);
        auto ret = args.ReturnValue.ToString();
        args.ReturnValue.Free();
        return ret;
    }

    std::string UObject::GetFullName()
    {
        if (!this)
            return "None";

        return std::format("{} {}", ClassPrivate->GetName(), GetPathName());
    }

    std::string UObject::GetCPPName()
    {
        if (!this)
            return "None";

        // TODO I probably can move this to UClass
        char Base = 'F';
        static auto ActorClass = UObject::FindClass(L"/Script/Engine.Actor");
        static auto ClassClass = UObject::FindClass(L"/Script/CoreUObject.Class");
        if (IsA(ClassClass))
        {
            auto Class = (UClass*)this;
            if (Class->IsChildOf(ActorClass)) Base = 'A';
            else Base = 'U';
        }
        return Base + GetName();
    }

    bool UObject::IsA(class UClass* Other)
    {
        if (auto Class = ClassPrivate)
            return Class->IsChildOf(Other);

        return false;
    }

    int32 UObject::GetChildOffset(const std::string& Name)
    {
        return ClassPrivate->GetChildOffset(Name);
    }

    UObject* UObject::FindFirstObjectOfClass(class UClass* ObjectClass)
    {
        for (int i = 0; i < Objects->Num(); i++)
        {
            auto Object = Objects->GetObject(i);
            if (!Object || Object->IsDefaultObject())
                continue;

            if (Object->IsA(ObjectClass))
                return Object;
        }

        return nullptr;
    }

    UFunction* UObject::GetFunction(const std::string& Name)
    {
        return ClassPrivate->GetChildFunction(Name);
    }

    UFunction* UStruct::GetChildFunction(const std::string& Name)
    {
        for (auto Func : GetFuncs())
        {
            if (Func->GetName() == Name)
                return Func;
        }

        return nullptr;
    }

    std::string UnrealProperty::GetCPPType()
    {
        auto ret = std::format("void /*{}*/", GetClassName());

        if (HasCastFlag(CASTCLASS_FFloatProperty)) ret = "float";
        else if (HasCastFlag(CASTCLASS_FDoubleProperty)) ret = "double";
        else if (HasCastFlag(CASTCLASS_FInt8Property)) ret = "int8";
        else if (HasCastFlag(CASTCLASS_FInt16Property)) ret = "int16";
        else if (HasCastFlag(CASTCLASS_FIntProperty)) ret = "int32";
        else if (HasCastFlag(CASTCLASS_FInt64Property)) ret = "int64";
        else if (HasCastFlag(CASTCLASS_FUInt16Property)) ret = "uint16";
        else if (HasCastFlag(CASTCLASS_FUInt32Property)) ret = "uint32";
        else if (HasCastFlag(CASTCLASS_FUInt64Property)) ret = "uint64";
        else if (HasCastFlag(CASTCLASS_FNameProperty)) ret = "FName";
        else if (HasCastFlag(CASTCLASS_FTextProperty)) ret = "FText";
        else if (HasCastFlag(CASTCLASS_FStrProperty)) ret = "FString";
        else if (HasCastFlag(CASTCLASS_FEnumProperty))
        {
            ret = GetChild<UEnum*>(UnrealOptions::PropSize + 8)->GetName();
        }
        else if (HasCastFlag(CASTCLASS_FStructProperty))
        {
            ret = GetChild<UStruct*>(UnrealOptions::PropSize)->GetCPPName();
        }
        else if (HasCastFlag(CASTCLASS_FBoolProperty))
        {
            ret = "bool";
            // auto FieldMask = GetChild<uint8>(UnrealOptions::PropSize + 3);
            // bool IsNativeBool = FieldMask == 0xFF;
            // if (IsNativeBool)
            // {
            //     ret = "bool";
            // }
            // else
            // {
            //     ret = "bool /* bit */";
            // }
        }
        else if (HasCastFlag(CASTCLASS_FArrayProperty))
        {
            ret = std::format("TArray<{}>", GetChild<UnrealProperty*>(UnrealOptions::PropSize + (UnrealOptions::ArrayThing ? 8 : 0))->GetCPPType());
        }
        else if (HasCastFlag(CASTCLASS_FSetProperty))
        {
            ret = std::format("TSet<{}>", GetChild<UnrealProperty*>(UnrealOptions::PropSize)->GetCPPType());
        }
        else if (HasCastFlag(CASTCLASS_FMapProperty))
        {
            auto Key = GetChild<UnrealProperty*>(UnrealOptions::PropSize);
            auto Val = GetChild<UnrealProperty*>(UnrealOptions::PropSize + 8);
            ret = std::format("TMap<{}, {}>", Key->GetCPPType(), Val->GetCPPType());
        }
        else if (HasCastFlag(CASTCLASS_FClassProperty))
        {
            auto Meta = GetChild<UClass*>(UnrealOptions::PropSize + 8);
            if (Meta)
            {
                ret = std::format("TSubclassOf<{}>", Meta->GetCPPName());
            }
            else
            {
                ret = "UClass*";
            }
        }
        else if (HasCastFlag(CASTCLASS_FObjectProperty))
        {
            ret = std::format("{}*", GetChild<UClass*>(UnrealOptions::PropSize)->GetCPPName());
        }
        else if (HasCastFlag(CASTCLASS_FSoftObjectProperty))
        {
            ret = std::format("TSoftObjectPtr<{}>", GetChild<UClass*>(UnrealOptions::PropSize)->GetCPPName());
        }
        else if (HasCastFlag(CASTCLASS_FByteProperty))
        {
            if (auto Enum = GetChild<UEnum*>(UnrealOptions::PropSize))
            {
                ret = Enum->GetName();
            }
            else
            {
                ret = "uint8";
            }
        }
        else if (HasCastFlag(CASTCLASS_FMulticastDelegateProperty))
        {
            auto Func = GetChild<UFunction*>(UnrealOptions::PropSize);
            auto RetProp = Func->GetReturnProp();
            auto RetType = RetProp ? RetProp->GetCPPType() : "void";
            ret = std::format("TMulticastDelegate<{}({})>", RetType, Func->GetParmsString());
        }
        else if (HasCastFlag(CASTCLASS_FDelegateProperty))
        {
            auto Func = GetChild<UFunction*>(UnrealOptions::PropSize);
            auto RetProp = Func->GetReturnProp();
            auto RetType = RetProp ? RetProp->GetCPPType() : "void";
            ret = std::format("TDelegate<{}({})>", RetType, Func->GetParmsString());
        }
        else if (HasCastFlag(CASTCLASS_FInterfaceProperty))
        {
            ret = std::format("TScriptInterface<I{}>", GetChild<UClass*>(UnrealOptions::PropSize)->GetNameSafe());
        }

        return ret;
    }

    std::string UnrealProperty::GetClassName()
    {
        if (!this)
            return "None";

        if (UnrealOptions::FFields)
        {
            auto Class = reinterpret_cast<FField*>(this)->Class;
            if (!Class)
                return "None";
            return Class->GetName();
        }

        return reinterpret_cast<UObject*>(this)->ClassPrivate->GetName();
    }

    EClassCastFlags UnrealProperty::GetCastFlags()
    {
        if (!this)
            return CASTCLASS_None;

        if (UnrealOptions::FFields)
            return reinterpret_cast<FField*>(this)->Class->CastFlags;

        return reinterpret_cast<UObject*>(this)->ClassPrivate->CastFlags;
    }
}