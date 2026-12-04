#pragma once

#include "CoreMinimal.h"
#include "FGInventoryComponent.h"
#include "ARModules.h"

class AFGItemPickup;
class UFGSaveSession;

/**
 * Everything that touches the game's private pickup and save data lives here.
 * FARCore is a friend of AFGItemPickup, UFGSaveSession and AFGScannableSubsystem
 * through Config/AccessTransformers.ini.
 */
class ARTIFACTRESPAWN_API FARCore
{
public:
	/**
	 * Hooks the game so that:
	 *  - a Somersloop or Mercer Sphere that gets collected stays in the world (empty and hidden) instead of being
	 *    destroyed, so it can come back later without reloading;
	 *  - ones the save says were destroyed (collected before this mod) are not destroyed on load,
	 *    for each kind that is turned on in the settings.
	 */
	static void InstallHooks();

	/**
	 * Which artifact this pickup is, whether or not it has been collected.
	 * EARKind::None for anything else, including artifacts players dropped.
	 */
	static EARKind GetKind(const AFGItemPickup* Pickup);

	static const TCHAR* KindName(EARKind Kind);

	/** Stable key used to remember an artifact in the save. */
	static FString PickupKey(const AFGItemPickup* Pickup);

	/** The items this kind of pickup holds before anyone collects it. */
	static FInventoryStack DefaultItems(const AFGItemPickup* Pickup);

	/** Makes sure collecting this pickup will not destroy it. */
	static void KeepOnPickup(AFGItemPickup* Pickup);

	/** Server: gives a collected pickup its items back. */
	static void Refill(AFGItemPickup* Pickup, const FInventoryStack& Items);

	/** Server: empties a pickup that came back too early (for example from the save), so it counts as collected again. */
	static void Empty(AFGItemPickup* Pickup);

	/** Hides a collected pickup (mesh, glow, sound, collision), or shows it again. Safe to call every pass. */
	static void SetCollectedLook(AFGItemPickup* Pickup, bool bCollected);

	/** Server: keeps the object scanner's list of collected pickups in step, so it only points at artifacts that are there. */
	static void SetScannerCollected(UWorld* World, const AFGItemPickup* Pickup, bool bCollected);
	static void SetScannerCollected(UWorld* World, const FGuid& PickupGuid, bool bCollected);

	/** How many artifacts this session were taken off the save's "destroyed" lists (diagnostic). */
	static int32 NumRestoredFromSave();

	/** Set by the pickup hook: the items a pickup held right before it was collected. */
	static bool ConsumeLastPickedItems(const AFGItemPickup* Pickup, FInventoryStack& OutItems);

private:
	/** Removes every enabled kind of artifact from the save's "destroyed actors" lists that apply to this level. */
	static void StripDestroyedArtifacts(UFGSaveSession* Session, ULevel* Level, bool bIncludePersistentLists);
};
