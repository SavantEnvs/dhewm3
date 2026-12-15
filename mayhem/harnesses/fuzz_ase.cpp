// ASCII Scene Export models via ASE_Load (renderModelManager's .ase loader).
#include "fuzz_env.h"
#include "renderer/Model_ase.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	FuzzEnvSetFile("models/fuzz.ase", data, size);
	try {
		aseModel_t *m = ASE_Load("models/fuzz.ase");
		if (m) ASE_Free(m);
	} catch (idException &) {
	}
	return 0;
}
