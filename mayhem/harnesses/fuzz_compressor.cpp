// idCompressor decoders (Huffman, Arithmetic, LZSS, LZSS word-aligned, LZW, run-length, bit
// stream) used for demo files and network/savegame streams. Input layout:
//   byte 0      decoder (scaled into 9 equal ranges), as the demo header's compressor byte does in
//               idDemoFile::OpenForReading
//   bytes 1..2  little-endian number of decompressed bytes the reader asks for
//   rest        the compressed stream
// The engine never drains a compressor "until it stops": idDemoFile reads exactly the sizes the
// demo's records declare, so the harness reads the declared length (in record-sized chunks) too.
#include "fuzz_env.h"
#include "framework/Compressor.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	FuzzEnvInit();
	if (size < 3) return -1;
	idCompressor *c;
	switch (data[0] * 9 / 256) {
	case 0: c = idCompressor::AllocNoCompression(); break;
	case 1: c = idCompressor::AllocBitStream(); break;
	case 2: c = idCompressor::AllocRunLength(); break;
	case 3: c = idCompressor::AllocRunLength_ZeroBased(); break;
	case 4: c = idCompressor::AllocHuffman(); break;
	case 5: c = idCompressor::AllocArithmetic(); break;
	case 6: c = idCompressor::AllocLZSS(); break;
	case 7: c = idCompressor::AllocLZSS_WordAligned(); break;
	default: c = idCompressor::AllocLZW(); break;
	}
	int want = data[1] | (data[2] << 8);
	idFile_Memory f("fuzz.demo", (const char *)data + 3, (int)size - 3);
	try {
		c->Init(&f, false, 8);
		static byte out[1024];
		int total = 0;
		while (total < want) {
			int chunk = Min(want - total, (int)sizeof(out));
			int n = c->Read(out, chunk);
			if (n <= 0) break;
			total += n;
		}
	} catch (idException &) {
	}
	delete c;
	return 0;
}
