#include "ARModules.h"
#include "ARSubsystem.h"
#include "ArtifactRespawnModule.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/ConfigPropertyBool.h"
#include "Configuration/Properties/WidgetExtension/CP_Integer.h"
#include "Configuration/Properties/WidgetExtension/CP_Section.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "ArtifactRespawn"

namespace
{
	const TCHAR* ModReference = TEXT("ArtifactRespawn");

	const TCHAR* RespawnTimeKey = TEXT("RespawnTimeMinutes");
	const TCHAR* SomersloopsKey = TEXT("EnableSomersloops");
	const TCHAR* MercerSpheresKey = TEXT("EnableMercerSpheres");

	constexpr int32 DefaultRespawnMinutes = 60;
	constexpr int32 MinRespawnMinutes = 1;
	constexpr int32 MaxRespawnMinutes = 600;
}

FARSettings FARSettings::Read(const UObject* WorldContext)
{
	FARSettings Settings;
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UConfigManager* ConfigManager = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	if (!ConfigManager)
	{
		return Settings;
	}
	FConfigId ConfigId;
	ConfigId.ModReference = ModReference;
	const UConfigPropertySection* Root = ConfigManager->GetConfigurationRootSection(ConfigId);
	if (!Root)
	{
		return Settings;
	}
	if (const UConfigPropertyInteger* Minutes = Cast<UConfigPropertyInteger>(Root->SectionProperties.FindRef(RespawnTimeKey)))
	{
		Settings.RespawnMinutes = FMath::Clamp(Minutes->Value, MinRespawnMinutes, MaxRespawnMinutes);
	}
	if (const UConfigPropertyBool* Somersloops = Cast<UConfigPropertyBool>(Root->SectionProperties.FindRef(SomersloopsKey)))
	{
		Settings.bSomersloops = Somersloops->Value;
	}
	if (const UConfigPropertyBool* MercerSpheres = Cast<UConfigPropertyBool>(Root->SectionProperties.FindRef(MercerSpheresKey)))
	{
		Settings.bMercerSpheres = MercerSpheres->Value;
	}
	return Settings;
}

UARModConfiguration::UARModConfiguration()
{
	ConfigId.ModReference = ModReference;
	DisplayName = LOCTEXT("ConfigName", "Somersloop & Mercer Sphere Respawn");
	Description = LOCTEXT("ConfigDescription", "How long collected Somersloops and Mercer Spheres take to come back, and which of them do.");
}

UARGameInstanceModule::UARGameInstanceModule()
{
	bRootModule = true;
	ModConfigurations.Add(UARModConfiguration::StaticClass());
}

void UARGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	// The settings are registered during INITIALIZATION (in Super), so they must exist by then.
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		BuildConfiguration();
	}
	Super::DispatchLifecycleEvent(Phase);
}

void UARGameInstanceModule::BuildConfiguration()
{
	UARModConfiguration* Config = GetMutableDefault<UARModConfiguration>();
	if (Config->RootSection)
	{
		return;
	}

	// SML's Blueprint property classes carry the menu widgets. Fall back to the plain classes if they ever move.
	UClass* SectionClass = LoadClass<UConfigPropertySection>(nullptr,
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertySection.BP_ConfigPropertySection_C"));
	UClass* IntegerClass = LoadClass<UConfigPropertyInteger>(nullptr,
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertyInteger.BP_ConfigPropertyInteger_C"));
	UClass* BoolClass = LoadClass<UConfigPropertyBool>(nullptr,
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertyBool.BP_ConfigPropertyBool_C"));
	if (!SectionClass || !IntegerClass || !BoolClass)
	{
		UE_LOG(LogArtifactRespawn, Warning, TEXT("SML config property classes not found; using plain ones (section: %s, integer: %s, bool: %s)"),
			SectionClass ? TEXT("ok") : TEXT("missing"), IntegerClass ? TEXT("ok") : TEXT("missing"), BoolClass ? TEXT("ok") : TEXT("missing"));
	}

	UConfigPropertySection* Root = NewObject<UConfigPropertySection>(Config,
		SectionClass ? SectionClass : UConfigPropertySection::StaticClass(), TEXT("RootSection"));
	// SML's classes default to one wide row that can only be edited from the main menu. We want a list that also works
	// from the pause menu (the settings are read again on every check).
	Root->bRequiresWorldReload = false;
	if (UCP_Section* Section = Cast<UCP_Section>(Root))
	{
		Section->WidgetType = ECP_SectionWidgetType::CPS_Vertical;
	}

	UConfigPropertyInteger* Minutes = NewObject<UConfigPropertyInteger>(Root,
		IntegerClass ? IntegerClass : UConfigPropertyInteger::StaticClass(), RespawnTimeKey);
	Minutes->DisplayName = LOCTEXT("RespawnTimeName", "Respawn time (minutes)");
	Minutes->Tooltip = LOCTEXT("RespawnTimeTooltip",
		"Minutes of play time before a collected Somersloop or Mercer Sphere comes back where it was.\n"
		"Changes apply right away, also to ones that are already waiting to come back.");
	Minutes->bRequiresWorldReload = false;
	Minutes->DefaultValue = DefaultRespawnMinutes;
	Minutes->Value = DefaultRespawnMinutes;
	if (UCP_Integer* Slider = Cast<UCP_Integer>(Minutes))
	{
		Slider->WidgetType = ECP_IntegerWidgetType::CPI_Slider;
		Slider->MinValue = MinRespawnMinutes;
		Slider->MaxValue = MaxRespawnMinutes;
	}
	Root->SectionProperties.Add(RespawnTimeKey, Minutes);

	auto AddCheckbox = [Root, BoolClass](const TCHAR* Key, const FText& Name, const FText& Tooltip)
	{
		UConfigPropertyBool* Checkbox = NewObject<UConfigPropertyBool>(Root,
			BoolClass ? BoolClass : UConfigPropertyBool::StaticClass(), Key);
		Checkbox->DisplayName = Name;
		Checkbox->Tooltip = Tooltip;
		Checkbox->bRequiresWorldReload = false;
		Checkbox->DefaultValue = true;
		Checkbox->Value = true;
		Root->SectionProperties.Add(Key, Checkbox);
	};
	AddCheckbox(SomersloopsKey,
		LOCTEXT("SomersloopsName", "Respawn Somersloops"),
		LOCTEXT("SomersloopsTooltip",
			"When on, collected Somersloops come back after the respawn time, and ones collected before this mod "
			"come back the next time the save loads.\nWhen off, collected Somersloops stay gone."));
	AddCheckbox(MercerSpheresKey,
		LOCTEXT("MercerSpheresName", "Respawn Mercer Spheres"),
		LOCTEXT("MercerSpheresTooltip",
			"When on, collected Mercer Spheres come back after the respawn time, and ones collected before this mod "
			"come back the next time the save loads.\nWhen off, collected Mercer Spheres stay gone."));

	Config->RootSection = Root;
}

UARGameWorldModule::UARGameWorldModule()
{
	bRootModule = true;
	ModSubsystems.Add(AARSubsystem::StaticClass());
}

#undef LOCTEXT_NAMESPACE
