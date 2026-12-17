#include "library.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "textUtils.h"

const char *const GENRE_NAMES[GENRE_COUNT] = {
	"Fantasy",	  "Science fiction",	"Crime and mystery",  "Thriller", "Horror",
	"Romance",	  "Historical fiction", "Classic literature", "Poetry",	  "Drama",
	"Children",	  "Young adult",		"Biography",		  "History",  "Popular science",
	"Philosophy", "Psychology",			"Computing",		  "Travel",	  "Cooking"};

static bool isValidIsbn13(const char *isbn)
{
	for (size_t i = 0; i < ISBN13_LENGTH; ++i)
	{
		if (!isDigit(isbn[i]))
			return false;
	}
	return isbn[ISBN13_LENGTH] == '\0';
}

static bool isValidTextField(const char *field, size_t capacity, const char *fieldName, char *error)
{
	size_t length = 0;
	while (length < capacity && field[length] != '\0')
		++length;
	if (length == capacity)
		return failf(error, "The %s is too long.", fieldName);
	if (length == 0)
		return failf(error, "The %s must not be empty.", fieldName);
	return true;
}

bool libraryCheckIsbn(const char *isbn, char *error)
{
	if (!isValidIsbn13(isbn))
		return failf(error, "The ISBN must be 13 digits.");
	return true;
}

bool libraryCheckBookTitle(const char *title, char *error)
{
	return isValidTextField(title, BOOK_TITLE_CAPACITY, "book title", error);
}

static bool validateBookFields(const Book *book, char *error)
{
	const int32_t latestYear = CURRENT_YEAR + YEAR_AHEAD_MAX;
	if (!libraryCheckIsbn(book->isbn, error))
		return false;
	if (!libraryCheckBookTitle(book->title, error))
		return false;
	if (book->year < YEAR_MIN || book->year > latestYear)
		return failf(error, "The publication year must be from %d to %d.", (int)YEAR_MIN,
					 (int)latestYear);
	if (book->priceCents < 0 || book->priceCents > PRICE_CENTS_MAX)
		return failf(error, "The price must be from 0.00 to %s.",
					 formatPrice(PRICE_CENTS_MAX).c_str());
	if ((unsigned)book->genre >= GENRE_COUNT)
		return failf(error, "The book genre is invalid.");
	return true;
}

static bool bookMatches(const Book *book, const BookFilter *filter)
{
	return containsFolded(book->title, filter->title.c_str()) &&
		   filter->years.contains(book->year) && filter->prices.contains(book->priceCents);
}

static int32_t compareBookIndexes(const Library *library, size_t left, size_t right,
								  BookSortKey key)
{
	const Book *a = &library->books[left];
	const Book *b = &library->books[right];
	if (key == SortByYear)
		return compareInt32(a->year, b->year);
	if (key == SortByPrice)
		return compareInt32(a->priceCents, b->priceCents);
	return compareFolded(a->title, b->title);
}

const Book *libraryBookByIsbn(const Library *library, const char *isbn)
{
	for (size_t i = 0; i < library->bookCount; ++i)
	{
		if (strcmp(library->books[i].isbn, isbn) == 0)
			return &library->books[i];
	}
	return NULL;
}

static const Reader *bookHolder(const Library *library, const char *isbn)
{
	if (isbn[0] == '\0')
		return NULL;
	for (size_t i = 0; i < library->readerCount; ++i)
	{
		if (strcmp(library->readers[i].loan.bookIsbn, isbn) == 0)
			return &library->readers[i];
	}
	return NULL;
}

const char *libraryBookDeleteRefusal(const Library *library, const char *isbn)
{
	if (libraryBookByIsbn(library, isbn) != NULL && bookHolder(library, isbn) != NULL)
		return "Cannot delete a book that is currently borrowed.";
	return NULL;
}

const char *libraryShownBookDeleteRefusal(const Library *library, const BookFilter *filter)
{
	for (size_t i = 0; i < library->bookCount; ++i)
	{
		const Book *book = &library->books[i];
		if (bookMatches(book, filter) && bookHolder(library, book->isbn) != NULL)
			return "Cannot delete the shown books because at least one is borrowed.";
	}
	return NULL;
}

