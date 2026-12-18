<!--
File: MANPAGE.md
Updated: Dec 17 2026 st93642
-->

# MANPAGE

Transport and Telecommunication Institute (TSI), Individual project 1.
Igors Oleinikovs, student code 93642. English version. [Russian version](MANPAGE_RU.md).

## Name

`individualProjectGui`, a small library program for books and readers. The data is kept in two
binary files and handled through a window drawn with Dear ImGui 1.93, GLFW 3.4 and OpenGL 3.

## Synopsis

```text
individualProjectGui [data folder]
```

With no argument the program uses the folder `data` in the working directory and creates it
when it is missing. With an argument the folder must already exist. Only the first argument is
used. A folder with neither data file opens as an empty library. The program returns 0 after a
normal close and 1 when the window cannot be opened or the data cannot be loaded.

## Binary file format

A data folder holds two data files, and may also hold a journal from a save that did not finish.

| Path | Contents |
|---|---|
| `books.bin` | 0 to 1000 books, 148 bytes each |
| `readers.bin` | 0 to 1000 readers, 128 bytes each, each with at most one borrowed book |
| `library.journal` | Left only by a save that did not finish: 28-byte header, then the books and readers of that save |
| `data_demo` | Sample folder: 5 books and 3 readers, two of them with a loan |
| `data_large` | Large sample folder: 990 books and 120 readers, 72 of them with a loan |
| `data` | Default folder, created on the first run without an argument |

When both files are missing the library opens empty. When only one of them is missing the load
fails with "The data set is incomplete. Missing books.bin." (or `readers.bin`).

Each file is a 16-byte header followed by `count` records. A record is the exact memory image of
the C++ structure `Book` or `Reader`, so numbers are 32-bit integers in the byte order of the
computer (little endian on the x86-64 and ARM computers that can run the window). The program
supports only little-endian processors: big-endian machines are not supported, because the Dear
ImGui window needs a desktop with OpenGL, which such machines do not offer. `static_assert` lines in `dataTypes.h`
and `fileStorage.cpp` stop the build if a compiler lays the structures out with other sizes.

| Offset | Size | Header field | Value |
|---|---|---|---|
| 0 | 8 | `reserved` | Written as zero bytes, not checked on load (older files may hold a text marker) |
| 8 | 4 | `recordSize` | `int32_t`, must be 148 in `books.bin` and 128 in `readers.bin` |
| 12 | 4 | `count` | `int32_t`, number of records, 0 to 1000 |

The file length must be exactly `16 + count * recordSize` bytes.

Book record, 148 bytes:

| Offset | Size | Field | Contents |
|---|---|---|---|
| 0 | 14 | `isbn` | 13 digits and a NUL |
| 14 | 120 | `title` | Text, NUL, then any bytes (new records use zero bytes) |
| 134 | 2 | `pad` | Padding so that `year` starts at a multiple of 4 |
| 136 | 4 | `year` | `int32_t`, publication year |
| 140 | 4 | `priceCents` | `int32_t`, price in whole cents, 1234 means 12.34 EUR |
| 144 | 4 | `genre` | `Genre` enum stored as `int32_t`, 0 to 19 |

Reader record, 128 bytes, with the nested `Loan` and two nested `Date` structures:

| Offset | Size | Field | Contents |
|---|---|---|---|
| 0 | 8 | `code` | Reader code text and NUL |
| 8 | 40 | `surname` | Text and NUL |
| 48 | 40 | `name` | Text and NUL |
| 88 | 14 | `loan.bookIsbn` | ISBN of the borrowed book and NUL, or zero bytes for no loan |
| 102 | 2 | `loan.pad` | Padding |
| 104 | 12 | `loan.borrowed` | `Date`: `year`, `month`, `day`, three `int32_t` |
| 116 | 12 | `loan.returned` | `Date`: agreed return date, three `int32_t` |

A date with all three fields 0 is an empty date and means "no date". Without a loan both dates are
empty.

Before the data files are read, load looks for `library.journal`. If it is valid, load first writes
both data files from it and the status later starts with "Finished an interrupted save." A damaged
or incomplete journal is deleted and the status starts with "Deleted a damaged save journal." If
that write fails, the start screen shows "Cannot finish the interrupted save." and the journal
stays.

The journal is a 28-byte header followed by all books and then all readers of that save.

| Offset | Size | Field | Value |
|---|---|---|---|
| 0 | 8 | `magic` | The characters `LIBJRNL1` |
| 8 | 4 | `bookRecordSize` | `int32_t`, 148 |
| 12 | 4 | `readerRecordSize` | `int32_t`, 128 |
| 16 | 4 | `bookCount` | `int32_t`, 0 to 1000 |
| 20 | 4 | `readerCount` | `int32_t`, 0 to 1000 |
| 24 | 4 | `crc32` | `uint32_t`, CRC-32 of bytes 0 to 23, all books and all readers |
| 28 | varies | records | `bookCount` books of 148 bytes, then `readerCount` readers of 128 bytes |

The journal of `data_demo` has 28 + 5 x 148 + 3 x 128 = 1,152 bytes. There is no padding
(`static_assert` on 28).

Load then checks the header, the record size, the count, the exact file length, that every text
field ends with a NUL inside its field, that every book genre is in the fixed list, that every book
price is from 0.00 to 9999.99, that every stored date is empty or a real calendar date, that each
loan names an existing book and that no book is lent to two readers. Load does not check the ISBN
shape, empty texts, year ranges or duplicate keys in a hand-made file. Add and Edit check all of
those.

Files written by earlier versions of the program have a different header or record size, so the
header and length checks refuse them.

Value rules used by Add and Edit:

| Value | Rule |
|---|---|
| ISBN | Exactly 13 digits, unique, cannot be changed by Edit (no prefix or check digit test) |
| Title | 1 to 119 bytes |
| Year | 1900 to `CURRENT_YEAR + 1`, that is 1900 to 2027 |
| Price | Typed as `12`, `12.5` or `12.50`, 0.00 to 9999.99 EUR |
| Genre | One of the 20 names in `GENRE_NAMES` |
| Reader code | 1 to 7 bytes, unique, cannot be changed by Edit |
| Surname, name | 1 to 39 bytes each |
| Book ISBN of a loan | Empty, or 13 digits of an existing book that no other reader holds |
| Dates of a loan | Typed and shown as `DD.MM.YYYY`, real calendar dates from 1900 to 9999, return date not before the date borrowed. They are ignored and stored as empty when the Book ISBN is empty |

## Build and run

Run the commands in the project root. The code is C++17. Dear ImGui and GLFW are kept in
`third_party` and are built with the program, so nothing is downloaded. Three routes build the
same program: the hand-written Visual Studio solution, CMake and the `Makefile`.

Route 1, Visual Studio. Open `individualProject.sln` in the project root and press F5. This is the
route the assignment asks for. The solution holds one project, `vs/individualProjectGui.vcxproj`,
with the configurations `Debug|x64` and `Release|x64`, the toolset `$(DefaultPlatformToolset)` and
`WindowsTargetPlatformVersion` `10.0`. It compiles the five `.cpp` files of `src`, the seven
vendored ImGui files and the vendored GLFW, defines `_GLFW_WIN32`, `WIN32` and
`_CRT_SECURE_NO_WARNINGS`, asks for `Level4` warnings in `src` and `TurnOffAllWarnings` in
`third_party`, and links `opengl32.lib`, `gdi32.lib`, `user32.lib` and `shell32.lib`. The include
folders are `src/core`, `src/gui`, `third_party/imgui` with `backends` and `misc/cpp`, and
`third_party/glfw/include`. The output goes to `$(SolutionDir)vs\bin` and the intermediates to
`$(SolutionDir)vs\obj`. Both are build output and are not part of the submission. Both
configurations were built with MSBuild 18 (MSVC 14.52, toolset `v145`) without changing the project,
and the program ran on `data_demo`.

The project lists its files by name, so a new source file must also be added to
`vs/individualProjectGui.vcxproj` and to `vs/individualProjectGui.vcxproj.filters`. Both
configurations set the debugger working directory to `$(SolutionDir)` and the command argument
`data_demo`, so F5 opens the sample folder from the project root. Both configurations also list
the argument history `data|data_large|data_demo|`, in the project file and again in
`vs/individualProjectGui.vcxproj.user`. This list fills the drop-down of command line arguments
next to the green start arrow, so `data_demo`, `data_large` and `data` can be picked there without
editing the project settings. The argument can still be changed
under Configuration properties, Debugging, Command arguments. The built file can be run from a
terminal:

```text
vs\bin\x64\Release\individualProjectGui.exe data_demo
```

Route 2, CMake. `CMakeLists.txt` builds the same sources and `CMakePresets.json` holds the presets.
A plain build with the generator of the machine needs no preset:

```text
cmake -S . -B build
cmake --build build
```

The program then sits in the build folder: `.\build\individualProjectGui.exe data_demo` on Windows
with MinGW, `./build/individualProjectGui data_demo` on Linux, and under `build\Release` for a
Visual Studio generator. The presets of `CMakePresets.json` do the same into their own folder.

Windows with Visual Studio 2026 (the preset writes `build/vs/individualProject.slnx`, which is a
different file from the hand-written `individualProject.sln` above. The start project is
`individualProjectGui` with the argument `data_demo`):

```text
cmake --preset vs
cmake --build --preset vs-release
.\build\vs\Release\individualProjectGui.exe data_demo
```

Windows with MinGW:

```text
cmake --preset mingw
cmake --build --preset mingw
.\build\mingw\individualProjectGui.exe data_demo
```

Linux (g++, OpenGL development files, a system GLFW or the X11 files needed for the bundled one):

```text
cmake --preset linux
cmake --build --preset linux
./build/linux/individualProjectGui data_demo
```

Route 3, the `Makefile`. It builds the same sources with `g++` and the bundled GLFW: `make`,
`make run` (which runs the program on `data`) and `make format-check`. `.clang-format` sits in the
project root, so `format-check` of the `Makefile` and of CMake finds a style and passes. It checks
`src` without changing it. The CMake target looks for `clang-format-18` and then for
`clang-format`. The run of 06.12.2026 used clang-format 23.1.3. There are no test targets.

## Using the program

The window shows the Books pane on the left, the Readers pane on the right and two lines of
statistics below them. The menu bar holds the File menu, a Books menu and a Readers menu, the
"Saved" or "Unsaved changes" flag and the last status message. A red message is an error.

- **File, Save** writes the journal and then both files. It is enabled only when there are unsaved
  changes. On failure the reason is shown in red. If a data file was already replaced, the message
  ends with "The save will be finished at the next start."
- **File, Exit** or the window close button ends the program. With unsaved changes the question
  "Save changes before closing?" offers Save, Discard and Cancel. After a failed save in which no
  data file was replaced, Discard also deletes the journal, so the next start has the old data.
  After a failed save in which a data file was already replaced, the question shows two red lines:
  "The last save was only partly written." and "The next start will finish it, even after Discard."
  Discard then keeps the journal.
- The **Books** and **Readers** menus repeat the commands of the table below them, one menu per
  pane: **Show all**, **Add**, **Edit selected**, **Delete selected**, **Delete shown (N)**,
  **Delete by** and **Sort**. Edit selected and Delete selected need a selected row, Delete shown
  (N) needs a row that is shown.
- **Sort** lists Title, Year and Price for books and Surname, Name and Borrowed for readers. The
  column in use is ticked. Choosing it again reverses the order, choosing another column starts
  with the A to Z or small to large order. This is the same sorting as a header click.
- **Delete by** opens a dialog for one named criterion, whatever is on the screen: ISBN, title,
  year range and price range for books, code, surname, name and borrowed range for readers. The
  window is titled "Delete books by title" and the like. A text criterion has one field, a range
  criterion has From and To, typed as in the filter row (`DD.MM.YYYY` for dates). The key criterion
  starts with the selected record already typed in. Under the fields the dialog counts while you
  type: "4 books match." or "1 book matches." When nothing is typed yet it says "Enter the title to delete by." instead,
  and the Delete button stays disabled while nothing matches. An unusable bound shows its reason in
  red under the fields.
- A **Delete by** that is confirmed closes the dialog and reports "Deleted 4 books." A borrowed book
  refuses the whole command: the red status line then says "Cannot delete the matching books because
  at least one is borrowed." for a title, year or price criterion, or "Cannot delete a book that is
  currently borrowed." for the ISBN criterion. Deleting readers is never refused and frees their
  books.
- **Add** opens an empty form. **Edit** opens the selected record. The key (ISBN or code) is read
  only in Edit. A refused form stays open and shows the reason in red under the fields.
- **Delete** asks "Delete ISBN ...?" or "Delete reader ...?" and deletes the selected record. A
  borrowed book cannot be deleted: the red message "Cannot delete a book that is currently
  borrowed." appears at once and no question is asked. Deleting a reader with a loan releases the
  book.
- **Shown (N)** deletes all N records shown by the applied filter after a question. For books the
  whole command is refused at once, with no question, when any shown book is borrowed. The report
  says "Deleted N shown books."
- **Filter row**: choose a criterion in the list (Books: Title, Year, Price. Readers: Surname,
  Name, Borrowed) and type. The table updates while typing. Title, surname and name match any part
  of the text and ignore the case of English letters. Year, price and borrowed date use a range:
  both limits are included and an empty limit means no limit. Dates are typed as `DD.MM.YYYY`. A
  value that cannot be read shows a red message and keeps the previous filter.
- **Sorting**: click the Title, Year or Price header (Books) or the Surname, Name or Borrowed
  header (Readers). A second click reverses the order. Equal keys keep their stored order.
- Click a row to select it. Changes stay in memory until File, Save. After a start that finished
  an interrupted save, the status begins with "Finished an interrupted save." After a damaged
  journal was deleted it begins with "Deleted a damaged save journal."

The filter row and the Delete by dialog select records in different ways. The filter row only
changes what the table shows, and the delete shown command works on those rows. A delete by
criterion stands on its own: the other search fields of the filter row play no part, and the
criterion can reach records that the table does not show.

## How it works, step by step

This section follows one run of the program from the start to the exit. Each step names the functions that do the work, and the names link to their entries in the function reference.

