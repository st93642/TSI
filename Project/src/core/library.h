#ifndef LIBRARY_H
#define LIBRARY_H

#include "dataTypes.h"

#include <cstddef>
#include <cstdint>

struct Library
{
	Book books[MAX_BOOKS];
	size_t bookCount;
	Reader readers[MAX_READERS];
	size_t readerCount;
};

struct BookView
{
	size_t indexes[MAX_BOOKS];
	size_t count;
	BookFilter filter;
	BookSortKey sortKey;
	bool descending;

	BookView() : indexes{}, count(0), filter{}, sortKey(SortByTitle), descending(false) {}
};

struct ReaderView
{
	size_t indexes[MAX_READERS];
	size_t count;
	ReaderFilter filter;
	ReaderSortKey sortKey;
	bool descending;

	ReaderView() : indexes{}, count(0), filter{}, sortKey(ReaderSortBySurname), descending(false) {}
};

extern const char *const GENRE_NAMES[GENRE_COUNT];

bool libraryCheckIsbn(const char *isbn, char *error);
bool libraryCheckBookTitle(const char *title, char *error);

bool libraryAddBook(Library *library, const Book *book, char *error);
bool libraryEditBook(Library *library, const Book *book, char *error);
/* nullptr when the delete is allowed, otherwise the reason to show. */
const char *libraryBookDeleteRefusal(const Library *library, const char *isbn);
const char *libraryShownBookDeleteRefusal(const Library *library, const BookFilter *filter);
bool libraryDeleteBook(Library *library, const char *isbn, char *error);
bool libraryDeleteShown(Library *library, const BookFilter *filter, char *error);

void libraryRefreshView(const Library *library, BookView *view);
void libraryRefreshView(const Library *library, ReaderView *view);
void libraryStatistics(const Library *library, LibraryStatistics *out);

const Book *libraryBookByIsbn(const Library *library, const char *isbn);

enum BookDeleteKey
{
	BookDeleteByIsbn = 0,
	BookDeleteByTitle = 1,
	BookDeleteByYear = 2,
	BookDeleteByPrice = 3
};

enum ReaderDeleteKey
{
	ReaderDeleteByCode = 0,
	ReaderDeleteBySurname = 1,
	ReaderDeleteByName = 2,
	ReaderDeleteByBorrowed = 3
};

/* Counts matching records; an empty criterion returns 0. */
size_t libraryCountBooksBy(const Library *library, BookDeleteKey key, const char *text,
						   Range range);
size_t libraryCountReadersBy(const Library *library, ReaderDeleteKey key, const char *text,
							 DateRange range);

/* Deletes records matching the criterion; fails if any matching book is borrowed. */
bool libraryDeleteBooksBy(Library *library, BookDeleteKey key, const char *text, Range range,
						  size_t *deleted, char *error);
bool libraryDeleteReadersBy(Library *library, ReaderDeleteKey key, const char *text,
							DateRange range, size_t *deleted, char *error);

bool libraryAddReader(Library *library, const Reader *reader, char *error);
bool libraryEditReader(Library *library, const Reader *reader, char *error);
bool libraryDeleteReader(Library *library, const char *code, char *error);

bool libraryDeleteShown(Library *library, const ReaderFilter *filter, char *error);
const Reader *libraryReaderByCode(const Library *library, const char *code);

#endif /* LIBRARY_H */
