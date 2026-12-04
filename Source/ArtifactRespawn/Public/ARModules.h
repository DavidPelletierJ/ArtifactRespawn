#pragma once

#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "ARModules.generated.h"

/** The two kinds of alien artifact this mod respawns. */
enum class EARKind : uint8
{
	None,
	Somersloop,
	MercerSphere,
};

/** The mod's settings, as read from the Mods menu. */
struct ARTIFACTRESPAWN_API FARSettings
{
	int32 RespawnMinutes = 60;
	bool bSomersloops = true;
	bool bMercerSpheres = true;

	bool IsEnabled(EARKind Kind) const
	{
		return (Kind == EARKind::Somersloop && bSomersloops) || (Kind == EARKind::MercerSphere && bMercerSpheres);
	}

	/** Reads the current values. Falls back to the defaults if the settings can't be found. */
	static FARSettings Read(const UObject* WorldContext);
};

/**
 * The mod's settings in the Mods menu. Built in C++ (see UARGameInstanceModule::BuildConfiguration),
 * so the mod needs no editor-made Blueprint assets.
 */
UCLASS()
class ARTIFACTRESPAWN_API UARModConfiguration : public UModConfiguration
{
	GENERATED_BODY()
public:
	UARModConfiguration();
};

/** Root game instance module: registers the settings. Found by SML automatically because bRootModule is set. */
UCLASS()
class ARTIFACTRESPAWN_API UARGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()
public:
	UARGameInstanceModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

private:
	/** Fills in the settings using SML's own property classes, so they get SML's slider and checkbox widgets. */
	static void BuildConfiguration();
};

/** Root game world module: spawns the respawn subsystem in every game world. */
UCLASS()
class ARTIFACTRESPAWN_API UARGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()
public:
	UARGameWorldModule();
};
