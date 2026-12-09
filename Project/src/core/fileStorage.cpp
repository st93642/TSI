#include "fileStorage.h"
#include "textUtils.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

constexpr size_t FILE_RESERVED_SIZE = 8;

constexpr char BOOKS_FILE_NAME[] = "books.bin";
constexpr char READERS_FILE_NAME[] = "readers.bin";
constexpr char JOURNAL_FILE_NAME[] = "library.journal";
constexpr char TEMP_SUFFIX[] = ".tmp";
constexpr char JOURNAL_MAGIC[8] = {'L', 'I', 'B', 'J', 'R', 'N', 'L', '1'};
constexpr char SAVE_FAILED[] = "Save failed. ";
constexpr char FINISH_FAILED[] = "Cannot finish the interrupted save. ";

/* reserved held a type marker in older versions; it is written as zeros and not checked. */
struct FileHeader
{
	char reserved[FILE_RESERVED_SIZE];
	int32_t recordSize;
	int32_t count;
};

struct JournalHeader
{
	char magic[sizeof(JOURNAL_MAGIC)];
	int32_t bookRecordSize;
	int32_t readerRecordSize;
	int32_t bookCount;
	int32_t readerCount;
	uint32_t crc32;
};

static_assert(sizeof(FileHeader) == 16, "FileHeader size");
static_assert(sizeof(JournalHeader) == 28, "JournalHeader size");
static_assert(sizeof(Book) == 148, "Book disk size");
static_assert(sizeof(Reader) == 128, "Reader disk size");

static uint32_t crc32Update(uint32_t crc, const void *data, size_t size)
{
	const auto *bytes = static_cast<const uint8_t *>(data);
	crc = ~crc;
	for (size_t i = 0; i < size; ++i)
	{
		crc ^= bytes[i];
		for (int bit = 0; bit < 8; ++bit)
			crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
	}
	return ~crc;
}

static uint32_t journalCrc32(const JournalHeader &header, const Book *books, const Reader *readers)
{
	uint32_t crc = crc32Update(0, &header, offsetof(JournalHeader, crc32));
	crc = crc32Update(crc, books, (size_t)header.bookCount * sizeof(Book));
	return crc32Update(crc, readers, (size_t)header.readerCount * sizeof(Reader));
}

static FILE *openBinaryWrite(const fs::path &path)
{
#ifdef _WIN32
	return _wfopen(path.c_str(), L"wb");
#else
	return std::fopen(path.c_str(), "wb");
#endif
}

static bool writeAll(FILE *file, const void *data, size_t size)
{
	return size == 0 || std::fwrite(data, size, 1, file) == 1;
}

static bool syncFile(FILE *file)
{
	if (std::fflush(file) != 0)
		return false;
#ifdef _WIN32
	return _commit(_fileno(file)) == 0;
#else
	return fsync(fileno(file)) == 0;
#endif
}

static fs::path tempPathFor(const fs::path &path)
{
	fs::path tmp = path;
	tmp += TEMP_SUFFIX;
	return tmp;
}

static void removeQuietly(const fs::path &path)
{
	std::error_code code;
	fs::remove(path, code);
}

static void syncDirectory(const fs::path &folder)
{
#ifndef _WIN32
	const int fd = open(folder.empty() ? "." : folder.c_str(), O_RDONLY);
	if (fd < 0)
		return;
	(void)fsync(fd);
	close(fd);
#else
	(void)folder;
#endif
}

template <typename Rec>
static bool readRecords(std::istream &file, const char *name, Rec *records, int32_t count,
						char *error)
{
	for (int32_t index = 0; index < count; ++index)
	{
		if (!file.read((char *)&records[index], sizeof(Rec)))
			return failf(error, "Cannot read %s record %d.", name, index + 1);
	}
	return true;
}

