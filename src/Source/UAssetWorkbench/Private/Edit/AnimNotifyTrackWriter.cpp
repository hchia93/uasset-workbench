#include "Edit/AnimAssetWriter.h"
#include "UAssetWorkbenchModule.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSequenceBase.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace
{
    class FAnimNotifyTrackWriter : public IAnimAssetWriter
    {
    public:
        virtual const TCHAR* GetSpecKey() const override
        {
            return TEXT("Tracks");
        }

        virtual bool Apply(FAnimAssetEditContext& Context, const TSharedPtr<FJsonValue>& Section) override
        {
#if WITH_EDITORONLY_DATA
            const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
            if (!Section->TryGetArray(Rows) || Rows->IsEmpty())
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s: Tracks must be a non-empty array of rows"), *Context.AssetPath);
                return false;
            }

            // Sync markers share the rows, and this layout has no place for them.
            const UAnimSequence* Sequence = Cast<UAnimSequence>(Context.AnimAsset);
            if (Sequence && !Sequence->AuthoredSyncMarkers.IsEmpty())
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s carries sync markers, Tracks only lays out notifies"), *Context.AssetPath);
                return false;
            }

            TArray<FAnimNotifyTrack> Tracks;
            TArray<int32> TrackIndices;
            TrackIndices.Init(INDEX_NONE, Context.AnimAsset->Notifies.Num());
            for (const TSharedPtr<FJsonValue>& Value : *Rows)
            {
                if (!ReadRow(Context, Value->AsObject(), Tracks, TrackIndices))
                {
                    return false;
                }
            }

            const int32 MissingIndex = TrackIndices.IndexOfByKey(INDEX_NONE);
            if (MissingIndex != INDEX_NONE)
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s: notify [%d] '%s' is on no row"), *Context.AssetPath, MissingIndex, *Context.AnimAsset->Notifies[MissingIndex].NotifyName.ToString());
                return false;
            }

            ReportOrderChanges(Context, TrackIndices);

            Context.AnimAsset->Modify();
            Context.AnimAsset->AnimNotifyTracks = MoveTemp(Tracks);
            for (int32 Index = 0; Index < TrackIndices.Num(); ++Index)
            {
                Context.AnimAsset->Notifies[Index].TrackIndex = TrackIndices[Index];
            }

            ++Context.Ops;
            return true;
#else
            return false;
#endif // WITH_EDITORONLY_DATA
        }

    private:
#if WITH_EDITORONLY_DATA
        bool ReadRow(const FAnimAssetEditContext& Context, const TSharedPtr<FJsonObject>& Desc, TArray<FAnimNotifyTrack>& OutTracks, TArray<int32>& OutTrackIndices) const
        {
            FString Name;
            const TArray<TSharedPtr<FJsonValue>>* Notifies = nullptr;
            if (!Desc.IsValid() || !Desc->TryGetStringField(TEXT("Name"), Name) || Name.IsEmpty() || !Desc->TryGetArrayField(TEXT("Notifies"), Notifies))
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s: every row needs a Name and a Notifies array"), *Context.AssetPath);
                return false;
            }

            const FName TrackName(*Name);
            if (OutTracks.ContainsByPredicate([TrackName](const FAnimNotifyTrack& Track) { return Track.TrackName == TrackName; }))
            {
                UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s: row '%s' appears twice"), *Context.AssetPath, *Name);
                return false;
            }

            const FAnimNotifyTrack* Current = Context.AnimAsset->AnimNotifyTracks.FindByPredicate([TrackName](const FAnimNotifyTrack& Track) { return Track.TrackName == TrackName; });
            const int32 Row = OutTracks.Emplace(TrackName, Current ? Current->TrackColor : FLinearColor::White);
            for (const TSharedPtr<FJsonValue>& Value : *Notifies)
            {
                int32 Index = INDEX_NONE;
                if (!Value->TryGetNumber(Index) || !OutTrackIndices.IsValidIndex(Index) || OutTrackIndices[Index] != INDEX_NONE)
                {
                    UE_LOG(LogUAssetWorkbenchEditor, Error, TEXT("%s: row '%s' lists an index that is not a notify or is already on a row: %d"), *Context.AssetPath, *Name, Index);
                    return false;
                }

                OutTrackIndices[Index] = Row;
            }

            return true;
        }

        // FAnimNotifyEvent sorts by time, then by row. Notifies that start together also fire in row order.
        void ReportOrderChanges(const FAnimAssetEditContext& Context, const TArray<int32>& TrackIndices) const
        {
            const TArray<FAnimNotifyEvent>& Notifies = Context.AnimAsset->Notifies;
            for (int32 First = 0; First < Notifies.Num(); ++First)
            {
                for (int32 Second = First + 1; Second < Notifies.Num(); ++Second)
                {
                    const bool bStartTogether = FMath::IsNearlyEqual(Notifies[First].GetTriggerTime(), Notifies[Second].GetTriggerTime(), UE_SMALL_NUMBER);
                    if (bStartTogether && TrackIndices[First] > TrackIndices[Second])
                    {
                        UE_LOG(LogUAssetWorkbenchEditor, Display, TEXT("  ORDER %s @ %.4f: [%d] '%s' now fires after [%d] '%s'"), *Context.AssetPath, Notifies[First].GetTriggerTime(), First, *Notifies[First].NotifyName.ToString(), Second, *Notifies[Second].NotifyName.ToString());
                    }
                }
            }
        }
#endif // WITH_EDITORONLY_DATA
    };
}

TUniquePtr<IAnimAssetWriter> MakeAnimNotifyTrackWriter()
{
    return MakeUnique<FAnimNotifyTrackWriter>();
}
