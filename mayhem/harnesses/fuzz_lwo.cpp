// LightWave LWO2/LWOB binary models via lwGetObject (renderModelManager's .lwo loader).
#include "fuzz_env.h"
#include "renderer/Model_lwo.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	FuzzEnvSetFile("models/fuzz.lwo", data, size);
	try {
		unsigned int failID = 0;
		int failpos = 0;
		lwObject *o = lwGetObject("models/fuzz.lwo", &failID, &failpos);
		if (o) lwFreeObject(o);
	} catch (idException &) {
	}
	return 0;
}
