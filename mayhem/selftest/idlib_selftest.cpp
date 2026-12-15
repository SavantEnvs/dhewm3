// Known-answer self-test for the dhewm3 code the fuzz harnesses reach (dhewm3 ships no unit tests).
// Each CHECK asserts a concrete value; mayhem/test.sh counts the "PASS"/"FAIL" lines.
#include <stdio.h>
#include <string.h>

#include "fuzz_env.h"
#include "idlib/Parser.h"
#include "idlib/MapFile.h"
#include "idlib/CmdArgs.h"
#include "idlib/LangDict.h"
#include "idlib/BitMsg.h"
#include "idlib/Dict.h"
#include "framework/Compressor.h"
#include "renderer/Model_ase.h"

static int passed = 0, failed = 0;

#define CHECK(name, cond)                                   \
	do {                                                    \
		bool ok_ = false;                                   \
		try { ok_ = (cond); } catch (idException &e_) { printf("  exception: %s\n", e_.error); ok_ = false; } \
		printf("%s %s\n", ok_ ? "PASS" : "FAIL", name);     \
		if (ok_) passed++; else failed++;                   \
	} while (0)

static void SetFile(const char *name, const char *text) {
	FuzzEnvSetFile(name, (const uint8_t *)text, strlen(text));
}

static bool TestIsoToUtf8() {
	char out[16];
	if (!D3_ISO8859_1toUTF8("caf\xe9", out, sizeof(out))) return false;
	return strcmp(out, "caf\xc3\xa9") == 0;
}

static bool TestIsoToUtf8Short() {
	char out[5];  // "caf" + 2-byte e-acute + NUL needs 6
	return D3_ISO8859_1toUTF8("caf\xe9", out, sizeof(out)) == NULL;
}

static bool TestUtf8ToIso() {
	char out[16];
	D3_UTF8toISO8859_1("na\xc3\xafve \xe2\x82\xac", out, sizeof(out), '?');
	return strcmp(out, "na\xefve ?") == 0;
}

static bool TestCountCodepoints() {
	return D3_UTF8CountCodepoints("a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80") == 4;
}

static bool TestParser() {
	const char *src = "#define TWO 2\n#define ADD(a,b) ((a)+(b))\nvalue ADD(TWO, 40) \"str\" $evalint(6*7)\n";
	idParser p(LEXFL_NOFATALERRORS);
	if (!p.LoadMemory(src, strlen(src), "selftest")) return false;
	idStr all;
	idToken t;
	while (p.ReadToken(&t)) { all += t; all += " "; }
	return all == "value ( ( 2 ) + ( 40 ) ) str 42 ";
}

static bool TestParserIfdef() {
	const char *src = "#define A\n#ifdef A\nyes\n#else\nno\n#endif\n#if 3 > 4\nbad\n#endif\nend";
	idParser p(LEXFL_NOFATALERRORS);
	p.LoadMemory(src, strlen(src), "selftest");
	idStr all;
	idToken t;
	while (p.ReadToken(&t)) { all += t; all += " "; }
	return all == "yes end ";
}

static bool TestMapFile() {
	SetFile("maps/t.map",
	        "Version 2\n"
	        "{\n\"classname\" \"worldspawn\"\n\"message\" \"hi\"\n"
	        " {\n brushDef3\n {\n"
	        "  ( 0 0 1 -64 ) ( ( 0.03125 0 0 ) ( 0 0.03125 0 ) ) \"textures/a\" 0 0 0\n"
	        "  ( 0 0 -1 -64 ) ( ( 0.03125 0 0 ) ( 0 0.03125 0 ) ) \"textures/a\" 0 0 0\n"
	        "  ( 1 0 0 -64 ) ( ( 0.03125 0 0 ) ( 0 0.03125 0 ) ) \"textures/b\" 0 0 0\n"
	        " }\n }\n}\n"
	        "{\n\"classname\" \"light\"\n\"origin\" \"1 2 3\"\n}\n");
	idMapFile m;
	if (!m.Parse("maps/t.map")) return false;
	if (m.GetNumEntities() != 2) return false;
	idMapEntity *w = m.GetEntity(0);
	if (idStr::Cmp(w->epairs.GetString("message"), "hi") != 0) return false;
	if (w->GetNumPrimitives() != 1) return false;
	idMapPrimitive *pr = w->GetPrimitive(0);
	if (pr->GetType() != idMapPrimitive::TYPE_BRUSH) return false;
	if (static_cast<idMapBrush *>(pr)->GetNumSides() != 3) return false;
	idVec3 o = m.GetEntity(1)->epairs.GetVector("origin");
	return o.x == 1 && o.y == 2 && o.z == 3;
}

