#ifndef FILE_STORAGE_H
#define FILE_STORAGE_H

#include "library.h"

enum RecoveryNote
{
	RecoveryNone = 0,
	RecoveryFinished = 1,
	RecoveryDiscarded = 2
};

bool libraryLoad(Library *library, const char *directory, RecoveryNote *note, char *error);
bool librarySave(const Library *library, const char *directory, int *replaced, char *error);
void libraryDropSave(const char *directory);

#endif
