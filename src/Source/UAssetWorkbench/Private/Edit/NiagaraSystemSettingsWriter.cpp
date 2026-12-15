#include "Edit/NiagaraSystemWriter.h"
#include "Export/NiagaraStackJsonSerializer.h"
#include "UAssetWorkbenchModule.h"
#include "UAssetWorkbenchUtil.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

#include "NiagaraEditorUtilities.h"
#include "NiagaraParameterStore.h"
#include "NiagaraSystem.h"
#include "NiagaraTypeRegistry.h"
#include "NiagaraTypes.h"

namespace
{
    // { "Properties": {...}, "AddUserParameters": [ { "Name": "User.Name", "Type": "..." } ], "UserParameters": { "User.Name": "value" } }
    class FNiagaraSystemSettingsWriter : public INiagaraSystemWriter
    {
    public:
        virtual const TCHAR* GetSpecKey() const override
        {
            return TEXT("System");
        }

        virtual bool Apply(FNiagaraSystemEditContext& Context, const TSharedPtr<FJsonValue>& Section) override
        {
            const TSharedPtr<FJsonObject>* Settings = nullptr;
            if (!Section->TryGetObject(Settings))
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("System must be an object with Properties and / or UserParameters"));
                return false;
            }

            const TSharedPtr<FJsonObject>* Properties = nullptr;
            const TSharedPtr<FJsonObject> Changed = (*Settings)->TryGetObjectField(TEXT("Properties"), Properties) ? NiagaraSystemEdit::DropUnchangedProperties(Context.System, *Properties, Context.Unchanged) : nullptr;
            if (Changed.IsValid() && Changed->Values.Num() > 0)
            {
                int32 Failures = 0;
                Context.System->Modify();
                const int32 Applied = UAssetWorkbench::ApplyProperties(Context.System, Changed, Failures);
                if (Failures > 0)
                {
                    return false;
                }
                Context.Ops += Applied;
                UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("Set %d system propert%s"), Applied, Applied == 1 ? TEXT("y") : TEXT("ies"));
            }

            const TArray<TSharedPtr<FJsonValue>>* AddUserParameters = nullptr;
            if ((*Settings)->TryGetArrayField(TEXT("AddUserParameters"), AddUserParameters))
            {
                for (const TSharedPtr<FJsonValue>& Entry : *AddUserParameters)
                {
                    if (!AddUserParameter(Context, Entry->AsObject()))
                    {
                        return false;
                    }
                }
            }

            const TSharedPtr<FJsonObject>* UserParameters = nullptr;
            if ((*Settings)->TryGetObjectField(TEXT("UserParameters"), UserParameters))
            {
                for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*UserParameters)->Values)
                {
                    if (!ApplyUserParameter(Context, Pair.Key, Pair.Value->AsString()))
                    {
                        return false;
                    }
                }
            }
            return true;
        }

    private:
        static bool ResolveUserParameterType(const FString& TypeName, const FString& ClassName, FNiagaraTypeDefinition& OutType)
        {
            if (TypeName == TEXT("Object"))
            {
                if (ClassName.IsEmpty())
                {
                    OutType = FNiagaraTypeDefinition::GetUObjectDef();
                    return true;
                }
                UClass* Class = UAssetWorkbench::ResolveClass(ClassName);
                if (!Class)
                {
                    UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Class %s not found for an Object user parameter"), *ClassName);
                    return false;
                }
                OutType = FNiagaraTypeDefinition(Class);
                return true;
            }

            TArray<FString> Names;
            for (const FNiagaraTypeDefinition& Registered : FNiagaraTypeRegistry::GetRegisteredUserVariableTypes())
            {
                if (Registered.GetName() == TypeName)
                {
                    OutType = Registered;
                    return true;
                }
                Names.Add(Registered.GetName());
            }
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Unknown user parameter type '%s'. Types: Object, %s"), *TypeName, *FString::Join(Names, TEXT(", ")));
            return false;
        }

        static bool AddUserParameter(FNiagaraSystemEditContext& Context, const TSharedPtr<FJsonObject>& Entry)
        {
            FString Name;
            FString TypeName;
            if (!Entry.IsValid() || !Entry->TryGetStringField(TEXT("Name"), Name) || !Entry->TryGetStringField(TEXT("Type"), TypeName))
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("AddUserParameters entries need Name and Type"));
                return false;
            }
            if (!Name.StartsWith(TEXT("User.")))
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("User parameter name '%s' must start with User."), *Name);
                return false;
            }

            FString ClassName;
            Entry->TryGetStringField(TEXT("Class"), ClassName);
            FNiagaraTypeDefinition Type;
            if (!ResolveUserParameterType(TypeName, ClassName, Type))
            {
                return false;
            }

            FNiagaraUserRedirectionParameterStore& Store = Context.System->GetExposedParameters();
            for (const FNiagaraVariableWithOffset& Existing : Store.ReadParameterVariables())
            {
                if (Existing.GetName().ToString() != Name)
                {
                    continue;
                }
                if (Existing.GetType() != Type)
                {
                    UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("User parameter %s already exists as %s"), *Name, *Existing.GetType().GetName());
                    return false;
                }
                ++Context.Unchanged;
                return true;
            }

            FNiagaraVariable Variable(Type, FName(*Name));
            FNiagaraEditorUtilities::ResetVariableToDefaultValue(Variable);
            Context.System->Modify();
            if (!Store.AddParameter(Variable, true, true))
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Failed to add user parameter %s"), *Name);
                return false;
            }

            ++Context.Ops;
            UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("Added user parameter %s (%s)"), *Name, *Type.GetName());
            return true;
        }

        static bool ApplyUserParameter(FNiagaraSystemEditContext& Context, const FString& Name, const FString& Text)
        {
            FNiagaraUserRedirectionParameterStore& Store = Context.System->GetExposedParameters();

            TArray<FString> Names;
            for (const FNiagaraVariableWithOffset& Var : Store.ReadParameterVariables())
            {
                if (Var.GetName().ToString() != Name)
                {
                    Names.Add(Var.GetName().ToString());
                    continue;
                }

                const FNiagaraTypeDefinition& Type = Var.GetType();
                if (Type.IsDataInterface())
                {
                    UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s is a data interface user parameter, not editable through UserParameters"), *Name);
                    return false;
                }

                if (Type.IsUObject())
                {
                    UObject* Asset = Type.GetClass() ? StaticLoadObject(Type.GetClass(), nullptr, *Text) : nullptr;
                    if (!Asset)
                    {
                        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Failed to load %s for user parameter %s"), *Text, *Name);
                        return false;
                    }
                    if (Store.GetUObject(Var) == Asset)
                    {
                        ++Context.Unchanged;
                        return true;
                    }
                    Context.System->Modify();
                    Store.SetUObject(Asset, Var);
                }
                else
                {
                    FNiagaraVariable Value(Var);
                    Value.AllocateData();
                    if (!NiagaraStackJson::StringToValue(Text, Value))
                    {
                        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("'%s' does not parse as %s for %s"), *Text, *Type.GetName(), *Name);
                        return false;
                    }

                    const uint8* CurrentData = Store.GetParameterData(Var);
                    if (CurrentData && FMemory::Memcmp(CurrentData, Value.GetData(), Type.GetSize()) == 0)
                    {
                        ++Context.Unchanged;
                        return true;
                    }
                    Context.System->Modify();
                    Store.SetParameterData(Value.GetData(), Value);
                }

                ++Context.Ops;
                UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("Set user parameter %s = %s"), *Name, *Text);
                return true;
            }

            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("User parameter '%s' not found. User parameters: %s"), *Name, *FString::Join(Names, TEXT(", ")));
            return false;
        }
    };
}

TUniquePtr<INiagaraSystemWriter> MakeNiagaraSystemSettingsWriter()
{
    return MakeUnique<FNiagaraSystemSettingsWriter>();
}
