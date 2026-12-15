// Maya ASCII models via MA_Load (renderModelManager's .ma loader).
#include "fuzz_env.h"
#include "renderer/Model_ma.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	FuzzEnvSetFile("models/fuzz.ma", data, size);
	try {
		maModel_t *m = MA_Load("models/fuzz.ma");
		if (m) MA_Free(m);
	} catch (idException &) {
	}
	return 0;
}
