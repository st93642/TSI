#include "guiApp.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "imgui_internal.h"
#include "imgui_stdlib.h"
#include "textUtils.h"

enum class Modal
{
	None,
	Add,
	Edit,
	Delete,
	Shown,
	By
};

enum
{
	FindText = 0,
	FindRangeA = 1,
	FindRangeB = 2
};

constexpr int FIND_KINDS = 3;
constexpr float FIELD_WIDTH = 300.0f;
constexpr float FIND_WIDTH = 130.0f;
constexpr float LABEL_WIDTH = 160.0f;
constexpr float TABLE_MIN_INNER_WIDTH = 560.0f;
constexpr float TABLE_PRICE_WIDTH = 108.0f; /* fits "9999.99 EUR" at 16 px */
constexpr float TABLE_GENRE_WIDTH = 160.0f; /* fits "Crime and mystery" at 16 px */
constexpr char BAD_YEAR_FROM[] = "Year from is not a whole number.";
constexpr char BAD_YEAR_TO[] = "Year to is not a whole number.";
constexpr char BAD_PRICE_FROM[] = "Price from is not a valid price.";
constexpr char BAD_PRICE_TO[] = "Price to is not a valid price.";
constexpr char BAD_DATE[] = "Enter a valid date as DD.MM.YYYY.";
constexpr char BAD_ORDER[] = "The from value must not be after the to value.";

using ParseValue = bool (*)(const char *text, int32_t *value);

struct ColumnSpec
{
	const char *name;
	ImGuiTableColumnFlags flags;
	float width;
	ImGuiID sortKey;
};

struct PaneInfo
{
	const char *title;
	const char *one;
	const char *many;
	const char *find[FIND_KINDS];
	const ColumnSpec *columns;
	int columnCount;
};

struct RecordPage
{
	int kind = FindText;
	std::string selected;
	std::string query;
	std::string boundA;
	std::string boundB;
	bool syncSort = false;
};

struct BookForm
{
	std::string isbn;
	std::string title;
	std::string year;
	std::string price;
	int genre = -1;
};

struct ReaderForm
{
	std::string code;
	std::string surname;
	std::string name;
	std::string bookIsbn;
	std::string dateBorrowed;
	std::string returnDate;
};

struct RecordDialog
{
	Modal modal = Modal::None;
	PaneId pane = PaneId::Books;
	std::string key;
	std::string error;
	BookForm book;
	ReaderForm reader;
	int deleteKey = 0;
	std::string value;
	std::string boundA;
	std::string boundB;
	size_t matched = 0;
};

const ImGuiTableColumnFlags FIXED = ImGuiTableColumnFlags_WidthFixed;
const ImGuiTableColumnFlags STRETCH = ImGuiTableColumnFlags_WidthStretch;
const ImGuiTableColumnFlags NO_SORT = ImGuiTableColumnFlags_NoSort;
const ImGuiTableColumnFlags FIRST_SORT = ImGuiTableColumnFlags_DefaultSort | STRETCH;

const ColumnSpec BOOK_COLUMNS[] = {{"ISBN", NO_SORT | FIXED, 128.0f, 0},
								   {"Title", FIRST_SORT, 2.0f, SortByTitle},
								   {"Year", FIXED, 48.0f, SortByYear},
								   {"Price", FIXED, TABLE_PRICE_WIDTH, SortByPrice},
								   {"Genre", NO_SORT | FIXED, TABLE_GENRE_WIDTH, 0}};

const ColumnSpec READER_COLUMNS[] = {{"Code", NO_SORT | FIXED, 52.0f, 0},
									 {"Surname", FIRST_SORT, 1.0f, ReaderSortBySurname},
									 {"Name", FIXED, 90.0f, ReaderSortByName},
									 {"Book", NO_SORT | STRETCH, 1.2f, 0},
									 {"Borrowed", FIXED, 110.0f, ReaderSortByDateBorrowed},
									 {"Return", NO_SORT | FIXED, 110.0f, 0}};

