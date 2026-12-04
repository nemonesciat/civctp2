#include "c3.h"
#include "slicif.h"
#include "CivPaths.h"
#include "c3errors.h"
#include "StrDB.h"
#include "aibench.h"        // scentest_SlicError
#include "c3files.h"        // c3files_PathIsValid

extern CivPaths *g_civPaths;
extern StringDB *g_theStringDB;

int slicif_find_file(char *filename, char *fullpath)
{
	if (g_civPaths->FindFile(C3DIR_GAMEDATA, filename, fullpath, true))
		return 1;

	// Not in the game data: a path relative to the working directory, as
	// for a scenario test script (see aibench.h)
	if (c3files_PathIsValid(filename))
	{
		strcpy(fullpath, filename);
		return 1;
	}

	char message[_MAX_PATH + 64];
	snprintf(message, sizeof(message), "'%s' not found in asset tree.", filename);
	if (!scentest_SlicError(message))
	{
		c3errors_ErrorDialog("Paths", "%s", message);
	}
	return 0;
}

void slicif_report_error(char *s)
{
	if (!scentest_SlicError(s))
	{
		c3errors_ErrorDialog("SLIC", s);
	}
}

int slicif_is_valid_string(char *s)
{
	return g_theStringDB->GetNameStr(s) != NULL;
}
