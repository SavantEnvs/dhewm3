// Minimal engine environment for the dhewm3 fuzz harnesses.
//
// The full engine cannot start without the proprietary Doom 3 game data, so the harnesses link the
// real idlib (and individual framework/renderer sources) against:
//   * a stub idCommon whose Error()/FatalError() throw idException (the engine's own error path:
//     idCommonLocal::Error longjmps back to the main loop; throwing is the closest standalone form),
//   * an in-memory idFileSystem that serves the current fuzz input for every read.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "sys/platform.h"
#include "idlib/Lib.h"
#include "idlib/Str.h"
#include "framework/Common.h"
#include "framework/FileSystem.h"
#include "framework/File.h"

// Initialise idLib once (idempotent).
void FuzzEnvInit(void);

// Make `data`/`size` the content of the one file `name` the stub file system serves; every other
// path (e.g. an #include) is "not found". NULL serves nothing.
void FuzzEnvSetFile(const char *name, const uint8_t *data, size_t size);

// Number of idCommon::Warning()/Error() calls since the last FuzzEnvSetFile().
int FuzzEnvWarnings(void);