**1. Start.** [`main`](#main) takes the data folder from the first argument, or uses `data` when there is none. It sets [`onError`](#onerror) as the GLFW error callback, starts GLFW and then calls [`openWindow`](#openwindow) and [`initImGui`](#initimgui). If one of them fails it prints "Failed to start the user interface." and the program returns 1. Otherwise it calls [`prepareLibrary`](#preparelibrary) and [`runLoop`](#runloop), and at the end it shuts the backends down. The exit code is 0 when the library was loaded and 1 when it was not.

**2. Load and recovery.** [`prepareLibrary`](#preparelibrary) creates the default folder `data` when no argument was given. A named folder that does not exist is refused with "The data folder was not found." Then it calls [`libraryLoad`](#libraryload), which works in this order:

1. [`recoverJournal`](#recoverjournal) looks for `library.journal`. A valid journal (checked by [`readValidJournal`](#readvalidjournal) with [`journalCrc32`](#journalcrc32) and [`crc32Update`](#crc32update)) is written to both tables with [`writeTable`](#writetable) and then deleted. A damaged journal is deleted and the old tables are kept. Stale `.tmp` files are removed as well.
2. When only one of `books.bin` and `readers.bin` exists, the load fails with "The data set is incomplete. Missing ..." When neither exists, the library is empty.
3. [`readTable`](#readtable) reads each file (through [`readRecords`](#readrecords)) and checks the 16-byte header and the exact file length.
4. [`checkLoaded`](#checkloaded) checks the texts, the genres, the prices, the dates and the loans.

The data goes into a temporary `Library` that replaces the live one only after every step succeeded. After a good load [`prepareLibrary`](#preparelibrary) fills both views with [`libraryRefreshView`](#libraryrefreshview-books), writes the status with [`setCountStatus`](#setcountstatus) ("Loaded 5 books and 3 readers.", with "Finished an interrupted save. " or "Deleted a damaged save journal. " in front when a journal was found) and selects the first rows with [`guiRecordsSync`](#guirecordssync). After a failure the window shows only the failure screen of [`drawFrame`](#drawframe).

**3. The frame loop.** [`runLoop`](#runloop) waits for an event for 0.016 seconds at most and then calls [`renderFrame`](#renderframe), unless the window is minimized. [`renderFrame`](#renderframe) calls [`drawFrame`](#drawframe), which draws the menu bar ([`drawMenuBar`](#drawmenubar)), the two panes ([`guiRecordsDrawPane`](#guirecordsdrawpane) for Books and for Readers), the statistics ([`drawStats`](#drawstats)), the open record dialog ([`guiRecordsDrawDialogs`](#guirecordsdrawdialogs)) and the close question ([`drawUnsaved`](#drawunsaved)). A pane is drawn by [`drawToolbar`](#drawtoolbar), [`drawSearchRow`](#drawsearchrow) and [`drawTable`](#drawtable), and the table draws each visible row with [`drawRow`](#drawrow) and [`drawCells`](#drawcells). The draw functions react to clicks in the same call, so there is no separate event step.

**4. The menus.** [`drawMenuBar`](#drawmenubar) draws File, Books and Readers. File, Save calls [`saveFiles`](#savefiles) and File, Exit calls [`askClose`](#askclose). [`drawPaneMenu`](#drawpanemenu) draws the Books or the Readers menu and [`drawSortMenu`](#drawsortmenu) its Sort submenu. Each item calls one of the commands [`guiRecordsShowAll`](#guirecordsshowall), [`guiRecordsOpenForm`](#guirecordsopenform), [`guiRecordsOpenDelete`](#guirecordsopendelete), [`guiRecordsOpenDeleteBy`](#guirecordsopendeleteby), [`guiRecordsSortBooks`](#guirecordssortbooks) and [`guiRecordsSortReaders`](#guirecordssortreaders), and [`guiRecordsHasSelection`](#guirecordshasselection) decides which items are enabled. The buttons of a pane end in the same functions ([`beginForm`](#beginform) and [`beginDelete`](#begindelete)).

**5. Add and Edit.** [`beginForm`](#beginform) opens the dialog, [`drawBookForm`](#drawbookform) or [`drawReaderForm`](#drawreaderform) draws the fields and [`guiRecordsDrawDialogs`](#guirecordsdrawdialogs) handles the buttons. The button calls [`submitRecord`](#submitrecord), which calls [`submitBook`](#submitbook) or [`submitReader`](#submitreader). They copy each text with [`copyFormText`](#copyformtext), read the numbers and dates with [`parseIntText`](#parseinttext), [`parsePrice`](#parseprice) and [`parseDate`](#parsedate) and give the finished record to the core: [`libraryAddBook`](#libraryaddbook), [`libraryEditBook`](#libraryeditbook), [`libraryAddReader`](#libraryaddreader) or [`libraryEditReader`](#libraryeditreader). The core checks the fields ([`validateBookFields`](#validatebookfields), [`validateReaderFields`](#validatereaderfields) and [`validateReaderLoan`](#validatereaderloan)) and changes the array only when everything is fine. A refusal stays in the dialog in red. On success [`guiComplete`](#guicomplete) sets the unsaved flag, refreshes the views and says "Change applied. Press Save to write the files."

**6. Delete and Delete shown.** [`beginDelete`](#begindelete) first asks the core for a refusal ([`libraryBookDeleteRefusal`](#librarybookdeleterefusal) or [`libraryShownBookDeleteRefusal`](#libraryshownbookdeleterefusal)). A borrowed book gives a red status message and no question. Otherwise the question from [`deleteQuestion`](#deletequestion) opens. The button calls [`deleteRecords`](#deleterecords), which uses [`libraryDeleteBook`](#librarydeletebook), [`libraryDeleteReader`](#librarydeletereader) or [`libraryDeleteShown`](#librarydeleteshown-books). One record is removed by shifting the later ones, and a set of records by one compaction pass ([`deleteBooksMatching`](#deletebooksmatching) or [`deleteReadersMatching`](#deletereadersmatching)). Readers are never refused, and deleting a reader frees the book.

**7. Delete by.** [`beginDeleteBy`](#begindeleteby) opens the dialog for one criterion. [`drawDeleteByForm`](#drawdeletebyform) draws the fields and [`updateDeleteMatches`](#updatedeletematches) recounts after every change. It reads the bounds with [`deleteBounds`](#deletebounds) and counts with [`libraryCountBooksBy`](#librarycountbooksby) or [`libraryCountReadersBy`](#librarycountreadersby). The Delete button runs [`deleteByCriterion`](#deletebycriterion), which calls [`libraryDeleteBooksBy`](#librarydeletebooksby) or [`libraryDeleteReadersBy`](#librarydeletereadersby). These check the criterion ([`bookCriterionOk`](#bookcriterionok) and [`readerCriterionOk`](#readercriterionok)), build a filter that has only that field ([`bookCriterion`](#bookcriterion) and [`readerCriterion`](#readercriterion)) and refuse the whole delete when a selected book is borrowed. The report is "Deleted 4 books." for example.

**8. Filter and sort.** Every change in the search fields calls [`runSearch`](#runsearch). It builds a filter with [`bookFilter`](#bookfilter) or [`readerFilter`](#readerfilter) (which use [`parseBounds`](#parsebounds) or [`parseDates`](#parsedates)) and, when the text is good, stores it in the view and calls [`libraryRefreshView`](#libraryrefreshview-books). That function selects the rows with [`filterBooks`](#filterbooks) or [`filterReaders`](#filterreaders) (the test for each record is [`bookMatches`](#bookmatches) or [`readerMatches`](#readermatches)) and orders them with [`sortIndexes`](#sortindexes), which joins each pair of halves with [`mergeRuns`](#mergeruns), and [`compareBookIndexes`](#comparebookindexes) or [`compareReaderIndexes`](#comparereaderindexes). A click on a column header reaches [`applySort`](#applysort) and a Sort menu item reaches [`guiRecordsSortBooks`](#guirecordssortbooks) or [`guiRecordsSortReaders`](#guirecordssortreaders). Both end in [`sortBooks`](#sortbooks) or [`sortReaders`](#sortreaders). After a menu sort [`syncSortColumn`](#syncsortcolumn) moves the arrow of the header.

**9. Statistics.** [`drawStats`](#drawstats) calls [`libraryStatistics`](#librarystatistics) in every frame and writes the two lines with [`formatPrice`](#formatprice).

**10. Save, discard and exit.** [`saveFiles`](#savefiles) calls [`librarySave`](#librarysave). It writes the journal ([`writeJournal`](#writejournal)), replaces `books.bin` and then `readers.bin` ([`writeTable`](#writetable) for each, which writes a `.tmp` file, flushes it and renames it over the old file) and deletes the journal. A failure gives a red message, and the number of replaced tables decides what the close question says. File, Exit and the window close button reach [`askClose`](#askclose) (the button through [`onClose`](#onclose)). With no unsaved changes the program ends. Otherwise [`drawUnsaved`](#drawunsaved) asks. Save ends the program only when [`saveFiles`](#savefiles) succeeds. Discard ends it and, after a failed save in which no table was replaced, first calls [`libraryDropSave`](#librarydropsave). Cancel goes back to the window.

**11. The file formats.** A table is a 16-byte header and the raw records ([`writeTable`](#writetable) writes it and [`readTable`](#readtable) reads it). The journal is a 28-byte header with a CRC-32 and the same records ([`writeJournal`](#writejournal) writes it and [`readValidJournal`](#readvalidjournal) reads it). The section "Binary file format" above gives the layouts.

## Conventions

The function reference lists every handwritten function in `src/core` and `src/gui`, grouped by
file in the order of the file, static helpers included. Code under `third_party` and the tests are
not described. The sources are ten files and 2,862 lines. They hold 164 functions: 152 function
definitions in the five `.cpp` files (`fileStorage.cpp` 19, `library.cpp` 41, `textUtils.cpp` 17,
`guiMain.cpp` 19, `guiRecords.cpp` 56), the 2 inline functions of `dataTypes.h` (`isEmptyDate` and
`compareDate`) and 10 members of the structures `Range` (4), `DateRange` (4), `BookView` (1) and
`ReaderView` (1). The two pairs of constructors share one entry each, so the reference has 162
entries. A definition is counted as a line in column 0 that contains `(` and is followed, after
any further signature lines, by a line that holds only the opening brace.

Every entry has the same parts in the same order. The heading names the function, and an overload
carries (books) or (readers). Then come the exact signature from the source and the purpose. Then
`Parameters.` gives each parameter with its meaning, its unit, its valid range and who owns it.
`Returns.` gives the result. `Errors.` gives every message with the case that causes it.
`Side effects.` names the files written, the global state, the unsaved flag and the views that
change. `Calls.` and `Called by.` list the project functions only, taken from the code. Where it
helps, `Example.` shows a short case.

- Every header in `src` is guarded: `#ifndef NAME_H` and `#define NAME_H` at the top, `#endif` at the end. The names are `DATA_TYPES_H`, `LIBRARY_H`, `TEXT_UTILS_H`,
  `FILE_STORAGE_H` and `GUI_APP_H`.
- The **library** is the `Library` structure in memory: the native arrays `books[1000]` and
  `readers[1000]` with their counts. Changing it does not write files. Only Save writes them.
- A **view** (`BookView`, `ReaderView`) holds an array of record indexes for the shown rows, the
  applied filter and the sort settings. Filtering and sorting never move stored records.
- An **index** or **row** counts from 0. A **count** is a number of items.
- `NULL` means no object. `NUL` is the zero byte that ends a text.
- A `char *error` argument is a caller buffer of `ERROR_CAPACITY` (256) bytes, or NULL when no
  message is needed. The text is written only when the function returns false.
- Every other pointer must not be NULL unless the entry says so.
- A pointer parameter is borrowed for the duration of the call. No function keeps a pointer that it
  receives or frees it. An output parameter such as `*value`, `*out` or `*deleted` is written by the
  function and the pointer must not be NULL.
- A returned `const Book *` or `const Reader *` points into the library arrays. The caller does not
  own it, and it is valid only until the next add or delete, because a delete moves the later
  records one place to the left.
- A returned `const char *` message is a constant text of the program. It must not be changed or
  freed. A returned `std::string` is a new string that the caller owns.
- A price is a whole number of cents (`int32_t`), a year is a whole number and the size of a text
  is in bytes. A text field with capacity N holds 1 to N - 1 bytes and a NUL.
- In the GUI a **frame** is one pass that draws the window and handles the input of that moment.
  Functions named `draw...` draw controls and react to clicks in the same call.

# Function reference

## src/core/dataTypes.h

Limits, the record types, the filters, the sort keys and the statistics type shared by the core
and the GUI. The main constants are `MAX_BOOKS` and `MAX_READERS` (1000 each), the text field
capacities (`BOOK_ISBN_CAPACITY` 14, `BOOK_TITLE_CAPACITY` 120, `READER_CODE_CAPACITY` 8,
`READER_SURNAME_CAPACITY` and `READER_NAME_CAPACITY` 40), `YEAR_MIN` 1900, `YEAR_MAX` 9999,
`CURRENT_YEAR` 2026, `YEAR_AHEAD_MAX` 1, `PRICE_CENTS_MAX` 999999 and `ERROR_CAPACITY` 256. The
program never reads the system clock: `CURRENT_YEAR` is a fixed constant.

The types are:

- `Genre`, an enumeration with a fixed 32-bit base type and 20 values from `GenreFantasy` (0) to
  `GenreCooking` (19).
- `Book`: `isbn[14]`, `title[120]`, `pad[2]`, `year`, `priceCents` and `genre`. 148 bytes.
- `Date`: `year`, `month`, `day`. 12 bytes. All three 0 means an empty date.
- `Loan`: `bookIsbn[14]`, `pad[2]`, `borrowed` and `returned` (both `Date`). 40 bytes.
- `Reader`: `code[8]`, `surname[40]`, `name[40]` and the nested `loan`. 128 bytes.
- `Range` and `DateRange`: an inclusive range of whole numbers or dates used by the filters.
- `BookFilter`: `title` text, `years` and `prices` ranges. `ReaderFilter`: `surname` and `name`
  texts and the `dates` range for the date borrowed. An empty text and an unused range match
  every record.
- `BookSortKey` (`SortByTitle` 1, `SortByYear` 2, `SortByPrice` 3) and `ReaderSortKey`
  (`ReaderSortBySurname` 1, `ReaderSortByName` 2, `ReaderSortByDateBorrowed` 3). The values are
  also the column ids of the GUI tables.
- `LibraryStatistics`: `borrowedCount`, `borrowedCents`, `totalCents` and `averageCents`.

`static_assert` lines check the genre count, the enum size, the record sizes 148, 12, 40 and 128,
and that 1000 books at the highest price fit into an `int32_t` total.

### isEmptyDate

```cpp
inline bool isEmptyDate(Date date)
```

Tells whether a date is the empty date that stands for "no date", the value of a reader without a loan.

Parameters.

- `date`: the date to test, passed by value. Any field values are allowed.

Returns. true when `year`, `month` and `day` are all 0, otherwise false. A date such as 0.1.2000 is not empty and is not valid either.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `validateReaderFields`, `readerMatches`, `formatDate`, `checkLoaded` and `formDate`.

Example. `isEmptyDate(Date{0, 0, 0})` is true. `Reader::loan.borrowed` of a reader without a book is such a date, and `formatDate` writes it as "none".

### compareDate

```cpp
inline int32_t compareDate(Date left, Date right)
```

Compares two dates in calendar order: first the years, then the months, then the days. The reader sort and the date filter use it, so it is the comparison of a data type with a complex structure.

Parameters.

- `left`: the first date, by value.
- `right`: the second date, by value. Neither date has to be valid. The fields are compared as plain numbers, so the empty date 0.0.0 comes before every real date.

Returns. -1 when `left` is earlier, 0 when the dates are equal and 1 when `left` is later.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `validateReaderFields`, `compareReaderIndexes` and `parseDates`.

Example. `compareDate({2026, 3, 1}, {2025, 12, 31})` is 1. `compareDate({2026, 3, 1}, {2026, 3, 1})` is 0.

### Range::Range

```cpp
Range() : from(INT32_MIN), to(INT32_MAX) {}
Range(int32_t fromValue, int32_t toValue) : from(fromValue), to(toValue) {}
```

The two constructors of `Range`, an inclusive range of whole numbers used for the year and price filters. The first makes an unused range with `from` set to `INT32_MIN` and `to` set to `INT32_MAX`, so it matches every value. The second sets both limits. A missing limit stays at its sentinel, so a real limit of 0 (a free book) still works.

Parameters.

- `fromValue`: the lower limit, included. A whole number such as a year or a price in cents.
- `toValue`: the upper limit, included. The constructor does not check that `fromValue` is not above `toValue`. The caller does it (see `parseBounds`).

Returns. Nothing (constructors).

Errors. None.

Side effects. None. The object is a plain value with no owned memory.

Calls. None.

Called by. `parseBounds` and `deleteBounds` make `Range` objects with the first constructor, and so does every `BookFilter`. The second constructor is not called by any function of the program. The ranges are set field by field in `parseBounds` instead.

### Range::contains

```cpp
bool contains(int32_t value) const
```

Tests one value against the range.

Parameters.

- `value`: the year, or the price in cents, of a book.

Returns. true when `from <= value <= to`. An unused range contains every `int32_t`.

Errors. None.

Side effects. None. The member is `const`.

Calls. None.

Called by. `bookMatches`.

Example. A range typed as from 2000 to 2010 contains 2010 but not 2011.

### Range::limited

```cpp
bool limited() const
```

Tells whether at least one limit was set, which means the range does not match everything.

Parameters. None.

Returns. true when `from` is not `INT32_MIN` or `to` is not `INT32_MAX`.

Errors. None.

Side effects. None. The member is `const`.

Calls. None.

Called by. `bookCriterionOk`.

### DateRange::DateRange

```cpp
DateRange() : from{}, to{} {}
DateRange(Date fromValue, Date toValue) : from(fromValue), to(toValue) {}
```

The two constructors of `DateRange`, an inclusive range of dates used for the date borrowed. The first makes an unused range with two empty dates. The second sets both limits. An empty limit means that side has no limit.

Parameters.

- `fromValue`: the first date, included. An empty date means no lower limit.
- `toValue`: the last date, included. An empty date means no upper limit. The order of the two dates is not checked here. `parseDates` checks it.

Returns. Nothing (constructors).

Errors. None.

Side effects. None.

Calls. None.

Called by. `parseDates` and `deleteBounds` make `DateRange` objects with the first constructor, and so does every `ReaderFilter`. No function calls the second constructor.

### DateRange::contains

```cpp
bool contains(Date value) const
```

Tests one date against the range with `compareDate`. An empty `from` or `to` is skipped, so that side is open.

Parameters.

- `value`: the date borrowed of a reader, by value.

Returns. true when the date is not before `from` and not after `to`. The empty date 0.0.0 is before every real date, so it passes a range that has only an upper limit.

Errors. None.

Side effects. None. The member is `const`.

Called by. `readerMatches`. That function first turns away a reader without a loan when the range is limited, so the case above never reaches the filter result.

Calls. `compareDate` and `isEmptyDate`.

### DateRange::limited

```cpp
bool limited() const
```

Tells whether at least one date limit was set.

Parameters. None.

Returns. true when `from` or `to` is not empty.

Errors. None.

Side effects. None. The member is `const`.

Calls. None.

Called by. `readerMatches` and `readerCriterionOk`.

## src/core/library.h

Declares the `Library` structure, the two views, the delete criteria and the public core functions.
The core functions return true on success, or false with a message in `error`. They check the whole
request before they change anything, so a refused call leaves the library unchanged.

```cpp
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
};

struct ReaderView
{
	size_t indexes[MAX_READERS];
	size_t count;
	ReaderFilter filter;
	ReaderSortKey sortKey;
	bool descending;
};
```

`GENRE_NAMES[20]` holds the display names of the genres, in the order of the `Genre` values.

The storage functions do not belong to this header: they are declared in `fileStorage.h`.

The delete criteria of the menu are `BookDeleteKey` and `ReaderDeleteKey`, in the order of the
caption arrays `BOOK_DELETE_KEYS` and `READER_DELETE_KEYS` in `guiApp.h`. A delete by criterion does
not use the filter of a view.

```cpp
enum BookDeleteKey { BookDeleteByIsbn = 0, BookDeleteByTitle = 1,
					 BookDeleteByYear = 2, BookDeleteByPrice = 3 };
enum ReaderDeleteKey { ReaderDeleteByCode = 0, ReaderDeleteBySurname = 1,
					   ReaderDeleteByName = 2, ReaderDeleteByBorrowed = 3 };
size_t libraryCountBooksBy(const Library *library, BookDeleteKey key, const char *text,
						   Range range);
bool libraryDeleteBooksBy(Library *library, BookDeleteKey key, const char *text, Range range,
						  size_t *deleted, char *error);
size_t libraryCountReadersBy(const Library *library, ReaderDeleteKey key, const char *text,
							 DateRange range);
bool libraryDeleteReadersBy(Library *library, ReaderDeleteKey key, const char *text,
							DateRange range, size_t *deleted, char *error);
```

`libraryCountBooksBy` and `libraryCountReadersBy` answer how many records a criterion selects, so
the dialog can show the number before anything is removed. The four bodies are in `library.cpp`.

### BookView::BookView

```cpp
BookView() : indexes{}, count(0), filter{}, sortKey(SortByTitle), descending(false) {}
```

Makes an empty book view: `count` is 0, the filter is empty, the sort key is `SortByTitle` and the order is ascending. A default-constructed view is valid and shows nothing until `libraryRefreshView` fills it.

Parameters. None.

Returns. Nothing (constructor).

Errors. None.

Side effects. Sets all 1000 `indexes` to 0. The view is about 8 KB. It needs no memory management.

Calls. None.

Called by. Implicitly, when `AppState` is created in `guiMain.cpp` (`AppState g_app = {}`).

### ReaderView::ReaderView

```cpp
ReaderView() : indexes{}, count(0), filter{}, sortKey(ReaderSortBySurname), descending(false) {}
```

Makes an empty reader view: `count` is 0, the filter is empty, the sort key is `ReaderSortBySurname` and the order is ascending.

Parameters. None.

Returns. Nothing (constructor).

Errors. None.

Side effects. Sets all 1000 `indexes` to 0. The view is about 8 KB.

Calls. None.

Called by. Implicitly, when `AppState` is created in `guiMain.cpp`.

## src/core/library.cpp

The record rules, the searches, the sorting, the deleting and the statistics. Every search and
lookup is a handwritten loop over the native arrays. `GENRE_NAMES` is defined here.

### isValidIsbn13

```cpp
static bool isValidIsbn13(const char *isbn)
```

Checks the shape of an ISBN: exactly 13 ASCII digits followed by the NUL. The prefix and the check digit are not tested, so any 13 digits pass.

Parameters.

- `isbn`: a NUL-terminated text in a buffer of at least 14 bytes (`BOOK_ISBN_CAPACITY`), such as `Book::isbn` or `Loan::bookIsbn`. Borrowed, not null. The function reads the 14 bytes at most, so it never goes past a full field.

Returns. true for 13 digits and a NUL, otherwise false.

Errors. None. The caller makes the message.

Side effects. None.

Calls. `isDigit`.

Called by. `libraryCheckIsbn` and `validateReaderFields`.

Example. "9780132350884" passes. "978-0132350884" and "978013235088" do not.

### isValidTextField

```cpp
static bool isValidTextField(const char *field, size_t capacity, const char *fieldName, char *error)
```

Checks that a fixed text field is not empty and that its NUL lies inside the field. The length is counted by hand and never reads past `capacity`, so a field that is full with no NUL cannot cause an overrun.

Parameters.

- `field`: the field, a char array in a record or in a form copy. Borrowed, not null.
- `capacity`: the size of the array in bytes, with room for the NUL. The valid text length is 1 to `capacity - 1`.
- `fieldName`: the name that goes into the message, for example `book title` or `reader surname`. A constant text, not stored.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null. Written only on false.

Returns. true when the text has 1 to `capacity - 1` bytes. false when no NUL was found or when the first byte is NUL.

Errors. "The `fieldName` is too long." when all `capacity` bytes are used. "The `fieldName` must not be empty." when the first byte is NUL. Example: "The book title is too long."

Side effects. None except the message.

Calls. `failf`.

Called by. `libraryCheckBookTitle` and `validateReaderFields`.

### libraryCheckIsbn

```cpp
bool libraryCheckIsbn(const char *isbn, char *error)
```

Checks the shape of an ISBN with `isValidIsbn13` and gives the message of the core. It is public so that the book form can report the ISBN before it reads the year and the price, and the user sees the first wrong field of the form.

Parameters.

- `isbn`: a NUL-terminated text in a buffer of at least 14 bytes. Borrowed, not null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true for 13 digits and a NUL.

Errors. false with "The ISBN must be 13 digits."

Side effects. None except the message.

Calls. `isValidIsbn13` and `failf`.

Called by. `validateBookFields` and `submitBook`.

### libraryCheckBookTitle

```cpp
bool libraryCheckBookTitle(const char *title, char *error)
```

Checks the title field of a book with `isValidTextField` and the capacity `BOOK_TITLE_CAPACITY` (120). It is public for the same reason as `libraryCheckIsbn`.

Parameters.

- `title`: the title text in a buffer of 120 bytes. Borrowed, not null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true for a title of 1 to 119 bytes.

Errors. false with "The book title is too long." or "The book title must not be empty."

Side effects. None except the message.

Calls. `isValidTextField`.

Called by. `validateBookFields` and `submitBook`.

### validateBookFields

```cpp
static bool validateBookFields(const Book *book, char *error)
```

Checks all fields of one book in a fixed order and stops at the first problem: the ISBN shape (`libraryCheckIsbn`), the title (`libraryCheckBookTitle`), the year, the price and the genre. It looks only at the book itself, not at other books.

Parameters.

- `book`: the book to check. Borrowed, not null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when every field is valid.

Errors. In the order of the checks: "The ISBN must be 13 digits." The title messages of `libraryCheckBookTitle`. "The publication year must be from 1900 to 2027." (`YEAR_MIN` to `CURRENT_YEAR + YEAR_AHEAD_MAX`). "The price must be from 0.00 to 9999.99." (0 to `PRICE_CENTS_MAX` cents). "The book genre is invalid." (not 0 to 19).

Side effects. None except the message.

Calls. `libraryCheckIsbn`, `libraryCheckBookTitle`, `formatPrice` and `failf`.

Called by. `libraryAddBook` and `libraryEditBook`.

### bookMatches

```cpp
static bool bookMatches(const Book *book, const BookFilter *filter)
```

Tests one book against a filter. The title must contain `filter->title` (any part, English letter case ignored), the year must be in `filter->years` and the price in `filter->prices`. This one test is the base of the view, of the delete shown command and of the delete by criterion.

Parameters.

- `book`: the book to test. Borrowed, not null.
- `filter`: the applied or requested filter. Borrowed, not null. It is read, never changed.

Returns. true when all three conditions hold. An empty title and unused ranges always hold, so an empty filter matches every book.

Errors. None.

Side effects. None.

Calls. `containsFolded` and `Range::contains`.

Called by. `libraryShownBookDeleteRefusal`, `deleteBooksMatching`, `libraryCountBooksBy` and `filterBooks`.

### compareBookIndexes

```cpp
static int32_t compareBookIndexes(const Library *library, size_t left, size_t right,
								  BookSortKey key)
```

Compares two books, given by their indexes in `library->books`, by the sort key. Year and price are compared as numbers, the title as text with English letter case ignored.

Parameters.

- `library`: holds the books. Borrowed, not null.
- `left`: the index of the first book, from 0 to `bookCount - 1`.
- `right`: the index of the second book, in the same range. The indexes are not checked. The caller passes shown indexes.
- `key`: `SortByTitle`, `SortByYear` or `SortByPrice`. Any other value sorts by title.

Returns. A negative number, 0 or a positive number when the left book sorts before, equal to or after the right book. The result is -1, 0 or 1.

Errors. None.

Side effects. None. The direction (ascending or descending) is applied by `libraryRefreshView`, not here.

Calls. `compareInt32` and `compareFolded`.

Called by. `libraryRefreshView` (books).

### libraryBookByIsbn

```cpp
const Book *libraryBookByIsbn(const Library *library, const char *isbn)
```

Finds a book by its ISBN with a linear search from the first book to the last.

Parameters.

- `library`: holds the books. Borrowed, not null.
- `isbn`: the exact ISBN text to look for, compared byte for byte with `strcmp`. Borrowed, not null. An empty text finds nothing because no stored book has an empty ISBN.

Returns. A pointer to the book inside `library->books`, or NULL when no book has this ISBN. The caller does not own the pointer and must not free it. It stays valid until the next add or delete, because a delete moves the later books one place to the left.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `libraryBookDeleteRefusal`, `libraryAddBook`, `libraryEditBook`, `libraryDeleteBook`, `libraryCountBooksBy`, `libraryStatistics`, `validateReaderLoan`, `checkLoaded`, `beginForm` and `drawRow`.

Example. `libraryEditBook` finds the stored book with it and replaces it. `beginForm` fills the edit form with the book it returns.

### bookHolder

```cpp
static const Reader *bookHolder(const Library *library, const char *isbn)
```

Finds the reader who holds a book, with a linear search over the readers.

Parameters.

- `library`: holds the readers. Borrowed, not null.
- `isbn`: the ISBN of the book. Borrowed, not null. An empty text always gives NULL, because readers without a loan have an empty `loan.bookIsbn` and would otherwise match.

Returns. A pointer to the reader whose `loan.bookIsbn` equals `isbn`, or NULL when nobody holds the book. The caller does not own the pointer. It points into `library->readers`.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `libraryBookDeleteRefusal`, `libraryShownBookDeleteRefusal` and `validateReaderLoan`.

### libraryBookDeleteRefusal

```cpp
const char *libraryBookDeleteRefusal(const Library *library, const char *isbn)
```

Tells whether one book may be deleted. A book that exists and is held by a reader may not. The GUI asks before it opens the delete question, and `libraryDeleteBook` asks again, so the rule lives in one place.

Parameters.

- `library`: holds the books and the readers. Borrowed, not null.
- `isbn`: the ISBN of the book. Borrowed, not null.

Returns. NULL when the delete is allowed. This includes an ISBN that does not exist, because `libraryDeleteBook` reports that case by itself. Otherwise the fixed text "Cannot delete a book that is currently borrowed." The text is a constant owned by the program. It must not be changed or freed.

Errors. None.

Side effects. None.

Calls. `libraryBookByIsbn` and `bookHolder`.

Called by. `libraryDeleteBook` and `beginDelete`.

### libraryShownBookDeleteRefusal

```cpp
const char *libraryShownBookDeleteRefusal(const Library *library, const BookFilter *filter)
```

Tells whether a whole set of books, the ones that match a filter, may be deleted. One linear pass over the books looks for a book that matches the filter and is held by a reader. The first one refuses the whole command, so a bulk delete never removes only part of a set.

Parameters.

- `library`: holds the books and the readers. Borrowed, not null.
- `filter`: the book filter. For the Shown command it is the applied filter of the view, for the delete by criterion it is the filter that `bookCriterion` makes. Borrowed, not null.

Returns. NULL when no matching book is borrowed. Otherwise the fixed text "Cannot delete the shown books because at least one is borrowed." It is a constant and must not be changed or freed.

Errors. None.

Side effects. None.

Calls. `bookMatches` and `bookHolder`.

Called by. `libraryDeleteShown` (books), `libraryDeleteBooksBy` and `beginDelete`.

Note. `libraryDeleteBooksBy` uses this function for its check but ignores the returned text and reports its own, "Cannot delete the matching books because at least one is borrowed."

### libraryAddBook

```cpp
bool libraryAddBook(Library *library, const Book *book, char *error)
```

Adds a new book at the end of the array after checking its fields, that its ISBN is not used and that the array is not full. All checks run before the first change, so a refused call leaves the library as it was.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `book`: the new book. Borrowed, not null. It is copied into the array, so the caller keeps its own object. The ISBN must be 13 digits, the title 1 to 119 bytes, the year 1900 to 2027, the price 0 to 999999 cents and the genre 0 to 19.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the book was added at index `bookCount` and `bookCount` grew by 1.

Errors. false with the message of `validateBookFields`, "That ISBN already exists." or "The book list is full (1000 books)." Nothing is changed on false.

Side effects. Changes `library->books` and `bookCount`. It does not touch the views or the unsaved flag. The caller refreshes the views and sets the flag (`guiComplete` does both). Nothing is written to a file.

Calls. `validateBookFields`, `libraryBookByIsbn` and `failf`.

Called by. `submitBook`.

Example. The Add book dialog calls it through `submitBook`. After a successful add the new book is in memory and the status line says "Change applied. Press Save to write the files."

### libraryEditBook

```cpp
bool libraryEditBook(Library *library, const Book *book, char *error)
```

Replaces the stored book that has the same ISBN with the new values. The ISBN is the key and cannot change, so a loan that refers to this book stays valid.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `book`: holds the ISBN of the stored book and the new title, year, price and genre. Borrowed, not null. It is copied into the array.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the record was replaced. The position in the array does not change.

Errors. false with the message of `validateBookFields` or "The book was not found." Nothing is changed on false.

Side effects. Overwrites one element of `library->books`. The views and the unsaved flag are not touched here.

Calls. `validateBookFields`, `libraryBookByIsbn` and `failf`.

Called by. `submitBook`.

### libraryDeleteBook

```cpp
bool libraryDeleteBook(Library *library, const char *isbn, char *error)
```

Deletes one book. The book is found with `libraryBookByIsbn` and refused when `libraryBookDeleteRefusal` reports that a reader holds it. Then a handwritten loop moves every later book one place to the left, so the array has no gaps and keeps its order.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `isbn`: the ISBN of the book. Borrowed, not null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the book was deleted and `bookCount` became 1 smaller.

Errors. false with "The book was not found." or "Cannot delete a book that is currently borrowed." Nothing is changed on false.

Side effects. Shifts the elements of `library->books` and lowers `bookCount`. Pointers to books that were returned earlier by `libraryBookByIsbn` are no longer valid. The views must be refreshed.

Calls. `libraryBookByIsbn`, `libraryBookDeleteRefusal` and `failf`.

Called by. `libraryDeleteBooksBy` and `deleteRecords`.

### deleteBooksMatching

```cpp
static size_t deleteBooksMatching(Library *library, const BookFilter *filter)
```

The one compaction of the book array. A single pass copies each book that does not match `filter` to the next free position (`write`) and then sets `bookCount` to the number kept. The kept books stay in their order and the array has no gaps. Both bulk deletes use it, so they behave alike.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `filter`: the filter whose books go away. Borrowed, not null. An empty filter matches and deletes every book.

Returns. The number of books that were removed, 0 when nothing matched.

Errors. None. The function does not look for a borrowed book and does not refuse a filter that selects everything. The callers do both.

Side effects. Rewrites `library->books` and `bookCount`. The views are stale afterwards.

Calls. `bookMatches`.

Called by. `libraryDeleteShown` (books) and `libraryDeleteBooksBy`.

### libraryDeleteShown (books)

```cpp
bool libraryDeleteShown(Library *library, const BookFilter *filter, char *error)
```

Deletes the books that match the filter of the shown rows (the Shown command). The whole command is refused first when one matching book is borrowed.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `filter`: the filter of the view, `g_app.books.filter`. Borrowed, not null. It must be the filter that the table shows, because the command deletes what the user sees.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the matching books were removed. This includes the case of no matching book, which removes nothing.

Errors. false with "Cannot delete the shown books because at least one is borrowed." Nothing is changed on false.

Side effects. Same as `deleteBooksMatching`. The number removed is not returned, so the GUI uses the number of shown rows that it read before the call.

Calls. `libraryShownBookDeleteRefusal`, `deleteBooksMatching` and `failf`.

Called by. `deleteRecords`.

### bookCriterion

```cpp
static BookFilter bookCriterion(BookDeleteKey key, const char *text, Range range)
```

Builds a filter that has only the field of the chosen criterion, so the other search fields play no part in a delete by criterion.

Parameters.

- `key`: `BookDeleteByTitle`, `BookDeleteByYear` or `BookDeleteByPrice`. With `BookDeleteByIsbn` or any other value the filter stays empty.
- `text`: the title text for `BookDeleteByTitle`. Borrowed, not null. Not used for the other keys.
- `range`: the year range or the price range in cents, by value. Used for `BookDeleteByYear` and `BookDeleteByPrice` only.

Returns. A `BookFilter` by value.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `libraryCountBooksBy` and `libraryDeleteBooksBy`.

### bookCriterionOk

```cpp
static bool bookCriterionOk(BookDeleteKey key, const char *text, Range range, char *error)
```

Checks that a delete criterion says something, so a delete never selects the whole table by mistake.

Parameters.

- `key`: the criterion.
- `text`: the typed text for a text criterion (ISBN or title). Borrowed, not null.
- `range`: the typed range for the year or price criterion, by value.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when a range criterion has at least one bound or a text criterion is not empty.

Errors. false with "Enter at least one bound of the range." for an unused year or price range, or "Enter the value that selects the records." for an empty ISBN or title.

Side effects. None except the message.

Calls. `failf` and `Range::limited`.

Called by. `libraryDeleteBooksBy`.

### libraryCountBooksBy

```cpp
size_t libraryCountBooksBy(const Library *library, BookDeleteKey key, const char *text, Range range)
```

Counts how many books a criterion selects from the whole library, so the dialog can show the number while the user types and before anything is removed. The ISBN criterion is an exact match and counts 0 or 1. The other criteria use the same test as the search, so a title matches any part of the text.

Parameters.

- `library`: the library to read. Borrowed, not null.
- `key`: the criterion (`BookDeleteByIsbn`, `BookDeleteByTitle`, `BookDeleteByYear` or `BookDeleteByPrice`).
- `text`: the ISBN or the title part. Borrowed, not null.
- `range`: the year range or the price range in cents, by value. An unused range selects every book, so the dialog does not call this function for an empty criterion.

Returns. The number of selected books, 0 to `bookCount`.

Errors. None. The function does not validate the criterion (`bookCriterionOk` does).

Side effects. None. The library is only read.

Calls. `bookMatches`, `libraryBookByIsbn` and `bookCriterion`.

Called by. `updateDeleteMatches`.

Example. For the title "ring" in a library with "The Ring" and "Spring" it returns 2.

### libraryDeleteBooksBy

```cpp
bool libraryDeleteBooksBy(Library *library, BookDeleteKey key, const char *text, Range range,
						  size_t *deleted, char *error)
```

Deletes the books of one named criterion, whether or not they are on screen. The ISBN criterion goes through `libraryDeleteBook`. The other criteria build a filter with `bookCriterion`, refuse the whole delete when one selected book is borrowed and otherwise remove them with `deleteBooksMatching`.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `key`: the criterion.
- `text`: the ISBN or the title part. Borrowed, not null.
- `range`: the year range or the price range in cents, by value.
- `deleted`: receives the number of removed books. Must not be null. It is set to 0 at the start, so it is 0 after a refusal.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the criterion was valid and the books were removed. Selecting no book is not an error and gives `*deleted` 0.

Errors. false with "Enter at least one bound of the range." or "Enter the value that selects the records." (from `bookCriterionOk`), with the messages of `libraryDeleteBook` for the ISBN criterion ("The book was not found." and "Cannot delete a book that is currently borrowed.") or with "Cannot delete the matching books because at least one is borrowed." for a title, year or price criterion. Nothing is changed on false.

Side effects. Same as `deleteBooksMatching` or `libraryDeleteBook`. The views and the unsaved flag are not touched.

Calls. `libraryShownBookDeleteRefusal`, `libraryDeleteBook`, `deleteBooksMatching`, `bookCriterion`, `bookCriterionOk` and `failf`.

Called by. `deleteByCriterion`.

Example. A title criterion "ring" with one borrowed match fails with the message above. The GUI shows it in red in the status line and the books stay.

### filterBooks

```cpp
static void filterBooks(const Library *library, BookView *view)
```

Fills the view with the indexes of the books that match `view->filter`, in stored order.

Parameters.

- `library`: the books to filter. Borrowed, not null.
- `view`: the view to fill. Borrowed, not null. Its `filter` is read, its `indexes` and `count` are rewritten. The sort fields are not used here.

Returns. Nothing.

Errors. None.

Side effects. Sets `view->count` and the first `count` elements of `view->indexes`. Cannot overflow, because `indexes` has room for `MAX_BOOKS` entries.

Calls. `bookMatches`.

Called by. `libraryRefreshView` (books).

### mergeRuns

```cpp
template <typename Compare> static void mergeRuns(size_t *indexes, size_t *scratch, size_t count, size_t mid, Compare compare)
```

Joins the two sorted runs `indexes[0 .. mid)` and `indexes[mid .. count)` into one sorted run. The block is first copied into `scratch`, then the two halves are read from that copy and written back into `indexes`, so a write can never cover an element that has not been read yet. The left run is taken first on a tie, which is what keeps the sort stable.

Parameters.

- `indexes`: the block to rewrite. Borrowed, not null.
- `scratch`: a buffer of at least `count` entries, used as the read side of the merge. Borrowed, not null.
- `count`: the length of the block, 0 to 1000.
- `mid`: the first index of the right run, 0 to `count`.
- `compare`: a callable that takes two indexes and returns a negative number, 0 or a positive number. It is taken by value.

Returns. Nothing.

Errors. None.

Side effects. Writes `count` entries of `scratch` and reorders `indexes[0 .. count)`. The cost is one copy in and one write out, so `count` reads and `count` writes.

Calls. No other function of the program.

Called by. `sortIndexes`.

### sortIndexes

```cpp
template <typename Compare> static void sortIndexes(size_t *indexes, size_t count, size_t *scratch, Compare compare)
```

A stable top-down merge sort. A block of one index is sorted already, so the function splits the block in half, sorts each half the same way and joins the two with `mergeRuns`. The same template sorts the book indexes and the reader indexes. The sort is written by hand and the standard library sort is not used.

Parameters.

- `indexes`: the array of record indexes to sort. Borrowed, not null. The elements are indexes into the library, not records.
- `count`: the number of elements, 0 to 1000. With 0 or 1 nothing happens.
- `scratch`: a buffer of at least `count` entries that the merge works through. Borrowed, not null. `libraryRefreshView` declares one the length of the whole view and all levels of the recursion share it.
- `compare`: a callable that takes two indexes and returns a negative number, 0 or a positive number. It is taken by value. `libraryRefreshView` passes a lambda that applies the sort key and the direction.

Returns. Nothing.

Errors. None.

Side effects. Reorders `indexes` and writes `count` entries of `scratch`. The cost is about count times log count comparisons and the same number of index moves at any input order; the recursion is about log2 count deep, so 10 levels for 1000 rows. The records themselves never move.

Calls. `sortIndexes` and `mergeRuns`.

Called by. `libraryRefreshView` (books), `libraryRefreshView` (readers) and `sortIndexes` itself.

### libraryRefreshView (books)

```cpp
void libraryRefreshView(const Library *library, BookView *view)
```

Rebuilds what the Books table shows: `filterBooks` selects the matching books, then `sortIndexes` orders them by `view->sortKey` and `view->descending` through a local `size_t scratch[MAX_BOOKS]` buffer. Descending order flips the sign of the comparison, so equal keys still keep their stored order.

Parameters.

- `library`: the books. Borrowed, not null.
- `view`: the book view. Borrowed, not null. Its `filter`, `sortKey` and `descending` are read. Its `indexes` and `count` are rewritten.

Returns. Nothing.

Errors. None.

Side effects. Rewrites `view->indexes` and `view->count`. It does not change the library. The GUI calls it after every change, search and sort, and once after the load.

Calls. `compareBookIndexes`, `filterBooks` and `sortIndexes`.

Called by. `guiComplete`, `prepareLibrary`, `runSearch` and `sortBooks`.

Example. After `sortBooks(SortByPrice, true)` the first shown row is the dearest book.

### libraryStatistics

```cpp
void libraryStatistics(const Library *library, LibraryStatistics *out)
```

Computes the numbers of the two status lines in one pass over the readers and one pass over the books: how many books are borrowed, their total price, the price of the whole library and the average price.

Parameters.

- `library`: the library to read. Borrowed, not null.
- `out`: receives the result. Must not be null. It is cleared first, so nothing of its old content stays.

Returns. Nothing. The fields of `out` are `borrowedCount` (readers with a loan), `borrowedCents` (the sum of the prices of the borrowed books), `totalCents` (the sum of all book prices) and `averageCents` (`totalCents / bookCount`, rounded down, 0 for an empty library).

Errors. None. A loan whose book is missing counts in `borrowedCount` and adds nothing to `borrowedCents`. `libraryLoad` does not allow this state, so it does not occur.

Side effects. Writes only `*out`. All sums are in whole cents and fit into `int32_t` because 1000 books at the highest price give 999,999,000.

Calls. `libraryBookByIsbn`.

Called by. `drawStats`.

Example. Two books at 10.00 and 15.01 and one loan of the first give `borrowedCount` 1, `borrowedCents` 1000, `totalCents` 2501 and `averageCents` 1250.

### validateReaderFields

```cpp
static bool validateReaderFields(const Reader *reader, char *error)
```

Checks all fields of one reader in a fixed order and stops at the first problem: the three texts, then the loan. A reader without a book must have no loan dates. A reader with a book needs a well-formed ISBN, two real dates and a return date that is not before the date borrowed. The function looks only at the reader itself. It does not look for the book or for other readers.

Parameters.

- `reader`: the reader to check. Borrowed, not null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when every field is valid.

Errors. In the order of the checks: "The reader code is too long." or "The reader code must not be empty." and the same two for "reader surname" and "reader name". Then "A reader without a borrowed book must not have loan dates." "The ISBN must be 13 digits." "The date borrowed is not a valid date." "The return date is not a valid date." "The return date must not be before the date borrowed."

Side effects. None except the message.

Calls. `isEmptyDate`, `compareDate`, `isValidIsbn13`, `isValidTextField`, `failf` and `isValidDate`.

Called by. `libraryAddReader` and `libraryEditReader`.

Example. A reader with an empty book ISBN and the date 01.02.2026 is refused, because the dates must stay empty.

### libraryReaderByCode

```cpp
const Reader *libraryReaderByCode(const Library *library, const char *code)
```

Finds a reader by the code with a linear search from the first reader to the last.

Parameters.

- `library`: holds the readers. Borrowed, not null.
- `code`: the exact code text, compared byte for byte with `strcmp`. Borrowed, not null.

Returns. A pointer to the reader inside `library->readers`, or NULL when there is none. The caller does not own the pointer. It is valid until the next add or delete of a reader.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `libraryAddReader`, `libraryEditReader`, `libraryDeleteReader`, `libraryCountReadersBy`, `beginForm` and `deleteQuestion`.

### validateReaderLoan

```cpp
static bool validateReaderLoan(const Library *library, const Reader *reader, const Reader *self,
							   char *error)
```

Checks the part of a loan that depends on the library: the book must exist and no other reader may hold it. A reader may keep the book that he or she already holds, which matters for an edit.

Parameters.

- `library`: the library. Borrowed, not null.
- `reader`: the reader whose loan is checked. Borrowed, not null. An empty `loan.bookIsbn` means no loan and always passes.
- `self`: the stored record of the same reader in an edit, or NULL for an add. The holder found for the book is accepted when it is this record (a pointer comparison).
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the loan is acceptable.

Errors. false with "The borrowed book does not exist." or "That book is already borrowed by another reader."

Side effects. None except the message.

Calls. `libraryBookByIsbn`, `bookHolder` and `failf`.

Called by. `libraryAddReader` and `libraryEditReader`.

### libraryAddReader

```cpp
bool libraryAddReader(Library *library, const Reader *reader, char *error)
```

Adds a new reader at the end of the array after checking the fields, that the code is not used, the loan and that the array is not full. All checks run before the first change.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `reader`: the new reader. Borrowed, not null. It is copied into the array. The code is 1 to 7 bytes, the surname and the name are 1 to 39 bytes each, and the loan is empty or valid.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the reader was added at index `readerCount` and `readerCount` grew by 1.

Errors. false with the message of `validateReaderFields`, "That reader code already exists.", the messages of `validateReaderLoan` or "The reader list is full (1000 readers)." Nothing is changed on false.

Side effects. Changes `library->readers` and `readerCount`. The views and the unsaved flag are not touched here. Nothing is written to a file.

Calls. `validateReaderFields`, `libraryReaderByCode`, `validateReaderLoan` and `failf`.

Called by. `submitReader`.

### libraryEditReader

```cpp
bool libraryEditReader(Library *library, const Reader *reader, char *error)
```

Replaces the stored reader that has the same code with the new values. The code is the key and cannot change. The loan may change, and this is how a book is handed out or taken back.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `reader`: holds the code of the stored reader and the new surname, name and loan. Borrowed, not null. It is copied into the array.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the record was replaced. The position in the array does not change.

Errors. false with the message of `validateReaderFields`, "The reader was not found." or the messages of `validateReaderLoan`. Nothing is changed on false.

Side effects. Overwrites one element of `library->readers`. The views and the unsaved flag are not touched here.

Calls. `validateReaderFields`, `libraryReaderByCode`, `validateReaderLoan` and `failf`.

Called by. `submitReader`.

Example. Editing a reader and clearing the book ISBN and both dates takes the book back. The statistics then show one loan less.

### libraryDeleteReader

```cpp
bool libraryDeleteReader(Library *library, const char *code, char *error)
```

Deletes one reader. A handwritten loop moves every later reader one place to the left, so the array has no gaps and keeps its order. A reader with a loan can be deleted. The book is then free, because the loan lives only in the reader record.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `code`: the code of the reader. Borrowed, not null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the reader was deleted and `readerCount` became 1 smaller.

Errors. false with "The reader was not found." Nothing is changed on false.

Side effects. Shifts the elements of `library->readers` and lowers `readerCount`. Pointers to readers that were returned earlier are no longer valid. The views must be refreshed.

Calls. `libraryReaderByCode` and `failf`.

Called by. `libraryDeleteReadersBy` and `deleteRecords`.

### readerMatches

```cpp
static bool readerMatches(const Reader *reader, const ReaderFilter *filter)
```

Tests one reader against a filter. The surname and the name must contain the filter texts (any part, English letter case ignored) and the date borrowed must be in the date range. When the date range is limited, a reader without a loan does not match, because an empty date would otherwise pass a range that has only an upper limit.

Parameters.

- `reader`: the reader to test. Borrowed, not null.
- `filter`: the applied or requested filter. Borrowed, not null. It is read, never changed.

Returns. true when all conditions hold. An empty filter matches every reader.

Errors. None.

Side effects. None.

Calls. `isEmptyDate`, `containsFolded`, `DateRange::limited` and `DateRange::contains`.

Called by. `deleteReadersMatching`, `libraryCountReadersBy` and `filterReaders`.

### deleteReadersMatching

```cpp
static size_t deleteReadersMatching(Library *library, const ReaderFilter *filter)
```

The one compaction of the reader array. It works like `deleteBooksMatching`: a single pass keeps the readers that do not match and sets `readerCount` to the number kept.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `filter`: the filter whose readers go away. Borrowed, not null. An empty filter deletes every reader.

Returns. The number of readers that were removed, 0 when nothing matched.

Errors. None.

Side effects. Rewrites `library->readers` and `readerCount`. The views are stale afterwards. The loans of the removed readers disappear with them.

Calls. `readerMatches`.

Called by. `libraryDeleteShown` (readers) and `libraryDeleteReadersBy`.

### libraryDeleteShown (readers)

```cpp
bool libraryDeleteShown(Library *library, const ReaderFilter *filter, char *)
```

Deletes the readers that match the filter of the shown rows (the Shown command). Readers are never refused. Deleting them frees their books.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `filter`: the filter of the view, `g_app.readers.filter`. Borrowed, not null.
- `error`: unused. The parameter has no name in the definition, because the call cannot fail. It exists so that both overloads have the same shape.

Returns. Always true.

Errors. None.

Side effects. Same as `deleteReadersMatching`. The number removed is not returned.

Calls. `deleteReadersMatching`.

Called by. `deleteRecords`.

### readerCriterion

```cpp
static ReaderFilter readerCriterion(ReaderDeleteKey key, const char *text, DateRange range)
```

Builds a filter that has only the field of the chosen criterion, so the other search fields play no part in a delete by criterion.

Parameters.

- `key`: `ReaderDeleteBySurname`, `ReaderDeleteByName` or `ReaderDeleteByBorrowed`. With `ReaderDeleteByCode` or any other value the filter stays empty.
- `text`: the surname or the name part. Borrowed, not null. Not used for the other keys.
- `range`: the range of the date borrowed, by value. Used for `ReaderDeleteByBorrowed` only.

Returns. A `ReaderFilter` by value.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `libraryCountReadersBy` and `libraryDeleteReadersBy`.

### readerCriterionOk

```cpp
static bool readerCriterionOk(ReaderDeleteKey key, const char *text, DateRange range, char *error)
```

Checks that a delete criterion says something, so a delete never selects the whole table by mistake.

Parameters.

- `key`: the criterion.
- `text`: the typed text for a text criterion (code, surname or name). Borrowed, not null.
- `range`: the typed range for the borrowed criterion, by value.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the borrowed range has at least one bound or a text criterion is not empty.

Errors. false with "Enter at least one bound of the range." for an unused date range, or "Enter the value that selects the records." for an empty code, surname or name.

Side effects. None except the message.

Calls. `failf` and `DateRange::limited`.

Called by. `libraryDeleteReadersBy`.

### libraryCountReadersBy

```cpp
size_t libraryCountReadersBy(const Library *library, ReaderDeleteKey key, const char *text,
							 DateRange range)
```

Counts how many readers a criterion selects from the whole library, so the dialog can show the number while the user types. The code criterion is an exact match and counts 0 or 1. The other criteria use the same test as the search.

Parameters.

- `library`: the library to read. Borrowed, not null.
- `key`: the criterion (`ReaderDeleteByCode`, `ReaderDeleteBySurname`, `ReaderDeleteByName` or `ReaderDeleteByBorrowed`).
- `text`: the code, the surname part or the name part. Borrowed, not null.
- `range`: the range of the date borrowed, by value. A limited range does not select readers without a loan.

Returns. The number of selected readers, 0 to `readerCount`.

Errors. None. The criterion is not validated here (`readerCriterionOk` does it).

Side effects. None.

Calls. `libraryReaderByCode`, `readerMatches` and `readerCriterion`.

Called by. `updateDeleteMatches`.

### libraryDeleteReadersBy

```cpp
bool libraryDeleteReadersBy(Library *library, ReaderDeleteKey key, const char *text,
							DateRange range, size_t *deleted, char *error)
```

Deletes the readers of one named criterion, whether or not they are on screen. The code criterion goes through `libraryDeleteReader`. The other criteria build a filter with `readerCriterion` and remove the matching readers with `deleteReadersMatching`. Readers are never refused.

Parameters.

- `library`: the library to change. Borrowed, not null.
- `key`: the criterion.
- `text`: the code, the surname part or the name part. Borrowed, not null.
- `range`: the range of the date borrowed, by value.
- `deleted`: receives the number of removed readers. Must not be null. It is set to 0 at the start.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the criterion was valid and the readers were removed. Selecting nobody is not an error and gives `*deleted` 0.

Errors. false with "Enter at least one bound of the range." or "Enter the value that selects the records." (from `readerCriterionOk`) or with "The reader was not found." for the code criterion. Nothing is changed on false.

Side effects. Same as `deleteReadersMatching` or `libraryDeleteReader`. The views and the unsaved flag are not touched.

Calls. `libraryDeleteReader`, `deleteReadersMatching`, `readerCriterion` and `readerCriterionOk`.

Called by. `deleteByCriterion`.

### filterReaders

```cpp
static void filterReaders(const Library *library, ReaderView *view)
```

Fills the view with the indexes of the readers that match `view->filter`, in stored order.

Parameters.

- `library`: the readers to filter. Borrowed, not null.
- `view`: the view to fill. Borrowed, not null. Its `filter` is read, its `indexes` and `count` are rewritten.

Returns. Nothing.

Errors. None.

Side effects. Sets `view->count` and the first `count` elements of `view->indexes`.

Calls. `readerMatches`.

Called by. `libraryRefreshView` (readers).

### compareReaderIndexes

```cpp
static int32_t compareReaderIndexes(const Library *library, size_t left, size_t right,
									ReaderSortKey key)
```

Compares two readers, given by their indexes in `library->readers`, by the sort key. The surname and the name are compared as text with English letter case ignored, the date borrowed with `compareDate`.

Parameters.

- `library`: holds the readers. Borrowed, not null.
- `left`: the index of the first reader, from 0 to `readerCount - 1`.
- `right`: the index of the second reader, in the same range. The indexes are not checked.
- `key`: `ReaderSortBySurname`, `ReaderSortByName` or `ReaderSortByDateBorrowed`. Any other value sorts by surname.

Returns. A negative number, 0 or a positive number when the left reader sorts before, equal to or after the right reader. Readers without a loan have the empty date, which comes before every real date.

Errors. None.

Side effects. None. The direction is applied by `libraryRefreshView`.

Calls. `compareDate` and `compareFolded`.

Called by. `libraryRefreshView` (readers).

### libraryRefreshView (readers)

```cpp
void libraryRefreshView(const Library *library, ReaderView *view)
```

Rebuilds what the Readers table shows: `filterReaders` selects the matching readers, then `sortIndexes` orders them by `view->sortKey` and `view->descending` through a local `size_t scratch[MAX_READERS]` buffer.

Parameters.

- `library`: the readers. Borrowed, not null.
- `view`: the reader view. Borrowed, not null. Its `filter`, `sortKey` and `descending` are read. Its `indexes` and `count` are rewritten.

Returns. Nothing.

Errors. None.

Side effects. Rewrites `view->indexes` and `view->count`. It does not change the library.

Calls. `sortIndexes`, `filterReaders` and `compareReaderIndexes`.

Called by. `guiComplete`, `prepareLibrary`, `runSearch` and `sortReaders`.

## src/core/textUtils.h

Declares the text, number, price, date and message helpers. The bodies are in `textUtils.cpp`.
The parsers leave their output unchanged when they return false.

## src/core/textUtils.cpp

Handwritten text, number, price and date helpers shared by the core and the GUI. The parsers
accept only the exact input forms of the program. Letter case is folded for English letters only.
The calendar constants (`MONTH_DAYS` and the leap year periods) are local to this file.

### format

```cpp
std::string format(const char *fmt, ...)
```

Formats text like `printf` and returns it as a `std::string`. It is used for the status messages, the dialog titles and the question texts of the GUI.

Parameters.

- `fmt`: a `printf` format text. Borrowed, not null. It must match the following arguments, as the compiler does not check it here.
- `...`: the values for the format.

Returns. The formatted text as a new string owned by the caller. The text is cut at 511 bytes, because a local buffer of 512 bytes is used.

Errors. None. Too long a result is cut without a message. All texts of the program are much shorter.

Side effects. None. Uses only a local buffer.

Calls. No other function of the program.

Called by. `formatPrice`, `formatDate`, `setCountStatus`, `saveFiles`, `drawPaneMenu`, `runSearch`, `deleteQuestion`, `drawToolbar` and `guiRecordsDrawDialogs`.

Example. `format("Showing %zu of %zu %s.", 3, 10, "books")` gives "Showing 3 of 10 books."

### isDigit

```cpp
bool isDigit(char c)
```

Tells whether a character is an ASCII digit from 0 to 9. The character is converted to `unsigned char` first, so a negative `char` value is safe.

Parameters.

- `c`: the character to test.

Returns. true for '0' to '9', otherwise false.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `isValidIsbn13` and `parseDigits`.

### foldAscii

```cpp
static int foldAscii(char c)
```

Converts one character to lower case for comparison. Only English letters change, because `tolower` works on one byte and the program sets no locale of its own. Other bytes, such as the bytes of an accented letter in UTF-8, stay as they are.

Parameters.

- `c`: the character to fold.

Returns. The lower case letter, or the same value for any other character, as an `int`.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `compareFolded` and `containsFolded`.

### parseDigits

```cpp
static const char *parseDigits(const char *text, int32_t *value)
```

Reads an unsigned run of digits at the start of a text with `std::from_chars`. It is the shared first step of `parseIntText` and `parsePrice`.

Parameters.

- `text`: a NUL-terminated text. Borrowed, not null. The first character must be a digit, so a sign, a space or an empty text is refused.
- `value`: receives the number. Must not be null. The function may write it even when it fails (for example for "-5"), so callers use a local variable.

Returns. A pointer to the first character after the digits, inside `text`, or NULL when there are no digits or the number does not fit into `int32_t`. Leading zeros are allowed, so "007" gives 7.

Errors. None. NULL is the only signal.

Side effects. May write `*value`.

Calls. `isDigit`.

Called by. `parseIntText` and `parsePrice`.

### parseIntText

```cpp
bool parseIntText(const char *text, int32_t *value)
```

Reads a whole number from a text typed by the user, for example a year. Only digits are accepted, so there is no sign, no space and no decimal part. The whole text must be used.

Parameters.

- `text`: the typed text. Borrowed, not null.
- `value`: receives the number only on success. Must not be null.

Returns. true when the text is one or more digits that fit into `int32_t`. false for an empty text, a text with any other character or too large a number. On false `*value` is not changed.

Errors. None. The callers (`bookFilter`, `deleteBounds` and `submitBook`) make their own messages.

Side effects. Writes `*value` on success only.

Calls. `parseDigits`.

Called by. `submitBook` and `parseBounds` (through its `parse` argument, handed over by `bookFilter` and `deleteBounds`).

Example. "2020" gives 2020. "20x", "-1", " 5" and "" are refused.

### formatPrice

```cpp
std::string formatPrice(int32_t cents)
```

Writes a price in cents as euros with two decimals, without a currency sign. The price 1234 becomes "12.34". The GUI adds " EUR" itself.

Parameters.

- `cents`: the price in whole cents. The valid range is 0 to 999999, but the function also formats larger sums, such as the library total, up to `INT32_MAX`. Negative values are not meant for it.

Returns. A new string owned by the caller, such as "0.05" or "9999.99".

Errors. None.

Side effects. None.

Calls. `format`.

Called by. `validateBookFields`, `checkLoaded`, `drawStats`, `beginForm` and `drawRow`.

Example. `formatPrice(5)` is "0.05". `formatPrice(999999000)` is "9999990.00".

### parsePrice

```cpp
bool parsePrice(const char *text, int32_t *cents)
```

Reads a price typed in euros and gives whole cents. The accepted forms are `12`, `12.5` and `12.50`. One decimal means tenths, so "12.5" is 1250 cents. No sign, no comma, no space and no more than two decimals. The upper limit of 9999.99 is not checked here. The book check does it.

Parameters.

- `text`: the typed text. Borrowed, not null.
- `cents`: receives the price in cents only on success. Must not be null.

Returns. true when the text has the accepted form and the result fits into `int32_t`. false for an empty text, "12." (a point with no decimals), ".5", "12.345", "1,5" or too large a number. On false `*cents` is not changed.

Errors. None. The callers make their own messages.

Side effects. Writes `*cents` on success only.

Calls. `parseDigits`.

Called by. `submitBook` and `parseBounds` (through its `parse` argument, handed over by `bookFilter` and `deleteBounds`).

Example. "0.05" gives 5. "12.5" gives 1250. "12" gives 1200.

### compareInt32

```cpp
int32_t compareInt32(int32_t left, int32_t right)
```

Compares two integers and returns -1, 0 or 1. It never subtracts, so there is no overflow for any pair of values.

Parameters.

- `left`: the first number.
- `right`: the second number.

Returns. -1 when `left` is smaller, 0 when they are equal and 1 when `left` is larger.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `compareBookIndexes` and `compareFolded`.

### compareFolded

```cpp
int32_t compareFolded(const char *left, const char *right)
```

Compares two texts byte by byte after folding English letters to lower case. Equal letters of different case are equal, so "apple" and "Apple" compare as 0. Other bytes compare by their value.

Parameters.

- `left`: the first text. Borrowed, not null. It must end with a NUL.
- `right`: the second text. Borrowed, not null. It must end with a NUL. The loop stops at the NUL of `left`, so stored records are checked at load time to be terminated.

Returns. A negative number, 0 or a positive number (-1, 0 or 1) when `left` sorts before, equal to or after `right`. A shorter text that is the start of a longer one sorts first.

Errors. None.

Side effects. None.

Calls. `foldAscii` and `compareInt32`.

Called by. `compareBookIndexes` and `compareReaderIndexes`.

### containsFolded

```cpp
bool containsFolded(const char *text, const char *pattern)
```

Tells whether a text contains a pattern as a substring, with English letter case ignored. It is the test of every text search and of the title, surname and name criteria. The search is a plain loop with no library function.

Parameters.

- `text`: the text to search in. Borrowed, not null. Must end with a NUL.
- `pattern`: the part to look for. Borrowed, not null. Must end with a NUL. An empty pattern matches every text.

Returns. true when the pattern appears anywhere in the text.

Errors. None.

Side effects. None. The loop never reads past the NUL of `text`.

Calls. `foldAscii`.

Called by. `bookMatches` and `readerMatches`.

Example. `containsFolded("The Ring", "ring")` is true. `containsFolded("The Ring", "rings")` is false.

### pluralWord

```cpp
const char *pluralWord(size_t count, const char *singular, const char *plural)
```

Chooses the singular or the plural word for a count, for the messages such as "1 book" and "2 books".

Parameters.

- `count`: the number of items.
- `singular`: the word for exactly 1. Borrowed, not null.
- `plural`: the word for every other count, including 0. Borrowed, not null.

Returns. `singular` when `count` is 1, otherwise `plural`. The pointer is one of the two arguments. The caller does not own it.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `setCountStatus`, `runSearch`, `deleteQuestion`, `drawDeleteByForm` and `guiRecordsDrawDialogs`.

### failf

```cpp
bool failf(char *error, const char *format, ...)
```

Writes a formatted message into an error buffer and returns false. A check can end with `return failf(error, ...)`, which sets the message and gives the false result in one line.

Parameters.

- `error`: the caller's buffer of `ERROR_CAPACITY` (256) bytes, or null. When it is null nothing is written.
- `format`: a `printf` format text. Borrowed, not null.
- `...`: the values for the format.

Returns. Always false.

Errors. None. A message longer than 255 bytes is cut and still ends with a NUL.

Side effects. Overwrites the buffer. Every error message of the core is written here.

Calls. No other function of the program.

Called by. `isValidTextField`, `libraryCheckIsbn`, `validateBookFields`, `libraryAddBook`, `libraryEditBook`, `libraryDeleteBook`, `libraryDeleteShown` (books), `bookCriterionOk`, `libraryDeleteBooksBy`, `validateReaderFields`, `validateReaderLoan`, `libraryAddReader`, `libraryEditReader`, `libraryDeleteReader`, `readerCriterionOk`, `readRecords`, `readTable`, `writeTable`, `writeJournal`, `recoverJournal`, `checkLoaded`, `libraryLoad`, `librarySave`, `parseBounds`, `parseDates`, `copyFormText`, `submitBook`, `submitReader` and `deleteByCriterion`.

Example. `failf(error, "The %s is too long.", "book title")` leaves "The book title is too long." in `error`.

### isLeapYear

```cpp
static bool isLeapYear(int32_t year)
```

Tells whether a year is a leap year in the Gregorian calendar: divisible by 4 and not by 100, or divisible by 400.

Parameters.

- `year`: the year, any `int32_t`.

Returns. true for a leap year. 2000 and 2024 are leap years, 1900 and 2026 are not.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `monthDays`.

### monthDays

```cpp
static int32_t monthDays(int32_t year, int32_t month)
```

Gives the number of days of a month, using the table `MONTH_DAYS` and one extra day for February of a leap year.

Parameters.

- `year`: the year, used only for February.
- `month`: the month, 1 to 12. The value is not checked here, because it indexes the table. `isValidDate` tests the range before it calls this function.

Returns. 28 to 31 days.

Errors. None. A month outside 1 to 12 would read outside the table, which is why the only caller checks first.

Side effects. None.

Calls. `isLeapYear`.

Called by. `isValidDate`.

### isValidDate

```cpp
bool isValidDate(Date date)
```

Tells whether a date is a real calendar date between `YEAR_MIN` (1900) and `YEAR_MAX` (9999). The empty date is not valid, and the callers treat it separately.

Parameters.

- `date`: the date to test, by value.

Returns. true when the year is 1900 to 9999, the month is 1 to 12 and the day is from 1 to the number of days of that month.

Errors. None.

Side effects. None.

Calls. `monthDays`.

Called by. `validateReaderFields`, `parseDate` and `checkLoaded`.

Example. 29.02.2024 is valid. 29.02.2026 and 31.04.2026 are not.

### parseDate

```cpp
bool parseDate(const char *text, Date *date)
```

Reads a date typed as `DD.MM.YYYY`. The format is exact: 10 characters, two digits, a point, two digits, a point and four digits, with leading zeros. The result must be a real date from 1900 to 9999.

Parameters.

- `text`: the typed text. Borrowed, not null.
- `date`: receives the date only on success. Must not be null.

Returns. true when the text has the exact form and `isValidDate` accepts the date. false for another length, other separators, a non-digit, a day that does not exist or a year outside the range. On false `*date` is not changed.

Errors. None. The callers make their own message ("Enter a valid date as DD.MM.YYYY." or "The date borrowed is not a valid date.").

Side effects. Writes `*date` on success only.

Calls. `isValidDate`.

Called by. `parseDates` and `submitReader`.

Example. "05.03.2026" is accepted. "5.3.2026", "2026-03-05" and "31.02.2026" are refused.

### formatDate

```cpp
std::string formatDate(Date date)
```

Writes a date as `DD.MM.YYYY` with leading zeros, or as the word "none" for the empty date.

Parameters.

- `date`: the date to write, by value. It is not validated.

Returns. A new string owned by the caller: "05.03.2026" or "none".

Errors. None.

Side effects. None.

Calls. `isEmptyDate` and `format`.

Called by. `formDate` and `drawRow`.

## src/core/fileStorage.h

Declares the reading and writing of the data files, kept apart from the record rules of
`library.h`. The file is 17 lines, includes `library.h` and is guarded by `FILE_STORAGE_H`. The bodies are in
`fileStorage.cpp`, which includes this header first, and are documented there.

```cpp
enum RecoveryNote { RecoveryNone = 0, RecoveryFinished = 1, RecoveryDiscarded = 2 };
bool libraryLoad(Library *library, const char *directory, RecoveryNote *note, char *error);
bool librarySave(const Library *library, const char *directory, int *replaced, char *error);
void libraryDropSave(const char *directory);
```

`RecoveryNote` tells what `libraryLoad` did with a journal it found. `note` and `replaced` may be
null. These three functions are the only ones that open a data file, so `library.cpp` never
touches the disk.

## src/core/fileStorage.cpp

The body of the storage module declared in `fileStorage.h`, which this file includes first. Reads
and writes `books.bin` and `readers.bin` through a redo journal `library.journal`. The file layout
is described in "Binary file format" above. `FileHeader` and `JournalHeader` are defined here. The
same template functions handle both record types.

### crc32Update

```cpp
static uint32_t crc32Update(uint32_t crc, const void *data, size_t size)
```

Computes or continues a CRC-32 (the common checksum with the reflected polynomial 0xEDB88320) over a block of bytes, one bit at a time. The journal uses it to detect a file that was cut or damaged. A result can be passed back as `crc` for the next block, so one checksum can cover several separate blocks.

Parameters.

- `crc`: the running value. Use 0 for the first block, or the result of the previous call.
- `data`: the bytes. Borrowed. May be any pointer when `size` is 0.
- `size`: the number of bytes, 0 or more. With 0 the result is `crc` unchanged.

Returns. The new running CRC-32 as a `uint32_t`.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `journalCrc32`.

Example. `crc32Update(0, "123456789", 9)` is 0xCBF43926. The same value comes from `crc32Update(crc32Update(0, "1234", 4), "56789", 5)`.

### journalCrc32

```cpp
static uint32_t journalCrc32(const JournalHeader &header, const Book *books, const Reader *readers)
```

Computes the checksum stored in a journal: the first 24 bytes of the header (everything before the `crc32` field), then all books, then all readers. The writer and the reader of a journal both call it, so the two sides cannot disagree.

Parameters.

- `header`: the journal header, by reference. Its `magic`, sizes and counts are summed. Its own `crc32` field is skipped. The counts say how many records follow.
- `books`: the first book, with at least `header.bookCount` books behind it. Borrowed. May be any pointer when the count is 0.
- `readers`: the first reader, with at least `header.readerCount` readers behind it. Borrowed.

Returns. The CRC-32 as a `uint32_t`.

Errors. None.

Side effects. None.

Calls. `crc32Update`.

Called by. `writeJournal` and `readValidJournal`.

### openBinaryWrite

```cpp
static FILE *openBinaryWrite(const fs::path &path)
```

Opens a file for binary writing and empties it if it exists. On Windows it calls `_wfopen` with the wide path text, so a folder name with non-English letters works. Elsewhere it calls `fopen` with mode "wb".

Parameters.

- `path`: the file to create or overwrite. Borrowed.

Returns. An open `FILE *` that the caller must close with `fclose`, or NULL when the file cannot be opened. The reason is not reported. The callers say "Cannot open ...".

Errors. None.

Side effects. Creates or truncates the file.

Calls. No other function of the program.

Called by. `writeTable` and `writeJournal`.

### writeAll

```cpp
static bool writeAll(FILE *file, const void *data, size_t size)
```

Writes a block of bytes to an open file in one `fwrite` call.

Parameters.

- `file`: the open file. Borrowed, not null.
- `data`: the bytes. Borrowed. May be any pointer when `size` is 0.
- `size`: the number of bytes. With 0 nothing is written, which is how an empty table is saved.

Returns. true when all bytes were written or `size` is 0, false when `fwrite` did not write the whole block.

Errors. None.

Side effects. Appends to the buffered file. The data is on disk only after `syncFile`.

Calls. No other function of the program.

Called by. `writeTable` and `writeJournal`.

### syncFile

```cpp
static bool syncFile(FILE *file)
```

Forces the data of an open file onto the disk. It flushes the buffer of the stream with `fflush`, then asks the system to commit the file: `_commit` on Windows and `fsync` elsewhere. Without it a power cut could leave a file that looks complete but is empty.

Parameters.

- `file`: the open file. Borrowed, not null.

Returns. true when both steps succeeded.

Errors. None. The callers report "Cannot write ...".

Side effects. Disk input and output. The file stays open.

Calls. No other function of the program.

Called by. `writeTable` and `writeJournal`.

### tempPathFor

```cpp
static fs::path tempPathFor(const fs::path &path)
```

Makes the name of the temporary file next to a data file by adding ".tmp", for example `data/books.bin` becomes `data/books.bin.tmp`. A table is written there first and then renamed over the real file.

Parameters.

- `path`: the final file path. Borrowed.

Returns. The temporary path as a new `fs::path`.

Errors. None.

Side effects. None. No file is touched.

Calls. No other function of the program.

Called by. `writeTable`, `recoverJournal`, `librarySave` and `libraryDropSave`.

### removeQuietly

```cpp
static void removeQuietly(const fs::path &path)
```

Deletes a file and ignores every problem, including a file that does not exist. It is used for cleanup, where a failure must not hide the real error.

Parameters.

- `path`: the file to delete. Borrowed.

Returns. Nothing.

Errors. None. The error code of `fs::remove` is dropped on purpose.

Side effects. Deletes the file when it exists.

Calls. No other function of the program.

Called by. `writeTable`, `writeJournal`, `recoverJournal`, `librarySave` and `libraryDropSave`.

### syncDirectory

```cpp
static void syncDirectory(const fs::path &folder)
```

Makes the changes of a folder (new names, renames and deletions) durable on Linux and similar systems by opening the folder and calling `fsync` on it. On Windows it does nothing.

Parameters.

- `folder`: the data folder. Borrowed. An empty path means the current folder ".".

Returns. Nothing.

Errors. None. When the folder cannot be opened the function returns silently, and the result of `fsync` is ignored.

Side effects. Disk input and output on Linux. Nothing on Windows.

Calls. No other function of the program.

Called by. `writeTable`, `recoverJournal`, `librarySave` and `libraryDropSave`.

### readRecords

```cpp
template <typename Rec>
static bool readRecords(std::istream &file, const char *name, Rec *records, int32_t count,
						char *error)
```

Reads `count` fixed-size records from an open file into an array, one `read` call per record. It is a template and serves both `Book` and `Reader`.

Parameters.

- `file`: the open stream, positioned just after the header. Borrowed.
- `name`: the file name for the message. Borrowed.
- `records`: the array to fill. It must have room for `count` records. Borrowed.
- `count`: how many records to read, 0 to the table capacity. The caller has already checked it against the header and the file length.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when all records were read.

Errors. false with "Cannot read <name> record <n>." where n counts from 1. The records read before the failure stay in the array.

Side effects. Moves the position of the stream and overwrites `records`.

Calls. `failf`.

Called by. `readTable`.

### readTable

```cpp
template <typename Rec>
static bool readTable(const fs::path &path, Rec *records, size_t *count, size_t capacity,
					  char *error)
```

Reads one data file (`books.bin` or `readers.bin`) into an array after checking the header and the exact file length. The 8 `reserved` bytes of the header are not checked. A template for both record types.

Parameters.

- `path`: the data file. Borrowed.
- `records`: the array to fill, with room for `capacity` records. Borrowed.
- `count`: receives the number of records only on success. Must not be null.
- `capacity`: the most records allowed, `MAX_BOOKS` or `MAX_READERS` (1000).
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the file was read completely.

Errors. In the order of the checks, with `<file>` for the path text: "Cannot open <file>." (the size or the open failed), "The file is too short: <file>." (less than 16 bytes), "The file header is invalid: <file>." (record size not 148 or 128, or a count below 0 or above the capacity), "The file length does not match the header: <file>." (length is not 16 + count x record size) and "Cannot read <file> record <n>." On false `*count` is not changed and `records` may be partly filled.

Side effects. Reads the file. Nothing is written.

Calls. `failf` and `readRecords`.

Called by. `libraryLoad`.

### writeTable

```cpp
template <typename Rec>
static bool writeTable(const fs::path &path, const Rec *records, size_t count, const char *prefix,
					   char *error)
```

Writes one data file safely. The table goes into `<path>.tmp` (16-byte header, then the records), is flushed to disk, and then the temporary file is renamed over the real file. Because the rename replaces the old file in one step, a reader of the folder sees either the old table or the new one. A template for both record types.

Parameters.

- `path`: the final data file, `books.bin` or `readers.bin` with the folder. Borrowed.
- `records`: the array to write. Borrowed. May be any pointer when `count` is 0.
- `count`: the number of records, 0 to 1000. It goes into the header as an `int32_t`.
- `prefix`: the text that starts every error message, `SAVE_FAILED` ("Save failed. ") for a normal save or `FINISH_FAILED` ("Cannot finish the interrupted save. ") for a recovery. Borrowed.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the file was replaced.

Errors. false with `<prefix>Cannot open <path>.` (the temporary file cannot be created), `<prefix>Cannot write <path>.` (a write, the flush or the close failed, and the temporary file is deleted) or `<prefix>Cannot replace <path>: <reason>.` (the rename failed, and the temporary file is deleted). The reason is the text of the system. The old data file stays as it was in all three cases.

Side effects. Creates and deletes `<path>.tmp`, replaces `path` and calls `syncDirectory` for the folder.

Calls. `failf`, `openBinaryWrite`, `writeAll`, `syncFile`, `tempPathFor`, `removeQuietly` and `syncDirectory`.

Called by. `recoverJournal` and `librarySave`.

### writeJournal

```cpp
static bool writeJournal(const fs::path &journalPath, const Library *library, char *error)
```

Writes the redo journal that precedes a save: a 28-byte header (the characters `LIBJRNL1`, the two record sizes, the two counts and the CRC-32), then all books, then all readers. The journal holds a complete copy of what the save is about to write, so a start after an interrupted save can finish the job.

Parameters.

- `journalPath`: the journal file, `library.journal` in the data folder. Borrowed.
- `library`: the data to record. Borrowed, not null. It is only read.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the journal was written and flushed to disk.

Errors. false with "Save failed. Cannot open <journalPath>." or "Save failed. Cannot write <journalPath>." In the second case the half-written journal is deleted.

Side effects. Creates the journal file straight under its final name, because a journal with a wrong CRC is treated as absent at the next start.

Calls. `failf`, `journalCrc32`, `openBinaryWrite`, `writeAll`, `syncFile` and `removeQuietly`.

Called by. `librarySave`.

### readValidJournal

```cpp
static bool readValidJournal(const fs::path &journalPath, Library *scratch)
```

Reads a journal and tells whether it is complete and undamaged. The tests are the magic text, the two record sizes, both counts within 0 to 1000, the exact file length, a successful read of all records and a matching CRC-32. Only a journal that passes everything is trusted.

Parameters.

- `journalPath`: the journal file. Borrowed.
- `scratch`: the library object that receives the books and readers of the journal. Borrowed, not null. It is not the live library.

Returns. true for a valid journal, and then `scratch` holds its books and readers with the counts set. false for any problem, with no message, because the caller treats a bad journal as a normal case and discards it.

Errors. None. After false `scratch` may hold partly read records, but its counts are not set.

Side effects. Reads the file and writes `scratch`.

Calls. `journalCrc32`.

Called by. `recoverJournal`.

### recoverJournal

```cpp
static bool recoverJournal(const fs::path &folder, const fs::path &bookPath,
						   const fs::path &readerPath, Library *scratch, RecoveryNote *note,
						   char *error)
```

Deals with the journal of an earlier save before the data files are read. There are three cases. With no journal it only deletes stale `.tmp` files. With a valid journal it writes both data files from it (roll forward) and then deletes the journal. With a damaged or incomplete journal it deletes the journal and leaves the data files as they were (discard).

Parameters.

- `folder`: the data folder. Borrowed.
- `bookPath`: the path of `books.bin`. Borrowed.
- `readerPath`: the path of `readers.bin`. Borrowed.
- `scratch`: a library object that can be overwritten. Borrowed, not null. It is cleared again after a journal was handled.
- `note`: receives `RecoveryFinished` or `RecoveryDiscarded` only when a journal existed. Must not be null. It is not set when there was no journal.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the folder is ready to be loaded.

Errors. false with "Cannot inspect <journal>: <reason>." (the check for the journal failed), with "Cannot finish the interrupted save. Cannot open|write|replace ..." (the roll forward failed, the journal stays so the next start can try again) or with "Cannot remove <journal>: <reason>."

Side effects. May rewrite `books.bin` and `readers.bin`, deletes `.tmp` files and the journal and calls `syncDirectory`.

Calls. `failf`, `tempPathFor`, `removeQuietly`, `syncDirectory`, `writeTable` and `readValidJournal`.

Called by. `libraryLoad`.

Example. The power failed after `books.bin` was replaced but before `readers.bin` was. The journal is valid, so the next start rewrites both files from it and the status begins with "Finished an interrupted save."

### fieldTerminated

```cpp
static bool fieldTerminated(const char *field, size_t capacity)
```

Tells whether a fixed text field has a NUL byte inside its size. A field filled to the end with no NUL would let a later search run past it.

Parameters.

- `field`: the field. Borrowed, not null.
- `capacity`: the size of the field in bytes.

Returns. true when one of the first `capacity` bytes is NUL.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `checkLoaded`.

### checkLoaded

```cpp
static bool checkLoaded(const Library *library, const char *booksPath, const char *readersPath,
						char *error)
```

The cheap checks that run on the data after it was read. They make the later code safe, because every search and compare assumes terminated texts and a valid genre, and every loan assumes an existing book. The books are checked first, then the readers. Every message starts with "The stored data failed validation. <file> record <n>: " and the record number counts from 1.

Parameters.

- `library`: the data that was just read. Borrowed, not null. It is only read.
- `booksPath`: the path of `books.bin` for the messages. Borrowed.
- `readersPath`: the path of `readers.bin` for the messages. Borrowed.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when all checks pass.

Errors. For a book: "A text field is not terminated." (ISBN or title), "The book genre is invalid." (not 0 to 19) and "The price must be from 0.00 to 9999.99." For a reader: "A text field is not terminated." (code, surname, name or loan ISBN), "The date borrowed is not a valid date." and "The return date is not a valid date." (a date that is not empty and not real), "The borrowed book does not exist." and "That book is already borrowed by another reader." (the ISBN is held by an earlier reader).

Side effects. None. The function does not check the shape of the ISBN, empty texts, years, duplicate keys or the order of the loan dates in a hand-made file. Add and Edit check those.

Calls. `isEmptyDate`, `libraryBookByIsbn`, `formatPrice`, `failf`, `isValidDate` and `fieldTerminated`.

Called by. `libraryLoad`.

### libraryLoad

```cpp
bool libraryLoad(Library *library, const char *directory, RecoveryNote *note, char *error)
```

Loads the library from a data folder. The steps are: `recoverJournal` rolls a journal forward or discards it, the two data files are checked for existence, `readTable` reads each one and `checkLoaded` validates the result. A folder with neither file gives an empty library. The data is read into a local `Library` (about 276 KB on the stack), and the live library is replaced only when everything succeeded.

Parameters.

- `library`: receives the loaded data. Must not be null. It is changed only when the function returns true.
- `directory`: the data folder, a NUL-terminated path. Borrowed, not null. The folder must exist (the GUI creates it first when no folder was named).
- `note`: may be null. Set to `RecoveryNone` at the start. On success it tells what happened to a journal: `RecoveryFinished` or `RecoveryDiscarded`.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the library was loaded or the folder was empty of data files.

Errors. false with the messages of `recoverJournal`, "Cannot inspect <file>: <reason>.", "The data set is incomplete. Missing books.bin." (or `readers.bin`) when only one data file exists, the messages of `readTable` or the messages of `checkLoaded`. On false `*library` is unchanged. Note that a journal may already have been rolled forward or deleted on disk, and `*note` stays `RecoveryNone`.

Side effects. May change the files of the folder through `recoverJournal`. Otherwise it only reads.

Calls. `failf`, `readTable`, `recoverJournal` and `checkLoaded`.

Called by. `prepareLibrary`.

Example. `prepareLibrary` calls it for the data folder at the start. `RECOVERY_TEXT[note]` then supplies "Finished an interrupted save. " or "Deleted a damaged save journal. " for the first status line.

### librarySave

```cpp
bool librarySave(const Library *library, const char *directory, int *replaced, char *error)
```

Saves the library with a redo journal, in this order: `writeJournal` writes a complete copy, then `writeTable` replaces `books.bin`, then `writeTable` replaces `readers.bin`, then the journal is deleted. If the program stops anywhere in between, the next `libraryLoad` finishes or discards the work, so the two files never stay out of step.

Parameters.

- `library`: the data to save. Borrowed, not null. It is only read.
- `directory`: the data folder, a NUL-terminated path. Borrowed, not null. It must exist.
- `replaced`: may be null. Set to 0 at the start, to 1 after `books.bin` was replaced and to 2 after both files were replaced. After a failure it tells the GUI whether the old data is still whole (0) or a journal is needed (1 or 2).
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null. It is set to an empty text first.

Returns. true when both files were replaced and the journal was removed.

Errors. false with "Save failed. Cannot open <path>." "Save failed. Cannot write <path>." "Save failed. Cannot replace <path>: <reason>." or "Save failed. Cannot remove <journal>: <reason>." If the journal cannot be created or written, no journal stays (a half-written one is deleted) and the old files stay unchanged (`*replaced` is 0). If a data file cannot be replaced, the `.tmp` files are deleted and the journal stays, so the next start can finish the save. If only the final delete of the journal fails, `*replaced` is 2 and the new files are already in place.

Side effects. Writes the journal, replaces the data files and deletes the journal. The data stays in memory, so the user can save again.

Calls. `failf`, `tempPathFor`, `removeQuietly`, `syncDirectory`, `writeTable` and `writeJournal`.

Called by. `saveFiles`.

### libraryDropSave

```cpp
void libraryDropSave(const char *directory)
```

Deletes the journal and the `.tmp` files of a failed save in which no table was replaced, so the next start keeps the old data and does not roll forward a save that the user dropped.

Parameters.

- `directory`: the data folder, a NUL-terminated path. Borrowed, not null.

Returns. Nothing.

Errors. None. Deletion errors are ignored. Then the folder is flushed on Linux.

Side effects. Deletes `library.journal`, `books.bin.tmp` and `readers.bin.tmp` when they exist. The data files are not touched.

Calls. `tempPathFor`, `removeQuietly` and `syncDirectory`.

Called by. `drawUnsaved`.

Example. A save failed with `*replaced` equal to 0. The user chose Discard in the close question, so `drawUnsaved` calls this function before the program ends.

## src/gui/guiApp.h

The shared GUI header, guarded by `GUI_APP_H`. It holds the window and layout constants
(`GUI_WINDOW_WIDTH` 1280, `GUI_WINDOW_HEIGHT` 800, the smallest size 960 by 600, the font size 16,
the padding, the button size and the red colour for errors), the `AppState` structure, the `PaneId`
enumeration (`Books`, `Readers`), the captions of the delete criteria and the functions that
`guiMain.cpp` and `guiRecords.cpp` call in each other. It includes `imgui.h` and `library.h`.

```cpp
struct AppState
{
	Library library;
	std::string directory;
	BookView books;
	ReaderView readers;
	bool unsaved;
};

extern AppState g_app;
```

`g_app` is the one application state, defined in `guiMain.cpp` as `AppState g_app = {}`, so every
field starts empty before the data folder is read.

The record commands let the menu bar reach everything the panes offer. `DELETE_KINDS` is the number
of delete criteria of a pane, and the two arrays hold one caption per value of `BookDeleteKey` and
`ReaderDeleteKey`, in that order.

```cpp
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
```

The captions are lower case because the menu writes "By title" and the dialog title "Delete books by
title". `drawDeleteByForm` puts a capital in front of the field label itself.

## src/gui/guiMain.cpp

The program start, the window, the frame loop, the menu bar with the File, Books and Readers menus,
the statistics lines, the unsaved changes question and Save. This file defines `g_app` and the
statics of the frame: the status text, the close and quit flags, the window, the start failure and
the two save flags.

### guiSetStatus

```cpp
bool guiSetStatus(bool ok, const char *message)
```

Sets the status message shown at the right end of the menu bar, in the normal colour for a good result or in red for an error. It returns `ok`, so a failing check can end with `return guiSetStatus(false, message)`.

Parameters.

- `ok`: true for a normal message, false for an error (red).
- `message`: the text. It is copied into the status string, so the caller's text may go away at once. NULL gives an empty message.

Returns. The value of `ok`.

Errors. None.

Side effects. Changes the two status globals `g_statusOk` and `g_statusText`. The text stays on screen until the next call.

Calls. No other function of the program.

Called by. `setCountStatus`, `saveFiles`, `guiComplete`, `runSearch`, `beginDelete` and `guiRecordsDrawDialogs`.

### setCountStatus

```cpp
static void setCountStatus(const char *note, const char *verb)
```

Writes a status line with the counts of the library, such as "Loaded 5 books and 3 readers." The word forms follow the counts (1 book, 2 books).

Parameters.

- `note`: a text put in front of the sentence. It is an empty text, or a recovery note that already ends with a space, such as "Finished an interrupted save. ". Borrowed, not null.
- `verb`: "Loaded" or "Saved". Borrowed, not null.

Returns. Nothing.

Errors. None.

Side effects. Sets the status (normal colour) through `guiSetStatus`.

Calls. `format`, `pluralWord` and `guiSetStatus`.

Called by. `saveFiles` and `prepareLibrary`.

Example. After a save of one book and no readers the line is "Saved 1 book and 0 readers."

### saveFiles

```cpp
static bool saveFiles(void)
```

Runs File, Save: calls `librarySave` for the current data folder. On success it clears the unsaved flag and shows the counts. After a failure it remembers that the save failed and whether a data table was already replaced. In that case it adds "The save will be finished at the next start." to the message and keeps the unsaved flag.

Parameters. None. It works on the global `g_app` (the library and the folder).

Returns. true when both files were written and the journal was removed.

Errors. The message of `librarySave` goes to the status line in red, followed by " The save will be finished at the next start." when `g_savePartial` is set. The flag is sticky: once a save has replaced a table, it stays set until a later save succeeds.

Side effects. Writes the journal and the data files through `librarySave`. Sets `g_saveFailed` and `g_savePartial`, clears them on success, clears `g_app.unsaved` on success and changes the status.

Calls. `format`, `librarySave`, `guiSetStatus` and `setCountStatus`.

Called by. `drawMenuBar` and `drawUnsaved`.

Example. A disk full error after `books.bin` was replaced gives `replaced` 1. The status is red, and the close question shows its two red lines.

### guiComplete

```cpp
void guiComplete(const char *message)
```

Finishes a change that succeeded. It marks the data as unsaved, refreshes both views because a change can affect both tables (a changed book title shows in the reader rows), shows a message and repairs the selection.

Parameters.

- `message`: the status text, for example "Deleted 4 books." NULL gives "Change applied. Press Save to write the files." The text is copied.

Returns. Nothing.

Errors. None.

Side effects. Sets `g_app.unsaved` to true, rewrites `g_app.books` and `g_app.readers` with `libraryRefreshView`, sets the status (normal colour) and calls `guiRecordsSync`. Nothing is written to a file.

Calls. `libraryRefreshView` (books), `libraryRefreshView` (readers), `guiSetStatus` and `guiRecordsSync`.

Called by. `submitRecord` and `guiRecordsDrawDialogs`.

### askClose

```cpp
static void askClose(void)
```

Starts a close request from File, Exit or from the window close button. Open record dialogs are closed first, so they do not hide the question. With unsaved changes the question "Save changes before closing?" is requested. Without them the program is told to quit.

Parameters. None.

Returns. Nothing.

Errors. None.

Side effects. Calls `guiRecordsCloseDialogs`, which drops an unfinished form. Sets `g_askClose` or `g_quit`.

Calls. `guiRecordsCloseDialogs`.

Called by. `drawMenuBar` and `onClose`.

### drawSortMenu

```cpp
static void drawSortMenu(PaneId id)
```

Draws the Sort submenu of one pane with the three sort columns (Title, Year, Price for books and Surname, Name, Borrowed for readers). The column in use is ticked. Choosing it again reverses the order, and choosing another column starts with A to Z or small to large.

Parameters.

- `id`: the pane, `PaneId::Books` or `PaneId::Readers`.

Returns. Nothing.

Errors. None.

Side effects. A click calls `guiRecordsSortBooks` or `guiRecordsSortReaders`, which change the sort settings of the view and rebuild it. Nothing is drawn when the submenu is closed.

Calls. `guiRecordsSortBooks` and `guiRecordsSortReaders`.

Called by. `drawPaneMenu`.

### drawPaneMenu

```cpp
static void drawPaneMenu(PaneId id, const char *title, const char *const *keys)
```

Draws the Books or the Readers menu with all commands of the pane: Show all, Add, Edit selected, Delete selected, Delete shown (N), Delete by (one item per criterion) and Sort. Each item does what the matching button or control in the pane does.

Parameters.

- `id`: the pane.
- `title`: the menu name, "Books" or "Readers". Borrowed.
- `keys`: the captions of the delete criteria, `BOOK_DELETE_KEYS` or `READER_DELETE_KEYS`, an array of `DELETE_KINDS` (4) texts. The menu writes them as "By title" and the like. Borrowed.

Returns. Nothing.

Errors. None.

Side effects. A click calls `guiRecordsShowAll`, `guiRecordsOpenForm`, `guiRecordsOpenDelete` or `guiRecordsOpenDeleteBy`. Edit selected and Delete selected are disabled without a selection, and Delete shown is disabled when no row is shown.

Calls. `format`, `drawSortMenu`, `guiRecordsShowAll`, `guiRecordsOpenForm`, `guiRecordsOpenDelete`, `guiRecordsOpenDeleteBy` and `guiRecordsHasSelection`.

Called by. `drawMenuBar`.

### drawMenuBar

```cpp
static void drawMenuBar(void)
```

Draws the main menu bar: the File menu (Save and Exit), the Books menu, the Readers menu, the flag "Unsaved changes" (red) or "Saved" and the status message (red for an error).

Parameters. None.

Returns. Nothing.

Errors. None.

Side effects. File, Save calls `saveFiles` and is enabled only while there are unsaved changes. File, Exit calls `askClose`.

Calls. `saveFiles`, `askClose` and `drawPaneMenu`.

Called by. `drawFrame`.

### drawUnsaved

```cpp
static void drawUnsaved(void)
```

Draws the modal question "Save changes before closing?" with the buttons Save, Discard and Cancel, in the middle of the window. After a partly written save it adds two red lines: "The last save was only partly written." and "The next start will finish it, even after Discard."

Parameters. None.

Returns. Nothing.

Errors. A failed Save does not close the program. The popup closes, the red status line shows the reason and the user can try again.

Side effects. Discard ends the program. When the last save failed before any table was replaced, it first calls `libraryDropSave`, so the next start has the old data. When a table was replaced (`g_savePartial`), the journal stays on purpose. Save calls `saveFiles` and ends the program only when it returns true. Cancel only closes the question. All three clear `g_askClose`.

Calls. `libraryDropSave` and `saveFiles`.

Called by. `drawFrame`.

### drawStats

```cpp
static void drawStats(void)
```

Draws the two statistics lines below the panes. The first line shows the number of books, their total value and the average price, or "Avg price: none (empty library)". The second line shows the number of loans and their value, or "Loan value: none (no loans)". Prices are in EUR with two decimals.

Parameters. None.

Returns. Nothing.

Errors. None.

Side effects. Calls `libraryStatistics` on the live library every frame, so the numbers are always current. Changes nothing.

Calls. `libraryStatistics` and `formatPrice`.

Called by. `drawFrame`.

Example. For `data_demo` the first line starts with "Books: 5".

### drawFrame

```cpp
static void drawFrame(void)
```

Draws one frame of the whole window. After a failed start it shows only "Could not open the library.", the folder, the reason in red and an Exit button. Otherwise it draws the menu bar, the Books and Readers panes side by side, the statistics, the record dialogs and the unsaved question. The window has no title bar and fills the screen below the menu bar.

Parameters. None.

Returns. Nothing.

Errors. None. The Exit button of the failure screen asks GLFW to close the window.

Side effects. Calls the drawing functions in this order: `drawMenuBar`, `guiRecordsDrawPane` for Books and for Readers, `drawStats`, `guiRecordsDrawDialogs`, `drawUnsaved`. The pane height is the free height minus the two statistics lines and the padding, and never below 1 pixel. The Books pane gets half of the width and the Readers pane the rest.

Calls. `drawMenuBar`, `drawUnsaved`, `drawStats`, `guiRecordsDrawPane` and `guiRecordsDrawDialogs`.

Called by. `renderFrame`.

### onClose

```cpp
static void onClose(GLFWwindow *window)
```

The GLFW callback for the window close button. After a successful start it cancels the close and calls `askClose`, so unsaved changes are never lost without a question. After a failed start it does nothing, so the window closes at once.

Parameters.

- `window`: the window that was asked to close. Owned by GLFW. Used only to cancel the request.

Returns. Nothing.

Errors. None.

Side effects. Resets the "should close" flag of the window and sets `g_askClose` or `g_quit` through `askClose`.

Calls. `askClose`.

Called by. GLFW, when the window close button is pressed (`openWindow` registers it).

### onError

```cpp
static void onError(int code, const char *text)
```

The GLFW error callback. It prints the error to the standard error stream as "GLFW error <code>: <text>".

Parameters.

- `code`: the GLFW error code.
- `text`: the description from GLFW, owned by GLFW and valid only during the call.

Returns. Nothing.

Errors. None.

Side effects. Writes one line to `stderr`.

Calls. No other function of the program.

Called by. GLFW, when it reports an error (`main` registers it).

### renderFrame

```cpp
static void renderFrame(void)
```

Runs one full frame: starts the OpenGL and GLFW backends of ImGui, calls `drawFrame`, renders, sets the viewport to the size of the framebuffer, clears it with the dark background colour, draws the ImGui data and swaps the buffers.

Parameters. None.

Returns. Nothing.

Errors. None.

Side effects. Draws to the window. The frame rate is limited by the swap interval of 1 that `openWindow` set.

Calls. `drawFrame`.

Called by. `runLoop`.

### openWindow

```cpp
static bool openWindow(void)
```

Creates the window and its OpenGL 3.0 context. The window is requested at 1280 by 800, is maximized and scales to the monitor. It is titled "Library". Vertical sync is on and `onClose` is registered as the close callback.

Parameters. None.

Returns. true when the window exists. false when GLFW could not create it (for example when no OpenGL 3.0 is available).

Errors. On false `main` prints "Failed to start the user interface." to `stderr` and the program returns 1. GLFW also reports through `onError`.

Side effects. Sets the global `g_window`, makes its context current and sets the swap interval.

Calls. No other function of the program. It also registers `onClose` with GLFW.

Called by. `main`.

### initImGui

```cpp
static bool initImGui(void)
```

Sets up Dear ImGui for the window: creates the context, turns off the `imgui.ini` file, enables keyboard navigation, loads the first font that exists from `FONT_FILES` at 16 px (Segoe UI on Windows or DejaVu Sans on Linux, otherwise the built-in font stays), applies the dark colours and scales the sizes by the monitor scale. It also sets the smallest window size, 960 by 600 times the scale, and starts the GLFW and OpenGL 3 backends with the GLSL version "#version 130".

Parameters. None.

Returns. true when both backends started.

Errors. On false `main` prints "Failed to start the user interface." and returns 1.

Side effects. Creates the ImGui context (destroyed in `main`), reads a font file and changes the window size limits.

Calls. No other function of the program.

Called by. `main`.

### prepareLibrary

```cpp
static int prepareLibrary(const char *directory, bool requireExisting)
```

Prepares the data at the start. With no argument the folder is created when it is missing. With an argument it must already exist. Then `libraryLoad` loads it, the two views are built, the status "Loaded N books and M readers." is set (with the recovery note in front) and the selection is set. A failure sets the flag that makes `drawFrame` show the failure screen.

Parameters.

- `directory`: the data folder. Borrowed, not null. It is stored in `g_app.directory`.
- `requireExisting`: true when the folder came from the command line and must exist, false for the default `data`, which is created.

Returns. 0 when the library was loaded. 1 after a failure, which is the exit code of the program.

Errors. The start screen shows one of "The data folder was not found." (a named folder is missing), "The data folder cannot be created." or the message of `libraryLoad` (for example "The data set is incomplete. Missing books.bin.").

Side effects. May create the folder. Sets `g_app.library`, `g_app.books`, `g_app.readers`, `g_app.directory`, the status and `g_failedStartup` with `g_failError`.

Calls. `libraryRefreshView` (books), `libraryRefreshView` (readers), `libraryLoad`, `setCountStatus` and `guiRecordsSync`.

Called by. `main`.

Example. `individualProjectGui data_demo` calls it with `requireExisting` true and gives "Loaded 5 books and 3 readers."

### runLoop

```cpp
static void runLoop(void)
```

The main loop. Each turn waits for an event for at most 0.016 seconds, so an idle program uses very little processor time, leaves when the quit flag is set after a successful start and draws one frame with `renderFrame`. A minimized window draws nothing.

Parameters. None.

Returns. Nothing. It returns when the window should close or when `g_quit` is set.

Errors. None.

Side effects. Processes the window events (which can call `onClose`) and draws frames.

Calls. `renderFrame`.

Called by. `main`.

### main

```cpp
int main(int argc, char *argv[])
```

The entry point. It sets the GLFW error callback, starts GLFW, opens the window, starts ImGui, prepares the library and runs the loop. At the end it shuts the backends down, destroys the ImGui context and terminates GLFW.

Parameters.

- `argc`: the number of arguments. With 2 or more, `argv[1]` is the data folder.
- `argv`: the arguments. Only the first one after the program name is used, and the folder must exist. With none, the folder `data` is used and created when it is missing.

Returns. 0 after a normal close. 1 when GLFW cannot start, when the window or ImGui cannot be set up or when the data cannot be loaded.

Errors. "Failed to start the user interface." goes to `stderr` when the window or ImGui fails. A data failure is shown in the window and still returns 1 after the user closes it.

Side effects. Opens a window, may create a folder, reads and writes the data files and ends the process.

Calls. `openWindow`, `initImGui`, `prepareLibrary` and `runLoop`. It also registers `onError` with GLFW.

Called by. The C runtime, at the start of the program.

Example. `individualProjectGui data_demo` opens the sample library. Running it with no argument opens the folder `data` in the working directory.

## src/gui/guiRecords.cpp

The Books and Readers panes: the toolbar, the filter row, the tables with sorting and selection,
the add and edit forms, the delete questions and the delete by criterion dialog. It also holds the
commands that the Books and Readers menus of `guiMain.cpp` call. `RecordPage` keeps the typed filter
values and the selected key of each pane, and `syncSort` notes that the sort arrow of the table
must follow a sort chosen in the menu. `RecordDialog` keeps the one open dialog with its target
key, the form drafts (`BookForm`, `ReaderForm`), the last form error and, for a delete by criterion,
the chosen criterion (`deleteKey`, a `Modal::By` dialog), the typed text (`value`), both bounds
(`boundA`, `boundB`) and the number of records the criterion now selects (`matched`). `PANES`,
`BOOK_COLUMNS` and `READER_COLUMNS` describe the two panes and their columns.

### page

```cpp
static RecordPage &page(PaneId id)
```

Gives the state of one pane: the selected key, the typed filter text and the sort-arrow flag. The two states live in the array `g_pages`, indexed by the pane.

Parameters.

- `id`: the pane, `PaneId::Books` (0) or `PaneId::Readers` (1).

Returns. A reference to the `RecordPage` of the pane. It stays valid for the whole run, because `g_pages` is a static array.

Errors. None.

Side effects. None. The caller may change the fields through the reference.

Calls. No other function of the program.

Called by. `guiRecordsSync`, `runSearch`, `beginForm`, `submitRecord`, `beginDelete`, `beginDeleteBy`, `drawCells`, `syncSortColumn`, `drawTable`, `drawSearchRow`, `drawToolbar`, `guiRecordsShowAll`, `guiRecordsSortBooks`, `guiRecordsSortReaders` and `guiRecordsHasSelection`.

### pane

```cpp
static const PaneInfo &pane(PaneId id)
```

Gives the fixed description of one pane: the title, the singular and plural item word ("book", "books"), the three names of the search criteria and the table columns. The data is the constant array `PANES`.

Parameters.

- `id`: the pane.

Returns. A reference to the `PaneInfo`. It is constant and valid for the whole run.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `runSearch`, `deleteQuestion`, `syncSortColumn`, `drawTable`, `drawSearchRow`, `guiRecordsDrawPane`, `drawDeleteByForm` and `guiRecordsDrawDialogs`.

### isBooks

```cpp
static bool isBooks(PaneId id)
```

Tells whether a pane is the Books pane. The functions of this file use it to choose between the book and the reader branch.

Parameters.

- `id`: the pane.

Returns. true for `PaneId::Books`, false for `PaneId::Readers`.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `shownCount`, `totalCount`, `rowKey`, `runSearch`, `beginForm`, `submitRecord`, `beginDelete`, `deleteKeys`, `criterionIsKey`, `criterionIsRange`, `deleteBounds`, `updateDeleteMatches`, `deleteByCriterion`, `deleteRecords`, `deleteQuestion`, `applySort`, `drawRow`, `syncSortColumn`, `drawSearchRow` and `guiRecordsDrawDialogs`.

### shownCount

```cpp
static size_t shownCount(PaneId id)
```

Gives the number of rows that the pane shows now, which is the count of its view after the filter.

Parameters.

- `id`: the pane.

Returns. `g_app.books.count` or `g_app.readers.count`, from 0 to 1000.

Errors. None.

Side effects. None.

Calls. `isBooks`.

Called by. `rowKey`, `shownHasKey`, `runSearch`, `deleteQuestion`, `drawTable`, `drawToolbar` and `guiRecordsDrawDialogs`.

### totalCount

```cpp
static size_t totalCount(PaneId id)
```

Gives the number of records of the pane in the whole library, shown or not.

Parameters.

- `id`: the pane.

Returns. `g_app.library.bookCount` or `g_app.library.readerCount`.

Errors. None.

Side effects. None.

Calls. `isBooks`.

Called by. `runSearch` and `drawTable`.

### rowKey

```cpp
static const char *rowKey(PaneId id, size_t i)
```

Gives the key of a shown row: the ISBN of a book or the code of a reader. The key is how the program remembers a selection, because a row number changes with every filter and sort.

Parameters.

- `id`: the pane.
- `i`: the row number among the shown rows, counted from 0.

Returns. A pointer to the key text inside the library record, or NULL when `i` is not below `shownCount(id)`. The caller does not own the pointer, and it is valid only until the library changes.

Errors. None.

Side effects. None.

Calls. `isBooks` and `shownCount`.

Called by. `shownHasKey`, `guiRecordsSync` and `drawTable`.

### shownHasKey

```cpp
static bool shownHasKey(PaneId id, const std::string &key)
```

Tells whether a key belongs to one of the shown rows, with a linear search over the rows.

Parameters.

- `id`: the pane.
- `key`: the ISBN or the code to look for. Borrowed. An empty key is never found.

Returns. true when a shown row has this key.

Errors. None.

Side effects. None.

Calls. `shownCount` and `rowKey`.

Called by. `guiRecordsSync`.

### guiRecordsSync

```cpp
void guiRecordsSync(void)
```

Keeps a valid selection in both panes. When the selected record is no longer shown (it was deleted or the filter hides it), the first shown row is selected, or nothing when the pane is empty. A selection that is still shown is kept.

Parameters. None.

Returns. Nothing.

Errors. None.

Side effects. Changes `selected` in the two `RecordPage` states. It is called after the load, after every search and after every change (`guiComplete`).

Calls. `page`, `rowKey` and `shownHasKey`.

Called by. `guiComplete`, `prepareLibrary` and `runSearch`.

### guiRecordsCloseDialogs

```cpp
void guiRecordsCloseDialogs(void)
```

Closes the open record dialog and throws its draft away. The reset takes effect at the next frame, when `guiRecordsDrawDialogs` sees no dialog and closes the popup. It is used by Cancel, after a successful submit and by `askClose`.

Parameters. None.

Returns. Nothing.

Errors. None.

Side effects. Resets `g_dialog` to its empty state: no dialog, empty form texts and no error.

Calls. No other function of the program.

Called by. `askClose`, `submitRecord` and `guiRecordsDrawDialogs`.

### parseBounds

```cpp
static bool parseBounds(const char *fromText, const char *toText, Range *range, ParseValue parse,
						const char *badFrom, const char *badTo, char *error)
```

Reads the two typed bounds of a number range with a parser that the caller names. An empty bound is unused, so a range may be open at either end. The result is stored only when both bounds are good.

Parameters.

- `fromText`: the typed lower bound. Borrowed. Empty means no lower limit.
- `toText`: the typed upper bound. Borrowed. Empty means no upper limit.
- `range`: receives the range only on success. Must not be null.
- `parse`: the function that reads one bound, `parseIntText` for years or `parsePrice` for prices (a `bool (*)(const char *, int32_t *)`).
- `badFrom`: the message for a lower bound that `parse` refuses. Borrowed.
- `badTo`: the message for a bad upper bound. Borrowed.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the bounds are good, also when both are empty.

Errors. false with `badFrom`, `badTo` or "The from value must not be after the to value." (both bounds given and `from` above `to`). The messages used are "Year from is not a whole number.", "Year to is not a whole number.", "Price from is not a valid price." and "Price to is not a valid price." `*range` is not changed on false.

Side effects. Writes `*range` on success only.

Calls. `failf`. It also calls the function that arrives in the `parse` argument.

Called by. `bookFilter` and `deleteBounds`.

Example. "2000" and "2010" give the years 2000 to 2010. "2010" and "2000" give the order message. "" and "1999" give every year up to 1999.

### bookFilter

```cpp
static bool bookFilter(const RecordPage &p, BookFilter *filter, char *error)
```

Builds the book filter that the typed search stands for. The criterion of the pane decides which field is set: Title copies the text, Year and Price read the two bounds with `parseBounds`. The other fields stay as they are in `*filter`.

Parameters.

- `p`: the state of the Books pane. Read only. Its `kind` is `FindText` (0, title), `FindRangeA` (1, year) or `FindRangeB` (2, price). Its `query`, `boundA` and `boundB` hold the typed text.
- `filter`: the filter to fill. Must not be null. The caller passes an empty filter.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the text could be turned into a filter. A title always works.

Errors. false with the messages of `parseBounds` for years or prices.

Side effects. Writes the one field of `*filter` that the criterion names. For years and prices it hands `parseIntText` or `parsePrice` to `parseBounds` as the parser.

Calls. `parseBounds`. It also passes `parseIntText` and `parsePrice` to `parseBounds` as a callback.

Called by. `runSearch`.

### parseDates

```cpp
static bool parseDates(const char *fromText, const char *toText, DateRange *range, char *error)
```

Reads the two typed bounds of a date range. An empty bound is unused. The result is stored only when both bounds are good.

Parameters.

- `fromText`: the first date as `DD.MM.YYYY`. Borrowed. Empty means no lower limit.
- `toText`: the last date as `DD.MM.YYYY`. Borrowed. Empty means no upper limit.
- `range`: receives the range only on success. Must not be null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the bounds are good, also when both are empty.

Errors. false with "Enter a valid date as DD.MM.YYYY." for either bound that `parseDate` refuses, or "The from value must not be after the to value." when the first date is later than the second. `*range` is not changed on false.

Side effects. Writes `*range` on success only.

Calls. `compareDate`, `failf` and `parseDate`.

Called by. `readerFilter` and `deleteBounds`.

### readerFilter

```cpp
static bool readerFilter(const RecordPage &p, ReaderFilter *filter, char *error)
```

Builds the reader filter that the typed search stands for. The criterion decides the field: Surname (`FindText`, 0) and Name (`FindRangeA`, 1) copy the text, Borrowed (`FindRangeB`, 2) reads the two dates with `parseDates`.

Parameters.

- `p`: the state of the Readers pane. Read only.
- `filter`: the filter to fill. Must not be null. The caller passes an empty filter.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the text could be turned into a filter. A surname or a name always works.

Errors. false with the messages of `parseDates` for the borrowed range.

Side effects. Writes the one field of `*filter` that the criterion names.

Calls. `parseDates`.

Called by. `runSearch`.

### runSearch

```cpp
static void runSearch(PaneId id)
```

Applies the typed filter of a pane. It builds the filter, and only when the text is good does it replace the filter of the view, refresh the view, repair the selection and say "Showing N of M books." (or readers). A bad text gives a red message and keeps the previous filter and the table as they were. It runs on every change of the search fields, so the table follows the typing.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. The red status shows the message of `bookFilter` or `readerFilter` (for example "Year from is not a whole number."). The word "book" or "books" follows the total count of the pane.

Side effects. Changes `g_app.books.filter` or `g_app.readers.filter`, refreshes the view and sets the status. It does not touch the library or the unsaved flag.

Calls. `libraryRefreshView` (books), `libraryRefreshView` (readers), `format`, `pluralWord`, `guiSetStatus`, `page`, `pane`, `isBooks`, `shownCount`, `totalCount`, `guiRecordsSync`, `bookFilter` and `readerFilter`.

Called by. `drawSearchRow` and `guiRecordsShowAll`.

Example. Typing "ring" in the title field of Books shows "Showing 2 of 5 books." in a library of 5 books where two titles contain it.

### formDate

```cpp
static std::string formDate(Date date)
```

Turns a stored date into the text of a form field. An empty date becomes an empty field, so the user can type a date at once. A real date becomes `DD.MM.YYYY`.

Parameters.

- `date`: the stored date, by value.

Returns. A new string: empty for the empty date, otherwise the result of `formatDate`.

Errors. None.

Side effects. None.

Calls. `isEmptyDate` and `formatDate`.

Called by. `beginForm`.

### beginForm

```cpp
static void beginForm(PaneId id, Modal modal)
```

Opens the Add or the Edit dialog of a pane. Add starts with empty fields, and the genre is not chosen. Edit copies the selected record into the fields: the book as text (year, and the price as "12.34") or the reader with the loan dates through `formDate`. The key stays in `dialog.key` and its field is read only.

Parameters.

- `id`: the pane.
- `modal`: `Modal::Add` or `Modal::Edit`.

Returns. Nothing.

Errors. None. When Edit has no selected record (nothing selected or the key is not found), the function returns without opening a dialog.

Side effects. Replaces `g_dialog`, so any other open dialog is dropped. It does not change the library.

Calls. `libraryBookByIsbn`, `libraryReaderByCode`, `formatPrice`, `page`, `isBooks` and `formDate`.

Called by. `drawToolbar` and `guiRecordsOpenForm`.

### copyText

```cpp
template <size_t N> static void copyText(char (&target)[N], const std::string &text)
```

Copies a form text into a fixed char array and fills the rest of the array with zero bytes, so a new record never holds stale bytes. It is a template and the array size `N` comes from the argument.

Parameters.

- `target`: the char array of `N` bytes, passed by reference. Owned by the caller, a field of a record under construction.
- `text`: the form text. Borrowed. The copy stops at the first NUL of the text. The text should be shorter than `N` to leave room for the NUL, which `copyFormText` checks first.

Returns. Nothing.

Errors. None. A text of `N` bytes or more is cut to `N` and then has no NUL, which is why callers go through `copyFormText`.

Side effects. Overwrites all `N` bytes of `target`.

Calls. No other function of the program.

Called by. `copyFormText`.

### copyFormText

```cpp
template <size_t N>
static bool copyFormText(char (&target)[N], const std::string &text, const char *fieldName,
						 char *error)
```

Copies a form text into a field of a record after checking that it fits, with room for the NUL. A template over the array size `N`.

Parameters.

- `target`: the char array of `N` bytes, by reference. Owned by the caller.
- `text`: the form text. Borrowed.
- `fieldName`: the name for the message, such as "ISBN", "book title", "reader code", "reader surname" or "reader name". Borrowed.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the text was copied.

Errors. false with "The <fieldName> is too long." when the text has `N` bytes or more. `target` is not changed on false. Example: "The reader code is too long."

Side effects. Writes `target` on success only, through `copyText`.

Calls. `failf` and `copyText`.

Called by. `submitBook` and `submitReader`.

### submitBook

```cpp
static bool submitBook(const RecordDialog &dialog, char *error)
```

Turns the book form into a `Book` and sends it to the core. The fields are checked in form order and the first problem is reported: ISBN, title, year, price, genre. Add calls `libraryAddBook` and Edit calls `libraryEditBook`.

Parameters.

- `dialog`: the open dialog. Read only. `dialog.book` holds the form texts. In Edit mode the ISBN comes from `dialog.key`, so the locked field cannot change it.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the core accepted the book.

Errors. false with "The ISBN is too long." or "The ISBN must be 13 digits." then "The book title is too long." or "The book title must not be empty." then "Year is not a whole number." then "Price is not a valid price." then "Choose a genre." and then any message of `libraryAddBook` or `libraryEditBook` (for example the year range, "That ISBN already exists." or "The book was not found.").

Side effects. On success the library changes. The views, the selection and the unsaved flag are handled by `submitRecord`.

Calls. `libraryCheckIsbn`, `libraryCheckBookTitle`, `libraryAddBook`, `libraryEditBook`, `parseIntText`, `parsePrice`, `failf` and `copyFormText`.

Called by. `submitRecord`.

### submitReader

```cpp
static bool submitReader(const RecordDialog &dialog, char *error)
```

Turns the reader form into a `Reader` and sends it to the core. The texts are copied first, then the loan dates are read, and only when a book ISBN was typed. Without a book ISBN the typed dates are ignored and the loan stays empty. Add calls `libraryAddReader` and Edit calls `libraryEditReader`.

Parameters.

- `dialog`: the open dialog. Read only. `dialog.reader` holds the form texts. In Edit mode the code comes from `dialog.key`.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the core accepted the reader.

Errors. false with "The reader code is too long.", "The reader surname is too long.", "The reader name is too long." or "The ISBN is too long." then "The date borrowed is not a valid date." or "The return date is not a valid date." (a date must be typed as `DD.MM.YYYY`) and then any message of `libraryAddReader` or `libraryEditReader` (for example "That reader code already exists." or "The borrowed book does not exist.").

Side effects. On success the library changes. The views, the selection and the unsaved flag are handled by `submitRecord`.

Calls. `libraryAddReader`, `libraryEditReader`, `failf`, `parseDate` and `copyFormText`.

Called by. `submitRecord`.

### submitRecord

```cpp
static bool submitRecord(char *error)
```

Applies the open Add or Edit dialog. It calls `submitBook` or `submitReader` for the pane of the dialog. On success the new or edited record becomes the selection, the dialog is closed and `guiComplete` marks the data as unsaved and refreshes the views.

Parameters.

- `error`: the caller's buffer of `ERROR_CAPACITY` bytes. `guiRecordsDrawDialogs` passes one and shows the text in red in the dialog.

Returns. true when the record was added or replaced.

Errors. false with the message of `submitBook` or `submitReader`. The dialog stays open with the typed text, so the user can correct the field.

Side effects. On success it changes the library, `page(id).selected`, `g_dialog` (closed), the views, the status ("Change applied. Press Save to write the files.") and `g_app.unsaved`.

Calls. `guiComplete`, `page`, `isBooks`, `guiRecordsCloseDialogs`, `submitBook` and `submitReader`.

Called by. `guiRecordsDrawDialogs`.

### fieldLabel

```cpp
static void fieldLabel(const char *label)
```

Draws the label of a form field and places the next control at a fixed column. The label is aligned to the frame padding, the control starts 160 px from the left and gets a width of 300 px.

Parameters.

- `label`: the text of the label. Borrowed.

Returns. Nothing.

Errors. None.

Side effects. Draws a text line and sets the position and width of the next ImGui item.

Calls. No other function of the program.

Called by. `textField` and `drawBookForm`.

### textField

```cpp
static bool textField(const char *label, std::string &value, bool locked = false)
```

Draws a labelled text input. The label is also the hint text and the identity of the control, so two fields in one dialog must have different labels. A locked field is read only. It shows the value and cannot change it, which is how the key (ISBN or code) is shown in Edit.

Parameters.

- `label`: the field name, such as "Title" or "Surname". Borrowed.
- `value`: the text edited in place. A reference to a field of the form draft. Owned by `g_dialog`.
- `locked`: true for a read-only field. The default is false.

Returns. true when the user changed the text in this frame.

Errors. None.

Side effects. Draws the input and may change `value`.

Calls. `fieldLabel`.

Called by. `drawBookForm`, `drawReaderForm` and `drawDeleteByForm`.

### drawBookForm

```cpp
static void drawBookForm(BookForm &form, bool editing)
```

Draws the fields of the book form: ISBN (locked in Edit), Title, Year, Price and the Genre list with the 20 names of `GENRE_NAMES`. When the user changes any field, the old error of the dialog is cleared, because it described text that is gone.

Parameters.

- `form`: the book draft inside `g_dialog`. Edited in place. `form.genre` is -1 until a genre is chosen.
- `editing`: true in Edit mode. It locks the ISBN field.

Returns. Nothing.

Errors. None.

Side effects. Changes the draft and clears `g_dialog.error` after an edit.

Calls. `fieldLabel` and `textField`.

Called by. `guiRecordsDrawDialogs`.

### drawReaderForm

```cpp
static void drawReaderForm(ReaderForm &form, bool editing)
```

Draws the fields of the reader form: Code (locked in Edit), Surname, Name, Book ISBN, Date borrowed and Return date. The two dates are typed as `DD.MM.YYYY` and are ignored when the Book ISBN is empty. A change clears the old error of the dialog.

Parameters.

- `form`: the reader draft inside `g_dialog`. Edited in place.
- `editing`: true in Edit mode. It locks the Code field.

Returns. Nothing.

Errors. None.

Side effects. Changes the draft and clears `g_dialog.error` after an edit.

Calls. `textField`.

Called by. `guiRecordsDrawDialogs`.

### beginDelete

```cpp
static void beginDelete(PaneId id, bool shown)
```

Starts a delete of the selected record (`shown` false) or of all shown records (`shown` true). For books the core is asked first: a borrowed book, or a borrowed book among the shown ones, gives a refusal. The refusal goes to the red status line at once, and no question opens. Otherwise the confirmation dialog opens. Readers are never refused.

Parameters.

- `id`: the pane.
- `shown`: false for the selected record (Delete), true for all shown records (Shown).

Returns. Nothing.

Errors. The red status shows "Cannot delete a book that is currently borrowed." for one book or "Cannot delete the shown books because at least one is borrowed." for the shown books.

Side effects. On a refusal it sets the status only. Otherwise it replaces `g_dialog` with a `Modal::Delete` or `Modal::Shown` dialog that holds the selected key. Nothing is deleted yet.

Calls. `libraryBookDeleteRefusal`, `libraryShownBookDeleteRefusal`, `guiSetStatus`, `page` and `isBooks`.

Called by. `drawToolbar` and `guiRecordsOpenDelete`.

### deleteKeys

```cpp
static const char *const *deleteKeys(PaneId id)
```

Gives the captions of the delete criteria of a pane, in the order of `BookDeleteKey` or `ReaderDeleteKey`.

Parameters.

- `id`: the pane.

Returns. `BOOK_DELETE_KEYS` ("ISBN", "title", "year range", "price range") or `READER_DELETE_KEYS` ("code", "surname", "name", "borrowed range"). Constant arrays of 4 texts.

Errors. None.

Side effects. None.

Calls. `isBooks`.

Called by. `drawDeleteByForm` and `guiRecordsDrawDialogs`.

### criterionIsKey

```cpp
static bool criterionIsKey(PaneId id, int key)
```

Tells whether a delete criterion is the key of the record: the ISBN for books or the code for readers. A key criterion needs an exact value and not a part of a text.

Parameters.

- `id`: the pane.
- `key`: the number of the criterion, a `BookDeleteKey` or `ReaderDeleteKey` value.

Returns. true for `BookDeleteByIsbn` (books) or `ReaderDeleteByCode` (readers).

Errors. None.

Side effects. None.

Calls. `isBooks`.

Called by. `beginDeleteBy`.

### criterionIsRange

```cpp
static bool criterionIsRange(PaneId id, int key)
```

Tells whether a delete criterion is typed as a range with From and To fields: the year and the price for books, the borrowed date for readers.

Parameters.

- `id`: the pane.
- `key`: the number of the criterion.

Returns. true for `BookDeleteByYear`, `BookDeleteByPrice` or `ReaderDeleteByBorrowed`.

Errors. None.

Side effects. None.

Calls. `isBooks`.

Called by. `criterionEmpty` and `drawDeleteByForm`.

### capital

```cpp
static std::string capital(const char *text)
```

Makes a copy of a text with the first letter in upper case. The menu writes the criterion captions in lower case, and the field label of the dialog needs a capital: "year range" becomes "Year range".

Parameters.

- `text`: the caption. Borrowed. May be empty.

Returns. A new string. An empty text gives an empty string.

Errors. None.

Side effects. None.

Calls. No other function of the program.

Called by. `drawDeleteByForm`.

### deleteBounds

```cpp
static bool deleteBounds(const RecordDialog &dialog, Range *range, DateRange *dates, char *error)
```

Reads the range that the typed range criterion of a delete dialog stands for. Both outputs start as unused ranges. Only the range of the chosen criterion is read, and for any other criterion the function succeeds and leaves both unused.

Parameters.

- `dialog`: the delete dialog. Read only. It supplies the pane, `deleteKey`, `boundA` and `boundB`.
- `range`: receives the year or price range for the books. Must not be null.
- `dates`: receives the borrowed range for the readers. Must not be null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the typed bounds are good.

Errors. false with the messages of `parseBounds` ("Year from is not a whole number." and the like) or of `parseDates` ("Enter a valid date as DD.MM.YYYY.").

Side effects. Writes both outputs, even on failure (they are the unused ranges then).

Calls. `isBooks`, `parseBounds` and `parseDates`. It also passes `parseIntText` and `parsePrice` to `parseBounds` as a callback.

Called by. `updateDeleteMatches` and `deleteByCriterion`.

### criterionEmpty

```cpp
static bool criterionEmpty(const RecordDialog &dialog)
```

Tells whether the delete dialog has nothing typed yet. A range criterion is empty when both bounds are empty, any other criterion when the text field is empty. An empty criterion would select the whole table, so the dialog shows it as selecting nothing.

Parameters.

- `dialog`: the delete dialog. Read only.

Returns. true when nothing is typed.

Errors. None.

Side effects. None.

Calls. `criterionIsRange`.

Called by. `updateDeleteMatches` and `drawDeleteByForm`.

### updateDeleteMatches

```cpp
static void updateDeleteMatches(RecordDialog &dialog)
```

Recounts how many records the typed criterion selects, for the line under the fields of the delete dialog. An empty criterion counts 0 and clears the error. A range that cannot be read counts 0 and puts its message in `dialog.error`. Otherwise the core counts with `libraryCountBooksBy` or `libraryCountReadersBy` and the error is cleared.

Parameters.

- `dialog`: the delete dialog. Changed: `matched` and `error`. It must be the open dialog.

Returns. Nothing.

Errors. None raised. A bad bound becomes `dialog.error`, shown in red under the fields.

Side effects. Sets `dialog.matched` and `dialog.error`. It only reads the library. It runs whenever a field changes and once when the dialog opens.

Calls. `libraryCountBooksBy`, `libraryCountReadersBy`, `isBooks`, `deleteBounds` and `criterionEmpty`.

Called by. `beginDeleteBy` and `drawDeleteByForm`.

### deleteByCriterion

```cpp
static bool deleteByCriterion(const RecordDialog &dialog, size_t *deleted, char *error)
```

Carries out the delete by criterion. It reads the typed bounds with `deleteBounds`, then calls `libraryDeleteBooksBy` or `libraryDeleteReadersBy`, which check the criterion and refuse a borrowed book.

Parameters.

- `dialog`: the delete dialog. Read only.
- `deleted`: receives the number of removed records. Must not be null.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the records were removed (also when none matched).

Errors. false with the message of `deleteBounds` or of the core: "Cannot delete the matching books because at least one is borrowed." (title, year or price), "Cannot delete a book that is currently borrowed." (ISBN), "The book was not found." and "The reader was not found." (a key that does not exist), "Enter at least one bound of the range." and "Enter the value that selects the records."

Side effects. Changes the library on success. The views and the unsaved flag are handled by the caller through `guiComplete`.

Calls. `libraryDeleteBooksBy`, `libraryDeleteReadersBy`, `failf`, `isBooks` and `deleteBounds`.

Called by. `guiRecordsDrawDialogs`.

### beginDeleteBy

```cpp
static void beginDeleteBy(PaneId id, int key)
```

Opens the "Delete by" dialog for one criterion. For the key criterion (ISBN or code) the field starts with the selected record, which is what such a delete usually wants. The match count is computed at once, so the dialog already says "1 book matches." or asks for a value.

Parameters.

- `id`: the pane.
- `key`: the criterion, a `BookDeleteKey` or `ReaderDeleteKey` value from 0 to 3.

Returns. Nothing.

Errors. None.

Side effects. Replaces `g_dialog` with a `Modal::By` dialog. Nothing is deleted.

Calls. `page`, `criterionIsKey` and `updateDeleteMatches`.

Called by. `guiRecordsOpenDeleteBy`.

### deleteRecords

```cpp
static bool deleteRecords(const RecordDialog &dialog, char *error)
```

Carries out the confirmed delete of the Delete and Shown dialogs. Shown deletes the rows of the applied filter, and Delete deletes the record with the key of the dialog.

Parameters.

- `dialog`: the delete dialog. Read only.
- `error`: the caller's buffer of `ERROR_CAPACITY` bytes, or null.

Returns. true when the records were deleted.

Errors. false with the message of `libraryDeleteShown`, `libraryDeleteBook` or `libraryDeleteReader`, for example "Cannot delete a book that is currently borrowed." The refusal normally comes earlier, in `beginDelete`, so this is a second line of defence.

Side effects. Changes the library on success. The views and the unsaved flag are handled by the caller.

Calls. `libraryDeleteBook`, `libraryDeleteShown` (books), `libraryDeleteShown` (readers), `libraryDeleteReader` and `isBooks`.

Called by. `guiRecordsDrawDialogs`.

### deleteQuestion

```cpp
static std::string deleteQuestion(const RecordDialog &dialog)
```

Builds the question text of a Delete or Shown dialog. The words follow the number.

Parameters.

- `dialog`: the delete dialog. Read only.

Returns. A new string: "Delete 3 shown books?" or "Delete 1 shown book?" for Shown, "Delete ISBN <isbn>?" for a book, "Delete reader <code>?" for a reader and "Delete reader <code> and release their book?" for a reader who holds a book.

Errors. None.

Side effects. None.

Calls. `libraryReaderByCode`, `format`, `pluralWord`, `pane`, `isBooks` and `shownCount`.

Called by. `guiRecordsDrawDialogs`.

### sortBooks

```cpp
static void sortBooks(ImGuiID key, bool descending)
```

Sets the sort key and the direction of the book view and rebuilds it with `libraryRefreshView`. The view filters first and then sorts, so the filter stays.

Parameters.

- `key`: the sort key as the column id of the table: 1 title, 2 year, 3 price (`BookSortKey`). It is the `ImGuiID` that the column was given.
- `descending`: true for the order from large to small or Z to A.

Returns. Nothing.

Errors. None.

Side effects. Sets `g_app.books.sortKey` and `descending` and rewrites the view. The library and the unsaved flag are not changed.

Calls. `libraryRefreshView` (books).

Called by. `applySort` and `guiRecordsSortBooks`.

### sortReaders

```cpp
static void sortReaders(ImGuiID key, bool descending)
```

Sets the sort key and the direction of the reader view and rebuilds it with `libraryRefreshView`.

Parameters.

- `key`: the sort key as the column id: 1 surname, 2 name, 3 date borrowed (`ReaderSortKey`).
- `descending`: true for the order from large to small or Z to A.

Returns. Nothing.

Errors. None.

Side effects. Sets `g_app.readers.sortKey` and `descending` and rewrites the view. The library and the unsaved flag are not changed.

Calls. `libraryRefreshView` (readers).

Called by. `applySort` and `guiRecordsSortReaders`.

### applySort

```cpp
static void applySort(PaneId id)
```

Reads a click on a column header of the table and sorts. ImGui marks the sort specs as dirty after a click. The first spec names the column and the direction, and the function calls `sortBooks` or `sortReaders`. A column that has no sort key (user id 0, such as ISBN or Genre) changes nothing. The dirty mark is cleared at the end.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. None.

Side effects. May change the sort settings and rebuild the view. It must be called while the table is open, after `TableHeadersRow`.

Calls. `isBooks`, `sortBooks` and `sortReaders`.

Called by. `drawTable`.

### drawCells

```cpp
static void drawCells(PaneId id, const char *const *cells, int count, bool selected)
```

Draws the cells of one table row. The first cell, the key, is a selectable item that spans the whole row, and a click selects the record by storing its key in the page. The other cells are plain text in the next columns.

Parameters.

- `id`: the pane.
- `cells`: the texts of the cells, `count` items. The first one is the key (the ISBN or the code). Borrowed, not null.
- `count`: the number of columns, 5 for books and 6 for readers.
- `selected`: true to draw the row highlighted.

Returns. Nothing.

Errors. None.

Side effects. A click sets `page(id).selected` to the key.

Calls. `page`.

Called by. `drawRow`.

### drawRow

```cpp
static void drawRow(PaneId id, size_t row, bool selected)
```

Builds and draws one shown row. A book row has the ISBN, the title, the year, the price as "12.34 EUR" and the genre name. A reader row has the code, the surname, the name, the title of the borrowed book (the ISBN when that book is not found, "none" when there is no loan), the date borrowed and the return date ("none" when empty).

Parameters.

- `id`: the pane.
- `row`: the position among the shown rows, from 0 to `shownCount(id) - 1`. It indexes the view, which gives the record.
- `selected`: true to draw the row highlighted.

Returns. Nothing.

Errors. None.

Side effects. None except drawing and the click handled in `drawCells`.

Calls. `libraryBookByIsbn`, `formatPrice`, `formatDate`, `isBooks` and `drawCells`.

Called by. `drawTable`.

### syncSortColumn

```cpp
static void syncSortColumn(PaneId id)
```

Moves the sort arrow of the table header to the column that a menu sort chose. A sort from the Sort menu changes the view directly, so the header must be told. The flag `syncSort` of the page asks for it, and the function clears the flag and sets the direction of the column that has the sort key of the view.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. None.

Side effects. Clears `page(id).syncSort` and sets the sort direction of one table column. Without the flag it does nothing. Must be called after the columns are set up.

Calls. `page`, `pane` and `isBooks`.

Called by. `drawTable`.

### drawTable

```cpp
static void drawTable(PaneId id)
```

Draws the table of a pane. With no shown row it writes "No books yet." (an empty library) or "No books match the filter." and stops. Otherwise it draws a sortable, scrollable table with the header frozen, handles sorting through `applySort` and draws only the visible rows with a list clipper, so even 1000 rows stay quick. The table keeps at least 560 px of inner width and scrolls sideways below that.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. None.

Side effects. Calls `syncSortColumn`, `applySort` and `drawRow`, so it may change the sort and the selection.

Calls. `page`, `pane`, `shownCount`, `totalCount`, `rowKey`, `applySort`, `drawRow` and `syncSortColumn`.

Called by. `guiRecordsDrawPane`.

### drawSearchRow

```cpp
static void drawSearchRow(PaneId id)
```

Draws the filter row: a list of the three criteria and the input fields. A text criterion (Title, Surname, Name) has one field with the hint "type to filter". A range criterion (Year and Price for books, Borrowed for readers) has the two fields "from" and "to". Every change calls `runSearch`, so the table follows the typing.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. None here. A bad value is reported by `runSearch` in the status line.

Side effects. Changes the typed texts and the criterion of the page and calls `runSearch` after a change.

Calls. `page`, `pane`, `isBooks` and `runSearch`.

Called by. `guiRecordsDrawPane`.

### drawToolbar

```cpp
static void drawToolbar(PaneId id)
```

Draws the buttons of a pane: Add, Edit, Delete and "Shown (N)", where N is the number of shown rows. Edit and Delete are disabled without a selection. Shown is disabled when no row is shown.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. None.

Side effects. A click calls `beginForm` (Add and Edit) or `beginDelete` (Delete and Shown), which open a dialog or set a refusal.

Calls. `format`, `page`, `shownCount`, `beginForm` and `beginDelete`.

Called by. `guiRecordsDrawPane`.

### guiRecordsDrawPane

```cpp
void guiRecordsDrawPane(PaneId id)
```

Draws one whole pane in this order: the title, the buttons, the filter row and the table. `drawFrame` calls it once for Books and once for Readers inside their child windows.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. None.

Side effects. Whatever the drawn controls do: selection, filter, sort and opening dialogs.

Calls. `pane`, `drawTable`, `drawSearchRow` and `drawToolbar`.

Called by. `drawFrame`.

### guiRecordsShowAll

```cpp
void guiRecordsShowAll(PaneId id)
```

This function and the next six are the commands of the Books and Readers menus. Each one does what the matching button in the pane does and adds nothing of its own.

Show all clears the typed search fields of the pane and applies the empty filter, so every record is shown again. The criterion that was chosen in the list stays.

Parameters.

- `id`: the pane.

Returns. Nothing.

Errors. None.

Side effects. Clears `query`, `boundA` and `boundB` of the page and runs `runSearch`, which sets "Showing N of N books."

Calls. `page` and `runSearch`.

Called by. `drawPaneMenu`.

### guiRecordsOpenForm

```cpp
void guiRecordsOpenForm(PaneId id, bool editing)
```

Opens the Add form (`editing` false) or the Edit form of the selected record (`editing` true). It is the menu form of the Add and Edit buttons.

Parameters.

- `id`: the pane.
- `editing`: true for Edit, false for Add.

Returns. Nothing.

Errors. None. Edit with no selection opens nothing (see `beginForm`).

Side effects. Opens a dialog through `beginForm`.

Calls. `beginForm`.

Called by. `drawPaneMenu`.

### guiRecordsOpenDelete

```cpp
void guiRecordsOpenDelete(PaneId id, bool shown)
```

Starts the delete of the selected record (`shown` false) or of all shown records (`shown` true). It is the menu form of the Delete and Shown buttons.

Parameters.

- `id`: the pane.
- `shown`: true for all shown records.

Returns. Nothing.

Errors. None here. A refusal for a borrowed book goes to the status line (see `beginDelete`).

Side effects. Opens a dialog or sets a refusal through `beginDelete`.

Calls. `beginDelete`.

Called by. `drawPaneMenu`.

### guiRecordsOpenDeleteBy

```cpp
void guiRecordsOpenDeleteBy(PaneId id, int key)
```

Opens the "Delete by" dialog for one criterion. It is the only way to reach that dialog, from the Delete by submenu.

Parameters.

- `id`: the pane.
- `key`: the criterion from 0 to 3, in the order of the captions in `deleteKeys`.

Returns. Nothing.

Errors. None.

Side effects. Opens a dialog through `beginDeleteBy`.

Calls. `beginDeleteBy`.

Called by. `drawPaneMenu`.

### guiRecordsSortBooks

```cpp
void guiRecordsSortBooks(BookSortKey key, bool descending)
```

Sorts the books from the Sort menu. After the sort it sets the flag that makes the next `drawTable` move the arrow of the table header to the new column.

Parameters.

- `key`: `SortByTitle`, `SortByYear` or `SortByPrice`.
- `descending`: true for the order from large to small or Z to A.

Returns. Nothing.

Errors. None.

Side effects. Calls `sortBooks` and sets `page(PaneId::Books).syncSort`.

Calls. `page` and `sortBooks`.

Called by. `drawSortMenu`.

### guiRecordsSortReaders

```cpp
void guiRecordsSortReaders(ReaderSortKey key, bool descending)
```

Sorts the readers from the Sort menu and sets the flag for the table arrow, like `guiRecordsSortBooks`.

Parameters.

- `key`: `ReaderSortBySurname`, `ReaderSortByName` or `ReaderSortByDateBorrowed`.
- `descending`: true for the order from large to small or Z to A.

Returns. Nothing.

Errors. None.

Side effects. Calls `sortReaders` and sets `page(PaneId::Readers).syncSort`.

Calls. `page` and `sortReaders`.

Called by. `drawSortMenu`.

### guiRecordsHasSelection

```cpp
bool guiRecordsHasSelection(PaneId id)
```

Tells whether the pane has a selected record. The menu uses it to disable Edit selected and Delete selected.

Parameters.

- `id`: the pane.

Returns. true when the selected key is not empty.

Errors. None.

Side effects. None.

Calls. `page`.

Called by. `drawPaneMenu`.

### drawDeleteByForm

```cpp
static void drawDeleteByForm(RecordDialog &dialog)
```

Draws the inside of the "Delete by" dialog: the input fields and the live line under them. A range criterion has the fields From and To. Any other criterion has one field, labelled with the caption and a capital letter, for example "Title" or "Surname". When a field changes, `updateDeleteMatches` recounts. The line says "Enter the <caption> to delete by." while nothing is typed, "1 book matches." for one record and "N books match." for any other number, including 0.

Parameters.

- `dialog`: the open delete dialog. Its fields and `matched` are used and the typed fields are changed in place.

Returns. Nothing.

Errors. None here. A bad bound is stored in `dialog.error`, which the dialog shows in red.

Side effects. Changes the typed text of the dialog and calls `updateDeleteMatches` after a change.

Calls. `pluralWord`, `pane`, `textField`, `deleteKeys`, `criterionIsRange`, `capital`, `criterionEmpty` and `updateDeleteMatches`.

Called by. `guiRecordsDrawDialogs`.

### guiRecordsDrawDialogs

```cpp
void guiRecordsDrawDialogs(void)
```

Draws the one open record dialog in the middle of the window and handles its buttons. The title is "Add book", "Edit reader", "Delete books by title", "Delete shown", "Delete book" and so on, followed by the fixed id `###RecordDialog`, so the popup keeps its identity when the title changes. The body is the form, the delete by form or the question. A dialog error is shown in red. The buttons are Cancel and then Add (named like the title), Apply or Delete. For a delete by criterion the second button is disabled while nothing matches.

Parameters. None. It works on `g_dialog`.

Returns. Nothing.

Errors. An Add or Edit that the core refuses keeps the dialog open and shows the message in red. A delete that fails closes the dialog and shows the message in the red status line.

Side effects. Cancel calls `guiRecordsCloseDialogs`. A form button calls `submitRecord`. A delete button calls `deleteByCriterion` (Delete by) or `deleteRecords`, closes the dialog and calls `guiComplete`. The report is "Deleted N books." for Delete by, "Deleted N shown books." for Shown (N is the number of shown rows read before the delete) and "Change applied. Press Save to write the files." for a single Delete.

Calls. `format`, `pluralWord`, `guiSetStatus`, `guiComplete`, `pane`, `isBooks`, `shownCount`, `guiRecordsCloseDialogs`, `submitRecord`, `drawBookForm`, `drawReaderForm`, `deleteKeys`, `deleteByCriterion`, `deleteRecords`, `deleteQuestion` and `drawDeleteByForm`.

Called by. `drawFrame`.

Example. Delete by title "ring" with 2 matches and no loan: the button Delete removes both books, the dialog closes and the status line says "Deleted 2 books."

## Existing library functions

The program calls the functions below from the C and C++ standard libraries, Dear ImGui, GLFW and
OpenGL. They are not project functions. None of them searches, sorts or deletes records: those
algorithms are the handwritten functions above. Each row gives the function, what the program uses
it for and the project functions that call it.

### C and C++ standard library

| Header | Function | Purpose | Used in |
| --- | --- | --- | --- |
| `<cstring>` | `size_t strlen(const char *text)` | Length of a text | `textUtils.cpp`: `parseDigits`, `parseDate`. `guiRecords.cpp`: `copyText`, `copyFormText` |
| `<cstring>` | `int strcmp(const char *a, const char *b)` | Exact comparison of an ISBN or a reader code | `library.cpp`: `libraryBookByIsbn`, `bookHolder`, `libraryReaderByCode`. `fileStorage.cpp`: `checkLoaded` |
| `<cstring>` | `int memcmp(const void *a, const void *b, size_t n)` | Compares the journal magic | `fileStorage.cpp`: `readValidJournal` |
| `<cstring>` | `void *memcpy(void *dest, const void *src, size_t n)` | Copies a checked form text into a record field, or the journal magic into the header | `guiRecords.cpp`: `copyText`. `fileStorage.cpp`: `writeJournal` |
| `<cstring>` | `void *memset(void *dest, int value, size_t n)` | Fills the statistics, the rest of a text field or the journal scratch library with zeros | `library.cpp`: `libraryStatistics`. `guiRecords.cpp`: `copyText`. `fileStorage.cpp`: `recoverJournal` |
| `<cctype>` | `int isdigit(int c)` | Tells whether a character is a digit | `textUtils.cpp`: `isDigit` |
| `<cctype>` | `int tolower(int c)` | Turns a capital letter into a small one | `textUtils.cpp`: `foldAscii` |
| `<cctype>` | `int toupper(int c)` | Capitalises the first letter of a field label | `guiRecords.cpp`: `capital` |
| `<cstdio>` | `int vsnprintf(char *buf, size_t n, const char *fmt, va_list args)` | Builds formatted texts and messages | `textUtils.cpp`: `format`, `failf` |
| `<cstdio>` | `int fprintf(FILE *stream, const char *fmt, ...)` | Prints a GLFW error | `guiMain.cpp`: `onError` |
| `<cstdio>` | `int fputs(const char *text, FILE *stream)` | Prints the start failure | `guiMain.cpp`: `main` |
| `<cstdio>` | `FILE *fopen(const char *name, const char *mode)`, `FILE *_wfopen(...)` | Opens a `.tmp` file or the journal for binary writing | `fileStorage.cpp`: `openBinaryWrite` |
| `<cstdio>` | `size_t fwrite(const void *ptr, size_t size, size_t n, FILE *stream)` | Writes a header or a block of records | `fileStorage.cpp`: `writeAll` |
| `<cstdio>` | `int fflush(FILE *stream)`, `int fclose(FILE *stream)` | Flushes and closes a written file | `fileStorage.cpp`: `syncFile`, `writeTable`, `writeJournal` |
| `<cstdio>` | `int fileno(FILE *)`, `int _fileno(FILE *)` | Handle of a stream, for `_commit` or `fsync` | `fileStorage.cpp`: `syncFile` |
| `<cstdarg>` | `va_start`, `va_end` | Read the extra arguments of a formatted text | `textUtils.cpp`: `format`, `failf` |
| `<charconv>` | `std::from_chars(const char *first, const char *last, int32_t &value)` | Reads digits into a number with an overflow check | `textUtils.cpp`: `parseDigits` |
| `<string>` | `std::string`, `std::to_string(int)` | Form drafts, filter texts and messages. Year text in the Edit form and table | `textUtils.cpp`, `guiMain.cpp`, `guiRecords.cpp` |
| `<algorithm>` | `std::max(a, b)` | Smallest inner width of a table | `guiRecords.cpp`: `drawTable` |
| `<filesystem>` | `std::filesystem::path`, `operator/` | Builds the file paths in the data folder | `fileStorage.cpp`: `libraryLoad`, `librarySave`, `libraryDropSave` |
| `<filesystem>` | `bool exists(const path &p, std::error_code &ec)` | Checks which data files exist and whether there is a journal | `fileStorage.cpp`: `libraryLoad`, `recoverJournal` |
| `<filesystem>` | `uintmax_t file_size(const path &p, std::error_code &ec)` | Length of a data file or the journal | `fileStorage.cpp`: `readTable`, `readValidJournal` |
| `<filesystem>` | `void rename(const path &from, const path &to, std::error_code &ec)` | Replaces a data file with its finished `.tmp` file | `fileStorage.cpp`: `writeTable` |
| `<filesystem>` | `bool remove(const path &p, std::error_code &ec)` | Deletes the journal and leftover `.tmp` files | `fileStorage.cpp`: `removeQuietly`, `recoverJournal`, `librarySave` |
| `<filesystem>` | `bool create_directory(const path &p, std::error_code &ec)` | Creates the default folder `data` | `guiMain.cpp`: `prepareLibrary` |
| `<filesystem>` | `bool is_directory(const path &p, std::error_code &ec)` | Checks the data folder | `guiMain.cpp`: `prepareLibrary` |
| `<filesystem>` | `bool is_regular_file(const path &p, std::error_code &ec)` | Checks that a font file exists | `guiMain.cpp`: `initImGui` |
| `<fstream>` | `std::ifstream`, `read` | Reads a data file or the journal | `fileStorage.cpp`: `readTable`, `readRecords`, `readValidJournal` |
| `<io.h>` (Windows), `<unistd.h>` (Linux) | `int _commit(int fd)`, `int fsync(int fd)` | Forces written data, and on Linux also the data folder, to the disk | `fileStorage.cpp`: `syncFile`, `syncDirectory` |
| `<fcntl.h>`, `<unistd.h>` (Linux) | `int open(const char *path, int flags)`, `int close(int fd)` | Opens and closes the data folder so it can be flushed | `fileStorage.cpp`: `syncDirectory` |

### Dear ImGui 1.93 (third_party/imgui)

| Function | Purpose | Used in |
| --- | --- | --- |
| `IMGUI_CHECKVERSION`, `CreateContext`, `DestroyContext`, `GetCurrentContext`, `GetIO`, `StyleColorsDark`, `GetStyle`, `ImFontAtlas::AddFontFromFileTTF`, `ImGuiStyle::ScaleAllSizes` | Start, style and end ImGui, load the font | `guiMain.cpp`: `initImGui`, `main` |
| `NewFrame`, `Render`, `GetDrawData` | Start and finish a frame | `guiMain.cpp`: `renderFrame` |
| `ImGui_ImplGlfw_InitForOpenGL`, `ImGui_ImplGlfw_NewFrame`, `ImGui_ImplGlfw_Shutdown`, `ImGui_ImplOpenGL3_Init`, `ImGui_ImplOpenGL3_NewFrame`, `ImGui_ImplOpenGL3_RenderDrawData`, `ImGui_ImplOpenGL3_Shutdown` | Connect ImGui to GLFW input and OpenGL drawing | `guiMain.cpp`: `initImGui`, `renderFrame`, `main` |
| `BeginMainMenuBar`, `EndMainMenuBar`, `BeginMenu`, `EndMenu`, `MenuItem`, `Separator` | Menu bar, the File menu and the two table menus | `guiMain.cpp`: `drawMenuBar`, `drawPaneMenu`, `drawSortMenu` |
| `Begin`, `End`, `SetNextWindowPos`, `SetNextWindowSize`, `BeginChild`, `EndChild`, `GetContentRegionAvail`, `GetFrameHeight`, `GetTextLineHeightWithSpacing` | Main window and the two panes | `guiMain.cpp`: `drawFrame`. `guiRecords.cpp`: `drawSearchRow`, `drawTable` |
| `OpenPopup`, `IsPopupOpen`, `BeginPopupModal`, `CloseCurrentPopup`, `EndPopup`, `GetMainViewport` | Modal dialogs in the middle of the window | `guiMain.cpp`: `drawUnsaved`. `guiRecords.cpp`: `guiRecordsDrawDialogs` |
| `Text`, `TextUnformatted`, `TextColored`, `TextWrapped`, `PushStyleColor`, `PopStyleColor`, `GetStyleColorVec4` | Text, status and error lines | `guiMain.cpp`, `guiRecords.cpp` |
| `Button`, `SameLine`, `BeginDisabled`, `EndDisabled`, `AlignTextToFramePadding`, `SetNextItemWidth`, `PushID`, `PopID` | Buttons and layout | `guiMain.cpp`, `guiRecords.cpp` |
| `InputTextWithHint` (with `std::string`, from `imgui_stdlib`), `Combo` | Text fields and lists | `guiRecords.cpp`: `textField`, `drawSearchRow`, `drawBookForm` |
| `BeginTable`, `EndTable`, `TableSetupColumn`, `TableSetupScrollFreeze`, `TableHeadersRow`, `TableNextRow`, `TableNextColumn`, `TableGetSortSpecs`, `TableSetColumnSortDirection` (from `imgui_internal.h`), `Selectable`, `ImGuiListClipper` | Tables, header sorting, the arrow after a menu sort, row selection and drawing only the visible rows | `guiRecords.cpp`: `drawTable`, `applySort`, `drawCells`, `syncSortColumn` |

### GLFW 3.4 (third_party/glfw) and OpenGL

| Function | Purpose | Used in |
| --- | --- | --- |
| `glfwSetErrorCallback`, `glfwInit`, `glfwTerminate` | Start and end GLFW | `guiMain.cpp`: `main` |
| `glfwWindowHint`, `glfwCreateWindow`, `glfwMakeContextCurrent`, `glfwSwapInterval`, `glfwSetWindowCloseCallback` | Create the window and its OpenGL context | `guiMain.cpp`: `openWindow` |
| `glfwGetWindowContentScale`, `glfwSetWindowSizeLimits` | Monitor scale and the smallest window size | `guiMain.cpp`: `initImGui` |
| `glfwWindowShouldClose`, `glfwSetWindowShouldClose`, `glfwWaitEventsTimeout`, `glfwGetWindowAttrib` | Main loop and closing | `guiMain.cpp`: `runLoop`, `onClose`, `drawFrame` |
| `glfwGetFramebufferSize`, `glfwSwapBuffers`, `glViewport`, `glClearColor`, `glClear` | Draw area, clearing and showing a frame | `guiMain.cpp`: `renderFrame` |
