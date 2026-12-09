#ifndef FILE_STORAGE_H
#define FILE_STORAGE_H

#include "library.h"

/* What libraryLoad did with a save journal it found; note may be null. */
enum RecoveryNote
{
	RecoveryNone = 0,
	RecoveryFinished = 1,
	RecoveryDiscarded = 2
};

bool libraryLoad(Library *library, const char *directory, RecoveryNote *note, char *error);
/* Writes books.bin and readers.bin via a redo journal; *replaced (0..2) tracks partial writes. */
bool librarySave(const Library *library, const char *directory, int *replaced, char *error);
/* Removes the journal and temporary files of a failed save that replaced no table. */
void libraryDropSave(const char *directory);

#endif /* FILE_STORAGE_H */
