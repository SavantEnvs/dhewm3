// See fuzz_env.h.
#include "fuzz_env.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "framework/CVarSystem.h"
#include "sys/sys_public.h"

static idList<char> g_file;  // current fuzz input (no terminator; ReadFile adds one)
static int g_warnings = 0;
static idStr g_name;     // the only path the file system serves ("" = none)

static bool Served(const char *name) { return name && g_name.Length() && idStr::Icmp(name, g_name) == 0; }

class idCommonFuzz : public idCommon {
public:
	virtual void Init(int, char **) {}
	virtual void Shutdown(void) {}
	virtual void Quit(void) {}
	virtual bool IsInitialized(void) const { return true; }
	virtual void Frame(void) {}
	virtual void GUIFrame(bool, bool) {}
	virtual void Async(void) {}
	virtual void StartupVariable(const char *, bool) {}
	virtual void InitTool(const toolFlag_t, const idDict *) {}
	virtual void ActivateTool(bool) {}
	virtual void WriteConfigToFile(const char *) {}
	virtual void WriteFlaggedCVarsToFile(const char *, int, const char *) {}
	virtual void BeginRedirect(char *, int, void (*)(const char *)) {}
	virtual void EndRedirect(void) {}
	virtual void SetRefreshOnPrint(bool) {}
	virtual void Printf(const char *fmt, ...) {}
	virtual void VPrintf(const char *fmt, va_list arg) {}
	virtual void DPrintf(const char *fmt, ...) {}
	virtual void Warning(const char *fmt, ...) { g_warnings++; }
	virtual void DWarning(const char *fmt, ...) {}
	virtual void PrintWarnings(void) {}
	virtual void ClearWarnings(const char *) {}
	virtual void Error(const char *fmt, ...) {
		char buf[1024];
		va_list ap;
		va_start(ap, fmt);
		idStr::vsnPrintf(buf, sizeof(buf), fmt, ap);
		va_end(ap);
		g_warnings++;
		throw idException(buf);
	}
	virtual void FatalError(const char *fmt, ...) {
		char buf[1024];
		va_list ap;
		va_start(ap, fmt);
		idStr::vsnPrintf(buf, sizeof(buf), fmt, ap);
		va_end(ap);
		g_warnings++;
		throw idException(buf);
	}
	virtual const idLangDict *GetLanguageDict(void) { return NULL; }
	virtual const char *KeysFromBinding(const char *) { return ""; }
	virtual const char *BindingFromKey(const char *) { return ""; }
	virtual int ButtonState(int) { return 0; }
	virtual int KeyState(int) { return 0; }
	virtual bool SetCallback(CallbackType, FunctionPointer, void *) { return false; }
	virtual bool GetAdditionalFunction(FunctionType, FunctionPointer *, void **) { return false; }
};

