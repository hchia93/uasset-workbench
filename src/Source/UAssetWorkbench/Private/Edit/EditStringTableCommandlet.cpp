#include "Edit/EditStringTableCommandlet.h"
#include "UAssetWorkbenchModule.h"
#include "UAssetWorkbenchUtil.h"
#include "UAssetWorkbenchVersion.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    bool HasKey(const FStringTable& Table, const FString& Key)
    {
        FString SourceString;
        return Table.GetSourceString(Key, SourceString);
    }

    void WriteMetaData(FStringTable& Table, const FString& Key, const FJsonObject& MetaData)
    {
        for (const auto& Pair : MetaData.Values)
        {
            const FName MetaDataId(*FString(Pair.Key));
            if (Pair.Value->IsNull())
            {
                Table.RemoveMetaData(Key, MetaDataId);
                continue;
            }
            Table.SetMetaData(Key, MetaDataId, Pair.Value->AsString());
        }
    }

    // Each old text has to be there. A replacement that finds nothing is a stale spec.
    bool ReplaceText(FString& InOutSourceString, const FJsonObject& Replacements)
    {
        for (const auto& Pair : Replacements.Values)
        {
            const FString OldText(Pair.Key);
            if (InOutSourceString.ReplaceInline(*OldText, *Pair.Value->AsString(), ESearchCase::CaseSensitive) == 0)
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Replace found no '%s' in: %s"), *OldText, *InOutSourceString);
                return false;
            }
        }
        return true;
    }

    bool AddEntry(FStringTable& Table, const FString& Key, const FJsonObject& Desc)
    {
        FString SourceString;
        if (HasKey(Table, Key) || !Desc.TryGetStringField(TEXT("SourceString"), SourceString))
        {
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Add '%s' needs a new key and a SourceString"), *Key);
            return false;
        }

        Table.SetSourceString(Key, SourceString);
        return true;
    }

    bool ModifyEntry(FStringTable& Table, const FString& Key, const FJsonObject& Desc)
    {
        FString SourceString;
        Table.GetSourceString(Key, SourceString);

        const TSharedPtr<FJsonObject>* Replacements = nullptr;
        const bool bHasSourceString = Desc.TryGetStringField(TEXT("SourceString"), SourceString);
        const bool bHasReplacements = Desc.TryGetObjectField(TEXT("Replace"), Replacements);
        if (bHasSourceString && bHasReplacements)
        {
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Modify '%s' takes SourceString or Replace, not both"), *Key);
            return false;
        }

        if (!bHasSourceString && !bHasReplacements && !Desc.HasField(TEXT("MetaData")))
        {
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Modify '%s' writes nothing. Expected SourceString, Replace or MetaData"), *Key);
            return false;
        }

        if (bHasReplacements && !ReplaceText(SourceString, **Replacements))
        {
            return false;
        }

        // SetSourceString on an unchanged string is harmless, the metadata stays with the key.
        Table.SetSourceString(Key, SourceString);
        return true;
    }

    bool RenameEntry(FStringTable& Table, const FString& Key, const FString& NewKey)
    {
        if (NewKey.IsEmpty() || HasKey(Table, NewKey))
        {
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Rename '%s' needs a NewKey that the table does not have"), *Key);
            return false;
        }

        FString SourceString;
        Table.GetSourceString(Key, SourceString);
        Table.SetSourceString(NewKey, SourceString);

        TMap<FName, FString> MetaData;
        Table.EnumerateMetaData(Key, [&MetaData](FName MetaDataId, const FString& Value)
        {
            MetaData.Add(MetaDataId, Value);
            return true;
        });
        for (const TPair<FName, FString>& Pair : MetaData)
        {
            Table.SetMetaData(NewKey, Pair.Key, Pair.Value);
        }

        Table.RemoveSourceString(Key);
        Table.ClearMetaData(Key);
        return true;
    }
}

