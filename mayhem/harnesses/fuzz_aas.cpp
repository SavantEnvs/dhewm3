// .aas area-awareness navigation files via idAASFileLocal::Load, the loader idAASFileManager::LoadAAS
// runs for every map the game loads (settings, planes, vertices, edges, faces, areas, nodes,
// portals, clusters, reachabilities). The input is served as "maps/fuzz.aas48"; the map CRC check
// is off (0), as when the manager loads without a map file CRC.
#include "fuzz_env.h"
#include "tools/compilers/aas/AASFile_local.h"

// Referenced only by idAASSettings::FromDict (the AAS compiler's entityDef lookup), never by Load.
class idDeclManager;
idDeclManager *declManager = NULL;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	FuzzEnvSetFile("maps/fuzz.aas48", data, size);
	try {
		idAASFileLocal *f = new idAASFileLocal;
		if (f->Load(idStr("maps/fuzz.aas48"), 0)) {
			f->MemorySize();
		}
		delete f;
	} catch (idException &) {
	}
	return 0;
}
