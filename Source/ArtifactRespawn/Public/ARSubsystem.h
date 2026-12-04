#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "FGSaveInterface.h"
#include "ARSubsystem.generated.h"

class AFGItemPickup;
class UFGItemDescriptor;

/** A Somersloop or Mercer Sphere that has been collected and is waiting to come back. */
USTRUCT()
struct FARCollectedArtifact
{
	GENERATED_BODY()

	/** Total play time (seconds) when it was collected. */
	UPROPERTY(SaveGame)
	int32 CollectedAt = 0;

	/** What it held, so it comes back the same. */
	UPROPERTY(SaveGame)
	TSubclassOf<UFGItemDescriptor> ItemClass;

	UPROPERTY(SaveGame)
	int32 NumItems = 0;

	/** EARKind, so the settings can be checked while its area isn't loaded. */
	UPROPERTY(SaveGame)
	uint8 Kind = 0;
};

/**
 * Every second it looks at the Somersloops and Mercer Spheres in loaded parts of the map:
 *  - collected ones stay hidden until they have waited long enough, then come back (host only),
 *    unless their kind is turned off in the settings;
 *  - on clients it only keeps the look (hidden or shown) in step with what the host replicates.
 *
 * Settings (Mods menu): RespawnTimeMinutes (slider), EnableSomersloops and EnableMercerSpheres (checkboxes).
 * Ones collected before the mod was installed are brought back by FARCore when their area loads.
 */
UCLASS()
class ARTIFACTRESPAWN_API AARSubsystem : public AModSubsystem, public IFGSaveInterface
{
	GENERATED_BODY()
public:
	AARSubsystem();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Begin IFGSaveInterface
	virtual void PreSaveGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void PostSaveGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void PreLoadGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void GatherDependencies_Implementation(TArray<UObject*>& OutDependentObjects) override {}
	virtual bool NeedTransform_Implementation() override { return false; }
	virtual bool ShouldSave_Implementation() const override { return true; }
	// End IFGSaveInterface

	/** Called by the pickup hook right after a player collects a Somersloop or Mercer Sphere. */
	void OnArtifactCollected(AFGItemPickup* Pickup);

	/** Runs one pass now. */
	UFUNCTION(BlueprintCallable, Category = "Artifact Respawn")
	void RunPass();

private:
	int32 GetPlaySeconds() const;

	/** Collected artifacts waiting to come back, keyed by FARCore::PickupKey. */
	UPROPERTY(SaveGame)
	TMap<FString, FARCollectedArtifact> mCollected;

	/** Total respawned this session (diagnostic). */
	int32 mRespawnedThisSession = 0;
	bool mLoggedFirstPass = false;

	FTimerHandle mPassTimer;
};