UEditStringTableCommandlet::UEditStringTableCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UEditStringTableCommandlet::Main(const FString& Params)
{
    if (UAssetWorkbench::AbortIfLiveEditor())
    {
        return ToExitCode(EUAssetWorkbenchExitType::EditorConflict);
    }

    UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("UAssetWorkbench v%s - EditStringTable"), UASSET_WORKBENCH_VERSION_STRING);

    FString SpecPath;
    if (!FParse::Value(*Params, TEXT("spec="), SpecPath))
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("No spec specified. Usage: -spec=\"C:/path/spec.json\" [-apply]"));
        return ToExitCode(EUAssetWorkbenchExitType::Failed);
    }

    SpecPath = SpecPath.TrimQuotes();
    const bool bApply = FParse::Param(*Params, TEXT("apply"));

    // Entries are mutated either way, only saving reads bApply, so a dry run relies on the process exiting
    // to throw the edit away. In-editor there is no such exit.
    if (!bApply && !IsRunningCommandlet())
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Dry run needs its own process to discard the in-memory edit. Close the editor and run the commandlet, or pass -apply."));
        return ToExitCode(EUAssetWorkbenchExitType::EditorConflict);
    }

    FString SpecText;
    if (!FFileHelper::LoadFileToString(SpecText, *SpecPath))
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Failed to read spec: %s"), *SpecPath);
        return ToExitCode(EUAssetWorkbenchExitType::Failed);
    }

    TSharedPtr<FJsonObject> Spec;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(SpecText);
    if (!FJsonSerializer::Deserialize(Reader, Spec) || !Spec.IsValid())
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Spec is not valid JSON: %s"), *SpecPath);
        return ToExitCode(EUAssetWorkbenchExitType::Failed);
    }

    const TArray<TSharedPtr<FJsonValue>>* Targets = nullptr;
    if (!Spec->TryGetArrayField(TEXT("Targets"), Targets))
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Spec has no Targets array"));
        return ToExitCode(EUAssetWorkbenchExitType::Failed);
    }

    UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("EditStringTable: %d target(s) %s"), Targets->Num(), bApply ? TEXT("[APPLY]") : TEXT("[DRY RUN]"));

    TArray<UStringTable*> Touched;
    int32 Ops = 0;
    for (const TSharedPtr<FJsonValue>& Value : *Targets)
    {
        const TSharedPtr<FJsonObject>& Entry = Value->AsObject();
        UAssetWorkbench::FFailureReasonCapture FailureReason;
        if (!Entry.IsValid() || !ApplyTarget(Entry, Touched, Ops))
        {
            UAssetWorkbench::ReportTargetFailure(TEXT("EditStringTable"), UAssetWorkbench::DescribeSpecTarget(Entry), FailureReason.GetReason());
            return ToExitCode(EUAssetWorkbenchExitType::Failed);
        }
    }

    if (!bApply)
    {
        UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("Done. %d entry write(s) staged across %d table(s) (dry run, not saved)."), Ops, Touched.Num());
        return ToExitCode(EUAssetWorkbenchExitType::Success);
    }

    for (UStringTable* Table : Touched)
    {
        UAssetWorkbench::FFailureReasonCapture FailureReason;
        if (!UAssetWorkbench::CompileAndSavePackage(Table, /* bCompileBlueprint */ false))
        {
            UAssetWorkbench::ReportTargetFailure(TEXT("EditStringTable"), Table->GetPathName(), FailureReason.GetReason());
            return ToExitCode(EUAssetWorkbenchExitType::Failed);
        }
    }

    UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("Done. %d entry write(s) across %d table(s) (saved)."), Ops, Touched.Num());
    return ToExitCode(EUAssetWorkbenchExitType::Success);
}

bool UEditStringTableCommandlet::ApplyTarget(const TSharedPtr<FJsonObject>& Entry, TArray<UStringTable*>& OutTouched, int32& OutOps) const
{
    FString AssetPath;
    if (!Entry->TryGetStringField(TEXT("AssetPath"), AssetPath))
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Target has no AssetPath field"));
        return false;
    }

    UStringTable* TableAsset = LoadObject<UStringTable>(nullptr, *AssetPath);
    if (!TableAsset)
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("Failed to load StringTable: %s"), *AssetPath);
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* Operations = nullptr;
    if (!Entry->TryGetArrayField(TEXT("Entries"), Operations))
    {
        UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s writes nothing. Expected an Entries array"), *AssetPath);
        return false;
    }

    TableAsset->Modify();
    FStringTable& Table = TableAsset->GetMutableStringTable().Get();

    for (const TSharedPtr<FJsonValue>& Value : *Operations)
    {
        const TSharedPtr<FJsonObject>& Desc = Value->AsObject();
        FString Op;
        FString Key;
        if (!Desc.IsValid() || !Desc->TryGetStringField(TEXT("Op"), Op) || !Desc->TryGetStringField(TEXT("Key"), Key))
        {
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s: entry operation needs Op and Key"), *AssetPath);
            return false;
        }

        if (Op != TEXT("Add") && !HasKey(Table, Key))
        {
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s has no entry with the key '%s'"), *AssetPath, *Key);
            return false;
        }

        bool bIsApplied = false;
        FString WrittenKey = Key;
        if (Op == TEXT("Add"))
        {
            bIsApplied = AddEntry(Table, Key, *Desc);
        }
        else if (Op == TEXT("Modify"))
        {
            bIsApplied = ModifyEntry(Table, Key, *Desc);
        }
        else if (Op == TEXT("Rename"))
        {
            WrittenKey.Reset();
            Desc->TryGetStringField(TEXT("NewKey"), WrittenKey);
            bIsApplied = RenameEntry(Table, Key, WrittenKey);
        }
        else if (Op == TEXT("Remove"))
        {
            Table.RemoveSourceString(Key);
            Table.ClearMetaData(Key);
            bIsApplied = true;
        }
        else
        {
            UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s: unknown entry Op '%s'. Accepted: Add, Modify, Rename, Remove"), *AssetPath, *Op);
        }

        if (!bIsApplied)
        {
            return false;
        }

        const TSharedPtr<FJsonObject>* MetaData = nullptr;
        if (Op != TEXT("Remove") && Desc->TryGetObjectField(TEXT("MetaData"), MetaData))
        {
            WriteMetaData(Table, WrittenKey, **MetaData);
        }

        UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("  %s: %s %s%s"), *TableAsset->GetName(), *Op, *Key, Op == TEXT("Rename") ? *FString::Printf(TEXT(" -> %s"), *WrittenKey) : TEXT(""));
        ++OutOps;
    }

    OutTouched.AddUnique(TableAsset);
    return true;
}
