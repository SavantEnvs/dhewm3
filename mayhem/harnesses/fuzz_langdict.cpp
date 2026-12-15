// .lang string tables via idLangDict::Load (common->GetLanguageDict / sys_lang).
#include "fuzz_env.h"
#include "idlib/LangDict.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	FuzzEnvSetFile("strings/fuzz.lang", data, size);
	try {
		idLangDict d;
		if (d.Load("strings/fuzz.lang", true)) {
			d.GetString("#str_00001");
			for (int i = 0; i < d.GetNumKeyVals(); i++) d.GetString(d.GetKeyVal(i)->key);
		}
	} catch (idException &) {
	}
	return 0;
}