const PaneInfo PANES[] = {
	{"Books", "book", "books", {"Title", "Year", "Price"}, BOOK_COLUMNS, IM_COUNTOF(BOOK_COLUMNS)},
	{"Readers",
	 "reader",
	 "readers",
	 {"Surname", "Name", "Borrowed"},
	 READER_COLUMNS,
	 IM_COUNTOF(READER_COLUMNS)}};

static RecordPage g_pages[2];
static RecordDialog g_dialog;

static RecordPage &page(PaneId id)
{
	return g_pages[static_cast<size_t>(id)];
}

static const PaneInfo &pane(PaneId id)
{
	return PANES[static_cast<size_t>(id)];
}

static bool isBooks(PaneId id)
{
	return id == PaneId::Books;
}

static size_t shownCount(PaneId id)
{
	return isBooks(id) ? g_app.books.count : g_app.readers.count;
}

static size_t totalCount(PaneId id)
{
	return isBooks(id) ? g_app.library.bookCount : g_app.library.readerCount;
}

static const char *rowKey(PaneId id, size_t i)
{
	if (i >= shownCount(id))
		return nullptr;
	if (isBooks(id))
		return g_app.library.books[g_app.books.indexes[i]].isbn;
	return g_app.library.readers[g_app.readers.indexes[i]].code;
}

static bool shownHasKey(PaneId id, const std::string &key)
{
	for (size_t i = 0; i < shownCount(id); ++i)
	{
		if (key == rowKey(id, i))
			return true;
	}
	return false;
}

void guiRecordsSync(void)
{
	for (PaneId id : {PaneId::Books, PaneId::Readers})
	{
		RecordPage &p = page(id);
		if (!p.selected.empty() && shownHasKey(id, p.selected))
			continue;
		const char *first = rowKey(id, 0);
		p.selected = first != nullptr ? first : "";
	}
}

void guiRecordsCloseDialogs(void)
{
	g_dialog = {};
}

static bool parseBounds(const char *fromText, const char *toText, Range *range, ParseValue parse,
						const char *badFrom, const char *badTo, char *error)
{
	Range next;
	if (fromText[0] != '\0' && !parse(fromText, &next.from))
		return failf(error, "%s", badFrom);
	if (toText[0] != '\0' && !parse(toText, &next.to))
		return failf(error, "%s", badTo);
	if (fromText[0] != '\0' && toText[0] != '\0' && next.from > next.to)
		return failf(error, "%s", BAD_ORDER);
	*range = next;
	return true;
}

static bool bookFilter(const RecordPage &p, BookFilter *filter, char *error)
{
	if (p.kind == FindRangeA)
		return parseBounds(p.boundA.c_str(), p.boundB.c_str(), &filter->years, parseIntText,
						   BAD_YEAR_FROM, BAD_YEAR_TO, error);
	if (p.kind == FindRangeB)
		return parseBounds(p.boundA.c_str(), p.boundB.c_str(), &filter->prices, parsePrice,
						   BAD_PRICE_FROM, BAD_PRICE_TO, error);
	filter->title = p.query;
	return true;
}

static bool parseDates(const char *fromText, const char *toText, DateRange *range, char *error)
{
	DateRange next;
	if (fromText[0] != '\0' && !parseDate(fromText, &next.from))
		return failf(error, "%s", BAD_DATE);
	if (toText[0] != '\0' && !parseDate(toText, &next.to))
		return failf(error, "%s", BAD_DATE);
	if (fromText[0] != '\0' && toText[0] != '\0' && compareDate(next.from, next.to) > 0)
		return failf(error, "%s", BAD_ORDER);
	*range = next;
	return true;
}

static bool readerFilter(const RecordPage &p, ReaderFilter *filter, char *error)
{
	if (p.kind == FindRangeB)
		return parseDates(p.boundA.c_str(), p.boundB.c_str(), &filter->dates, error);
	if (p.kind == FindRangeA)
		filter->name = p.query;
	else
		filter->surname = p.query;
	return true;
}