template <typename Rec>
static bool readTable(const fs::path &path, Rec *records, size_t *count, size_t capacity,
					  char *error)
{
	std::error_code code;
	const uintmax_t size = fs::file_size(path, code);
	std::ifstream file(path, std::ios::binary);
	const std::string name = path.string();
	FileHeader header = {};
	if (code || !file)
		return failf(error, "Cannot open %s.", name.c_str());
	if (!file.read((char *)&header, sizeof(header)))
		return failf(error, "The file is too short: %s.", name.c_str());
	if (header.recordSize != (int32_t)sizeof(Rec) || header.count < 0 ||
		(size_t)header.count > capacity)
		return failf(error, "The file header is invalid: %s.", name.c_str());
	if (size != sizeof(header) + (size_t)header.count * sizeof(Rec))
		return failf(error, "The file length does not match the header: %s.", name.c_str());
	if (!readRecords(file, name.c_str(), records, header.count, error))
		return false;
	*count = (size_t)header.count;
	return true;
}

template <typename Rec>
static bool writeTable(const fs::path &path, const Rec *records, size_t count, const char *prefix,
					   char *error)
{
	const fs::path tmpPath = tempPathFor(path);
	FILE *file = openBinaryWrite(tmpPath);
	FileHeader header = {};
	header.recordSize = (int32_t)sizeof(Rec);
	header.count = (int32_t)count;
	if (file == nullptr)
		return failf(error, "%sCannot open %s.", prefix, path.string().c_str());
	const bool wrote = writeAll(file, &header, sizeof(header)) &&
					   writeAll(file, records, count * sizeof(Rec)) && syncFile(file);
	const bool closed = std::fclose(file) == 0;
	if (!wrote || !closed)
	{
		removeQuietly(tmpPath);
		return failf(error, "%sCannot write %s.", prefix, path.string().c_str());
	}
	std::error_code code;
	fs::rename(tmpPath, path, code);
	if (code)
	{
		removeQuietly(tmpPath);
		return failf(error, "%sCannot replace %s: %s.", prefix, path.string().c_str(),
					 code.message().c_str());
	}
	syncDirectory(path.parent_path());
	return true;
}

static bool writeJournal(const fs::path &journalPath, const Library *library, char *error)
{
	JournalHeader header = {};
	std::memcpy(header.magic, JOURNAL_MAGIC, sizeof(JOURNAL_MAGIC));
	header.bookRecordSize = (int32_t)sizeof(Book);
	header.readerRecordSize = (int32_t)sizeof(Reader);
	header.bookCount = (int32_t)library->bookCount;
	header.readerCount = (int32_t)library->readerCount;
	header.crc32 = journalCrc32(header, library->books, library->readers);
	FILE *file = openBinaryWrite(journalPath);
	if (file == nullptr)
		return failf(error, "Save failed. Cannot open %s.", journalPath.string().c_str());
	const bool wrote = writeAll(file, &header, sizeof(header)) &&
					   writeAll(file, library->books, library->bookCount * sizeof(Book)) &&
					   writeAll(file, library->readers, library->readerCount * sizeof(Reader)) &&
					   syncFile(file);
	const bool closed = std::fclose(file) == 0;
	if (!wrote || !closed)
	{
		removeQuietly(journalPath);
		return failf(error, "Save failed. Cannot write %s.", journalPath.string().c_str());
	}
	return true;
}

static bool readValidJournal(const fs::path &journalPath, Library *scratch)
{
	std::error_code code;
	const uintmax_t size = fs::file_size(journalPath, code);
	std::ifstream file(journalPath, std::ios::binary);
	JournalHeader header = {};
	if (code || !file || !file.read((char *)&header, sizeof(header)))
		return false;
	if (std::memcmp(header.magic, JOURNAL_MAGIC, sizeof(JOURNAL_MAGIC)) != 0 ||
		header.bookRecordSize != (int32_t)sizeof(Book) ||
		header.readerRecordSize != (int32_t)sizeof(Reader) || header.bookCount < 0 ||
		(size_t)header.bookCount > MAX_BOOKS || header.readerCount < 0 ||
		(size_t)header.readerCount > MAX_READERS)
		return false;
	const uintmax_t expectedSize = sizeof(JournalHeader) +
								   (uintmax_t)header.bookCount * sizeof(Book) +
								   (uintmax_t)header.readerCount * sizeof(Reader);
	if (size != expectedSize)
		return false;
	const size_t bookBytes = (size_t)header.bookCount * sizeof(Book);
	const size_t readerBytes = (size_t)header.readerCount * sizeof(Reader);
	if ((bookBytes > 0 && !file.read((char *)scratch->books, (std::streamsize)bookBytes)) ||
		(readerBytes > 0 && !file.read((char *)scratch->readers, (std::streamsize)readerBytes)))
		return false;
	if (journalCrc32(header, scratch->books, scratch->readers) != header.crc32)
		return false;
	scratch->bookCount = (size_t)header.bookCount;
	scratch->readerCount = (size_t)header.readerCount;
	return true;
}

