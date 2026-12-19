# Project defence brief: Library, Ind_proj_93642

**Updated:** 19 December 2026.
**Code described:** the current sources in `C:\Users\Admin\Ind_proj_93642\src` (10 source files,
2,862 lines, 152 function definitions in the five `.cpp` files).
**Purpose:** a short brief for the oral defence, with a live run-through order and a map of
where each function is. The full detail, with one entry per function, is in
[MANPAGE.md](MANPAGE.md) and in the Russian [MANPAGE_RU.md](MANPAGE_RU.md).

## Contents

1. [What the project does](#1-what-the-project-does)
2. [Architecture](#2-architecture)
3. [Key design decisions](#3-key-design-decisions)
4. [Build, run and test](#4-build-run-and-test)
5. [Main numbers](#5-main-numbers)
6. [Live run-through](#6-live-run-through)
7. [Where each function is](#7-where-each-function-is)
8. [Likely questions and short answers](#8-likely-questions-and-short-answers)
9. [Additional questions](#9-additional-questions)
10. [Top 6 to rehearse word for word](#10-top-6-to-rehearse-word-for-word)

## 1. What the project does

> This is a small library program in C++17 with a Dear ImGui window. Books and readers are kept in
> two native arrays of structures, `Book books[1000]` and `Reader readers[1000]`, and saved in two
> binary files, `books.bin` and `readers.bin`. A reader can borrow one book, stored as a nested
> `Loan` with two nested `Date` structures, and a book can be held by only one reader. The window
> lets the user add, edit, filter and sort books and readers by three criteria each, delete one
> record, the shown rows, or the records of one of four named criteria from the menu bar, and see
> four statistics. Search, sorting, deleting and the statistics are my own loops.

The window shows Books on the left, Readers on the right and the statistics below. Each pane has a
filter row and a sortable table. The menu bar has File, Books and Readers. Filtering is live, and
all changes stay in memory until File, Save writes both files.

A book has an ISBN of 13 digits, a title, a publication year, a price in whole cents and one of 20
genres. A reader has a code, a surname, a name and at most one loan: the ISBN of the borrowed book,
the date borrowed and the agreed return date.

## 2. Architecture

```text
   guiMain.cpp      start, window, frame loop, menu bar, statistics, Save
        |
   guiRecords.cpp   panes, filter row, tables, forms, delete dialogs
        |
   guiApp.h         AppState and the record commands
      /        \
   library      fileStorage     rules, search, sort, delete  |  load, save, journal
      \        /
   textUtils        numbers, prices, dates, text compare and search, messages
```

- `src/core` (7 files) holds the data types, the rules and the file handling. It includes no GUI
  header, so the same core could sit behind a console menu.
- `src/gui` (3 files) draws the window with Dear ImGui 1.93, GLFW 3.4 and OpenGL 3, all vendored in
  `third_party`. The GUI changes records only through the core functions.
- Reading and writing the files is its own module, declared in `fileStorage.h`.

| File | Lines | Contents |
| --- | --- | --- |
| `src/core/dataTypes.h` | 179 | Limits, `Genre`, `Book`, `Date`, `Loan`, `Reader`, ranges, filters, sort keys, statistics type |
| `src/core/library.h` | 90 | `Library` with the native arrays, the two views, the delete criteria, the public core functions |
| `src/core/library.cpp` | 523 | Checks, lookups, add, edit, delete, filtering, merge sort, statistics |
| `src/core/textUtils.h` / `textUtils.cpp` | 25 / 178 | Parsing and formatting of numbers, prices and dates, case-folded compare and search, `failf` |
| `src/core/fileStorage.h` / `fileStorage.cpp` | 17 / 455 | `RecoveryNote`, journal, reading and writing tables, load checks, load and save |
| `src/gui/guiApp.h` | 60 | `AppState`, `PaneId`, GUI constants, the delete captions, the record commands |
| `src/gui/guiMain.cpp` | 408 | `main`, window setup, frame, menu bar, statistics, unsaved question |
| `src/gui/guiRecords.cpp` | 927 | Pane state, filters, forms, tables, sorting, the delete dialogs |

## 3. Key design decisions

- **Native arrays.** The records sit packed at the start of `books[1000]` and `readers[1000]`, and
  the counts mark the used part. `std::string` is used only for form drafts, filter texts and
  messages.
- **The loan is stored once.** `reader.loan.bookIsbn` names the borrowed book. A book has no
  borrowed flag, and who holds it is found by searching the readers.
- **Views instead of moving records.** `BookView` and `ReaderView` hold an array of record indexes,
  the applied filter and the sort settings. Filtering and sorting never move stored records.
- **Own algorithms.** A linear lookup by key, a case-folded substring search, range tests, a stable
  top-down merge sort over the view indexes with a scratch buffer, a shift loop for one delete and
  one compaction loop shared by delete shown and delete by criterion. No library sort, search or
  delete function is used.
- **Stable sort.** The merge takes the left run first on a tie, so equal keys keep their stored
  order, also in descending order.
- **Delete by criterion is independent of the filter.** The menu names one criterion (ISBN, title,
  year range or price range for books, code, surname, name or borrowed range for readers). The
  dialog counts the matches while the user types. An empty criterion is refused, and a borrowed
  book refuses the whole delete.
- **Price in whole cents.** Integer cents are exact, so totals have no rounding errors.
- **Fixed current year.** `CURRENT_YEAR` is 2026, so the latest publication year is 2027 on every
  computer.
- **Journaled save.** Save writes `library.journal` (28-byte header with a CRC-32, then all books
  and readers), then replaces `books.bin` and `readers.bin` through `.tmp` files, then deletes the
  journal. If a replace fails, the journal stays and the next load writes both files from it, so
  the two files never mix two saves. A damaged journal is deleted and the old data stays.
- **Load checks.** Load checks the header, the record size, the count, the exact length, terminated
  texts, the genre, the price range, the dates and the loan links, into a local copy that replaces
  the live data only when every check passed.
- **Little-endian files.** A record is the memory image of the structure. Big-endian machines are
  not supported.

## 4. Build, run and test

Run the commands in the project root.

**Visual Studio.** Open `individualProject.sln`, choose Debug or Release x64 and press F5. The
project `vs/individualProjectGui.vcxproj` starts the program with `data_demo` from the project root.
The drop-down of command line arguments next to the green start arrow also offers `data_large` and
`data`, from the argument history `data|data_large|data_demo|` in the project file and in
`vs/individualProjectGui.vcxproj.user`. From a terminal:

```text
msbuild individualProject.sln /p:Configuration=Release /p:Platform=x64
vs\bin\x64\Release\individualProjectGui.exe data_demo
```

**CMake.** The presets are `vs` (with the build presets `vs-debug` and `vs-release`), `mingw` and
`linux`:

```text
cmake --preset vs
cmake --build --preset vs-release
.\build\vs\Release\individualProjectGui.exe data_demo
```

**Makefile.** `make` (or `mingw32-make` on Windows), `make run` (runs on `data`) and
`make format-check`. On Linux `make GLFW=vendor` builds the bundled GLFW.

**Arguments.** With no argument the program uses `data` and creates it when it is missing. With an
argument the folder must already exist. The exit code is 0 after a normal close and 1 when the
window or the data cannot be opened.

**Style check.** `format-check` in CMake and in the Makefile runs `clang-format --dry-run -Werror`
over `src` with the `.clang-format` in the project root.

**Testing.** The project ships no test files and has no test targets. The program was tested by
hand in the window: 31 manual cases, all passed, cases 14 to 31 on Linux under Xvfb. Some rules of
delete by criterion were checked at core level with a small throwaway console program. The earlier
checks were built and run on 05.12.2026 and 06.12.2026 with Visual Studio 2026 (MSVC 14.52), MinGW
(GCC 16.2) and Linux (GCC 15.2), all without compiler warnings. On 06.12.2026 Valgrind Memcheck found
0 errors on the GUI, with one 112-byte leak of the Mesa graphics driver suppressed. The details are
in chapter 6 of the report and in the man pages.

## 5. Main numbers

| Item | Value |
| --- | --- |
| Source | 10 files, 2,862 lines, 152 function definitions in the five `.cpp` files |
| Parameters | Most functions have at most 4. Four have 5, three have 6 and `parseBounds` has 7 |
| Main storage | `Book books[1000]`, `Reader readers[1000]`, `Library` about 276 KB |
| Nested types | `Reader` > `Loan` > `Date`, `Genre` enum with 20 values |
| Sizes | Book 148, Reader 128, Loan 40, Date 12, file header 16, journal header 28 bytes |
| Text limits | ISBN 13, title 119, code 7, surname and name 39 bytes |
| Year and price | Year 1900 to 2027, price 0.00 to 9999.99 EUR stored in cents |
| Dates | `DD.MM.YYYY`, 1900 to 9999, empty date 0.0.0 |
| `data_demo` | 5 books and 3 readers, 2 with a loan. Files 756 and 400 bytes |
| `data_demo` statistics | Total value 149.97 EUR, average 29.99 EUR, 2 loans, loan value 83.33 EUR |
| `data_large` | 990 books and 120 readers, 72 with a loan. Files 146,536 and 15,376 bytes |
| `data_large` statistics | Total value 27,143.01 EUR, average 27.41 EUR, 72 loans, loan value 1,909.64 EUR |
| Sort | Stable merge sort, about 0.09 ms by price, 0.07 ms by year and 0.25 ms by title for the 990 books of `data_large` (Linux Release, 15.12.2026, report 4.2) |
| History | No git in the project folder. The report counts 378 commits on 26 days up to 18.11.2026 from an archive |

## 6. Live run-through

The lecturer will probably ask me to run the program and show it working. This is the order to
follow. Every step names the function behind it, so the next question "where is that in the code"
has its answer ready.

### 6.1 Before the defence

1. Build once in the project root, in a Developer PowerShell:

   ```text
   cmake --preset vs
   cmake --build --preset vs-release
   ```

   Or open `individualProject.sln` and build Release x64.
2. Make a copy of the demo data, so the real `data_demo` stays as it is:

   ```text
   Copy-Item data_demo data_defence -Recurse
   ```

3. Start the program on the copy:

   ```text
   .\build\vs\Release\individualProjectGui.exe data_defence
   ```

   In Visual Studio type `data_defence` in the command line arguments box and press F5.
4. Keep Visual Studio open with `src` loaded. Ctrl+G jumps to a line number and Ctrl+, finds a
   function by name.

### 6.2 Run-through order

| Step | What I do | What she sees | Code behind it |
| --- | --- | --- | --- |
| 1 | Start the program on `data_defence` | 5 books, 3 readers, statistics 149.97, 29.99, 2 loans, 83.33 | `main` (guiMain.cpp:388), `libraryLoad` (fileStorage.cpp:370) |
| 2 | Show the layout | Books left, Readers right, statistics below, menu File, Books, Readers | `drawFrame` (guiMain.cpp:230), `drawStats` (guiMain.cpp:212) |
| 3 | Books filter Title, type `THE` | Only "Wolves of the Calla", "Showing 1 of 5 books." | `runSearch` (guiRecords.cpp:251), `containsFolded` (textUtils.cpp:104) |
| 4 | Switch the filter to Price, from `20` to `40` | 38.72 and 33.05, "Showing 2 of 5 books." | `bookMatches` (library.cpp:67) |
| 5 | Books, Show all, then click the Price header twice | 44.61, 38.72, 33.05, 19.32, 14.27 | `applySort` (guiRecords.cpp:610), `sortIndexes` (library.cpp:281) |
| 6 | Books, Sort, Year | Books ordered by year, equal years keep their stored order | `drawSortMenu` (guiMain.cpp:97), `mergeRuns` (library.cpp:260) |
| 7 | Add a book with ISBN `123` | "The ISBN must be 13 digits." | `submitBook` (guiRecords.cpp:337), `isValidIsbn13` (library.cpp:15) |
| 8 | Add ISBN `0000000000001`, any title, year 2020, price 10 | Accepted, 6 books, "Unsaved changes" in the menu bar | `libraryAddBook` (library.cpp:125) |
| 9 | Edit reader R03 and lend the new book | Accepted, Loans 3 | `libraryEditReader` (library.cpp:383), `validateReaderLoan` (library.cpp:353) |
| 10 | Select the new book and press Delete | "Cannot delete a book that is currently borrowed." | `libraryDeleteBook` (library.cpp:149), `bookHolder` (library.cpp:95) |
| 11 | Books, Delete by, By year range, 2020 to 2020 | "1 book matches.", the delete is refused for the same reason | `drawDeleteByForm` (guiRecords.cpp:820), `libraryDeleteBooksBy` (library.cpp:228) |
| 12 | Readers filter Borrowed with a from and to date | Only readers whose loan started in that range | `readerMatches` (library.cpp:408), `DateRange::contains` (dataTypes.h:123) |
| 13 | Edit R03 and clear Book ISBN, delete the new book, File, Save | Loans 2, 5 books, "Saved" | `librarySave` (fileStorage.cpp:411) |
| 14 | Close and start again on `data_defence` | The saved state is back | `libraryLoad` (fileStorage.cpp:370) |
| 15 | Make any change and close the window | "Save changes before closing?" with Save, Discard and Cancel | `askClose` (guiMain.cpp:88), `drawUnsaved` (guiMain.cpp:182) |

### 6.3 Refused inputs to show if asked

From the rules in report Table 8:

| Input | Expected |
| --- | --- |
| Add book, ISBN `123456789012` (12 digits) | "The ISBN must be 13 digits." |
| Add or Edit book, year `1800` | "The publication year must be from 1900 to 2027." |
| Add or Edit book, price `10000` | "The price must be from 0.00 to 9999.99." |
| Edit R03 with the book that R02 holds | "That book is already borrowed by another reader." |
| Delete Dark Tower (held by R02) | "Cannot delete a book that is currently borrowed." |
| Reader form, borrowed `10.11.2026`, return `01.11.2026` | "The return date must not be before the date borrowed." |
| Books, Year from `2020` to `2010` | "The from value must not be after the to value.", the previous filter stays |

### 6.4 If she asks for more

- **Large data.** Start with `data_large`: 990 books and 120 readers, total value 27,143.01 EUR,
  72 loans. Sorting and filtering show no visible delay (report Table 14, case 13).
- **Missing folder.** `.\build\vs\Release\individualProjectGui.exe no_such_folder` shows "Could not
  open the library." and "The data folder was not found." The exit code is 1 (`prepareLibrary` (guiMain.cpp:351)).
- **Tests.** There are no automated tests in the project. I show the 31 manual cases in chapter 6
  of the report.
- **Damaged file.** Only on a copy. A file cut by one byte is refused by the length check in
  `readTable` (fileStorage.cpp:138) and the file is not changed.

## 7. Where each function is

How to answer "where is this function and what does it do": name the file, jump to the line with
Ctrl+G, then say one sentence from the table. All 152 functions are described one by one in
[MANPAGE.md](MANPAGE.md). The line numbers below were checked against the sources on 19 December
2026.

### 8.1 Files at a glance

- `src/gui/guiMain.cpp`: start, window, menu bar, statistics, Save and close.
- `src/gui/guiRecords.cpp`: the two panes, filters, tables, forms and delete dialogs.
- `src/core/library.cpp`: rules, lookups, add, edit, delete, filtering, merge sort, statistics.
- `src/core/fileStorage.cpp`: load, save, journal and file checks.
- `src/core/textUtils.cpp`: numbers, prices, dates and text compare.
- `src/core/dataTypes.h`: the structures, the enum, the limits and the size checks.

### 8.2 Start, window and menu

| File and line | Function | What it does |
| --- | --- | --- |
| `gui/guiMain.cpp:388` | `main` | Reads the data folder argument (default `data`), opens the window, loads the data and runs the loop |
| `gui/guiMain.cpp:351` | `prepareLibrary` | Creates or checks the folder, calls `libraryLoad` and builds both views |
| `gui/guiMain.cpp:307` | `openWindow` | Opens the GLFW window of 1280 by 800 with OpenGL 3 |
| `gui/guiMain.cpp:322` | `initImGui` | Sets up Dear ImGui, the font and the style |
| `gui/guiMain.cpp:376` | `runLoop` | Waits for events and draws frames until the window closes |
| `gui/guiMain.cpp:230` | `drawFrame` | Draws one frame: menu bar, both panes, statistics and dialogs |
| `gui/guiMain.cpp:156` | `drawMenuBar` | Menu bar with File, Books, Readers, the saved flag and the status text |
| `gui/guiMain.cpp:120` | `drawPaneMenu` | Books and Readers menus: Show all, Add, Edit, Delete, Delete shown, Delete by, Sort |
| `gui/guiMain.cpp:97` | `drawSortMenu` | Sort submenu, a second click on the same key reverses the order |
| `gui/guiMain.cpp:212` | `drawStats` | Shows the four statistics under the panes |
| `gui/guiMain.cpp:58` | `saveFiles` | File, Save: calls `librarySave` and shows the result |
| `gui/guiMain.cpp:88` | `askClose` | Closes at once when saved, otherwise asks about unsaved changes |
| `gui/guiMain.cpp:182` | `drawUnsaved` | Dialog "Save changes before closing?" with Save, Discard and Cancel |

### 8.3 Data model

| File and line | Function | What it does |
| --- | --- | --- |
| `core/dataTypes.h:24` | `enum Genre` | 20 genres stored as `int32_t` |
| `core/dataTypes.h:48` | `struct Book` | ISBN, title, year, price in cents, genre, 148 bytes |
| `core/dataTypes.h:58` | `struct Date` | Day, month and year, 12 bytes |
| `core/dataTypes.h:79` | `struct Loan` | Borrowed book ISBN and two nested dates, 40 bytes |
| `core/dataTypes.h:87` | `struct Reader` | Code, surname, name and a nested `Loan`, 128 bytes |
| `core/dataTypes.h:123` | `DateRange::contains` | Tests a date against the from and to dates, used for the borrowed range |
| `core/dataTypes.h:163` | `struct LibraryStatistics` | Total, average, loan count and loan value |

### 8.4 Validation and text

| File and line | Function | What it does |
| --- | --- | --- |
| `core/library.cpp:15` | `isValidIsbn13` | ISBN must be exactly 13 digits |
| `core/library.cpp:49` | `validateBookFields` | Checks ISBN, title, year 1900 to 2027, price and genre |
| `core/library.cpp:319` | `validateReaderFields` | Checks code, surname, name and the loan dates |
| `core/library.cpp:353` | `validateReaderLoan` | The borrowed book must exist and must not be held by another reader |
| `core/textUtils.cpp:68` | `parsePrice` | Turns text like `19.32` into whole cents |
| `core/textUtils.cpp:63` | `formatPrice` | Turns cents back into `19.32` |
| `core/textUtils.cpp:153` | `parseDate` | Accepts only `DD.MM.YYYY` |
| `core/textUtils.cpp:146` | `isValidDate` | Year 1900 to 9999 and the day within the month |
| `core/textUtils.cpp:135` | `isLeapYear` | Leap year rule: by 4, not by 100, or by 400 |
| `core/textUtils.cpp:94` | `compareFolded` | Compares two texts ignoring English letter case |
| `core/textUtils.cpp:104` | `containsFolded` | Own substring search ignoring case, used by the title, surname and name filters |
| `core/textUtils.cpp:124` | `failf` | Writes an error message into the caller's buffer and returns false |

### 8.5 Records: add, edit, delete

| File and line | Function | What it does |
| --- | --- | --- |
| `core/library.cpp:125` | `libraryAddBook` | Checks the fields and a unique ISBN, appends the book |
| `core/library.cpp:138` | `libraryEditBook` | Replaces the book with the same ISBN after the checks |
| `core/library.cpp:149` | `libraryDeleteBook` | Refuses a borrowed book, otherwise shifts the later books left |
| `core/library.cpp:368` | `libraryAddReader` | Checks the fields, a unique code and the loan, appends the reader |
| `core/library.cpp:383` | `libraryEditReader` | Replaces the reader, also lends or returns a book |
| `core/library.cpp:396` | `libraryDeleteReader` | Deletes one reader by code |
| `core/library.cpp:177` | `libraryDeleteShown (books)` | Deletes all books that pass the current filter |
| `core/library.cpp:430` | `libraryDeleteShown (readers)` | Deletes all readers that pass the current filter |
| `core/library.cpp:228` | `libraryDeleteBooksBy` | Delete by ISBN, title, year range or price range |
| `core/library.cpp:476` | `libraryDeleteReadersBy` | Delete by code, surname, name or borrowed range |
| `core/library.cpp:211` | `libraryCountBooksBy` | Counts the matches while the user types in the Delete by dialog |
| `core/library.cpp:164` | `deleteBooksMatching` | One compaction loop that removes all matching books |
| `core/library.cpp:114` | `libraryShownBookDeleteRefusal` | Refuses Delete shown when a shown book is on loan |

### 8.6 Search, sort and statistics

| File and line | Function | What it does |
| --- | --- | --- |
| `core/library.cpp:67` | `bookMatches` | Tests one book against the title, year and price filter |
| `core/library.cpp:408` | `readerMatches` | Tests one reader against the surname, name and borrowed filter |
| `core/library.cpp:249` | `filterBooks` | Collects the indexes of matching books in stored order |
| `core/library.cpp:281` | `sortIndexes` | Own stable top-down merge sort of the view indexes |
| `core/library.cpp:260` | `mergeRuns` | Merges two sorted halves, the left row wins a tie |
| `core/library.cpp:73` | `compareBookIndexes` | Compares two books by title, year or price |
| `core/library.cpp:291` | `libraryRefreshView (books)` | Filters and then sorts the book view |
| `core/library.cpp:516` | `libraryRefreshView (readers)` | Filters and then sorts the reader view |
| `core/library.cpp:85` | `libraryBookByIsbn` | Linear lookup of a book by ISBN |
| `core/library.cpp:343` | `libraryReaderByCode` | Linear lookup of a reader by code |
| `core/library.cpp:95` | `bookHolder` | Finds the reader who holds a given book |
| `core/library.cpp:300` | `libraryStatistics` | Total value, average price, loan count and loan value |

### 8.7 Files, load and save

| File and line | Function | What it does |
| --- | --- | --- |
| `core/fileStorage.cpp:370` | `libraryLoad` | Finishes a pending journal, reads both files into a copy, checks it and only then replaces the data |
| `core/fileStorage.cpp:411` | `librarySave` | Journal, then `books.bin` and `readers.bin` through `.tmp` and rename, then deletes the journal |
| `core/fileStorage.cpp:448` | `libraryDropSave` | Removes the journal after Discard when nothing was replaced |
| `core/fileStorage.cpp:138` | `readTable` | Reads one file and checks the header, count and exact length |
| `core/fileStorage.cpp:162` | `writeTable` | Writes one file to `.tmp`, flushes it and renames it |
| `core/fileStorage.cpp:296` | `checkLoaded` | Checks every loaded record and the loan links |
| `core/fileStorage.cpp:192` | `writeJournal` | Writes `library.journal` with the header, CRC and all records |
| `core/fileStorage.cpp:217` | `readValidJournal` | Reads the journal and accepts it only with a correct CRC |
| `core/fileStorage.cpp:248` | `recoverJournal` | Finishes an interrupted save from a valid journal or deletes a damaged one |
| `core/fileStorage.cpp:67` | `journalCrc32` | CRC-32 over header bytes 0 to 23 and all records |
| `core/fileStorage.cpp:112` | `syncDirectory` | Flushes the folder on Linux, does nothing on Windows |

### 8.8 GUI panes, forms and dialogs

| File and line | Function | What it does |
| --- | --- | --- |
| `gui/guiRecords.cpp:771` | `guiRecordsDrawPane` | Draws one pane: title, toolbar, filter row and table |
| `gui/guiRecords.cpp:751` | `drawToolbar` | Buttons Add, Edit, Delete and Shown (N) |
| `gui/guiRecords.cpp:727` | `drawSearchRow` | Filter kind list with a text field or from and to fields, filters on every key press |
| `gui/guiRecords.cpp:251` | `runSearch` | Builds the filter from the fields and refreshes the view, shows "Showing N of M" |
| `gui/guiRecords.cpp:201` | `parseBounds` | Reads from and to values and refuses from after to |
| `gui/guiRecords.cpp:686` | `drawTable` | Draws the table with sortable column headers |
| `gui/guiRecords.cpp:610` | `applySort` | Passes a header click to the core sort |
| `gui/guiRecords.cpp:287` | `beginForm` | Opens the Add or Edit form, Edit fills it from the selected row |
| `gui/guiRecords.cpp:337` | `submitBook` | Reads the book form and calls `libraryAddBook` or `libraryEditBook` |
| `gui/guiRecords.cpp:359` | `submitReader` | Reads the reader form and calls `libraryAddReader` or `libraryEditReader` |
| `gui/guiRecords.cpp:438` | `beginDelete` | Opens the confirm dialog for Delete or Shown (N) |
| `gui/guiRecords.cpp:820` | `drawDeleteByForm` | Delete by dialog with the live match count |
| `gui/guiRecords.cpp:542` | `deleteByCriterion` | Calls `libraryDeleteBooksBy` or `libraryDeleteReadersBy` |
| `gui/guiRecords.cpp:848` | `guiRecordsDrawDialogs` | Draws the open form or delete dialog |

### 8.9 One action through the code

- **Start:** `main` (guiMain.cpp:388) > `prepareLibrary` (guiMain.cpp:351) > `libraryLoad` (fileStorage.cpp:370) > `recoverJournal` (fileStorage.cpp:248) > `readTable` (fileStorage.cpp:138) > `checkLoaded` (fileStorage.cpp:296).
- **Filter:** `drawSearchRow` (guiRecords.cpp:727) > `runSearch` (guiRecords.cpp:251) > `libraryRefreshView` (library.cpp:291) > `filterBooks` (library.cpp:249) > `bookMatches` (library.cpp:67).
- **Sort:** `applySort` (guiRecords.cpp:610) > `sortBooks` (guiRecords.cpp:596) > `libraryRefreshView` (library.cpp:291) > `sortIndexes` (library.cpp:281) > `mergeRuns` (library.cpp:260).
- **Add a book:** `drawToolbar` (guiRecords.cpp:751) > `beginForm` (guiRecords.cpp:287) > `guiRecordsDrawDialogs` (guiRecords.cpp:848) > `submitRecord` (guiRecords.cpp:380) > `submitBook` (guiRecords.cpp:337) > `libraryAddBook` (library.cpp:125) > `validateBookFields` (library.cpp:49).
- **Delete by:** `drawDeleteByForm` (guiRecords.cpp:820) > `updateDeleteMatches` (guiRecords.cpp:511) > `deleteByCriterion` (guiRecords.cpp:542) > `libraryDeleteBooksBy` (library.cpp:228) > `deleteBooksMatching` (library.cpp:164).
- **Save:** `drawMenuBar` (guiMain.cpp:156) > `saveFiles` (guiMain.cpp:58) > `librarySave` (fileStorage.cpp:411) > `writeJournal` (fileStorage.cpp:192) > `writeTable` (fileStorage.cpp:162).

## 8. Likely questions and short answers

Ordered by likelihood, from the list prepared for the defence. Details are in the man pages and in
the report.

### 8.1 Straight from the assignment

**Where are the nested structures and the enum?**
`Reader` contains `Loan`, and `Loan` contains two `Date` structures, `borrowed` and `returned`.
`enum Genre : int32_t` has 20 values. All are in `src/core/dataTypes.h`.

**Which are the three delete and three search criteria?**
Delete by offers ISBN, title part, year range and price range for books and code, surname, name and
borrowed date range for readers (`libraryDeleteBooksBy`, `libraryDeleteReadersBy` in `library.cpp`).
`Shown (N)` deletes the rows of the filter (`libraryDeleteShown`). The filter row searches books by
title part, year range and price range and readers by surname, name and borrowed date range.

**Where is the search on a complex structure?**
The borrowed date range works on `Loan.borrowed`, a `Date` inside `Loan` inside `Reader`.
`DateRange::contains` in `dataTypes.h` compares it with `compareDate`, field by field.

**Which are the three calculations of different complexity?**
The total value and the average price of the books (integer division, so parts of a cent are cut)
and the number and value of loans, which join readers to books by ISBN. The join across two record
types is the key one. All are in `libraryStatistics` in `library.cpp`.

**How does sorting work, and why not the library sort?**
`sortIndexes` in `library.cpp` is a stable top-down merge sort over the view indexes, with
`mergeRuns` joining the halves. The task forbids a library sort, and `std::sort` is not stable.

**Why is the sort stable?**
`mergeRuns` takes the right row only when `compare(right, left) < 0`, so on a tie the left row,
which stood earlier, is written first. The filter lists records in stored order, so equal keys keep
their stored order, also when the order is reversed.

**Show the sort on a few elements.**
Four books by year: 2006 (row 0), 2006 (row 1), 2016 (row 2), 2024 (row 3). The halves are [0, 1]
and [2, 3]. Rows 0 and 1 tie, so row 0 stays first. The halves are already sorted, and the final
merge keeps 0, 1, 2, 3. By price, 44.61, 38.72, 19.32, 14.27 gives 3, 2, 1, 0.

**Why are prices stored in cents?**
Whole cents are exact, while floating point would round. `static_assert` in `dataTypes.h` checks
that 1000 books at 999,999 cents (999,999,000 in total) fit in an `int32_t`.

### 8.2 Tricky questions

**Why not zero the CRC field and hash the whole journal?**
Zero bytes still change the CRC register, so a field zeroed for the calculation is not the same as
leaving it out. `journalCrc32` in `fileStorage.cpp` hashes in parts: the header up to
`offsetof(JournalHeader, crc32)`, then the books, then the readers.

**What does the CRC cover?**
The journal header is 28 bytes and its `crc32` field is at bytes 24 to 27. The CRC covers bytes 0 to
23 of the header and all book and reader records after it (`journalCrc32`).

**Are `books.bin` and `readers.bin` protected by a CRC?**
No. `readTable` checks the header (`recordSize`, count from 0 to 1000) and the exact length, and
`checkLoaded` checks the records. Both are in `fileStorage.cpp`.

**An empty criterion is refused, so how do you delete everything?**
Show all, then `Shown (N)`. If any shown book is on loan, the whole command is refused with
"Cannot delete the shown books because at least one is borrowed."
(`libraryShownBookDeleteRefusal` in `library.cpp`, report Table 8).

**Is the search case-insensitive for all letters?**
No, only for English letters. `foldAscii` in `textUtils.cpp` uses `tolower` on single bytes in the
default C locale. Text is stored as single bytes, and the report states this limit in section 2.1.

**How large is a `size_t` index?**
8 bytes on x64 and 4 bytes on x86. The indexes of the views live only in memory and are never
written to the files.

**What happens with nonzero padding bytes?**
Load does not check the `pad[2]` bytes. New records start from `Book book = {}` or `Reader reader = {}`
in `submitBook` and `submitReader` (`guiRecords.cpp`), which sets the padding to zero.

### 8.3 Files and recovery

**What is the order of a Save, if the program is killed in the middle?**
`librarySave` writes `library.journal` and flushes it, writes `books.bin.tmp` and renames it to
`books.bin`, does the same for `readers.bin`, then deletes the journal. If it stops before both
files are replaced, the journal stays.

**What happens at the next start after a killed Save?**
`recoverJournal` writes both files from a valid journal, so the save is finished. A damaged journal
is deleted. If the user closed with Discard after a failed save, the journal was kept only when a
file had already been replaced, otherwise `libraryDropSave` removed it.

**Why a journal?**
Two files cannot be replaced in one atomic step. The journal holds the whole new state, so the next
load can finish the save and the two files never mix two saves.

**Why does Linux flush the folder?**
A rename is safe only after the folder entry is on disk. `syncDirectory` in `fileStorage.cpp` calls
`fsync` on the folder on Linux and does nothing on Windows, which has no portable folder flush.

**In which order is a broken file checked?**
The header (`recordSize` and count limits), the exact length, the checks of each record (terminated
texts, genre, price, dates), and then the cross-checks: every loan names an existing book and
no book is lent twice. The cross-checks need both tables. See `readTable`, `checkLoaded` and
`libraryLoad`, and report Table 8.

**What if the examiner corrupts a file live?**
A file cut by one byte fails the length check, a genre 25 fails "The book genre is invalid." and a
double loan fails "That book is already borrowed by another reader." The start screen shows the
reason and the file is not changed (report Table 8).

### 8.4 Architecture

**Does the core know about the GUI?**
No. `src/core` includes no ImGui or GLFW header. The GUI changes the data only through the functions
in `library.h` and `fileStorage.h`.

**Why both a `.sln` and CMake?**
The hand-written `individualProject.sln` opens in Visual Studio directly with relative paths, while
a CMake-generated solution carries absolute paths. CMake and the Makefile build MinGW and Linux and
carry `format-check`. The downside is that a new `.cpp` must be added to the `.vcxproj`,
`CMakeLists.txt` and the `Makefile`.

**What does `static_assert` catch?**
A layout that differs from the expected sizes at compile time: `Book` 148, `Reader` 128, `Loan` 40,
`Date` 12, the headers 16 and 28 and the genre count (`dataTypes.h`, `fileStorage.cpp`). It does not
check the contents of a file.

**How fast is a sort?**
The report (4.2 and 6.2) gives about 0.09 ms by price, 0.07 ms by year and 0.25 ms by title for the
990 books of `data_large`, measured on 15.12.2026 in the Linux Release build.

**Why are the prototypes in report 3.4 not part of the work?**
They are the design history: four earlier variants, from console menus to the shipped window. Their
files are not part of the submission.

## 9. Additional questions

**How is input checked, and is the ISBN check digit tested?**
The form reads texts in `submitBook` and `submitReader` (`guiRecords.cpp`), and the core checks the
rules in `validateBookFields`, `validateReaderFields` and `validateReaderLoan` (`library.cpp`).
`isValidIsbn13` checks only that the ISBN is 13 digits, with no prefix or check digit test.

**How are dates validated, including leap years?**
`parseDate` accepts exactly `DD.MM.YYYY`, and `isValidDate` checks the year 1900 to 9999 and the day
against `monthDays`. `isLeapYear` applies the rule divisible by 4, not by 100, or by 400. All are in
`textUtils.cpp`.

**How is memory managed?**
The main data is in native arrays inside `AppState g_app`, a global object in `guiMain.cpp`. There
is no `new`, `delete` or `std::vector` for records. `std::string` is used for form drafts, filters
and messages. `libraryLoad` builds a local `Library loaded = {}` on the stack.

**How are errors reported?**
With return values, not exceptions. Functions return `bool` or a pointer, and `failf`
(`textUtils.cpp`) writes the message into the caller's error buffer. The GUI shows it in red.

**How does the binary layout stay the same across compilers?**
Records are written as the memory image of the structure. `static_assert` stops the build if sizes
differ, and explicit `pad[2]` fields keep the numbers aligned. The files use the little-endian byte
order of the processor, and big-endian machines are not supported.

**What do the tests cover and how are they run?**
The project has no test files or test targets. Testing is manual: 31 cases in report Table 14, all
passed, plus core-level checks of delete by criterion with a throwaway console program.

**What is the cost of search, sort and delete?**
Lookup, filter and delete are O(n) passes, with the text length as a factor for a text search. The
merge sort is O(n log n) at any input order. The loan statistics join readers with books in
O(readers x books).

**Why sort indexes instead of the records?**
The stored order and the files stay unchanged, and moving an 8-byte index is cheaper than moving a
148-byte record (`libraryRefreshView`).

**Is there a console version that shares the core?**
Not in the shipped project. The core does not depend on the GUI, and the first prototype was a
console menu (report 3.4), so a console front end could call the same core functions.

**What are the known limitations?**
Case folding only for English letters, `CURRENT_YEAR` fixed at 2026, no folder flush on Windows, one
program per data folder at a time and load does not repeat every form rule such as the ISBN shape
or duplicate keys.

**What would you improve with more time?**
Read the current year from the clock or a setting, fold the case of more letters with UTF-8, and
check duplicate keys and ISBN shape on load.

## 10. Top 6 to rehearse word for word

1. **CRC coverage and why not zeroing.** The CRC covers header bytes 0 to 23 and all records. Zero
   bytes still change the register, so `journalCrc32` hashes the parts separately.
2. **`sortIndexes` walkthrough with equal keys.** Show the four books by year above and explain that
   `mergeRuns` takes the left row on a tie.
3. **Killed in the middle of Save.** Journal, flush, `books.bin.tmp`, rename, `readers.bin.tmp`,
   rename, delete the journal. The next start finishes the save from a valid journal.
4. **Empty criterion and delete all.** An empty criterion is refused so a slip cannot delete the
   table. To delete all, use Show all and `Shown (N)`, refused if a shown book is on loan.
5. **Load cross-check order.** Header, exact length, record checks, then the loan cross-checks that
   need both tables.
6. **Git history.** The project folder `C:\Users\Admin\Ind_proj_93642` has no `.git`. The report
   counts 378 commits on 26 days up to 18.11.2026 from an archived copy. Have that archive or a
   `git log` of it ready, because it cannot be shown from the project folder.