static void runSearch(PaneId id)
{
	char error[ERROR_CAPACITY];
	if (isBooks(id))
	{
		BookFilter next = {};
		if (!bookFilter(page(id), &next, error))
		{
			guiSetStatus(false, error);
			return;
		}
		g_app.books.filter = next;
		libraryRefreshView(&g_app.library, &g_app.books);
	}
	else
	{
		ReaderFilter next = {};
		if (!readerFilter(page(id), &next, error))
		{
			guiSetStatus(false, error);
			return;
		}
		g_app.readers.filter = next;
		libraryRefreshView(&g_app.library, &g_app.readers);
	}
	guiRecordsSync();
	guiSetStatus(true, format("Showing %zu of %zu %s.", shownCount(id), totalCount(id),
							  pluralWord(totalCount(id), pane(id).one, pane(id).many))
						   .c_str());
}

static std::string formDate(Date date)
{
	return isEmptyDate(date) ? std::string() : formatDate(date);
}

static void beginForm(PaneId id, Modal modal)
{
	RecordDialog next;
	next.pane = id;
	next.modal = modal;
	if (modal == Modal::Edit)
	{
		next.key = page(id).selected;
		if (isBooks(id))
		{
			const Book *book = libraryBookByIsbn(&g_app.library, next.key.c_str());
			if (book == nullptr)
				return;
			next.book = {book->isbn, book->title, std::to_string(book->year),
						 formatPrice(book->priceCents), static_cast<int>(book->genre)};
		}
		else
		{
			const Reader *reader = libraryReaderByCode(&g_app.library, next.key.c_str());
			if (reader == nullptr)
				return;
			next.reader = {reader->code,
						   reader->surname,
						   reader->name,
						   reader->loan.bookIsbn,
						   formDate(reader->loan.borrowed),
						   formDate(reader->loan.returned)};
		}
	}
	g_dialog = next;
}

template <size_t N> static void copyText(char (&target)[N], const std::string &text)
{
	const size_t length = std::strlen(text.c_str());
	const size_t count = length < N ? length : N;
	std::memcpy(target, text.c_str(), count);
	std::memset(target + count, 0, N - count);
}

template <size_t N>
static bool copyFormText(char (&target)[N], const std::string &text, const char *fieldName,
						 char *error)
{
	if (std::strlen(text.c_str()) >= N)
		return failf(error, "The %s is too long.", fieldName);
	copyText(target, text);
	return true;
}

static bool submitBook(const RecordDialog &dialog, char *error)
{
	const BookForm &form = dialog.book;
	Book book = {};
	if (!copyFormText(book.isbn, dialog.modal == Modal::Edit ? dialog.key : form.isbn, "ISBN",
					  error) ||
		!libraryCheckIsbn(book.isbn, error))
		return false;
	if (!copyFormText(book.title, form.title, "book title", error) ||
		!libraryCheckBookTitle(book.title, error))
		return false;
	if (!parseIntText(form.year.c_str(), &book.year))
		return failf(error, "Year is not a whole number.");
	if (!parsePrice(form.price.c_str(), &book.priceCents))
		return failf(error, "Price is not a valid price.");
	if (form.genre < 0 || static_cast<unsigned>(form.genre) >= GENRE_COUNT)
		return failf(error, "Choose a genre.");
	book.genre = static_cast<Genre>(form.genre);
	return dialog.modal == Modal::Add ? libraryAddBook(&g_app.library, &book, error)
									  : libraryEditBook(&g_app.library, &book, error);
}