bool libraryAddBook(Library *library, const Book *book, char *error)
{
	if (!validateBookFields(book, error))
		return false;
	if (libraryBookByIsbn(library, book->isbn) != NULL)
		return failf(error, "That ISBN already exists.");
	if (library->bookCount >= MAX_BOOKS)
		return failf(error, "The book list is full (%d books).", (int)MAX_BOOKS);
	library->books[library->bookCount] = *book;
	library->bookCount += 1;
	return true;
}

bool libraryEditBook(Library *library, const Book *book, char *error)
{
	if (!validateBookFields(book, error))
		return false;
	const Book *found = libraryBookByIsbn(library, book->isbn);
	if (found == NULL)
		return failf(error, "The book was not found.");
	library->books[found - library->books] = *book;
	return true;
}

bool libraryDeleteBook(Library *library, const char *isbn, char *error)
{
	const Book *found = libraryBookByIsbn(library, isbn);
	if (found == NULL)
		return failf(error, "The book was not found.");
	const char *refusal = libraryBookDeleteRefusal(library, isbn);
	if (refusal != NULL)
		return failf(error, "%s", refusal);
	const size_t at = (size_t)(found - library->books);
	for (size_t i = at; i + 1 < library->bookCount; ++i)
		library->books[i] = library->books[i + 1];
	library->bookCount -= 1;
	return true;
}

static size_t deleteBooksMatching(Library *library, const BookFilter *filter)
{
	size_t write = 0;
	for (size_t i = 0; i < library->bookCount; ++i)
	{
		if (!bookMatches(&library->books[i], filter))
			library->books[write++] = library->books[i];
	}
	const size_t deleted = library->bookCount - write;
	library->bookCount = write;
	return deleted;
}

bool libraryDeleteShown(Library *library, const BookFilter *filter, char *error)
{
	const char *refusal = libraryShownBookDeleteRefusal(library, filter);
	if (refusal != NULL)
		return failf(error, "%s", refusal);
	deleteBooksMatching(library, filter);
	return true;
}

static BookFilter bookCriterion(BookDeleteKey key, const char *text, Range range)
{
	BookFilter filter;
	if (key == BookDeleteByTitle)
		filter.title = text;
	else if (key == BookDeleteByYear)
		filter.years = range;
	else if (key == BookDeleteByPrice)
		filter.prices = range;
	return filter;
}

static bool bookCriterionOk(BookDeleteKey key, const char *text, Range range, char *error)
{
	if (key == BookDeleteByYear || key == BookDeleteByPrice)
	{
		if (!range.limited())
			return failf(error, "Enter at least one bound of the range.");
		return true;
	}
	if (text[0] == '\0')
		return failf(error, "Enter the value that selects the records.");
	return true;
}

size_t libraryCountBooksBy(const Library *library, BookDeleteKey key, const char *text, Range range)
{
	if (key == BookDeleteByIsbn)
		return libraryBookByIsbn(library, text) != NULL ? 1 : 0;
	const BookFilter filter = bookCriterion(key, text, range);
	size_t count = 0;
	for (size_t i = 0; i < library->bookCount; ++i)
	{
		if (bookMatches(&library->books[i], &filter))
			++count;
	}
	return count;
}

constexpr char BORROWED_MATCH[] =
	"Cannot delete the matching books because at least one is borrowed.";

bool libraryDeleteBooksBy(Library *library, BookDeleteKey key, const char *text, Range range,
						  size_t *deleted, char *error)
{
	*deleted = 0;
	if (!bookCriterionOk(key, text, range, error))
		return false;
	if (key == BookDeleteByIsbn)
	{
		if (!libraryDeleteBook(library, text, error))
			return false;
		*deleted = 1;
		return true;
	}
	const BookFilter filter = bookCriterion(key, text, range);
	const char *refusal = libraryShownBookDeleteRefusal(library, &filter);
	if (refusal != NULL)
		return failf(error, "%s", BORROWED_MATCH);
	*deleted = deleteBooksMatching(library, &filter);
	return true;
}

static void filterBooks(const Library *library, BookView *view)
{
	view->count = 0;
	for (size_t i = 0; i < library->bookCount; ++i)
	{
		if (bookMatches(&library->books[i], &view->filter))
			view->indexes[view->count++] = i;
	}
}

template <typename Compare>
static void mergeRuns(size_t *indexes, size_t *scratch, size_t count, size_t mid, Compare compare)
{
	for (size_t i = 0; i < count; ++i)
		scratch[i] = indexes[i];
	size_t left = 0;
	size_t right = mid;
	size_t at = 0;
	while (left < mid && right < count)
	{
		if (compare(scratch[right], scratch[left]) < 0)
			indexes[at++] = scratch[right++];
		else
			indexes[at++] = scratch[left++];
	}
	while (left < mid)
		indexes[at++] = scratch[left++];
	while (right < count)
		indexes[at++] = scratch[right++];
}

