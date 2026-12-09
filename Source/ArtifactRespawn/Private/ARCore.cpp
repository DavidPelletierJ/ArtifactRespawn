#include "ARCore.h"
#include "ArtifactRespawnModule.h"
#include "ARSubsystem.h"
#include "FGItemPickup.h"
#include "FGItemPickup_Spawnable.h"
#include "FGSaveSession.h"
#include "FGObjectReference.h"
#include "FGScannableSubsystem.h"
#include "FGCharacterPlayer.h"
#include "Resources/FGItemDescriptor.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Subsystem/SubsystemActorManager.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Patching/NativeHookManager.h"

namespace
{
	int32 GRestoredFromSave = 0;

	/** Items held by the pickup currently being collected (set before the pickup runs, read right after). */
	TWeakObjectPtr<const AFGItemPickup> GPickingUp;
	FInventoryStack GPickingUpItems;

	/** Somersloop = WAT1, Mercer Sphere = WAT2 (their names in the game files). */
	EARKind KindFromItem(const UClass* ItemClass)
	{
		if (!ItemClass)
		{
			return EARKind::None;
		}
		static const FName Somersloop(TEXT("Desc_WAT1_C"));
		static const FName MercerSphere(TEXT("Desc_WAT2_C"));
		const FName Name = ItemClass->GetFName();
		return Name == Somersloop ? EARKind::Somersloop : Name == MercerSphere ? EARKind::MercerSphere : EARKind::None;
	}

	/**
	 * Puts every part of a returned artifact back the way the map defines it. The Mercer Sphere's pickup animation
	 * shrinks its model to nothing and hides part of it, and the game never undoes that because it normally deletes a
	 * collected artifact. Logs each change, so a new kind of leftover is easy to spot.
	 */
	void RestoreDefaultLook(AFGItemPickup* Pickup)
	{
		TInlineComponentArray<USceneComponent*> Components(Pickup);
		for (USceneComponent* Component : Components)
		{
			const USceneComponent* Template = Component ? Cast<USceneComponent>(Component->GetArchetype()) : nullptr;
			if (!Template || Template->GetClass() != Component->GetClass())
			{
				continue;
			}
			TArray<FString> Changes;
			if (Component->IsVisible() != Template->IsVisible())
			{
				Changes.Add(FString::Printf(TEXT("visible %d"), Component->IsVisible()));
				Component->SetVisibility(Template->IsVisible());
			}
			if (Component->bHiddenInGame != Template->bHiddenInGame)
			{
				Changes.Add(FString::Printf(TEXT("hidden in game %d"), Component->bHiddenInGame));
				Component->SetHiddenInGame(Template->bHiddenInGame);
			}
			if (Component != Pickup->GetRootComponent()
				&& !Component->GetRelativeTransform().Equals(Template->GetRelativeTransform(), 0.01))
			{
				Changes.Add(FString::Printf(TEXT("moved to %s"), *Component->GetRelativeTransform().ToString()));
				Component->SetRelativeTransform(Template->GetRelativeTransform());
			}
			UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component);
			const UPrimitiveComponent* PrimitiveTemplate = Cast<UPrimitiveComponent>(Template);
			if (Primitive && PrimitiveTemplate)
			{
				for (int32 Index = 0; Index < Primitive->GetNumMaterials(); ++Index)
				{
					UMaterialInterface* Material = Primitive->GetMaterial(Index);
					UMaterialInterface* Default = PrimitiveTemplate->GetMaterial(Index);
					if (Material != Default && Material && Material->IsA<UMaterialInstanceDynamic>())
					{
						// Fade or dissolve effects run on a material copy: go back to the plain material.
						Changes.Add(FString::Printf(TEXT("material %d was %s"), Index, *Material->GetName()));
						Primitive->SetMaterial(Index, Default);
					}
				}
			}
			if (Changes.Num() > 0)
			{
				UE_LOG(LogArtifactRespawn, Log, TEXT("Restored %s on %s (%s): %s"), *Component->GetName(), *Pickup->GetName(),
					*Component->GetClass()->GetName(), *FString::Join(Changes, TEXT(", ")));
			}
		}
	}

	EARKind KindFromPickupClass(const UClass* PickupClass)
	{
		static const FName Somersloop(TEXT("BP_WAT1_C"));
		static const FName MercerSphere(TEXT("BP_WAT2_C"));
		for (const UClass* Class = PickupClass; Class; Class = Class->GetSuperClass())
		{
			if (Class->GetFName() == Somersloop)
			{
				return EARKind::Somersloop;
			}
			if (Class->GetFName() == MercerSphere)
			{
				return EARKind::MercerSphere;
			}
		}
		return EARKind::None;
	}

	bool IsAmbientComponent(const UActorComponent* Component)
	{
		// Glow particles and the artifact's hum (Wwise "Ak" components; we don't link the AkAudio module).
		return Component->IsA<UFXSystemComponent>() || Component->GetClass()->GetName().StartsWith(TEXT("Ak"));
	}
}

