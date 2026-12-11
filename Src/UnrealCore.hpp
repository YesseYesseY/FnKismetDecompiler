#include "UnrealContainers.hpp"
using namespace UC;

#include "UnrealCoreEnums.hpp"
#include "Memcury.hpp"

#define UnrealMessageBox(...) MessageBoxA(NULL, std::format(__VA_ARGS__).c_str(), "UnrealCore", MB_OK)
#define CheckAddr(FailMsg) if (!Addr) { UnrealMessageBox(FailMsg); return; }

#define OFFSET_PROP(Type, Name) \
private: \
    static inline int32 _offset_##Name = -1; \
public: \
    Type& _get_##Name() const { return *(Type*)(int64(this) + _offset_##Name); } \
    void _put_##Name(Type val) { *(Type*)(int64(this) + _offset_##Name) = val; } \
    __declspec(property(get = _get_##Name, put = _put_##Name)) Type Name;

namespace UnrealCore
{
    namespace UnrealOptions
    {
        extern inline bool ChunkedObjectArray = false;
        extern inline bool FFields = false;
        extern inline bool Doubles = false;
        extern inline bool ShortName = false;
        extern inline bool ArrayThing = false;
        extern inline int32 PropSize = -1;
    }

    extern inline float EngineVersion = -1.0f;
    extern inline float GameVersion = -1.0f;

    class FName
    {
    public:
        int32 ComparisonIndex;
        int32 Number;

    public:
        std::string ToString();
        std::wstring ToWString();
    };

    // Shouldn't change? atleast on the ue versions that matter
    struct FUObjectItem
    {
        class UObject* Object;
        int32 Flags;
        int32 ClusterRootIndex;
        int32 SerialNumber;
    };

    class UObjectArray
    {
        enum
        {
            NumElementsPerChunk = 64 * 1024,
        };

        OFFSET_PROP(FUObjectItem*, Objects);
        OFFSET_PROP(int32, MaxElements);
        OFFSET_PROP(int32, NumElements);
        OFFSET_PROP(int32, MaxChunks);
        OFFSET_PROP(int32, NumChunks);

        static void Init()
        {
            _offset_Objects = 0;

            if (UnrealOptions::ChunkedObjectArray)
            {
                _offset_MaxElements = 16;
                _offset_NumElements = 20;
                _offset_MaxChunks = 24;
                _offset_NumChunks = 28;
            }
            else
            {
                _offset_MaxElements = 8;
                _offset_NumElements = 12;
            }
        }

    private:
        FUObjectItem* Fixed_GetObjectItem(int32 Index)
        {
            if (Index >= 0 && Index < NumElements)
                return &Objects[Index];

            return nullptr;
        }

    private:
        FUObjectItem* Chunked_GetObjectItem(int32 Index)
        {
            const int32 ChunkIndex = Index / NumElementsPerChunk;
            const int32 WithinChunkIndex = Index % NumElementsPerChunk;
            if (Index < 0 || Index >= NumElements)
                return nullptr;

            if (ChunkIndex >= NumChunks)
                return nullptr;

            if (Index >= MaxElements)
                return nullptr;

            FUObjectItem* Chunk = reinterpret_cast<FUObjectItem**>(Objects)[ChunkIndex];
            if (!Chunk)
                return nullptr;

            return &Chunk[WithinChunkIndex];
        }

    public:
        int32 Num()
        {
            return NumElements;
        }

        FUObjectItem* GetObjectItem(int32 Index)
        {
            if (UnrealOptions::ChunkedObjectArray)
                return Chunked_GetObjectItem(Index);

            return Fixed_GetObjectItem(Index);
        }

        class UObject* GetObject(int32 Index)
        {
            if (auto ObjItem = GetObjectItem(Index))
                return ObjItem->Object;

            return nullptr;
        }
    };

    class UObject
    {
    private:
        static inline UObject* (*StaticFindObject)(class UClass*, UObject*, const wchar_t*, bool) = nullptr;
        static inline void (*ProcessEventNative)(UObject*, class UFunction*, void*) = nullptr;

    public:
        static inline UObjectArray* Objects = nullptr;

    public:
        void** VTable;
        OFFSET_PROP(EObjectFlags, ObjectFlags);
        OFFSET_PROP(UClass*, ClassPrivate);
        OFFSET_PROP(FName, NamePrivate);
        OFFSET_PROP(UObject*, Outer);

    public:
        static void Init()
        {
            // StaticFindObject
            {
                // TODO There's easier ways to get this than just spamming patterns

                // 18.40
                auto Addr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 45 33 ED 45 8A F9").Get();

                if (!Addr) // 19.40
                    Addr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 4C 89 64 24 ? 55 41 55 41 57 48 8B EC 48 83 EC 50 4C 8B E9").Get();

                if (!Addr) // 20.40
                    Addr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 4C 89 64 24 ? 55 41 55 41 57 48 8B EC 48 83 EC 60").Get();

                if (!Addr) // 26.30 // Needs to be before 24.40
                    Addr = Memcury::Scanner::FindPattern("48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 60 4C 8B E9 48 8D 4D").Get();

                if (!Addr) // 24.40
                    Addr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8B EC 48 83 EC 60 33 DB 4C 8B F9").Get();

                if (!Addr) // 4.1 to 14.60
                    Addr = Memcury::Scanner::FindStringRef(L"Illegal call to StaticFindObject() while serializing object data!").ScanFor({ 0x48, 0x89, 0x5C }, false).Get();

                CheckAddr("Failed to find StaticFindObject");

                StaticFindObject = decltype(StaticFindObject)(Addr);
            }

            // ProcessEvent
            {
                auto Addr = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC F0 00 00 00").Get();

                if (!Addr) // 18.40
                    Addr = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 56 41 57 48 81 EC 40 01 00 00").Get();

                if (!Addr) // 19.40
                    Addr = Memcury::Scanner::FindPattern("40 55 53 56 57 41 54 41 56 41 57 48 81 EC F0 00 00 00").Get();

                if (!Addr) // 20.40
                    Addr = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 30 01 00 00").Get();

                if (!Addr) // 24.40
                    Addr = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 10 01 00 00 48 8D 6C 24 ? 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 45 33 F6").Get();

                if (!Addr) // 26.30
                    Addr = Memcury::Scanner::FindPattern("40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 20 01 00 00 48 8D 6C 24 ? 48 89 9D ? ? ? ? 48 8B 05").Get();

                CheckAddr("Failed to find ProcessEvent");

                ProcessEventNative = decltype(ProcessEventNative)(Addr);
            }

            // Objects
            {
                // 4.1
                auto Addr = Memcury::Scanner::FindPattern("48 8B 05 ? ? ? ? 48 8D 0C 49 48 8D 14 C8 EB ? 48 8B D3 8B 42 ? C1 E8 1D A8 01 74").RelativeOffset(3).Get();

                if (!Addr) // 7.30 to 26.30  -  Can be used for 4.1 aswell if scanning for 48 8B 0D
                    Addr = Memcury::Scanner::FindStringRef(L"Material=").ScanFor({ 0x48, 0x8B, 0x05 }).RelativeOffset(3).Get();

                // if (!Addr)
                //     Addr = Memcury::Scanner::FindStringRef(L"SubmitRemoteVoiceData(%s) Size: %d received!").ScanFor({ 0x48, 0x8B, 0x05 }, true, 1).RelativeOffset(3).Get();

                CheckAddr("Failed to find Objects");

                Objects = (UObjectArray*)(Addr);
            }

            // FMemory::Realloc
            {
                // 4.1
                auto Addr = Memcury::Scanner::FindPattern("4C 8B D1 48 8B 0D ? ? ? ? 48 85 C9 75 ? 49 8B CA").GetAs<void*>();

                if (!Addr) // 20.40, 24.40, 26.30
                    Addr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B F1 41 8B D8 48 8B 0D ? ? ? ? 48 8B FA").GetAs<void*>();

                if (!Addr) // Honestly forgot
                    Addr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B F1 41 8B D8 48 8B 0D ? ? ? ? E8").GetAs<void*>();

                if (!Addr) // 7.30
                    Addr = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B F1 41 8B D8 48 8B 0D").GetAs<void*>();

                CheckAddr("Failed to find FMemory::Realloc");

                FMemory::Init(Addr);
            }

            // EngineVersion and GameVersion
            {
                static auto SystemLib = UObject::FindObject(L"/Script/Engine.Default__KismetSystemLibrary");
                static auto Func = UObject::FindFunction(L"/Script/Engine.KismetSystemLibrary.GetEngineVersion");
                FString Ver;
                SystemLib->ProcessEvent(Func, &Ver);
                auto VerStr = Ver.ToString();
                Ver.Free();
                EngineVersion = std::stof(VerStr);
                GameVersion = std::stof(VerStr.substr(VerStr.find_last_of('-') + 1));
                if (VerStr.starts_with("4.26.1"))
                    EngineVersion = 4.261f;
                else if (VerStr.starts_with("5.1.1"))
                    EngineVersion = 5.11f;
                // UnrealMessageBox("{}\n{}", EngineVersion, GameVersion);
            }

            UnrealOptions::ChunkedObjectArray = EngineVersion >= 4.21f;
            UnrealOptions::FFields = EngineVersion >= 4.25f;
            UnrealOptions::Doubles = GameVersion >= 21.0f; // FUN FACT: 20.40 uses doubles for FVector, FRotator, etc. BUT in kismet script gets stored as floats!!! There goes an hour of my life!
            UnrealOptions::ShortName = GameVersion >= 20.0f; // Idk when it happened, probably 20.00
            UnrealOptions::ArrayThing = EngineVersion >= 5.11f;

            _offset_ObjectFlags = 0x8;
            _offset_ClassPrivate = 0x10;
            _offset_NamePrivate = 0x18;
            _offset_Outer = 0x20; // Even tho FName gets shorter eventually, it pads out to always be these offsets
        }

        static UObject* FindObject(const wchar_t* Name)
        {
            return StaticFindObject(nullptr, nullptr, Name, false);
        }

        static class UClass* FindClass(const wchar_t* Name)
        {
            static auto ClassClass = (UClass*)FindObject(L"/Script/CoreUObject.Class");
            return (UClass*)StaticFindObject(ClassClass, nullptr, Name, false); 
        }

        static class UFunction* FindFunction(const wchar_t* Name)
        {
            static auto FunctionClass = FindClass(L"/Script/CoreUObject.Function");
            return (UFunction*)StaticFindObject(FunctionClass, nullptr, Name, true); 
        }

        // This ignores default objects
        static UObject* FindFirstObjectOfClass(class UClass* ObjectClass);

    public:
        int32 GetChildOffset(const std::string& Name);

        template <typename T = UObject*>
        T* GetChildPtr(int32 Offset)
        {
            return (T*)(int64(this) + Offset);
        }

        template <typename T = UObject*>
        T& GetChild(int32 Offset)
        {
            return *GetChildPtr<T>(Offset);
        }

        template <typename T = UObject*>
        T* GetChildPtr(const std::string& Name)
        {
            return GetChildPtr<T>(GetChildOffset(Name));
        }

        template <typename T = UObject*>
        T& GetChild(const std::string& Name)
        {
            return GetChild<T>(GetChildOffset(Name));
        }

        UFunction* GetFunction(const std::string& Name);

    public:
        void ProcessEvent(class UFunction* Function, void* Args = nullptr)
        {
            ProcessEventNative(this, Function, Args);
        }

        void ProcessEvent(const std::string& FunctionName, void* Args = nullptr)
        {
            if (auto Function = GetFunction(FunctionName))
            {
                ProcessEventNative(this, Function, Args);
            }
        }

        std::string GetName()
        {
            if (this)
                return NamePrivate.ToString();

            return "None";
        }

        std::string GetNameSafe()
        {
            auto ret = GetName();

            if (ret[0] >= '0' && ret[0] <= '9')
                ret[0] = '_';

            for (int i = 0; i < ret.size(); i++)
            {
                auto c = ret[i];
                if (c == '_' ||
                    (c >= 'a' && c <= 'z') ||
                    (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9')) continue;

                ret[i] = '_';
            }

            return ret;
        }

        std::wstring GetWName()
        {
            return NamePrivate.ToWString();
        }

        bool HasObjectFlag(EObjectFlags Flag)
        {
            return (ObjectFlags & Flag) != EObjectFlags::RF_NoFlags;
        }

        bool IsDefaultObject()
        {
            return HasObjectFlag(EObjectFlags::RF_ClassDefaultObject);
        }

        std::string GetPathName();
        std::string GetFullName();
        std::string GetCPPName();

        bool IsA(class UClass* Other);
    };

    class UField : public UObject
    {
    public:
        OFFSET_PROP(UField*, Next);

        static void Init()
        {
            _offset_Next = 0x28;
        }
    };

    class FFieldClass
    {
    public:
        OFFSET_PROP(FName, Name);
        OFFSET_PROP(EClassCastFlags, CastFlags);

        static void Init()
        {
            _offset_Name = 0x0;
            _offset_CastFlags = 0x10;
        }

        std::string GetName()
        {
            return Name.ToString();
        }
    };

    class FField
    {
    public:
        OFFSET_PROP(FField*, Next);
        OFFSET_PROP(FFieldClass*, Class);
        OFFSET_PROP(FName, Name);

        static void Init()
        {
            bool ShortVariant = EngineVersion >= 5.1f; // Idk when this happened

            _offset_Class = 0x8;
            _offset_Next = ShortVariant ? 0x18 : 0x20;
            _offset_Name = _offset_Next + 0x8;
        }
    };

    class FProperty : public FField
    {
    public:
        OFFSET_PROP(int32, Size);
        OFFSET_PROP(EPropertyFlags, PropertyFlags);
        OFFSET_PROP(int32, Offset);

        static void Init()
        {
            bool ShortVariant = EngineVersion >= 5.1f; // Idk when this happened

            _offset_PropertyFlags = UnrealOptions::ShortName ? 0x38 : 0x40;
            _offset_Offset = _offset_PropertyFlags + 0xC;

            if (UnrealOptions::FFields)
                UnrealOptions::PropSize = UnrealOptions::ShortName ? 0x70 : 0x78;

            if (ShortVariant)
            {
                _offset_PropertyFlags -= 8;
                _offset_Offset -= 8;
                UnrealOptions::PropSize -= 8;
            }

            _offset_Size = _offset_PropertyFlags - 4;
        }
    };

    class UProperty : public UField
    {
    public:
        OFFSET_PROP(int32, Size);
        OFFSET_PROP(EPropertyFlags, PropertyFlags);
        OFFSET_PROP(int32, Offset);

        static void Init()
        {
            _offset_Size = 0x34;
            _offset_PropertyFlags = 0x38;
            _offset_Offset = 0x44;
        }

        bool HasPropertyFlag(EPropertyFlags Flag)
        {
            return (PropertyFlags & Flag) != CPF_None;
        }
    };

    class UEnum : public UField
    {
    public:
        TArray<TPair<FName, int64>> GetNames()
        {
            return GetChild<TArray<TPair<FName, int64>>>(0x40); // the offset is 0x40 for 4.1 to 28.30.
        }

        std::string GetNameForValue(int64 value)
        {
            for (auto Name : GetNames())
            {
                if (Name.Value() == value)
                {
                    return Name.Key().ToString();
                }
            }

            return std::format("{}({})", GetName(), value);
        }
    };

    class UnrealProperty
    {
    public:
        template <typename T>
        T& GetChild(int32 Offset)
        {
            return *(T*)(int64(this) + Offset);
        }

        std::string GetName()
        {
            if (!this)
                return "None";

            if (UnrealOptions::FFields)
                return reinterpret_cast<FField*>(this)->Name.ToString();

            return reinterpret_cast<UObject*>(this)->GetName();
        }

        std::string GetNameSafe()
        {
            auto ret = GetName();

            if (ret[0] >= '0' && ret[0] <= '9')
                ret[0] = '_';

            for (int i = 0; i < ret.size(); i++)
            {
                auto c = ret[i];
                if (c == '_' ||
                    (c >= 'a' && c <= 'z') ||
                    (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9')) continue;

                ret[i] = '_';
            }

            return ret;
        }

        std::string GetClassName();

        std::string GetFullName()
        {
            if (!this)
                return "None";

            if (UnrealOptions::FFields)
            {
                // TODO
                return std::format("{} {}", GetClassName(), GetName());
            }

            return reinterpret_cast<UObject*>(this)->GetFullName();
        }

        EClassCastFlags GetCastFlags();

        bool HasCastFlag(EClassCastFlags Flag)
        {
            if (!this)
                return false;

            return (GetCastFlags() & Flag) != CASTCLASS_None;
        }

        UnrealProperty* GetNext()
        {
            if (!this)
                return nullptr;

            if (UnrealOptions::FFields)
                return reinterpret_cast<UnrealProperty*>(reinterpret_cast<FField*>(this)->Next);

            return reinterpret_cast<UnrealProperty*>(reinterpret_cast<UField*>(this)->Next);
        }

        int32 GetOffset()
        {
            if (!this)
                return -1;

            if (UnrealOptions::FFields)
                return reinterpret_cast<FProperty*>(this)->Offset;

            return reinterpret_cast<UProperty*>(this)->Offset;
        }

        EPropertyFlags GetPropertyFlags()
        {
            if (!this)
                return CPF_None;

            if (UnrealOptions::FFields)
                return reinterpret_cast<FProperty*>(this)->PropertyFlags;

            return reinterpret_cast<UProperty*>(this)->PropertyFlags;
        }

        int32 GetSize()
        {
            if (!this)
                return 0;

            if (UnrealOptions::FFields)
                return reinterpret_cast<FProperty*>(this)->Size;

            return reinterpret_cast<UProperty*>(this)->Size;
        }

        bool HasPropertyFlag(EPropertyFlags Flag)
        {
            if (!this)
                return false;

            return (GetPropertyFlags() & Flag) != CPF_None;
        }

        std::string GetCPPType(); // TODO: Change to native GetCPPType?
    };

    class UStruct : public UField
    {
    public:
        OFFSET_PROP(UStruct*, Super);
        OFFSET_PROP(UField*, Children);
        OFFSET_PROP(UnrealProperty*, ChildProperties);
        OFFSET_PROP(int32, Size);
        OFFSET_PROP(TArray<uint8>, Script);

        static void Init()
        {
            _offset_Super = 0x30;
            if (EngineVersion >= 4.22f)
                _offset_Super += 0x10;

            _offset_Children = _offset_Super + 0x8;
            _offset_Size = _offset_Children + 0x8;
            if (UnrealOptions::FFields)
            {
                _offset_ChildProperties = _offset_Children + 0x8;
                _offset_Size += 0x8;
            }
            _offset_Script = _offset_Size + 0x8;
        }

    public:
        bool IsChildOf(UStruct* Other)
        {
            for (auto Struct = this; Struct; Struct = Struct->Super)
            {
                if (Struct == Other)
                {
                    return true;
                }
            }

            return false;
        }

        std::vector<UFunction*> GetFuncs(bool Recursive = true)
        {
            static auto FunctionClass = UObject::FindClass(L"/Script/CoreUObject.Function");

            std::vector<UFunction*> ret;
            for (auto Struct = this; Struct; Struct = Struct->Super)
            {
                for (auto Child = Struct->Children; Child; Child = Child->Next)
                {
                    if (Child->IsA(FunctionClass))
                    {
                        ret.push_back((UFunction*)Child);
                    }
                }

                if (!Recursive)
                    break;
            }
            return ret;
        }

        std::vector<UnrealProperty*> GetProps(bool Recursive = true)
        {
            std::vector<UnrealProperty*> ret;

            if (UnrealOptions::FFields)
            {
                for (auto Struct = this; Struct; Struct = Struct->Super)
                {
                    for (auto Child = Struct->ChildProperties; Child; Child = Child->GetNext())
                    {
                        ret.push_back((UnrealProperty*)Child);
                    }

                    if (!Recursive)
                        break;
                }
            }
            else
            {
                static auto PropertyClass = UObject::FindClass(L"/Script/CoreUObject.Property");
                for (auto Struct = this; Struct; Struct = Struct->Super)
                {
                    for (auto Child = Struct->Children; Child; Child = Child->Next)
                    {
                        if (Child->IsA(PropertyClass))
                            ret.push_back((UnrealProperty*)Child);
                    }

                    if (!Recursive)
                        break;
                }
            }

            return ret;
        }

        std::vector<std::pair<UStruct*, std::vector<UnrealProperty*>>> GetPropsAdvanced()
        {
            std::vector<std::pair<UStruct*, std::vector<UnrealProperty*>>> ret;

            if (UnrealOptions::FFields)
            {
                for (auto Struct = this; Struct; Struct = Struct->Super)
                {
                    std::pair<UStruct*, std::vector<UnrealProperty*>> toadd;
                    toadd.first = Struct;
                    for (auto Child = Struct->ChildProperties; Child; Child = Child->GetNext())
                    {
                        toadd.second.push_back((UnrealProperty*)Child);
                    }
                    ret.push_back(toadd);
                }
            }
            else
            {
                static auto PropertyClass = UObject::FindClass(L"/Script/CoreUObject.Property");
                for (auto Struct = this; Struct; Struct = Struct->Super)
                {
                    std::pair<UStruct*, std::vector<UnrealProperty*>> toadd;
                    toadd.first = Struct;
                    for (auto Child = Struct->Children; Child; Child = Child->Next)
                    {
                        if (Child->IsA(PropertyClass))
                            toadd.second.push_back((UnrealProperty*)Child);
                    }
                    ret.push_back(toadd);
                }
            }

            return ret;
        }

        int32 GetChildOffset(const std::string& Name)
        {
            for (auto Prop : GetProps())
            {
                if (Prop->GetName() == Name)
                    return Prop->GetOffset();
            }

            return -1;
        }

        UnrealProperty* GetChildProp(const std::string& Name)
        {
            for (auto Prop : GetProps())
            {
                if (Prop->GetName() == Name)
                {
                    return Prop;
                }
            }

            return nullptr;
        }

        UFunction* GetChildFunction(const std::string& Name);
    };

    class UClass : public UStruct
    {
    public:
        OFFSET_PROP(EClassCastFlags, CastFlags);
        OFFSET_PROP(UObject*, DefaultObject);

        static void Init()
        {
            auto StructClass = UObject::FindClass(L"/Script/CoreUObject.Struct");
            auto ClassClass = UObject::FindClass(L"/Script/CoreUObject.Class");

            // Why is UClass so messy :(
            if (EngineVersion >= 5.0f || ClassClass->Size == 0x238)
                _offset_CastFlags = StructClass->Size + 0x28;
            else if (EngineVersion >= 4.22f)
                _offset_CastFlags = StructClass->Size + 0x20;
            else
                _offset_CastFlags = StructClass->Size + 0x30;

            if (GameVersion > 19.40f)
                _offset_DefaultObject = _offset_CastFlags + 0x38;
            else if (EngineVersion == 4.22f || EngineVersion == 4.25f || EngineVersion == 4.26f)
                _offset_DefaultObject = _offset_CastFlags + 0x48;
            else
                _offset_DefaultObject = _offset_CastFlags + 0x40;
        }
    };

    class UFunction : public UStruct
    {
    public:
        OFFSET_PROP(void*, ExecFunc);
        OFFSET_PROP(EFunctionFlags, FunctionFlags);

        static void Init()
        {
            auto StructClass = UObject::FindClass(L"/Script/CoreUObject.Struct");
            _offset_FunctionFlags = StructClass->Size;
            _offset_ExecFunc = _offset_FunctionFlags + 0x28;
        }

        bool HasFunctionFlag(EFunctionFlags Flag)
        {
            return (FunctionFlags & Flag) != EFunctionFlags::FUNC_None;
        }

        UnrealProperty* GetReturnProp()
        {
            for (auto Prop : GetProps())
            {
                if (Prop->HasPropertyFlag(CPF_ReturnParm))
                {
                    return Prop;
                }
            }

            return nullptr;
        }

        std::vector<UnrealProperty*> GetParms(bool IncludeReturn = false)
        {
            std::vector<UnrealProperty*> Ret;

            for (auto Prop : GetProps(false))
            {
                if (!Prop->HasPropertyFlag(CPF_Parm))
                    continue;

                if (!IncludeReturn && Prop->HasPropertyFlag(CPF_ReturnParm))
                    continue;
                    
                Ret.push_back(Prop);
            }

            return Ret;
        }

        std::string GetParmsString()
        {
            std::string Ret;

            std::vector<UnrealProperty*> Parms = GetParms();
            for (int i = 0; i < Parms.size(); i++)
            {
                Ret += std::format("{}{} {}", Parms[i]->GetCPPType(), Parms[i]->HasPropertyFlag(CPF_OutParm) ? "*" : "", Parms[i]->GetNameSafe());
                if (i != Parms.size() - 1)
                    Ret += ", ";
            }

            return Ret;
        }
    };

    struct FWeakObjectPtr
    {
        int32 ObjectIndex;
        int32 ObjectSerialNumber;
    };

    struct FSoftObjectPath
    {
        FName AssetPathName;
        FString SubPathString;
    };

    template <typename T>
    struct TPersistentObjectPtr
    {
        FWeakObjectPtr WeakPtr;
        int32 TagAtLastTest;
        T ObjectID;
    };

    struct FSoftObjectPtr : public TPersistentObjectPtr<FSoftObjectPath>
    {
        std::string GetPath()
        {
            auto ret = ObjectID.AssetPathName.ToString();
            if (ObjectID.SubPathString.Num() > 1)
            {
                ret += std::format(":{}", ObjectID.SubPathString.ToString());
            }
            return ret;
        }
    };

    class FText
    {
        uint8 pad[0x18];

    public:
        std::string ToString()
        {
            static auto TextLib = UObject::FindObject(L"/Script/Engine.Default__KismetTextLibrary");
            static auto Func = UObject::FindFunction(L"/Script/Engine.KismetTextLibrary.Conv_TextToString");
            struct {
                FText Text;
                FString Ret;
            } args { *this };
            TextLib->ProcessEvent(Func, &args);
            auto ret = args.Ret.ToString();
            args.Ret.Free();
            return ret;
        }
    };

    static void InitUnrealCore()
    {
        UObject::Init();
        UObjectArray::Init();
        UField::Init();
        UStruct::Init();
        UProperty::Init();
        UClass::Init();

        UnrealOptions::PropSize = UObject::FindClass(L"/Script/CoreUObject.Property")->Size;

        FField::Init();
        FFieldClass::Init();
        FProperty::Init();
    }
}