static bool recoverJournal(const fs::path &folder, const fs::path &bookPath,
						   const fs::path &readerPath, Library *scratch, RecoveryNote *note,
						   char *error)
{
	const fs::path journalPath = folder / JOURNAL_FILE_NAME;
	std::error_code code;
	const bool exists = fs::exists(journalPath, code);
	if (code)
		return failf(error, "Cannot inspect %s: %s.", journalPath.string().c_str(),
					 code.message().c_str());
	if (exists)
	{
		const bool valid = readValidJournal(journalPath, scratch);
		if (valid)
		{
			if (!writeTable(bookPath, scratch->books, scratch->bookCount, FINISH_FAILED, error) ||
				!writeTable(readerPath, scratch->readers, scratch->readerCount, FINISH_FAILED,
							error))
				return false;
		}
		removeQuietly(tempPathFor(bookPath));
		removeQuietly(tempPathFor(readerPath));
		fs::remove(journalPath, code);
		if (code)
			return failf(error, "Cannot remove %s: %s.", journalPath.string().c_str(),
						 code.message().c_str());
		syncDirectory(folder);
		*note = valid ? RecoveryFinished : RecoveryDiscarded;
		std::memset(scratch, 0, sizeof(*scratch));
	}
	else
	{
		removeQuietly(tempPathFor(bookPath));
		removeQuietly(tempPathFor(readerPath));
	}
	return true;
}

static bool fieldTerminated(const char *field, size_t capacity)
{
	for (size_t i = 0; i < capacity; ++i)
	{
		if (field[i] == '\0')
			return true;
	}
	return false;
}

static bool checkLoaded(const Library *library, const char *booksPath, const char *readersPath,
						char *error)
{
	for (size_t i = 0; i < library->bookCount; ++i)
	{
		const Book *book = &library->books[i];
		if (!fieldTerminated(book->isbn, BOOK_ISBN_CAPACITY) ||
			!fieldTerminated(book->title, BOOK_TITLE_CAPACITY))
		{
			return failf(error,
						 "The stored data failed validation. %s record %d: "
						 "A text field is not terminated.",
						 booksPath, (int)i + 1);
		}
		if ((unsigned)book->genre >= GENRE_COUNT)
		{
			return failf(error,
						 "The stored data failed validation. %s record %d: "
						 "The book genre is invalid.",
						 booksPath, (int)i + 1);
		}
		if (book->priceCents < 0 || book->priceCents > PRICE_CENTS_MAX)
		{
			const std::string maxPrice = formatPrice(PRICE_CENTS_MAX);
			return failf(error,
						 "The stored data failed validation. %s record %d: "
						 "The price must be from 0.00 to %s.",
						 booksPath, (int)i + 1, maxPrice.c_str());
		}
	}
	for (size_t i = 0; i < library->readerCount; ++i)
	{
		const Reader *reader = &library->readers[i];
		const char *isbn = reader->loan.bookIsbn;
		if (!fieldTerminated(reader->code, READER_CODE_CAPACITY) ||
			!fieldTerminated(reader->surname, READER_SURNAME_CAPACITY) ||
			!fieldTerminated(reader->name, READER_NAME_CAPACITY) ||
			!fieldTerminated(isbn, BOOK_ISBN_CAPACITY))
		{
			return failf(error,
						 "The stored data failed validation. %s record %d: "
						 "A text field is not terminated.",
						 readersPath, (int)i + 1);
		}
		if (!isEmptyDate(reader->loan.borrowed) && !isValidDate(reader->loan.borrowed))
		{
			return failf(error, "The stored data failed validation. %s record %d: %s", readersPath,
						 (int)i + 1, "The date borrowed is not a valid date.");
		}
		if (!isEmptyDate(reader->loan.returned) && !isValidDate(reader->loan.returned))
		{
			return failf(error, "The stored data failed validation. %s record %d: %s", readersPath,
						 (int)i + 1, "The return date is not a valid date.");
		}
		if (isbn[0] == '\0')
			continue;
		if (libraryBookByIsbn(library, isbn) == NULL)
		{
			return failf(error, "The stored data failed validation. %s record %d: %s", readersPath,
						 (int)i + 1, "The borrowed book does not exist.");
		}
		for (size_t j = 0; j < i; ++j)
		{
			if (strcmp(library->readers[j].loan.bookIsbn, isbn) == 0)
			{
				return failf(error, "The stored data failed validation. %s record %d: %s",
							 readersPath, (int)i + 1,
							 "That book is already borrowed by another reader.");
			}
		}
	}
	return true;
}