template <typename Compare>
static void sortIndexes(size_t *indexes, size_t count, size_t *scratch, Compare compare)
{
	if (count < 2)
		return;
	const size_t mid = count / 2;
	sortIndexes(indexes, mid, scratch, compare);
	sortIndexes(indexes + mid, count - mid, scratch, compare);
	mergeRuns(indexes, scratch, count, mid, compare);
}

void libraryRefreshView(const Library *library, BookView *view)
{
	const int32_t sign = view->descending ? -1 : 1;
	size_t scratch[MAX_BOOKS];
	filterBooks(library, view);
	sortIndexes(view->indexes, view->count, scratch, [&](size_t left, size_t right)
				{ return sign * compareBookIndexes(library, left, right, view->sortKey); });
}

void libraryStatistics(const Library *library, LibraryStatistics *out)
{
	memset(out, 0, sizeof(*out));
	for (size_t i = 0; i < library->readerCount; ++i)
	{
		const char *isbn = library->readers[i].loan.bookIsbn;
		if (isbn[0] == '\0')
			continue;
		const Book *held = libraryBookByIsbn(library, isbn);
		++out->borrowedCount;
		if (held != NULL)
			out->borrowedCents += held->priceCents;
	}
	for (size_t i = 0; i < library->bookCount; ++i)
		out->totalCents += library->books[i].priceCents;
	if (library->bookCount > 0)
		out->averageCents = out->totalCents / (int32_t)library->bookCount;
}

static bool validateReaderFields(const Reader *reader, char *error)
{
	const Loan *loan = &reader->loan;
	if (!isValidTextField(reader->code, READER_CODE_CAPACITY, "reader code", error) ||
		!isValidTextField(reader->surname, READER_SURNAME_CAPACITY, "reader surname", error) ||
		!isValidTextField(reader->name, READER_NAME_CAPACITY, "reader name", error))
		return false;
	if (loan->bookIsbn[0] == '\0')
	{
		if (!isEmptyDate(loan->borrowed) || !isEmptyDate(loan->returned))
			return failf(error, "A reader without a borrowed book must not have loan dates.");
		return true;
	}
	if (!isValidIsbn13(loan->bookIsbn))
		return failf(error, "The ISBN must be 13 digits.");
	if (!isValidDate(loan->borrowed))
		return failf(error, "The date borrowed is not a valid date.");
	if (!isValidDate(loan->returned))
		return failf(error, "The return date is not a valid date.");
	if (compareDate(loan->returned, loan->borrowed) < 0)
		return failf(error, "The return date must not be before the date borrowed.");
	return true;
}

const Reader *libraryReaderByCode(const Library *library, const char *code)
{
	for (size_t i = 0; i < library->readerCount; ++i)
	{
		if (strcmp(library->readers[i].code, code) == 0)
			return &library->readers[i];
	}
	return NULL;
}

static bool validateReaderLoan(const Library *library, const Reader *reader, const Reader *self,
							   char *error)
{
	const char *isbn = reader->loan.bookIsbn;
	if (isbn[0] != '\0')
	{
		if (libraryBookByIsbn(library, isbn) == NULL)
			return failf(error, "The borrowed book does not exist.");
		const Reader *holder = bookHolder(library, isbn);
		if (holder != NULL && holder != self)
			return failf(error, "That book is already borrowed by another reader.");
	}
	return true;
}

bool libraryAddReader(Library *library, const Reader *reader, char *error)
{
	if (!validateReaderFields(reader, error))
		return false;
	if (libraryReaderByCode(library, reader->code) != NULL)
		return failf(error, "That reader code already exists.");
	if (!validateReaderLoan(library, reader, NULL, error))
		return false;
	if (library->readerCount >= MAX_READERS)
		return failf(error, "The reader list is full (%d readers).", (int)MAX_READERS);
	library->readers[library->readerCount] = *reader;
	library->readerCount += 1;
	return true;
}

bool libraryEditReader(Library *library, const Reader *reader, char *error)
{
	if (!validateReaderFields(reader, error))
		return false;
	const Reader *found = libraryReaderByCode(library, reader->code);
	if (found == NULL)
		return failf(error, "The reader was not found.");
	if (!validateReaderLoan(library, reader, found, error))
		return false;
	library->readers[found - library->readers] = *reader;
	return true;
}

