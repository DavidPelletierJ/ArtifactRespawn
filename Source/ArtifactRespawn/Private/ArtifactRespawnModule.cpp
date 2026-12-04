#include "ArtifactRespawnModule.h"
#include "ARCore.h"

DEFINE_LOG_CATEGORY(LogArtifactRespawn);

void FArtifactRespawnModule::StartupModule()
{
	// SML native hooks only work in the packaged game, not in the editor.
#if !WITH_EDITOR
	FARCore::InstallHooks();
#endif
}

void FArtifactRespawnModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FArtifactRespawnModule, ArtifactRespawn)