static bool submitReader(const RecordDialog &dialog, char *error)
{
	const ReaderForm &form = dialog.reader;
	Reader reader = {};
	if (!copyFormText(reader.code, dialog.modal == Modal::Edit ? dialog.key : form.code,
					  "reader code", error) ||
		!copyFormText(reader.surname, form.surname, "reader surname", error) ||
		!copyFormText(reader.name, form.name, "reader name", error) ||
		!copyFormText(reader.loan.bookIsbn, form.bookIsbn, "ISBN", error))
		return false;
	if (!form.bookIsbn.empty())
	{
		if (!parseDate(form.dateBorrowed.c_str(), &reader.loan.borrowed))
			return failf(error, "The date borrowed is not a valid date.");
		if (!parseDate(form.returnDate.c_str(), &reader.loan.returned))
			return failf(error, "The return date is not a valid date.");
	}
	return dialog.modal == Modal::Add ? libraryAddReader(&g_app.library, &reader, error)
									  : libraryEditReader(&g_app.library, &reader, error);
}

static bool submitRecord(char *error)
{
	const PaneId id = g_dialog.pane;
	const bool ok = isBooks(id) ? submitBook(g_dialog, error) : submitReader(g_dialog, error);
	if (!ok)
		return false;
	page(id).selected =
		g_dialog.modal == Modal::Edit
			? g_dialog.key.c_str()
			: (isBooks(id) ? g_dialog.book.isbn.c_str() : g_dialog.reader.code.c_str());
	guiRecordsCloseDialogs();
	guiComplete(nullptr);
	return true;
}

static void fieldLabel(const char *label)
{
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::SameLine(LABEL_WIDTH);
	ImGui::SetNextItemWidth(FIELD_WIDTH);
}

static bool textField(const char *label, std::string &value, bool locked = false)
{
	fieldLabel(label);
	ImGui::PushID(label);
	const bool changed =
		ImGui::InputTextWithHint("##v", label, &value, locked ? ImGuiInputTextFlags_ReadOnly : 0);
	ImGui::PopID();
	return changed;
}

static void drawBookForm(BookForm &form, bool editing)
{
	bool changed = textField("ISBN", form.isbn, editing);
	changed = textField("Title", form.title) || changed;
	changed = textField("Year", form.year) || changed;
	changed = textField("Price", form.price) || changed;
	fieldLabel("Genre");
	changed =
		ImGui::Combo("##genre", &form.genre, GENRE_NAMES, static_cast<int>(GENRE_COUNT)) || changed;
	if (changed)
		g_dialog.error.clear();
}

static void drawReaderForm(ReaderForm &form, bool editing)
{
	bool changed = textField("Code", form.code, editing);
	changed = textField("Surname", form.surname) || changed;
	changed = textField("Name", form.name) || changed;
	changed = textField("Book ISBN", form.bookIsbn) || changed;
	changed = textField("Date borrowed", form.dateBorrowed) || changed;
	changed = textField("Return date", form.returnDate) || changed;
	if (changed)
		g_dialog.error.clear();
}

static void beginDelete(PaneId id, bool shown)
{
	const std::string key = page(id).selected;
	if (isBooks(id))
	{
		const char *refusal =
			shown ? libraryShownBookDeleteRefusal(&g_app.library, &g_app.books.filter)
				  : libraryBookDeleteRefusal(&g_app.library, key.c_str());
		if (refusal != nullptr)
		{
			guiSetStatus(false, refusal);
			return;
		}
	}
	g_dialog = {};
	g_dialog.pane = id;
	g_dialog.modal = shown ? Modal::Shown : Modal::Delete;
	g_dialog.key = key;
}

static const char *const *deleteKeys(PaneId id)
{
	return isBooks(id) ? BOOK_DELETE_KEYS : READER_DELETE_KEYS;
}

static bool criterionIsKey(PaneId id, int key)
{
	return key == (isBooks(id) ? static_cast<int>(BookDeleteByIsbn)
							   : static_cast<int>(ReaderDeleteByCode));
}

static bool criterionIsRange(PaneId id, int key)
{
	return isBooks(id) ? key == static_cast<int>(BookDeleteByYear) ||
							 key == static_cast<int>(BookDeleteByPrice)
					   : key == static_cast<int>(ReaderDeleteByBorrowed);
}

static std::string capital(const char *text)
{
	std::string word(text);
	if (!word.empty())
		word[0] = static_cast<char>(toupper(static_cast<unsigned char>(word[0])));
	return word;
}

