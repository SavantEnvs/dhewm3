// idParser: the lexer + C-like preprocessor (#define/#if/macros/$evalint) under every decl,
// material, script and GUI file. Entry: idParser::LoadMemory + ReadToken, as idDeclManager does.
#include "fuzz_env.h"
#include "idlib/Parser.h"
#include <stdlib.h>
#include <string.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	if (size < 2) return -1;
	// First two bytes choose the lexer flags (all real callers pick some subset).
	int flags = (data[0] | (data[1] << 8)) & ((1 << 14) - 1);
	data += 2; size -= 2;
	FuzzEnvSetFile(NULL, NULL, 0);  // #include finds nothing
	// LoadMemory keeps the pointer and expects a terminated buffer (ReadFile always adds one).
	char *buf = (char *)malloc(size + 1);
	memcpy(buf, data, size);
	buf[size] = 0;
	try {
		idParser p(flags);
		if (!p.LoadMemory(buf, (int)size, "fuzz.script")) { free(buf); return 0; }
		idToken tok;
		int n = 0;
		while (p.ReadToken(&tok) && n++ < 100000) {
			tok.GetIntValue();
			tok.GetFloatValue();
		}
	} catch (idException &) {
	}
	free(buf);
	return 0;
}
