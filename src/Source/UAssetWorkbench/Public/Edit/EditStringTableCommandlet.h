#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"

#include "EditStringTableCommandlet.generated.h"

class FJsonObject;
class UStringTable;

// Adds, changes, renames and removes StringTable entries, with their metadata. unreal.StringTableLibrary only reads,
// so this is the scripted way to write one.
//   UnrealEditor-Cmd.exe Project.uproject -run=EditStringTable -spec="C:/path/spec.json" [-apply]
// Contract: Docs/Edit.md
UCLASS()
class UEditStringTableCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UEditStringTableCommandlet();

    virtual int32 Main(const FString& Params) override;

private:
    // Returns false on the first failed entry, leaving the table unsaved.
    bool ApplyTarget(const TSharedPtr<FJsonObject>& Entry, TArray<UStringTable*>& OutTouched, int32& OutOps) const;
};