bool libraryLoad(Library *library, const char *directory, RecoveryNote *note, char *error)
{
	if (note != nullptr)
		*note = RecoveryNone;
	Library loaded = {};
	const fs::path folder = fs::path(directory);
	const fs::path bookPath = folder / BOOKS_FILE_NAME;
	const fs::path readerPath = folder / READERS_FILE_NAME;
	RecoveryNote recovered = RecoveryNone;
	if (!recoverJournal(folder, bookPath, readerPath, &loaded, &recovered, error))
		return false;
	std::error_code code;
	const bool bookMissing = !fs::exists(bookPath, code);
	if (code)
		return failf(error, "Cannot inspect %s: %s.", bookPath.string().c_str(),
					 code.message().c_str());
	const bool readerMissing = !fs::exists(readerPath, code);
	if (code)
		return failf(error, "Cannot inspect %s: %s.", readerPath.string().c_str(),
					 code.message().c_str());
	if (bookMissing != readerMissing)
	{
		const char *missingName = bookMissing ? BOOKS_FILE_NAME : READERS_FILE_NAME;
		return failf(error, "The data set is incomplete. Missing %s.", missingName);
	}
	const std::string bookName = bookPath.string();
	const std::string readerName = readerPath.string();
	if (!bookMissing)
	{
		if (!readTable<Book>(bookPath, loaded.books, &loaded.bookCount, MAX_BOOKS, error) ||
			!readTable<Reader>(readerPath, loaded.readers, &loaded.readerCount, MAX_READERS,
							   error) ||
			!checkLoaded(&loaded, bookName.c_str(), readerName.c_str(), error))
			return false;
	}
	if (note != nullptr)
		*note = recovered;
	*library = loaded;
	return true;
}

bool librarySave(const Library *library, const char *directory, int *replaced, char *error)
{
	if (error != nullptr)
		error[0] = '\0';
	int unused = 0;
	int *done = replaced != nullptr ? replaced : &unused;
	*done = 0;
	const fs::path folder = fs::path(directory);
	const fs::path journalPath = folder / JOURNAL_FILE_NAME;
	const fs::path bookPath = folder / BOOKS_FILE_NAME;
	const fs::path readerPath = folder / READERS_FILE_NAME;
	if (!writeJournal(journalPath, library, error))
		return false;
	syncDirectory(folder);
	bool ok = writeTable(bookPath, library->books, library->bookCount, SAVE_FAILED, error);
	if (ok)
	{
		*done = 1;
		ok = writeTable(readerPath, library->readers, library->readerCount, SAVE_FAILED, error);
	}
	if (ok)
		*done = 2;
	if (!ok)
	{
		removeQuietly(tempPathFor(bookPath));
		removeQuietly(tempPathFor(readerPath));
		return false;
	}
	std::error_code code;
	fs::remove(journalPath, code);
	if (code)
		return failf(error, "Save failed. Cannot remove %s: %s.", journalPath.string().c_str(),
					 code.message().c_str());
	syncDirectory(folder);
	return true;
}

void libraryDropSave(const char *directory)
{
	const fs::path folder = fs::path(directory);
	removeQuietly(folder / JOURNAL_FILE_NAME);
	removeQuietly(tempPathFor(folder / BOOKS_FILE_NAME));
	removeQuietly(tempPathFor(folder / READERS_FILE_NAME));
	syncDirectory(folder);
}
