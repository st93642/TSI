#ifndef DATA_TYPES_H
#define DATA_TYPES_H

#include <cstddef>
#include <cstdint>
#include <string>

constexpr size_t MAX_BOOKS = 1000;
constexpr size_t MAX_READERS = 1000;
constexpr size_t READER_CODE_CAPACITY = 8;
constexpr size_t READER_SURNAME_CAPACITY = 40;
constexpr size_t READER_NAME_CAPACITY = 40;
constexpr size_t GENRE_COUNT = 20;
constexpr size_t BOOK_ISBN_CAPACITY = 14;
constexpr size_t BOOK_TITLE_CAPACITY = 120;
constexpr size_t ISBN13_LENGTH = 13;
constexpr int32_t YEAR_MIN = 1900;
constexpr int32_t YEAR_MAX = 9999;
constexpr int32_t YEAR_AHEAD_MAX = 1;
constexpr int32_t CURRENT_YEAR = 2026;
constexpr int32_t PRICE_CENTS_MAX = 999999;
constexpr size_t ERROR_CAPACITY = 256;

enum Genre : int32_t
{
	GenreFantasy = 0,
	GenreScienceFiction,
	GenreCrimeAndMystery,
	GenreThriller,
	GenreHorror,
	GenreRomance,
	GenreHistoricalFiction,
	GenreClassicLiterature,
	GenrePoetry,
	GenreDrama,
	GenreChildren,
	GenreYoungAdult,
	GenreBiography,
	GenreHistory,
	GenrePopularScience,
	GenrePhilosophy,
	GenrePsychology,
	GenreComputing,
	GenreTravel,
	GenreCooking
};

struct Book
{
	char isbn[BOOK_ISBN_CAPACITY];
	char title[BOOK_TITLE_CAPACITY];
	char pad[2];
	int32_t year;
	int32_t priceCents;
	Genre genre;
};

struct Date
{
	int32_t year;
	int32_t month;
	int32_t day;
};

inline bool isEmptyDate(Date date)
{
	return date.year == 0 && date.month == 0 && date.day == 0;
}

inline int32_t compareDate(Date left, Date right)
{
	if (left.year != right.year)
		return (left.year > right.year) - (left.year < right.year);
	if (left.month != right.month)
		return (left.month > right.month) - (left.month < right.month);
	return (left.day > right.day) - (left.day < right.day);
}

struct Loan
{
	char bookIsbn[BOOK_ISBN_CAPACITY];
	char pad[2];
	Date borrowed;
	Date returned;
};

struct Reader
{
	char code[READER_CODE_CAPACITY];
	char surname[READER_SURNAME_CAPACITY];
	char name[READER_NAME_CAPACITY];
	Loan loan;
};

/* Sentinel bounds so 0 is still searchable. */
struct Range
{
	int32_t from;
	int32_t to;

	Range() : from(INT32_MIN), to(INT32_MAX) {}
	Range(int32_t fromValue, int32_t toValue) : from(fromValue), to(toValue) {}

	bool contains(int32_t value) const
	{
		return value >= from && value <= to;
	}

	bool limited() const
	{
		return from != INT32_MIN || to != INT32_MAX;
	}
};

struct DateRange
{
	Date from;
	Date to;

	DateRange() : from{}, to{} {}
	DateRange(Date fromValue, Date toValue) : from(fromValue), to(toValue) {}

	bool contains(Date value) const
	{
		return (isEmptyDate(from) || compareDate(value, from) >= 0) &&
			   (isEmptyDate(to) || compareDate(value, to) <= 0);
	}

	bool limited() const
	{
		return !isEmptyDate(from) || !isEmptyDate(to);
	}
};

struct ReaderFilter
{
	std::string surname;
	std::string name;
	DateRange dates;
};

enum ReaderSortKey
{
	ReaderSortBySurname = 1,
	ReaderSortByName = 2,
	ReaderSortByDateBorrowed = 3
};

struct BookFilter
{
	std::string title;
	Range years;
	Range prices;
};

enum BookSortKey
{
	SortByTitle = 1,
	SortByYear = 2,
	SortByPrice = 3
};

struct LibraryStatistics
{
	size_t borrowedCount;
	int32_t borrowedCents;
	int32_t totalCents;
	int32_t averageCents;
};

static_assert((int)GenreCooking + 1 == (int)GENRE_COUNT, "Genre enum count");
static_assert(sizeof(Genre) == 4, "Genre storage size");
static_assert(sizeof(Book) == 148, "Book disk size");
static_assert(sizeof(Date) == 12, "Date size");
static_assert(sizeof(Loan) == 40, "Loan size");
static_assert(sizeof(Reader) == 128, "Reader size");
static_assert((int64_t)MAX_BOOKS * PRICE_CENTS_MAX <= INT32_MAX, "Price totals fit int32_t");

#endif /* DATA_TYPES_H */
