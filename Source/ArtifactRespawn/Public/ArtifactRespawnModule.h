#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

ARTIFACTRESPAWN_API DECLARE_LOG_CATEGORY_EXTERN(LogArtifactRespawn, Log, All);

class FArtifactRespawnModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