FInventoryStack FARCore::DefaultItems(const AFGItemPickup* Pickup)
{
	const AFGItemPickup* Archetype = Pickup ? Cast<AFGItemPickup>(Pickup->GetArchetype()) : nullptr;
	return Archetype ? Archetype->mPickupItems : FInventoryStack();
}

EARKind FARCore::GetKind(const AFGItemPickup* Pickup)
{
	if (!IsValid(Pickup) || Pickup->IsA<AFGItemPickup_Spawnable>())
	{
		return EARKind::None; // spawnable pickups are item stacks players dropped, not map artifacts
	}
	if (!Pickup->HasAnyFlags(RF_WasLoaded) && !Pickup->IsNetStartupActor())
	{
		return EARKind::None; // only artifacts that are part of the map
	}
	const EARKind FromItem = KindFromItem(Pickup->GetPickupItemClass());
	if (FromItem != EARKind::None)
	{
		return FromItem;
	}
	// Already collected (or an item we don't know): look at the kind of pickup and what it normally holds.
	static TMap<const UClass*, EARKind> ClassCache;
	if (const EARKind* Cached = ClassCache.Find(Pickup->GetClass()))
	{
		return *Cached;
	}
	EARKind Kind = KindFromPickupClass(Pickup->GetClass());
	if (Kind == EARKind::None)
	{
		Kind = KindFromItem(DefaultItems(Pickup).Item.GetItemClass());
	}
	ClassCache.Add(Pickup->GetClass(), Kind);
	return Kind;
}

const TCHAR* FARCore::KindName(EARKind Kind)
{
	switch (Kind)
	{
	case EARKind::Somersloop: return TEXT("Somersloop");
	case EARKind::MercerSphere: return TEXT("Mercer Sphere");
	default: return TEXT("none");
	}
}

FString FARCore::PickupKey(const AFGItemPickup* Pickup)
{
	const FGuid& Guid = Pickup->GetItemPickupGuid();
	return Guid.IsValid() ? Guid.ToString(EGuidFormats::Digits) : Pickup->GetPathName();
}

void FARCore::KeepOnPickup(AFGItemPickup* Pickup)
{
	Pickup->mDestroyOnPickup = false;
}

void FARCore::Refill(AFGItemPickup* Pickup, const FInventoryStack& Items)
{
	Pickup->mPickupItems = Items;
	Pickup->FlushNetDormancy();
	Pickup->ForceNetUpdate();
	Pickup->UpdateVisuals();
}

void FARCore::Empty(AFGItemPickup* Pickup)
{
	Refill(Pickup, FInventoryStack());
}

void FARCore::SetCollectedLook(AFGItemPickup* Pickup, bool bCollected)
{
	// The tag marks pickups we hid, so we only ever undo our own changes. Tags are not saved:
	// after a reload a collected artifact is simply hidden again.
	static const FName HiddenTag(TEXT("AR_Collected"));
	if (Pickup->ActorHasTag(HiddenTag) == bCollected)
	{
		return;
	}
	if (bCollected)
	{
		Pickup->Tags.AddUnique(HiddenTag);
	}
	else
	{
		Pickup->Tags.Remove(HiddenTag);
	}
	Pickup->SetActorHiddenInGame(bCollected);
	Pickup->SetActorEnableCollision(!bCollected);
	if (!bCollected)
	{
		// The pickup animation hides the artifact itself, and only the artifact's own redraw shows it again. The host
		// redraws it when it puts the items back, but a player who joined only hears that it's back, so redraw it here.
		Pickup->UpdateVisuals();
		RestoreDefaultLook(Pickup); // undoes the pickup animation, which ran wherever the artifact was seen collected
	}
	TInlineComponentArray<UActorComponent*> Components(Pickup);
	for (UActorComponent* Component : Components)
	{
		if (Component && IsAmbientComponent(Component))
		{
			if (bCollected)
			{
				Component->Deactivate();
			}
			else
			{
				Component->Activate(/*bReset*/ true);
			}
		}
	}
}

void FARCore::SetScannerCollected(UWorld* World, const FGuid& PickupGuid, bool bCollected)
{
	AFGScannableSubsystem* Scannable = World && PickupGuid.IsValid() ? AFGScannableSubsystem::Get(World) : nullptr;
	if (!Scannable)
	{
		return;
	}
	if (bCollected)
	{
		Scannable->mDestroyedPickups.Add(PickupGuid);
	}
	else
	{
		Scannable->mDestroyedPickups.Remove(PickupGuid);
	}
}

void FARCore::SetScannerCollected(UWorld* World, const AFGItemPickup* Pickup, bool bCollected)
{
	SetScannerCollected(World, Pickup->GetItemPickupGuid(), bCollected);
}

int32 FARCore::NumRestoredFromSave()
{
	return GRestoredFromSave;
}

bool FARCore::ConsumeLastPickedItems(const AFGItemPickup* Pickup, FInventoryStack& OutItems)
{
	if (GPickingUp.Get() != Pickup)
	{
		return false;
	}
	OutItems = GPickingUpItems;
	GPickingUp.Reset();
	return OutItems.HasItems();
}