static bool deleteBounds(const RecordDialog &dialog, Range *range, DateRange *dates, char *error)
{
	const int key = dialog.deleteKey;
	*range = Range();
	*dates = DateRange();
	if (isBooks(dialog.pane))
	{
		if (key == static_cast<int>(BookDeleteByYear))
			return parseBounds(dialog.boundA.c_str(), dialog.boundB.c_str(), range, parseIntText,
							   BAD_YEAR_FROM, BAD_YEAR_TO, error);
		if (key == static_cast<int>(BookDeleteByPrice))
			return parseBounds(dialog.boundA.c_str(), dialog.boundB.c_str(), range, parsePrice,
							   BAD_PRICE_FROM, BAD_PRICE_TO, error);
		return true;
	}
	if (key == static_cast<int>(ReaderDeleteByBorrowed))
		return parseDates(dialog.boundA.c_str(), dialog.boundB.c_str(), dates, error);
	return true;
}

static bool criterionEmpty(const RecordDialog &dialog)
{
	if (criterionIsRange(dialog.pane, dialog.deleteKey))
		return dialog.boundA.empty() && dialog.boundB.empty();
	return dialog.value.empty();
}

static void updateDeleteMatches(RecordDialog &dialog)
{
	char error[ERROR_CAPACITY];
	Range range;
	DateRange dates;
	dialog.matched = 0;
	if (criterionEmpty(dialog))
	{
		dialog.error.clear();
		return;
	}
	if (!deleteBounds(dialog, &range, &dates, error))
	{
		dialog.error = error;
		return;
	}
	if (isBooks(dialog.pane))
	{
		dialog.matched =
			libraryCountBooksBy(&g_app.library, static_cast<BookDeleteKey>(dialog.deleteKey),
								dialog.value.c_str(), range);
	}
	else
	{
		dialog.matched =
			libraryCountReadersBy(&g_app.library, static_cast<ReaderDeleteKey>(dialog.deleteKey),
								  dialog.value.c_str(), dates);
	}
	dialog.error.clear();
}

static bool deleteByCriterion(const RecordDialog &dialog, size_t *deleted, char *error)
{
	Range range;
	DateRange dates;
	char message[ERROR_CAPACITY];
	if (!deleteBounds(dialog, &range, &dates, message))
		return failf(error, "%s", message);
	if (isBooks(dialog.pane))
	{
		return libraryDeleteBooksBy(&g_app.library, static_cast<BookDeleteKey>(dialog.deleteKey),
									dialog.value.c_str(), range, deleted, error);
	}
	return libraryDeleteReadersBy(&g_app.library, static_cast<ReaderDeleteKey>(dialog.deleteKey),
								  dialog.value.c_str(), dates, deleted, error);
}

static void beginDeleteBy(PaneId id, int key)
{
	RecordDialog next;
	next.pane = id;
	next.modal = Modal::By;
	next.deleteKey = key;
	if (criterionIsKey(id, key))
		next.value = page(id).selected;
	g_dialog = next;
	updateDeleteMatches(g_dialog);
}

static bool deleteRecords(const RecordDialog &dialog, char *error)
{
	Library *library = &g_app.library;
	if (dialog.modal == Modal::Shown)
		return isBooks(dialog.pane) ? libraryDeleteShown(library, &g_app.books.filter, error)
									: libraryDeleteShown(library, &g_app.readers.filter, error);
	return isBooks(dialog.pane) ? libraryDeleteBook(library, dialog.key.c_str(), error)
								: libraryDeleteReader(library, dialog.key.c_str(), error);
}

static std::string deleteQuestion(const RecordDialog &dialog)
{
	const PaneId id = dialog.pane;
	const size_t count = shownCount(id);
	const char *key = dialog.key.c_str();
	if (dialog.modal == Modal::Shown)
		return format("Delete %zu shown %s?", count,
					  pluralWord(count, pane(id).one, pane(id).many));
	if (isBooks(id))
		return format("Delete ISBN %s?", key);
	const Reader *reader = libraryReaderByCode(&g_app.library, key);
	if (reader != nullptr && reader->loan.bookIsbn[0] != '\0')
		return format("Delete reader %s and release their book?", key);
	return format("Delete reader %s?", key);
}