static bool TestCmdArgs() {
	idCmdArgs a("set  com_name \"Doom 3\" // comment", false);
	return a.Argc() == 3 && idStr::Cmp(a.Argv(0), "set") == 0 && idStr::Cmp(a.Argv(2), "Doom 3") == 0 &&
	       idStr::Cmp(a.Args(), "com_name Doom 3") == 0;
}

static bool TestLangDict() {
	SetFile("strings/t.lang", "{\n\"#str_00001\" \"Hello\"\n\"#str_00002\" \"World\"\n}\n");
	idLangDict d;
	if (!d.Load("strings/t.lang", true)) return false;
	return d.GetNumKeyVals() == 2 && idStr::Cmp(d.GetString("#str_00002"), "World") == 0;
}

static bool RoundTrip(idCompressor *(*alloc)(void)) {
	char text[2048];
	for (int i = 0; i < (int)sizeof(text); i++) text[i] = "the quick brown fox "[i % 20] + (i / 512);
	idFile_Memory w("w");
	idCompressor *c = alloc();
	c->Init(&w, true, 8);
	c->Write(text, sizeof(text));
	c->FinishCompress();
	delete c;
	idFile_Memory r("r", w.GetDataPtr(), w.Length());
	c = alloc();
	c->Init(&r, false, 8);
	char back[sizeof(text)];
	int n = c->Read(back, sizeof(back));
	delete c;
	return n == (int)sizeof(text) && memcmp(text, back, sizeof(text)) == 0;
}

static bool TestBitMsg() {
	byte buf[256];
	idBitMsg m;
	m.Init(buf, sizeof(buf));
	m.WriteInt(-12345);
	m.WriteBits(5, 3);
	m.WriteString("hello");
	idDict d;
	d.Set("k", "v");
	m.WriteDeltaDict(d, NULL);
	m.BeginReading();
	char s[32];
	idDict d2;
	return m.ReadInt() == -12345 && m.ReadBits(3) == 5 && m.ReadString(s, sizeof(s)) == 5 &&
	       strcmp(s, "hello") == 0 && m.ReadDeltaDict(d2, NULL) &&
	       idStr::Cmp(d2.GetString("k"), "v") == 0;
}

static bool TestAse() {
	SetFile("models/t.ase",
	        "*3DSMAX_ASCIIEXPORT 200\n"
	        "*GEOMOBJECT {\n *NODE_NAME \"box\"\n *MESH {\n"
	        "  *MESH_NUMVERTEX 3\n  *MESH_NUMFACES 1\n"
	        "  *MESH_VERTEX_LIST {\n   *MESH_VERTEX 0 0.0 0.0 0.0\n   *MESH_VERTEX 1 1.0 0.0 0.0\n"
	        "   *MESH_VERTEX 2 0.0 1.0 0.0\n  }\n"
	        "  *MESH_FACE_LIST {\n   *MESH_FACE 0: A: 0 B: 1 C: 2 AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 0 *MESH_MTLID 0\n  }\n"
	        " }\n}\n");
	aseModel_t *m = ASE_Load("models/t.ase");
	if (!m) return false;
	bool ok = m->objects.Num() == 1 && idStr::Cmp(m->objects[0]->name, "\"box\"") == 0 &&
	          m->objects[0]->mesh.numVertexes == 3 && m->objects[0]->mesh.numFaces == 1 &&
	          m->objects[0]->mesh.vertexes[1].x == 1.0f;
	if (!ok) {
		printf("  ase: objects=%d", m->objects.Num());
		if (m->objects.Num()) printf(" name=%s nv=%d nf=%d", m->objects[0]->name, m->objects[0]->mesh.numVertexes, m->objects[0]->mesh.numFaces);
		printf("\n");
	}
	ASE_Free(m);
	return ok;
}

int main() {
	FuzzEnvInit();
	CHECK("iso8859_1_to_utf8", TestIsoToUtf8());
	CHECK("iso8859_1_to_utf8_short_buffer", TestIsoToUtf8Short());
	CHECK("utf8_to_iso8859_1", TestUtf8ToIso());
	CHECK("utf8_count_codepoints", TestCountCodepoints());
	CHECK("parser_macros_evalint", TestParser());
	CHECK("parser_ifdef_if", TestParserIfdef());
	CHECK("mapfile_parse", TestMapFile());
	CHECK("cmdargs_tokenize", TestCmdArgs());
	CHECK("langdict_load", TestLangDict());
	CHECK("compressor_lzss", RoundTrip(idCompressor::AllocLZSS));
	CHECK("compressor_huffman", RoundTrip(idCompressor::AllocHuffman));
	CHECK("compressor_arithmetic", RoundTrip(idCompressor::AllocArithmetic));
	CHECK("compressor_lzw", RoundTrip(idCompressor::AllocLZW));
	CHECK("bitmsg_roundtrip", TestBitMsg());
	CHECK("ase_load", TestAse());
	printf("SUMMARY passed=%d failed=%d\n", passed, failed);
	return failed ? 1 : 0;
}