void FARCore::StripDestroyedArtifacts(UFGSaveSession* Session, ULevel* Level, bool bIncludePersistentLists)
{
	UWorld* World = Level ? Level->GetWorld() : nullptr;
	if (!Session || !World)
	{
		return;
	}
	const FARSettings Settings = FARSettings::Read(World);
	if (!Settings.bSomersloops && !Settings.bMercerSpheres)
	{
		return;
	}

	// The actors are still alive at this point: the game is about to destroy everything on these lists.
	int32 RemovedSomersloops = 0;
	int32 RemovedMercerSpheres = 0;
	auto StripList = [World, &Settings, &RemovedSomersloops, &RemovedMercerSpheres](TArray<FObjectReferenceDisc>& List, bool bNameFilter)
	{
		List.RemoveAll([&](const FObjectReferenceDisc& Ref)
		{
			if (bNameFilter && !Ref.PathName.Contains(TEXT("WAT")))
			{
				return false; // cheap filter for the potentially huge legacy list
			}
			const AFGItemPickup* Pickup = Cast<AFGItemPickup>(Ref.Resolve(World));
			const EARKind Kind = Pickup ? GetKind(Pickup) : EARKind::None;
			if (!Settings.IsEnabled(Kind))
			{
				return false;
			}
			++(Kind == EARKind::Somersloop ? RemovedSomersloops : RemovedMercerSpheres);
			return true;
		});
	};

	if (TUniquePtr<FPerStreamingLevelSaveData>* LevelData = Session->mPerLevelDataMap.Find(UFGSaveSession::GetSaveLevelName(Level)))
	{
		if (LevelData->IsValid())
		{
			StripList((*LevelData)->DestroyedActors, false);
		}
	}
	if (bIncludePersistentLists)
	{
		StripList(Session->mPersistentAndRuntimeData.DestroyedActors, false);
		for (auto& LevelAndList : Session->mPersistentAndRuntimeData.LevelToDestroyedActorsMap)
		{
			StripList(LevelAndList.Value, false);
		}
	}
	StripList(Session->mUnresolvedWorldSaveData.DestroyedActors, true);

	const int32 Removed = RemovedSomersloops + RemovedMercerSpheres;
	if (Removed > 0)
	{
		GRestoredFromSave += Removed;
		UE_LOG(LogArtifactRespawn, Log, TEXT("Level %s: %d Somersloops and %d Mercer Spheres brought back from the save (%d so far this session)"),
			*UFGSaveSession::GetSaveLevelName(Level), RemovedSomersloops, RemovedMercerSpheres, GRestoredFromSave);
	}
}

void FARCore::InstallHooks()
{
	// Handlers are defined outside the macros: commas inside template arguments would break macro parsing.

	// A level streams in and the save system is about to destroy what was destroyed before: spare the artifacts.
	auto BeforeLoadDestroyActors = [](auto& Scope, UFGSaveSession* Self, ULevel* Level)
	{
		StripDestroyedArtifacts(Self, Level, Level && Level->IsPersistentLevel());
	};
	SUBSCRIBE_METHOD(UFGSaveSession::LoadDestroyActors, BeforeLoadDestroyActors);

	// Older saves keep destroyed actors in a separate "unresolved" list that is applied here.
	auto BeforeResolveLegacy = [](auto& Scope, UFGSaveSession* Self, ULevel* Level)
	{
		StripDestroyedArtifacts(Self, Level, false);
	};
	SUBSCRIBE_METHOD(UFGSaveSession::TryResolveLegacyDestroyedActors, BeforeResolveLegacy);

	// A player collects something. If it's a Somersloop or Mercer Sphere, keep the actor so it can come back.
	auto BeforePickUp = [](auto& Scope, AFGItemPickup* Self, AFGCharacterPlayer* ByCharacter)
	{
		if (GetKind(Self) != EARKind::None)
		{
			KeepOnPickup(Self);
			GPickingUp = Self;
			GPickingUpItems = Self->GetPickupItems();
		}
	};
	SUBSCRIBE_METHOD(AFGItemPickup::PickUpByCharacter, BeforePickUp);

	auto AfterPickUp = [](AFGItemPickup* Self, AFGCharacterPlayer* ByCharacter)
	{
		if (!IsValid(Self) || GetKind(Self) == EARKind::None || !Self->IsPickedUp())
		{
			return;
		}
		if (Self->HasAuthority())
		{
			// The game normally deletes a collected artifact, so it never tells players it's empty. We keep it, so
			// wake it up on the network: players who joined must hear it was collected, or they never see it come back.
			Self->FlushNetDormancy();
			Self->ForceNetUpdate();
		}
		SetCollectedLook(Self, true);
		UWorld* World = Self->GetWorld();
		USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
		if (AARSubsystem* Subsystem = Manager ? Manager->GetSubsystemActor<AARSubsystem>() : nullptr)
		{
			Subsystem->OnArtifactCollected(Self);
		}
	};
	SUBSCRIBE_METHOD_AFTER(AFGItemPickup::PickUpByCharacter, AfterPickUp);

	UE_LOG(LogArtifactRespawn, Log, TEXT("Somersloop and Mercer Sphere hooks installed"));
}