static void sortBooks(ImGuiID key, bool descending)
{
	g_app.books.sortKey = static_cast<BookSortKey>(key);
	g_app.books.descending = descending;
	libraryRefreshView(&g_app.library, &g_app.books);
}

static void sortReaders(ImGuiID key, bool descending)
{
	g_app.readers.sortKey = static_cast<ReaderSortKey>(key);
	g_app.readers.descending = descending;
	libraryRefreshView(&g_app.library, &g_app.readers);
}

static void applySort(PaneId id)
{
	ImGuiTableSortSpecs *specs = ImGui::TableGetSortSpecs();
	if (specs == nullptr || !specs->SpecsDirty)
		return;
	if (specs->SpecsCount > 0 && specs->Specs[0].ColumnUserID != 0)
	{
		const ImGuiID key = specs->Specs[0].ColumnUserID;
		const bool descending = specs->Specs[0].SortDirection == ImGuiSortDirection_Descending;
		if (isBooks(id))
			sortBooks(key, descending);
		else
			sortReaders(key, descending);
	}
	specs->SpecsDirty = false;
}

static void drawCells(PaneId id, const char *const *cells, int count, bool selected)
{
	if (ImGui::Selectable(cells[0], selected,
						  ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap))
		page(id).selected = cells[0];
	for (int i = 1; i < count; ++i)
	{
		ImGui::TableNextColumn();
		ImGui::TextUnformatted(cells[i]);
	}
}

static void drawRow(PaneId id, size_t row, bool selected)
{
	if (isBooks(id))
	{
		const Book *book = &g_app.library.books[g_app.books.indexes[row]];
		const std::string year = std::to_string(book->year);
		const std::string price = formatPrice(book->priceCents) + " EUR";
		const char *cells[] = {book->isbn, book->title, year.c_str(), price.c_str(),
							   GENRE_NAMES[book->genre]};
		drawCells(id, cells, IM_COUNTOF(cells), selected);
		return;
	}
	const Reader *reader = &g_app.library.readers[g_app.readers.indexes[row]];
	const Loan *loan = &reader->loan;
	const Book *held =
		loan->bookIsbn[0] != '\0' ? libraryBookByIsbn(&g_app.library, loan->bookIsbn) : nullptr;
	const std::string borrowed = formatDate(loan->borrowed);
	const std::string returned = formatDate(loan->returned);
	const char *title =
		held != nullptr ? held->title : (loan->bookIsbn[0] != '\0' ? loan->bookIsbn : "none");
	const char *cells[] = {reader->code, reader->surname,  reader->name,
						   title,		 borrowed.c_str(), returned.c_str()};
	drawCells(id, cells, IM_COUNTOF(cells), selected);
}

static void syncSortColumn(PaneId id)
{
	RecordPage &p = page(id);
	if (!p.syncSort)
		return;
	p.syncSort = false;
	const ImGuiID key = isBooks(id) ? static_cast<ImGuiID>(g_app.books.sortKey)
									: static_cast<ImGuiID>(g_app.readers.sortKey);
	const bool descending = isBooks(id) ? g_app.books.descending : g_app.readers.descending;
	const PaneInfo &info = pane(id);
	for (int i = 0; i < info.columnCount; ++i)
	{
		if (info.columns[i].sortKey == key)
		{
			ImGui::TableSetColumnSortDirection(
				i, descending ? ImGuiSortDirection_Descending : ImGuiSortDirection_Ascending,
				false);
			return;
		}
	}
}

