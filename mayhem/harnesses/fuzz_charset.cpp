// Charset converters exported by idlib/Str.h: D3_ISO8859_1toUTF8, D3_UTF8toISO8859_1,
// D3_UTF8CountCodepoints (upstream fix 88f7b8c07e: off-by-one write in D3_ISO8859_1toUTF8 when the
// output buffer is short). The first byte is the output buffer length; the buffer is a heap buffer
// of exactly that size so ASan sees any write past it.
#include "fuzz_env.h"
#include <stdlib.h>
#include <string.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	if (size < 2) return -1;
	int outLen = data[0] ? data[0] : 1;
	char invalid = (char)data[1];
	data += 2; size -= 2;
	char *in = (char *)malloc(size + 1);
	memcpy(in, data, size);
	in[size] = 0;
	char *out = (char *)malloc(outLen);
	D3_ISO8859_1toUTF8(in, out, outLen);
	D3_UTF8toISO8859_1(in, out, outLen, invalid);
	D3_UTF8CountCodepoints(in);
	D3_UTF8CountCodepoints(in, size / 2);
	free(out);
	free(in);
	return 0;
}