bool libraryDeleteReader(Library *library, const char *code, char *error)
{
	const Reader *found = libraryReaderByCode(library, code);
	if (found == NULL)
		return failf(error, "The reader was not found.");
	const size_t at = (size_t)(found - library->readers);
	for (size_t i = at; i + 1 < library->readerCount; ++i)
		library->readers[i] = library->readers[i + 1];
	library->readerCount -= 1;
	return true;
}

static bool readerMatches(const Reader *reader, const ReaderFilter *filter)
{
	const DateRange *dates = &filter->dates;
	return containsFolded(reader->surname, filter->surname.c_str()) &&
		   containsFolded(reader->name, filter->name.c_str()) &&
		   (!dates->limited() || !isEmptyDate(reader->loan.borrowed)) &&
		   dates->contains(reader->loan.borrowed);
}

static size_t deleteReadersMatching(Library *library, const ReaderFilter *filter)
{
	size_t write = 0;
	for (size_t i = 0; i < library->readerCount; ++i)
	{
		if (!readerMatches(&library->readers[i], filter))
			library->readers[write++] = library->readers[i];
	}
	const size_t deleted = library->readerCount - write;
	library->readerCount = write;
	return deleted;
}

bool libraryDeleteShown(Library *library, const ReaderFilter *filter, char *)
{
	deleteReadersMatching(library, filter);
	return true;
}

static ReaderFilter readerCriterion(ReaderDeleteKey key, const char *text, DateRange range)
{
	ReaderFilter filter;
	if (key == ReaderDeleteBySurname)
		filter.surname = text;
	else if (key == ReaderDeleteByName)
		filter.name = text;
	else if (key == ReaderDeleteByBorrowed)
		filter.dates = range;
	return filter;
}

static bool readerCriterionOk(ReaderDeleteKey key, const char *text, DateRange range, char *error)
{
	if (key == ReaderDeleteByBorrowed)
	{
		if (!range.limited())
			return failf(error, "Enter at least one bound of the range.");
		return true;
	}
	if (text[0] == '\0')
		return failf(error, "Enter the value that selects the records.");
	return true;
}

size_t libraryCountReadersBy(const Library *library, ReaderDeleteKey key, const char *text,
							 DateRange range)
{
	if (key == ReaderDeleteByCode)
		return libraryReaderByCode(library, text) != NULL ? 1 : 0;
	const ReaderFilter filter = readerCriterion(key, text, range);
	size_t count = 0;
	for (size_t i = 0; i < library->readerCount; ++i)
	{
		if (readerMatches(&library->readers[i], &filter))
			++count;
	}
	return count;
}

bool libraryDeleteReadersBy(Library *library, ReaderDeleteKey key, const char *text,
							DateRange range, size_t *deleted, char *error)
{
	*deleted = 0;
	if (!readerCriterionOk(key, text, range, error))
		return false;
	if (key == ReaderDeleteByCode)
	{
		if (!libraryDeleteReader(library, text, error))
			return false;
		*deleted = 1;
		return true;
	}
	const ReaderFilter filter = readerCriterion(key, text, range);
	*deleted = deleteReadersMatching(library, &filter);
	return true;
}

static void filterReaders(const Library *library, ReaderView *view)
{
	view->count = 0;
	for (size_t i = 0; i < library->readerCount; ++i)
	{
		if (readerMatches(&library->readers[i], &view->filter))
			view->indexes[view->count++] = i;
	}
}

static int32_t compareReaderIndexes(const Library *library, size_t left, size_t right,
									ReaderSortKey key)
{
	const Reader *a = &library->readers[left];
	const Reader *b = &library->readers[right];
	if (key == ReaderSortByName)
		return compareFolded(a->name, b->name);
	if (key == ReaderSortByDateBorrowed)
		return compareDate(a->loan.borrowed, b->loan.borrowed);
	return compareFolded(a->surname, b->surname);
}

void libraryRefreshView(const Library *library, ReaderView *view)
{
	const int32_t sign = view->descending ? -1 : 1;
	size_t scratch[MAX_READERS];
	filterReaders(library, view);
	sortIndexes(view->indexes, view->count, scratch, [&](size_t left, size_t right)
				{ return sign * compareReaderIndexes(library, left, right, view->sortKey); });
}