static void drawTable(PaneId id)
{
	const PaneInfo &info = pane(id);
	if (shownCount(id) == 0)
	{
		ImGui::Text(totalCount(id) == 0 ? "No %s yet." : "No %s match the filter.", info.many);
		return;
	}
	const ImGuiTableFlags flags = ImGuiTableFlags_Sortable | ImGuiTableFlags_ScrollX |
								  ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
								  ImGuiTableFlags_Borders | ImGuiTableFlags_SizingStretchProp;
	const float avail = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize;
	const float innerWidth = std::max(TABLE_MIN_INNER_WIDTH, avail);
	if (!ImGui::BeginTable(info.many, info.columnCount, flags, ImVec2(0.0f, 0.0f), innerWidth))
		return;
	for (int i = 0; i < info.columnCount; ++i)
	{
		const ColumnSpec &column = info.columns[i];
		ImGui::TableSetupColumn(column.name, column.flags, column.width, column.sortKey);
	}
	syncSortColumn(id);
	ImGui::TableSetupScrollFreeze(1, 1);
	ImGui::TableHeadersRow();
	applySort(id);
	ImGuiListClipper clipper;
	clipper.Begin(static_cast<int>(shownCount(id)));
	while (clipper.Step())
	{
		for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
		{
			const char *key = rowKey(id, static_cast<size_t>(row));
			ImGui::PushID(row);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			drawRow(id, static_cast<size_t>(row), key != nullptr && page(id).selected == key);
			ImGui::PopID();
		}
	}
	ImGui::EndTable();
}

