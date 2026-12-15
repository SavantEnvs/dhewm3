// .map files (entities, brushDef3, patchDef2/3, Q3 brushes, epairs) via idMapFile::Parse, which dmap,
// the editor and the game's map loader all use; the input is served as "maps/fuzz.map".
#include "fuzz_env.h"
#include "idlib/MapFile.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	FuzzEnvSetFile("maps/fuzz.map", data, size);
	try {
		idMapFile map;
		if (map.Parse("maps/fuzz.map")) {
			map.GetGeometryCRC();
			for (int i = 0; i < map.GetNumEntities(); i++) {
				idMapEntity *e = map.GetEntity(i);
				e->epairs.GetString("classname");
				e->GetGeometryCRC();
			}
			map.RemovePrimitiveData();
		}
	} catch (idException &) {
	}
	return 0;
}
