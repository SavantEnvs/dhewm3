// Console / command-line tokenizer (idCmdArgs::TokenizeString, fixed 64-arg / 2048-byte buffer) as
// used for every console command, +set argument and network command, plus the idDict/idStr helpers
// the tokens are fed to.
#include "fuzz_env.h"
#include "idlib/CmdArgs.h"
#include "idlib/Dict.h"
#include <stdlib.h>
#include <string.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	if (size < 1) return -1;
	bool keep = data[0] & 1;
	// Console text is a C string: stop at the first NUL like every caller's buffer does.
	char *c = (char *)malloc(size);
	memcpy(c, data + 1, size - 1);
	c[size - 1] = 0;
	idStr text = c;
	free(c);
	try {
		idCmdArgs args(text.c_str(), keep);
		idStr joined = args.Args(0, -1, true);
		idCmdArgs again(joined.c_str(), keep);
		idDict d;
		for (int i = 0; i + 1 < args.Argc(); i += 2) d.Set(args.Argv(i), args.Argv(i + 1));
		for (int i = 0; i < args.Argc(); i++) {
			idStr s = args.Argv(i);
			s.RemoveColors();
			s.StripFileExtension();
			s.BackSlashesToSlashes();
			s.StripPath();
			d.GetInt(args.Argv(i));
		}
		args.AppendArg(text.c_str());
	} catch (idException &) {
	}
	return 0;
}