static void drawSearchRow(PaneId id)
{
	RecordPage &p = page(id);
	ImGui::SetNextItemWidth(FIND_WIDTH);
	bool changed = ImGui::Combo("##find", &p.kind, pane(id).find, FIND_KINDS);
	const bool range = p.kind == FindRangeB || (isBooks(id) && p.kind == FindRangeA);
	ImGui::SameLine();
	float width = ImGui::GetContentRegionAvail().x;
	if (range)
	{
		width = (width - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
		ImGui::SetNextItemWidth(width);
		changed |= ImGui::InputTextWithHint("##from", "from", &p.boundA);
		ImGui::SameLine();
	}
	ImGui::SetNextItemWidth(width);
	if (range)
		changed |= ImGui::InputTextWithHint("##to", "to", &p.boundB);
	else
		changed |= ImGui::InputTextWithHint("##query", "type to filter", &p.query);
	if (changed)
		runSearch(id);
}

static void drawToolbar(PaneId id)
{
	const std::string shown = format("Shown (%zu)", shownCount(id));
	if (ImGui::Button("Add"))
		beginForm(id, Modal::Add);
	ImGui::SameLine();
	ImGui::BeginDisabled(page(id).selected.empty());
	if (ImGui::Button("Edit"))
		beginForm(id, Modal::Edit);
	ImGui::SameLine();
	if (ImGui::Button("Delete"))
		beginDelete(id, false);
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(shownCount(id) == 0);
	if (ImGui::Button(shown.c_str()))
		beginDelete(id, true);
	ImGui::EndDisabled();
}

void guiRecordsDrawPane(PaneId id)
{
	ImGui::TextUnformatted(pane(id).title);
	drawToolbar(id);
	drawSearchRow(id);
	drawTable(id);
}

void guiRecordsShowAll(PaneId id)
{
	RecordPage &p = page(id);
	p.query.clear();
	p.boundA.clear();
	p.boundB.clear();
	runSearch(id);
}

void guiRecordsOpenForm(PaneId id, bool editing)
{
	beginForm(id, editing ? Modal::Edit : Modal::Add);
}

void guiRecordsOpenDelete(PaneId id, bool shown)
{
	beginDelete(id, shown);
}

void guiRecordsOpenDeleteBy(PaneId id, int key)
{
	beginDeleteBy(id, key);
}

void guiRecordsSortBooks(BookSortKey key, bool descending)
{
	sortBooks(key, descending);
	page(PaneId::Books).syncSort = true;
}

void guiRecordsSortReaders(ReaderSortKey key, bool descending)
{
	sortReaders(key, descending);
	page(PaneId::Readers).syncSort = true;
}

bool guiRecordsHasSelection(PaneId id)
{
	return !page(id).selected.empty();
}

static void drawDeleteByForm(RecordDialog &dialog)
{
	const PaneId id = dialog.pane;
	const char *const *keys = deleteKeys(id);
	const int key = dialog.deleteKey;
	bool changed = false;
	if (criterionIsRange(id, key))
	{
		changed = textField("From", dialog.boundA) || changed;
		changed = textField("To", dialog.boundB) || changed;
	}
	else
	{
		const std::string label = capital(keys[key]);
		changed = textField(label.c_str(), dialog.value) || changed;
	}
	if (changed)
		updateDeleteMatches(dialog);
	if (criterionEmpty(dialog))
		ImGui::Text("Enter the %s to delete by.", keys[key]);
	else if (dialog.matched == 1)
		ImGui::Text("%zu %s matches.", dialog.matched,
					pluralWord(dialog.matched, pane(id).one, pane(id).many));
	else
		ImGui::Text("%zu %s match.", dialog.matched,
					pluralWord(dialog.matched, pane(id).one, pane(id).many));
}

void guiRecordsDrawDialogs(void)
{
	const PaneId id = g_dialog.pane;
	const Modal modal = g_dialog.modal;
	const bool form = modal == Modal::Add || modal == Modal::Edit;
	const bool by = modal == Modal::By;
	const bool shown = modal == Modal::Shown;
	const std::string title =
		form ? format("%s %s", modal == Modal::Add ? "Add" : "Edit", pane(id).one)
			 : (by ? format("Delete %s by %s", pane(id).many, deleteKeys(id)[g_dialog.deleteKey])
				   : (shown ? "Delete shown" : format("Delete %s", pane(id).one)));
	const std::string popup = title + "###RecordDialog";
	if (modal != Modal::None && !ImGui::IsPopupOpen(popup.c_str()))
		ImGui::OpenPopup(popup.c_str());
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
							ImVec2(0.5f, 0.5f));
	if (!ImGui::BeginPopupModal(popup.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	/* Close the popup in its own scope after an external reset. */
	if (modal == Modal::None)
	{
		ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
		return;
	}
	if (form)
	{
		if (isBooks(id))
			drawBookForm(g_dialog.book, modal == Modal::Edit);
		else
			drawReaderForm(g_dialog.reader, modal == Modal::Edit);
	}
	else if (by)
		drawDeleteByForm(g_dialog);
	else
		ImGui::TextUnformatted(deleteQuestion(g_dialog).c_str());
	if (!g_dialog.error.empty())
		ImGui::TextColored(GUI_RED, "%s", g_dialog.error.c_str());
	const bool cancel = ImGui::Button("Cancel", GUI_BUTTON);
	ImGui::SameLine();
	ImGui::BeginDisabled(by && g_dialog.matched == 0);
	const bool apply = ImGui::Button(
		form ? (modal == Modal::Add ? title.c_str() : "Apply") : "Delete", GUI_BUTTON);
	ImGui::EndDisabled();
	if (cancel)
		guiRecordsCloseDialogs();
	else if (apply)
	{
		char error[ERROR_CAPACITY];
		error[0] = '\0';
		if (form)
		{
			if (!submitRecord(error))
				g_dialog.error = error;
		}
		else
		{
			const std::string done =
				format("Deleted %zu shown %s.", shownCount(id),
					   pluralWord(shownCount(id), pane(id).one, pane(id).many));
			size_t deleted = 0;
			const bool ok =
				by ? deleteByCriterion(g_dialog, &deleted, error) : deleteRecords(g_dialog, error);
			std::string message;
			if (by)
				message = format("Deleted %zu %s.", deleted,
								 pluralWord(deleted, pane(id).one, pane(id).many));
			else if (shown)
				message = done;
			guiRecordsCloseDialogs();
			if (ok)
				guiComplete(by || shown ? message.c_str() : nullptr);
			else
				guiSetStatus(false, error);
		}
	}
	if (g_dialog.modal == Modal::None)
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}
