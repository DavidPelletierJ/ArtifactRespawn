#include "ARSubsystem.h"
#include "ARCore.h"
#include "ARModules.h"
#include "ArtifactRespawnModule.h"
#include "FGItemPickup.h"
#include "FGGameState.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace
{
	/** Seconds between passes. A pass only looks at pickups in loaded areas, so it is cheap. */
	constexpr float PassIntervalSeconds = 1.f;
}

AARSubsystem::AARSubsystem()
{
	// Replicated so clients also run a pass, which keeps collected artifacts hidden on their screens.
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
}

void AARSubsystem::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimer(mPassTimer, this, &AARSubsystem::RunPass, PassIntervalSeconds, /*bLoop*/ true);
}

void AARSubsystem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(mPassTimer);
	Super::EndPlay(EndPlayReason);
}

int32 AARSubsystem::GetPlaySeconds() const
{
	const AFGGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFGGameState>() : nullptr;
	return GameState ? GameState->GetTotalPlayDuration() : 0;
}

void AARSubsystem::OnArtifactCollected(AFGItemPickup* Pickup)
{
	if (!HasAuthority() || !Pickup)
	{
		return;
	}
	FARCollectedArtifact Record;
	Record.CollectedAt = GetPlaySeconds();
	Record.Kind = static_cast<uint8>(FARCore::GetKind(Pickup));
	FInventoryStack Items;
	if (!FARCore::ConsumeLastPickedItems(Pickup, Items))
	{
		Items = FARCore::DefaultItems(Pickup);
	}
	Record.ItemClass = Items.Item.GetItemClass();
	Record.NumItems = Items.NumItems;
	mCollected.Add(FARCore::PickupKey(Pickup), Record);
	FARCore::SetScannerCollected(GetWorld(), Pickup, true);
}

void AARSubsystem::RunPass()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Clients: only keep the look in step with the host.
	if (!HasAuthority())
	{
		for (TActorIterator<AFGItemPickup> It(World); It; ++It)
		{
			if (FARCore::GetKind(*It) != EARKind::None)
			{
				// Collecting must never remove it on this machine either, or it couldn't come back here.
				FARCore::KeepOnPickup(*It);
				FARCore::SetCollectedLook(*It, It->IsPickedUp());
			}
		}
		return;
	}

	const double StartTime = FPlatformTime::Seconds();
	const int32 Now = GetPlaySeconds();
	const FARSettings Settings = FARSettings::Read(this);
	const int32 RequiredSeconds = Settings.RespawnMinutes * 60;

	int32 Loaded = 0;
	int32 Waiting = 0;
	int32 RespawnedNow = 0;
	int32 Recollected = 0;
	TSet<FString> LoadedKeys;

	for (TActorIterator<AFGItemPickup> It(World); It; ++It)
	{
		AFGItemPickup* Pickup = *It;
		const EARKind Kind = FARCore::GetKind(Pickup);
		if (Kind == EARKind::None)
		{
			continue;
		}
		++Loaded;
		FARCore::KeepOnPickup(Pickup); // in case it gets collected before the pickup hook sees it
		const FString Key = FARCore::PickupKey(Pickup);
		LoadedKeys.Add(Key);
		FARCollectedArtifact* Record = mCollected.Find(Key);
		const bool bTimeUp = Record && Now - Record->CollectedAt >= RequiredSeconds;
		const bool bMayRespawn = Settings.IsEnabled(Kind) && bTimeUp;

		if (!Pickup->IsPickedUp())
		{
			if (Record && !bMayRespawn)
			{
				// We know it was collected and it isn't due yet, but it's back (for example the game's own pickup
				// logic destroyed it and the save brought it back): make it collected again.
				FARCore::Empty(Pickup);
				FARCore::SetCollectedLook(Pickup, true);
				FARCore::SetScannerCollected(World, Pickup, true);
				++Recollected;
				++Waiting;
				continue;
			}
			mCollected.Remove(Key);
			FARCore::SetCollectedLook(Pickup, false);
			FARCore::SetScannerCollected(World, Pickup, false);
			continue;
		}

		if (!Record)
		{
			// Collected without us noticing: start its timer now.
			const FInventoryStack Defaults = FARCore::DefaultItems(Pickup);
			FARCollectedArtifact NewRecord;
			NewRecord.CollectedAt = Now;
			NewRecord.ItemClass = Defaults.Item.GetItemClass();
			NewRecord.NumItems = Defaults.NumItems;
			NewRecord.Kind = static_cast<uint8>(Kind);
			Record = &mCollected.Add(Key, NewRecord);
		}

		if (!bMayRespawn)
		{
			++Waiting;
			FARCore::SetCollectedLook(Pickup, true);
			FARCore::SetScannerCollected(World, Pickup, true);
			continue;
		}

		FInventoryStack Items = Record->ItemClass && Record->NumItems > 0
			? FInventoryStack(Record->NumItems, Record->ItemClass)
			: FARCore::DefaultItems(Pickup);
		if (!Items.HasItems())
		{
			continue; // nothing known to put back; try again next pass
		}
		FARCore::Refill(Pickup, Items);
		FARCore::SetCollectedLook(Pickup, false);
		FARCore::SetScannerCollected(World, Pickup, false);
		mCollected.Remove(Key);
		++RespawnedNow;
	}

	// Artifacts in areas that aren't loaded: once their time is up, let the object scanner find them again.
	// The artifact itself comes back as soon as its area loads.
	int32 ReadyElsewhere = 0;
	for (const auto& Entry : mCollected)
	{
		if (LoadedKeys.Contains(Entry.Key))
		{
			continue;
		}
		const bool bReady = Settings.IsEnabled(static_cast<EARKind>(Entry.Value.Kind)) && Now - Entry.Value.CollectedAt >= RequiredSeconds;
		FGuid Guid;
		if (FGuid::Parse(Entry.Key, Guid))
		{
			FARCore::SetScannerCollected(World, Guid, !bReady);
		}
		ReadyElsewhere += bReady ? 1 : 0;
	}

	mRespawnedThisSession += RespawnedNow;
	if (RespawnedNow > 0 || Recollected > 0 || !mLoggedFirstPass)
	{
		mLoggedFirstPass = true;
		UE_LOG(LogArtifactRespawn, Log,
			TEXT("Pass (%.2f ms, respawn time %d min, Somersloops %s, Mercer Spheres %s): %d loaded, %d came back now (%d this session), ")
			TEXT("%d waiting nearby (%d re-collected), %d tracked in total, %d ready in unloaded areas, %d brought back from the save this session"),
			(FPlatformTime::Seconds() - StartTime) * 1000.0, Settings.RespawnMinutes,
			Settings.bSomersloops ? TEXT("on") : TEXT("off"), Settings.bMercerSpheres ? TEXT("on") : TEXT("off"),
			Loaded, RespawnedNow, mRespawnedThisSession, Waiting, Recollected, mCollected.Num(), ReadyElsewhere,
			FARCore::NumRestoredFromSave());
	}
}
