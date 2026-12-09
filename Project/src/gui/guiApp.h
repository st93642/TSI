#ifndef GUI_APP_H
#define GUI_APP_H

#include "imgui.h"
#include "library.h"

#include <cstddef>
#include <cstdint>
#include <string>

constexpr int GUI_WINDOW_WIDTH = 1280;
constexpr int GUI_WINDOW_HEIGHT = 800;
constexpr int GUI_MIN_WINDOW_WIDTH = 960;
constexpr int GUI_MIN_WINDOW_HEIGHT = 600;
constexpr float GUI_FONT = 16.0f;
constexpr float GUI_PAD = 8.0f;
const ImVec2 GUI_BUTTON(120.0f, 0.0f);
const ImVec4 GUI_RED(0.95f, 0.35f, 0.35f, 1.0f);

struct AppState
{
	Library library;
	std::string directory;
	BookView books;
	ReaderView readers;
	bool unsaved;
};

extern AppState g_app;

bool guiSetStatus(bool ok, const char *message);
void guiComplete(const char *message);

enum class PaneId
{
	Books,
	Readers
};

/* One caption per delete criterion, in the order of BookDeleteKey and ReaderDeleteKey. */
constexpr int DELETE_KINDS = 4;
constexpr const char *const BOOK_DELETE_KEYS[DELETE_KINDS] = {"ISBN", "title", "year range",
															  "price range"};
constexpr const char *const READER_DELETE_KEYS[DELETE_KINDS] = {"code", "surname", "name",
																"borrowed range"};

void guiRecordsDrawPane(PaneId id);
void guiRecordsDrawDialogs(void);
void guiRecordsCloseDialogs(void);
void guiRecordsSync(void);

void guiRecordsShowAll(PaneId id);
void guiRecordsOpenForm(PaneId id, bool editing);
void guiRecordsOpenDelete(PaneId id, bool shown);
void guiRecordsOpenDeleteBy(PaneId id, int key);
void guiRecordsSortBooks(BookSortKey key, bool descending);
void guiRecordsSortReaders(ReaderSortKey key, bool descending);
bool guiRecordsHasSelection(PaneId id);

#endif /* GUI_APP_H */