class idFileSystemFuzz : public idFileSystem {
public:
	virtual void Init(void) {}
	virtual void Restart(void) {}
	virtual void Shutdown(bool) {}
	virtual bool IsInitialized(void) const { return true; }
	virtual bool PerformingCopyFiles(void) const { return false; }
	virtual idModList *ListMods(void) { return NULL; }
	virtual void FreeModList(idModList *) {}
	virtual idFileList *ListFiles(const char *, const char *, bool, bool, const char *) { return NULL; }
	virtual idFileList *ListFilesTree(const char *, const char *, bool, const char *) { return NULL; }
	virtual void FreeFileList(idFileList *) {}
	virtual const char *OSPathToRelativePath(const char *p) { return p; }
	virtual const char *RelativePathToOSPath(const char *p, const char *) { return p; }
	virtual const char *BuildOSPath(const char *, const char *, const char *p) { return p; }
	virtual void CreateOSPath(const char *) {}
	virtual bool FileIsInPAK(const char *) { return false; }
	virtual void UpdatePureServerChecksums(void) {}
	virtual fsPureReply_t SetPureServerChecksums(const int[MAX_PURE_PAKS], int[MAX_PURE_PAKS]) { return PURE_OK; }
	virtual void GetPureServerChecksums(int[MAX_PURE_PAKS]) {}
	virtual void SetRestartChecksums(const int[MAX_PURE_PAKS]) {}
	virtual void ClearPureChecksums(void) {}
	// Like idFileSystemLocal::ReadFile: a Mem_Alloc'd copy with a NUL terminator, length returned.
	virtual int ReadFile(const char *name, void **buffer, ID_TIME_T *timestamp) {
		if (timestamp) *timestamp = 0;
		if (!Served(name)) { if (buffer) *buffer = NULL; if (timestamp) *timestamp = FILE_NOT_FOUND_TIMESTAMP; return -1; }
		if (!buffer) return g_file.Num();
		char *b = (char *)Mem_Alloc(g_file.Num() + 1);
		if (g_file.Num()) memcpy(b, g_file.Ptr(), g_file.Num());
		b[g_file.Num()] = 0;
		*buffer = b;
		return g_file.Num();
	}
	virtual void FreeFile(void *buffer) { Mem_Free(buffer); }
	virtual int WriteFile(const char *, const void *, int, const char *) { return -1; }
	virtual void RemoveFile(const char *) {}
	virtual idFile *OpenFileRead(const char *name, bool, const char *) {
		if (!Served(name)) return NULL;
		static const char empty[1] = {0};
		return new idFile_Memory(name, g_file.Num() ? (const char *)g_file.Ptr() : empty, g_file.Num());
	}
	virtual idFile *OpenFileWrite(const char *, const char *) { return NULL; }
	virtual idFile *OpenFileAppend(const char *, bool, const char *) { return NULL; }
	virtual idFile *OpenFileByMode(const char *name, fsMode_t mode) {
		return mode == FS_READ ? OpenFileRead(name, true, NULL) : NULL;
	}
	virtual idFile *OpenExplicitFileRead(const char *name) { return OpenFileRead(name, true, NULL); }
	virtual idFile *OpenExplicitFileWrite(const char *) { return NULL; }
	virtual void CloseFile(idFile *f) { delete f; }
	virtual void BackgroundDownload(backgroundDownload_t *) {}
	virtual void ResetReadCount(void) {}
	virtual int GetReadCount(void) { return 0; }
	virtual void AddToReadCount(int) {}
	virtual void FindDLL(const char *, char dllPath[MAX_OSPATH]) { dllPath[0] = 0; }
	virtual void ClearDirCache(void) {}
	virtual bool HasD3XP(void) { return false; }
	virtual bool RunningD3XP(void) { return false; }
	virtual void CopyFile(const char *, const char *) {}
	virtual int ValidateDownloadPakForChecksum(int, char path[MAX_STRING_CHARS]) { return 0; }
	virtual idFile *MakeTemporaryFile(void) { return NULL; }
	virtual int AddZipFile(const char *) { return 0; }
	virtual findFile_t FindFile(const char *name, bool) { return Served(name) ? FIND_YES : FIND_NO; }
	virtual int GetNumMaps() { return 0; }
	virtual const idDict *GetMapDecl(int) { return NULL; }
	virtual void FindMapScreenshot(const char *, char *buf, int len) { if (len > 0) buf[0] = 0; }
	virtual bool FilenameCompare(const char *s1, const char *s2) const { return idStr::Icmp(s1, s2) != 0; }
};

static idCommonFuzz g_common;
static idFileSystemFuzz g_fileSystem;

// Engine globals the linked sources reference.
idCommon *common = &g_common;
idFileSystem *fileSystem = &g_fileSystem;
idCVarSystem *cvarSystem = NULL;
idCVar *idCVar::staticVars = NULL;

void FuzzEnvInit(void) {
	static bool done = false;
	if (done) return;
	done = true;
	idLib::common = &g_common;
	idLib::fileSystem = &g_fileSystem;
	idLib::cvarSystem = NULL;
	idLib::sys = NULL;
	idLib::Init();
}

void FuzzEnvSetFile(const char *name, const uint8_t *data, size_t size) {
	g_name = name ? name : "";
	g_file.SetNum((int)size, false);
	if (size) memcpy(g_file.Ptr(), data, size);
	g_warnings = 0;
}

int FuzzEnvWarnings(void) { return g_warnings; }

// sys/ functions referenced by linked framework code on paths the harnesses don't take
// (idFile_Permanent: real files are never opened, the stub file system serves memory files).
ID_TIME_T Sys_FileTimeStamp(FILE *) { return 0; }
