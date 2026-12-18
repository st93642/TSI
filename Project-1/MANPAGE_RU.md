<!--
File: MANPAGE_RU.md
Updated: Dec 17 2026 st93642
-->

# MANPAGE

Transport and Telecommunication Institute (TSI), Individual project 1.
Igors Oleinikovs, код студента 93642. Русская версия. [Английская версия](MANPAGE.md).

Имена функций, блоки кода и точные сообщения программы оставлены на английском.

## Имя

`individualProjectGui`, небольшая библиотечная программа для книг и читателей. Данные хранятся в двух
двоичных файлах и обрабатываются через окно, нарисованное с помощью Dear ImGui 1.93, GLFW 3.4 и OpenGL 3.

## Синтаксис

```text
individualProjectGui [data folder]
```

Без аргументов программа использует папку `data` в рабочем каталоге и создаёт её, если её нет. С аргументом папка должна уже существовать. Используется только первый аргумент. Папка, в которой нет ни одного файла данных, открывается как пустая библиотека. Программа возвращает 0 после нормального закрытия и 1, если окно не удаётся открыть или данные не удаётся загрузить.

## Формат двоичного файла

Папка данных содержит два файла данных и может также содержать журнал от сохранения, которое не завершилось.

| Путь | Содержимое |
|---|---|
| `books.bin` | от 0 до 1000 книг, по 148 байт каждая |
| `readers.bin` | от 0 до 1000 читателей, по 128 байт каждый, у каждого не более одной взятой книги |
| `library.journal` | Остаётся только после сохранения, которое не завершилось: 28-байтовый заголовок, затем книги и читатели этого сохранения |
| `data_demo` | Пример папки: 5 книг и 3 читателя, у двух из них есть выдача |
| `data_large` | Большой пример папки: 990 книг и 120 читателей, у 72 из них есть выдача |
| `data` | Папка по умолчанию, создаётся при первом запуске без аргумента |

Если оба файла отсутствуют, библиотека открывается пустой. Если отсутствует только один из них, загрузка завершается ошибкой "The data set is incomplete. Missing books.bin." (или `readers.bin`).

Каждый файл состоит из 16-байтового заголовка, за которым следуют `count` записей. Запись является точным образом в памяти структуры C++ `Book` или `Reader`, поэтому числа представляют собой 32-битные целые в порядке байтов компьютера (little endian на компьютерах x86-64 и ARM, на которых может работать окно). Программа поддерживает только процессоры little-endian: машины big-endian не поддерживаются, потому что окну Dear ImGui нужен рабочий стол с OpenGL, которого у таких машин нет. Строки `static_assert` в `dataTypes.h` и `fileStorage.cpp` останавливают сборку, если компилятор размещает структуры с другими размерами.

| Смещение | Размер | Поле заголовка | Значение |
|---|---|---|---|
| 0 | 8 | `reserved` | Записывается нулевыми байтами, при загрузке не проверяется (в старых файлах может содержаться текстовая метка) |
| 8 | 4 | `recordSize` | `int32_t`, должно быть 148 в `books.bin` и 128 в `readers.bin` |
| 12 | 4 | `count` | `int32_t`, число записей, от 0 до 1000 |

Длина файла должна быть точно `16 + count * recordSize` байт.

Запись книги, 148 байт:

| Смещение | Размер | Поле | Содержимое |
|---|---|---|---|
| 0 | 14 | `isbn` | 13 цифр и NUL |
| 14 | 120 | `title` | Текст, NUL, затем любые байты (в новых записях используются нулевые байты) |
| 134 | 2 | `pad` | Выравнивание, чтобы `year` начинался по адресу, кратному 4 |
| 136 | 4 | `year` | `int32_t`, год издания |
| 140 | 4 | `priceCents` | `int32_t`, цена в целых центах, 1234 означает 12.34 EUR |
| 144 | 4 | `genre` | Перечисление `Genre`, хранимое как `int32_t`, от 0 до 19 |

Запись читателя, 128 байт, с вложенными структурами `Loan` и двумя вложенными структурами `Date`:

| Смещение | Размер | Поле | Содержимое |
|---|---|---|---|
| 0 | 8 | `code` | Текст кода читателя и NUL |
| 8 | 40 | `surname` | Текст и NUL |
| 48 | 40 | `name` | Текст и NUL |
| 88 | 14 | `loan.bookIsbn` | ISBN взятой книги и NUL или нулевые байты, если выдачи нет |
| 102 | 2 | `loan.pad` | Выравнивание |
| 104 | 12 | `loan.borrowed` | `Date`: `year`, `month`, `day`, три `int32_t` |
| 116 | 12 | `loan.returned` | `Date`: согласованная дата возврата, три `int32_t` |

Дата, у которой все три поля равны 0, является пустой датой и означает "no date". Без выдачи обе даты пустые.

Перед чтением файлов данных загрузка ищет `library.journal`. Если журнал действителен, сначала из него записываются оба файла данных, и статус потом начинается с "Finished an interrupted save." Повреждённый или неполный журнал удаляется, и статус начинается с "Deleted a damaged save journal." Если эта запись не удалась, стартовый экран показывает "Cannot finish the interrupted save." и журнал остаётся.

Журнал состоит из 28-байтового заголовка, за которым идут все книги и затем все читатели этого сохранения.

| Смещение | Размер | Поле | Значение |
|---|---|---|---|
| 0 | 8 | `magic` | Символы `LIBJRNL1` |
| 8 | 4 | `bookRecordSize` | `int32_t`, 148 |
| 12 | 4 | `readerRecordSize` | `int32_t`, 128 |
| 16 | 4 | `bookCount` | `int32_t`, от 0 до 1000 |
| 20 | 4 | `readerCount` | `int32_t`, от 0 до 1000 |
| 24 | 4 | `crc32` | `uint32_t`, CRC-32 байтов 0-23, всех книг и всех читателей |
| 28 | меняется | records | `bookCount` книг по 148 байт, затем `readerCount` читателей по 128 байт |

Журнал `data_demo` занимает 28 + 5 x 148 + 3 x 128 = 1152 байта. Выравнивания нет (`static_assert` на 28).

Затем загрузка проверяет заголовок, размер записи, количество, точную длину файла, то, что каждое текстовое поле заканчивается NUL внутри своего поля, что жанр каждой книги входит в фиксированный список, что цена каждой книги от 0.00 до 9999.99, что каждая сохранённая дата пустая или является реальной календарной датой, что каждая выдача указывает на существующую книгу и что ни одна книга не выдана двум читателям. Загрузка не проверяет формат ISBN, пустые тексты, диапазоны года и повторяющиеся ключи в созданном вручную файле. Add и Edit проверяют всё это.

Файлы, записанные предыдущими версиями программы, имеют другой заголовок или другой размер записи, поэтому проверки заголовка и длины их отклоняют.

Правила значений, используемые Add и Edit:

| Значение | Правило |
|---|---|
| ISBN | Ровно 13 цифр, уникальный, не может быть изменён в Edit (проверки префикса или контрольной цифры нет) |
| Title | от 1 до 119 байт |
| Year | от 1900 до `CURRENT_YEAR + 1`, то есть от 1900 до 2027 |
| Price | вводится как `12`, `12.5` или `12.50`, от 0.00 до 9999.99 EUR |
| Genre | одно из 20 имён в `GENRE_NAMES` |
| Код читателя | от 1 до 7 байт, уникальный, не может быть изменён в Edit |
| Surname, name | от 1 до 39 байт каждый |
| ISBN книги для выдачи | пустой или 13 цифр существующей книги, которой не пользуется другой читатель |
| Даты выдачи | вводятся и показываются как `DD.MM.YYYY`, реальные календарные даты с 1900 по 9999, дата возврата не раньше даты выдачи. Они игнорируются и сохраняются пустыми, если поле ISBN книги пусто |

## Сборка и запуск

Выполняйте команды в корне проекта. Код написан на C++17. Dear ImGui и GLFW находятся в
`third_party` и собираются вместе с программой, поэтому ничего не загружается. Три способа собирают
одну и ту же программу: решение Visual Studio, написанное вручную, CMake и `Makefile`.

Способ 1, Visual Studio. Откройте `individualProject.sln` в корне проекта и нажмите F5. Именно этот
способ указан в задании. В решении один проект, `vs/individualProjectGui.vcxproj`, с конфигурациями
`Debug|x64` и `Release|x64`, набором инструментов `$(DefaultPlatformToolset)` и
`WindowsTargetPlatformVersion` `10.0`. Он компилирует пять файлов `.cpp` из `src`, семь файлов ImGui
из стороннего кода и сторонний GLFW, определяет `_GLFW_WIN32`, `WIN32` и `_CRT_SECURE_NO_WARNINGS`,
требует предупреждения `Level4` в `src` и `TurnOffAllWarnings` в `third_party` и связывает
`opengl32.lib`, `gdi32.lib`, `user32.lib` и `shell32.lib`. Пути включения: `src/core`, `src/gui`,
`third_party/imgui` с `backends` и `misc/cpp`, а также `third_party/glfw/include`. Результат пишется
в `$(SolutionDir)vs\bin`, промежуточные файлы в `$(SolutionDir)vs\obj`. Это выходные файлы сборки,
они не входят в сдачу работы. Обе конфигурации собраны MSBuild 18 (MSVC 14.52, набор `v145`) без
изменения проекта, и программа запускалась на `data_demo`.

Проект перечисляет файлы по имени, поэтому новый исходный файл нужно добавить и в
`vs/individualProjectGui.vcxproj`, и в `vs/individualProjectGui.vcxproj.filters`. Обе конфигурации
задают рабочий каталог отладчика `$(SolutionDir)` и аргумент командной строки `data_demo`, поэтому
F5 открывает папку с примером из корня проекта. Обе конфигурации также перечисляют историю
аргументов `data|data_large|data_demo|`, в файле проекта и ещё раз в
`vs/individualProjectGui.vcxproj.user`. Этот список заполняет раскрывающийся список аргументов
командной строки рядом с зелёной стрелкой запуска, поэтому там можно выбрать `data_demo`,
`data_large` или `data`, не меняя настройки проекта. Аргумент по-прежнему можно изменить в Configuration
properties, Debugging, Command arguments, а собранный файл можно запустить из терминала:

```text
vs\bin\x64\Release\individualProjectGui.exe data_demo
```

Способ 2, CMake. `CMakeLists.txt` собирает те же исходные файлы, а пресеты лежат в
`CMakePresets.json`. Обычная сборка генератором машины не требует пресета:

```text
cmake -S . -B build
cmake --build build
```

Затем программа находится в папке сборки: `.\build\individualProjectGui.exe data_demo` в Windows с
MinGW, `./build/individualProjectGui data_demo` в Linux, а для генератора Visual Studio в
`build\Release`. Пресеты `CMakePresets.json` делают то же самое в своей папке.

Windows с Visual Studio 2026 (пресет записывает `build/vs/individualProject.slnx`, это другой файл,
а не написанное вручную `individualProject.sln` выше. Начальный проект: `individualProjectGui` с
аргументом `data_demo`):

```text
cmake --preset vs
cmake --build --preset vs-release
.\build\vs\Release\individualProjectGui.exe data_demo
```

Windows с MinGW:

```text
cmake --preset mingw
cmake --build --preset mingw
.\build\mingw\individualProjectGui.exe data_demo
```

Linux (g++, файлы разработки OpenGL, системная GLFW или файлы X11, необходимые для встроенной версии):

```text
cmake --preset linux
cmake --build --preset linux
./build/linux/individualProjectGui data_demo
```

Способ 3, `Makefile`. Он собирает те же исходные файлы с помощью `g++` и встроенного GLFW: `make`,
`make run` (запускает программу на `data`) и `make format-check`. Файл `.clang-format` лежит в корне
проекта, поэтому `format-check` в `Makefile` и в CMake находит стиль и проходит проверку. Он
проверяет `src`, не меняя его. Цель CMake ищет `clang-format-18`, затем `clang-format`. Запуск
06.12.2026 использовал clang-format 23.1.3. Тестовых целей нет.

## Использование программы

В окне слева показана панель Books, справа панель Readers, а под ними две строки статистики. В
строке меню находятся меню File, меню Books, меню Readers, флаг "Saved" или "Unsaved changes" и
последнее сообщение о состоянии. Красное сообщение означает ошибку.

- **File, Save** записывает журнал и затем оба файла. Доступно только при наличии несохранённых
  изменений. При неудаче причина показывается красным. Если файл данных уже был заменён, сообщение
  заканчивается "The save will be finished at the next start."
- **File, Exit** или кнопка закрытия окна завершает программу. При несохранённых изменениях вопрос
  "Save changes before closing?" предлагает Save, Discard и Cancel. После неудачного сохранения, в
  котором ни один файл данных не был заменён, Discard также удаляет журнал, поэтому при следующем
  запуске остаются старые данные. После неудачного сохранения, в котором файл данных уже был
  заменён, в вопросе появляются две красные строки: "The last save was only partly written." и
  "The next start will finish it, even after Discard." Тогда Discard оставляет журнал.
- Меню **Books** и **Readers** повторяют команды таблицы под ними, по одному меню на панель:
  **Show all**, **Add**, **Edit selected**, **Delete selected**, **Delete shown (N)**, **Delete by**
  и **Sort**. Edit selected и Delete selected требуют выбранной строки, Delete shown (N) требует
  показанной строки.
- **Sort** для книг предлагает Title, Year и Price, для читателей Surname, Name и Borrowed.
  Действующая колонка отмечена галочкой. Повторный выбор меняет порядок на обратный, выбор другой
  колонки начинает с порядка от A до Z или от меньшего к большему. Это та же сортировка, что и по
  щелчку на заголовке.
- **Delete by** открывает диалог с одним указанным критерием, что бы ни было на экране: ISBN,
  название, диапазон лет и диапазон цен для книг, код, фамилию, имя и диапазон выдачи для читателей.
  Заголовок окна "Delete books by title" и так далее. У текстового критерия одно поле, у
  критерия-диапазона поля From и To, которые вводятся как в строке фильтра (`DD.MM.YYYY` для дат).
  Критерий-ключ открывается с уже введённой выбранной записью. Под полями диалог считает во время
  ввода: "4 books match." или "1 book matches." Пока ничего не введено, он вместо этого пишет
  "Enter the title to delete by.", а кнопка Delete остаётся отключённой, пока ничего не подходит.
  Непригодная граница показывает свою причину красным под полями.
- После подтверждения **Delete by** диалог закрывается и сообщает "Deleted 4 books." Взятая книга
  отклоняет всю команду: красная строка состояния тогда говорит
  "Cannot delete the matching books because at least one is borrowed." для критерия по названию,
  году или цене или "Cannot delete a book that is currently borrowed." для критерия ISBN. Удаление
  читателей никогда не отклоняется и освобождает их книги.
- **Add** открывает пустую форму. **Edit** открывает выбранную запись. Ключ (ISBN или код) доступен
  только для чтения в Edit. Отклонённая форма остаётся открытой и показывает причину красным цветом
  под полями.
- **Delete** задаёт вопрос "Delete ISBN ...?" или "Delete reader ...?" и удаляет выбранную запись.
  Взятую книгу нельзя удалить: красное сообщение "Cannot delete a book that is currently borrowed."
  появляется сразу, и вопрос не задаётся. При удалении читателя с выдачей книга освобождается.
- **Shown (N)** после запроса подтверждения удаляет все N записей, показанных применённым фильтром.
  Для книг вся команда отклоняется сразу, без вопроса, если какая-либо показанная книга взята. В
  отчёте говорится "Deleted N shown books."
- **Строка фильтра**: выберите критерий в списке (Books: Title, Year, Price. Readers: Surname, Name,
  Borrowed) и вводите значение. Таблица обновляется во время ввода. Критерии Title, Surname и Name
  ищут совпадение с любой частью текста и не учитывают регистр английских букв. Для Year, Price и
  Borrowed задаётся диапазон: обе границы включаются, пустая граница означает отсутствие
  ограничения. Даты вводятся как `DD.MM.YYYY`. Если значение не удаётся прочитать, появляется
  красное сообщение и сохраняется предыдущий фильтр.
- **Сортировка**: щёлкните по заголовку Title, Year или Price (Books) либо по заголовку Surname,
  Name или Borrowed (Readers). Повторный щелчок меняет порядок на обратный. При равных ключах
  сохраняется исходный порядок.
- Щёлкните по строке, чтобы выбрать её. Изменения остаются в памяти до File, Save. После запуска,
  который завершил прерванное сохранение, статус начинается с "Finished an interrupted save." После
  удаления повреждённого журнала он начинается с "Deleted a damaged save journal."

Строка фильтра и диалог Delete by выбирают записи по-разному. Строка фильтра только меняет то, что
показывает таблица, и команда удаления показанных работает с этими строками. Критерий удаления
существует сам по себе: другие поля поиска в строке фильтра не участвуют, и критерий может достать
записи, которых таблица не показывает.

## Как это работает, шаг за шагом

Этот раздел проводит через один запуск программы от старта до выхода. В каждом шаге названы функции, которые делают работу, и названия ведут к их записям в справочнике по функциям.

**1. Запуск.** [`main`](#main) берёт папку данных из первого аргумента или использует `data`, если аргумента нет. Она задаёт [`onError`](#onerror) как обработчик ошибок GLFW, запускает GLFW и затем вызывает [`openWindow`](#openwindow) и [`initImGui`](#initimgui). Если одна из них не удалась, печатается "Failed to start the user interface." и программа возвращает 1. Иначе вызываются [`prepareLibrary`](#preparelibrary) и [`runLoop`](#runloop), а в конце останавливаются backend'ы. Код выхода равен 0, если библиотека загружена, и 1, если нет.

**2. Загрузка и восстановление.** [`prepareLibrary`](#preparelibrary) создаёт папку `data` по умолчанию, когда аргумента не было. Названная папка, которой нет, отклоняется сообщением "The data folder was not found." Затем вызывается [`libraryLoad`](#libraryload), которая работает в таком порядке:

1. [`recoverJournal`](#recoverjournal) ищет `library.journal`. Корректный журнал (его проверяет [`readValidJournal`](#readvalidjournal) через [`journalCrc32`](#journalcrc32) и [`crc32Update`](#crc32update)) записывается в обе таблицы через [`writeTable`](#writetable) и затем удаляется. Повреждённый журнал удаляется, а старые таблицы остаются. Устаревшие `.tmp` файлы тоже удаляются.
2. Если существует только один из файлов `books.bin` и `readers.bin`, загрузка завершается с "The data set is incomplete. Missing ..." Если нет ни одного, библиотека пуста.
3. [`readTable`](#readtable) читает каждый файл (через [`readRecords`](#readrecords)) и проверяет 16-байтовый заголовок и точную длину файла.
4. [`checkLoaded`](#checkloaded) проверяет тексты, жанры, цены, даты и выдачи.

Данные попадают во временную `Library`, которая заменяет живую только после успеха всех шагов. После удачной загрузки [`prepareLibrary`](#preparelibrary) заполняет оба представления через [`libraryRefreshView`](#libraryrefreshview-books), пишет состояние через [`setCountStatus`](#setcountstatus) ("Loaded 5 books and 3 readers.", а если был журнал, то впереди "Finished an interrupted save. " или "Deleted a damaged save journal. ") и выделяет первые строки через [`guiRecordsSync`](#guirecordssync). После сбоя окно показывает только экран ошибки из [`drawFrame`](#drawframe).

**3. Цикл кадров.** [`runLoop`](#runloop) ждёт события не дольше 0,016 секунды и затем вызывает [`renderFrame`](#renderframe), если окно не свёрнуто. [`renderFrame`](#renderframe) вызывает [`drawFrame`](#drawframe), которая рисует строку меню ([`drawMenuBar`](#drawmenubar)), две панели ([`guiRecordsDrawPane`](#guirecordsdrawpane) для Books и для Readers), статистику ([`drawStats`](#drawstats)), открытый диалог записи ([`guiRecordsDrawDialogs`](#guirecordsdrawdialogs)) и вопрос при закрытии ([`drawUnsaved`](#drawunsaved)). Панель рисуют [`drawToolbar`](#drawtoolbar), [`drawSearchRow`](#drawsearchrow) и [`drawTable`](#drawtable), а таблица рисует каждую видимую строку через [`drawRow`](#drawrow) и [`drawCells`](#drawcells). Функции рисования реагируют на щелчки в том же вызове, поэтому отдельного шага обработки событий нет.

**4. Меню.** [`drawMenuBar`](#drawmenubar) рисует File, Books и Readers. File, Save вызывает [`saveFiles`](#savefiles), а File, Exit вызывает [`askClose`](#askclose). [`drawPaneMenu`](#drawpanemenu) рисует меню Books или Readers, а [`drawSortMenu`](#drawsortmenu) его подменю Sort. Каждый пункт вызывает одну из команд [`guiRecordsShowAll`](#guirecordsshowall), [`guiRecordsOpenForm`](#guirecordsopenform), [`guiRecordsOpenDelete`](#guirecordsopendelete), [`guiRecordsOpenDeleteBy`](#guirecordsopendeleteby), [`guiRecordsSortBooks`](#guirecordssortbooks) и [`guiRecordsSortReaders`](#guirecordssortreaders), а [`guiRecordsHasSelection`](#guirecordshasselection) решает, какие пункты доступны. Кнопки панели приходят в те же функции ([`beginForm`](#beginform) и [`beginDelete`](#begindelete)).

**5. Add и Edit.** [`beginForm`](#beginform) открывает диалог, [`drawBookForm`](#drawbookform) или [`drawReaderForm`](#drawreaderform) рисует поля, а [`guiRecordsDrawDialogs`](#guirecordsdrawdialogs) обрабатывает кнопки. Кнопка вызывает [`submitRecord`](#submitrecord), которая вызывает [`submitBook`](#submitbook) или [`submitReader`](#submitreader). Они копируют каждый текст через [`copyFormText`](#copyformtext), читают числа и даты через [`parseIntText`](#parseinttext), [`parsePrice`](#parseprice) и [`parseDate`](#parsedate) и передают готовую запись ядру: [`libraryAddBook`](#libraryaddbook), [`libraryEditBook`](#libraryeditbook), [`libraryAddReader`](#libraryaddreader) или [`libraryEditReader`](#libraryeditreader). Ядро проверяет поля ([`validateBookFields`](#validatebookfields), [`validateReaderFields`](#validatereaderfields) и [`validateReaderLoan`](#validatereaderloan)) и меняет массив только когда всё в порядке. Отказ остаётся в диалоге красным. При успехе [`guiComplete`](#guicomplete) ставит флаг несохранённых изменений, обновляет представления и пишет "Change applied. Press Save to write the files."

**6. Delete и Delete shown.** [`beginDelete`](#begindelete) сначала спрашивает у ядра об отказе ([`libraryBookDeleteRefusal`](#librarybookdeleterefusal) или [`libraryShownBookDeleteRefusal`](#libraryshownbookdeleterefusal)). Выданная книга даёт красное сообщение состояния и никакого вопроса. Иначе открывается вопрос из [`deleteQuestion`](#deletequestion). Кнопка вызывает [`deleteRecords`](#deleterecords), которая использует [`libraryDeleteBook`](#librarydeletebook), [`libraryDeleteReader`](#librarydeletereader) или [`libraryDeleteShown`](#librarydeleteshown-books). Одна запись удаляется сдвигом следующих, а набор записей одним проходом уплотнения ([`deleteBooksMatching`](#deletebooksmatching) или [`deleteReadersMatching`](#deletereadersmatching)). Читателям отказа не бывает, а удаление читателя освобождает книгу.

**7. Delete by.** [`beginDeleteBy`](#begindeleteby) открывает диалог для одного критерия. [`drawDeleteByForm`](#drawdeletebyform) рисует поля, а [`updateDeleteMatches`](#updatedeletematches) пересчитывает после каждого изменения. Она читает границы через [`deleteBounds`](#deletebounds) и считает через [`libraryCountBooksBy`](#librarycountbooksby) или [`libraryCountReadersBy`](#librarycountreadersby). Кнопка Delete запускает [`deleteByCriterion`](#deletebycriterion), которая вызывает [`libraryDeleteBooksBy`](#librarydeletebooksby) или [`libraryDeleteReadersBy`](#librarydeletereadersby). Они проверяют критерий ([`bookCriterionOk`](#bookcriterionok) и [`readerCriterionOk`](#readercriterionok)), строят фильтр только с этим полем ([`bookCriterion`](#bookcriterion) и [`readerCriterion`](#readercriterion)) и отклоняют всё удаление, если выбранная книга выдана. Отчёт, например, "Deleted 4 books."

**8. Фильтр и сортировка.** Каждое изменение в полях поиска вызывает [`runSearch`](#runsearch). Она строит фильтр через [`bookFilter`](#bookfilter) или [`readerFilter`](#readerfilter) (они используют [`parseBounds`](#parsebounds) или [`parseDates`](#parsedates)) и, если текст верен, сохраняет его в представлении и вызывает [`libraryRefreshView`](#libraryrefreshview-books). Та выбирает строки через [`filterBooks`](#filterbooks) или [`filterReaders`](#filterreaders) (проверка каждой записи это [`bookMatches`](#bookmatches) или [`readerMatches`](#readermatches)) и упорядочивает их через [`sortIndexes`](#sortindexes), который соединяет половины через [`mergeRuns`](#mergeruns), и [`compareBookIndexes`](#comparebookindexes) или [`compareReaderIndexes`](#comparereaderindexes). Щелчок по заголовку столбца приходит в [`applySort`](#applysort), а пункт меню Sort приходит в [`guiRecordsSortBooks`](#guirecordssortbooks) или [`guiRecordsSortReaders`](#guirecordssortreaders). Оба пути заканчиваются в [`sortBooks`](#sortbooks) или [`sortReaders`](#sortreaders). После сортировки из меню [`syncSortColumn`](#syncsortcolumn) переносит стрелку заголовка.

**9. Статистика.** [`drawStats`](#drawstats) вызывает [`libraryStatistics`](#librarystatistics) в каждом кадре и пишет две строки через [`formatPrice`](#formatprice).

**10. Сохранение, отказ и выход.** [`saveFiles`](#savefiles) вызывает [`librarySave`](#librarysave). Она пишет журнал ([`writeJournal`](#writejournal)), заменяет `books.bin` и затем `readers.bin` ([`writeTable`](#writetable) для каждого: пишет `.tmp` файл, сбрасывает его на диск и переименовывает поверх старого) и удаляет журнал. Сбой даёт красное сообщение, а число заменённых таблиц определяет, что скажет вопрос при закрытии. File, Exit и кнопка закрытия окна приходят в [`askClose`](#askclose) (кнопка через [`onClose`](#onclose)). Без несохранённых изменений программа завершается. Иначе спрашивает [`drawUnsaved`](#drawunsaved). Save завершает программу, только когда [`saveFiles`](#savefiles) успешна. Discard завершает её и после неудачного сохранения, в котором не заменена ни одна таблица, сначала вызывает [`libraryDropSave`](#librarydropsave). Cancel возвращает в окно.

**11. Форматы файлов.** Таблица это 16-байтовый заголовок и сырые записи ([`writeTable`](#writetable) пишет её, а [`readTable`](#readtable) читает). Журнал это 28-байтовый заголовок с CRC-32 и те же записи ([`writeJournal`](#writejournal) пишет его, а [`readValidJournal`](#readvalidjournal) читает). Раскладки даёт раздел "Формат двоичного файла" выше.

## Соглашения

Справочник по функциям перечисляет все написанные вручную функции в `src/core` и `src/gui`,
сгруппированные по файлам в порядке их следования, включая статические вспомогательные функции. Код
в `third_party` и тесты не описываются. Исходники это десять файлов и 2862 строк. В них 164
функции: 152 определения функции в пяти файлах `.cpp` (`fileStorage.cpp` 19, `library.cpp` 41,
`textUtils.cpp` 17, `guiMain.cpp` 19, `guiRecords.cpp` 56), 2 встроенные функции `dataTypes.h`
(`isEmptyDate` и `compareDate`) и 10 членов структур `Range` (4), `DateRange` (4), `BookView` (1) и
`ReaderView` (1). Две пары конструкторов делят по одной записи, поэтому в справочнике 162 записи.
Определением считается строка в нулевой колонке, содержащая `(`, после которой, возможно через
другие строки сигнатуры, идёт строка только с открывающей фигурной скобкой.

Каждая запись состоит из одних и тех же частей в одном порядке. Заголовок называет функцию, а у
перегрузки есть пометка (books) или (readers). Затем идут точная сигнатура из исходника и
назначение. Далее `Параметры.` даёт каждый параметр с его смыслом, единицей, допустимым диапазоном
и тем, кто им владеет. `Результат.` даёт результат. `Ошибки.` даёт каждое сообщение со случаем, в
котором оно возникает. `Побочные эффекты.` называют записываемые файлы, глобальное состояние, флаг
несохранённых изменений и изменяемые представления. `Вызывает.` и `Вызывается из.` перечисляют
только функции проекта, взятые из кода. Где это полезно, `Пример.` показывает короткий случай.

- Каждый заголовок в `src` защищён: `#ifndef NAME_H` и `#define NAME_H` в начале, `#endif` в конце. Имена: `DATA_TYPES_H`, `LIBRARY_H`, `TEXT_UTILS_H`, `FILE_STORAGE_H` и
  `GUI_APP_H`.
- **Библиотека** - это структура `Library` в памяти: обычные массивы `books[1000]` и `readers[1000]`
  вместе со счётчиками. Изменение библиотеки не записывает файлы. Только Save записывает их.
- **Представление** (`BookView`, `ReaderView`) содержит массив индексов записей для показываемых
  строк, применённый фильтр и настройки сортировки. Фильтрация и сортировка никогда не перемещают
  сохранённые записи.
- **Индекс** или **строка** отсчитывается от 0. **Количество** - это число элементов.
- `NULL` означает отсутствие объекта. `NUL`: нулевой байт, завершающий текст.
- Аргумент `char *error`: буфер вызывающего кода размером `ERROR_CAPACITY` (256) байт или NULL, если
  сообщение не нужно. Текст записывается только когда функция возвращает false.
- Все остальные указатели не должны быть NULL, если в описании не указано иное.
- Параметр-указатель берётся взаймы на время вызова. Ни одна функция не хранит полученный указатель
  и не освобождает его. Выходной параметр вроде `*value`, `*out` или `*deleted` записывается
  функцией, и указатель не должен быть NULL.
- Возвращаемый `const Book *` или `const Reader *` указывает внутрь массивов библиотеки. Вызывающий
  код им не владеет, и он действителен только до следующего добавления или удаления, потому что
  удаление сдвигает следующие записи на одно место влево.
- Возвращаемое сообщение `const char *` это постоянный текст программы. Его нельзя менять или
  освобождать. Возвращаемая `std::string` это новая строка, которой владеет вызывающий код.
- Цена это целое число центов (`int32_t`), год это целое число, размер текста указан в байтах. Поле
  текста с ёмкостью N содержит от 1 до N - 1 байт и NUL.
- В GUI **кадр** - это один проход, который рисует окно и обрабатывает ввод в данный момент. Функции
  с именами `draw...` рисуют элементы управления и реагируют на щелчки в том же вызове.

# Справочник по функциям

## src/core/dataTypes.h

Ограничения, типы записей, фильтры, ключи сортировки и тип статистики, общие для ядра
и графического интерфейса. Основные константы: `MAX_BOOKS` и `MAX_READERS` (по 1000), ёмкости
текстовых полей (`BOOK_ISBN_CAPACITY` 14, `BOOK_TITLE_CAPACITY` 120, `READER_CODE_CAPACITY` 8,
`READER_SURNAME_CAPACITY` и `READER_NAME_CAPACITY` 40), `YEAR_MIN` 1900, `YEAR_MAX` 9999,
`CURRENT_YEAR` 2026, `YEAR_AHEAD_MAX` 1, `PRICE_CENTS_MAX` 999999 и `ERROR_CAPACITY` 256. Программа
никогда не считывает системные часы: `CURRENT_YEAR` является фиксированной константой.

Типы:

- `Genre`, перечисление с фиксированным 32-битным базовым типом и 20 значениями от `GenreFantasy` (0)
  до `GenreCooking` (19).
- `Book`: `isbn[14]`, `title[120]`, `pad[2]`, `year`, `priceCents` и `genre`. 148 байт.
- `Date`: `year`, `month`, `day`. 12 байт. Все три значения, равные 0, означают пустую дату.
- `Loan`: `bookIsbn[14]`, `pad[2]`, `borrowed` и `returned` (оба `Date`). 40 байт.
- `Reader`: `code[8]`, `surname[40]`, `name[40]` и вложенная `loan`. 128 байт.
- `Range` и `DateRange`: диапазон целых чисел или дат с включёнными границами, используемый фильтрами.
- `BookFilter`: текст `title`, диапазоны `years` и `prices`. `ReaderFilter`: тексты `surname` и `name`
  и диапазон `dates` для даты выдачи. Пустой текст и неиспользуемый диапазон соответствуют
  любой записи.
- `BookSortKey` (`SortByTitle` 1, `SortByYear` 2, `SortByPrice` 3) и `ReaderSortKey`
  (`ReaderSortBySurname` 1, `ReaderSortByName` 2, `ReaderSortByDateBorrowed` 3). Эти значения также
  являются идентификаторами столбцов таблиц графического интерфейса.
- `LibraryStatistics`: `borrowedCount`, `borrowedCents`, `totalCents` и `averageCents`.

Строки `static_assert` проверяют количество жанров, размер перечисления, размеры записей 148, 12, 40 и 128,
а также то, что сумма стоимости 1000 книг по максимальной цене помещается в `int32_t`.

### isEmptyDate

```cpp
inline bool isEmptyDate(Date date)
```

Проверяет, пуста ли дата, то есть означает ли она "даты нет". Так хранится дата читателя без выдачи.

Параметры.

- `date`: проверяемая дата, передаётся по значению. Допустимы любые значения полей.

Результат. true, если `year`, `month` и `day` равны 0, иначе false. Дата вроде 0.1.2000 не пуста, но и не корректна.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `validateReaderFields`, `readerMatches`, `formatDate`, `checkLoaded` и `formDate`.

Пример. `isEmptyDate(Date{0, 0, 0})` даёт true. Такая дата лежит в `Reader::loan.borrowed` читателя без книги, а `formatDate` пишет её как "none".

### compareDate

```cpp
inline int32_t compareDate(Date left, Date right)
```

Сравнивает две даты в календарном порядке: сначала годы, потом месяцы, потом дни. Ею пользуются сортировка читателей и фильтр по дате, поэтому это сравнение данных сложной структуры.

Параметры.

- `left`: первая дата, по значению.
- `right`: вторая дата, по значению. Даты не обязаны быть корректными. Поля сравниваются как обычные числа, поэтому пустая дата 0.0.0 стоит раньше любой настоящей.

Результат. -1, если `left` раньше, 0 при равенстве и 1, если `left` позже.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `validateReaderFields`, `compareReaderIndexes` и `parseDates`.

Пример. `compareDate({2026, 3, 1}, {2025, 12, 31})` даёт 1. `compareDate({2026, 3, 1}, {2026, 3, 1})` даёт 0.

### Range::Range

```cpp
Range() : from(INT32_MIN), to(INT32_MAX) {}
Range(int32_t fromValue, int32_t toValue) : from(fromValue), to(toValue) {}
```

Два конструктора `Range`, замкнутого диапазона целых чисел для фильтров по году и цене. Первый создаёт неиспользуемый диапазон: `from` равен `INT32_MIN`, `to` равен `INT32_MAX`, поэтому подходит любое значение. Второй задаёт обе границы. Отсутствующая граница остаётся крайним значением, так что настоящая граница 0 (бесплатная книга) тоже работает.

Параметры.

- `fromValue`: нижняя граница, включительно. Целое число, например год или цена в центах.
- `toValue`: верхняя граница, включительно. Конструктор не проверяет, что `fromValue` не больше `toValue`. Это делает вызывающий код (см. `parseBounds`).

Результат. Ничего (конструкторы).

Ошибки. Нет.

Побочные эффекты. Нет. Объект является простым значением без собственной памяти.

Вызывает. Ничего.

Вызывается из. `parseBounds` и `deleteBounds` создают `Range` первым конструктором, так же как и каждый `BookFilter`. Второй конструктор не вызывает ни одна функция программы. В `parseBounds` границы задаются по полям.

### Range::contains

```cpp
bool contains(int32_t value) const
```

Проверяет одно значение по диапазону.

Параметры.

- `value`: год или цена книги в центах.

Результат. true, если `from <= value <= to`. Неиспользуемый диапазон содержит любое число `int32_t`.

Ошибки. Нет.

Побочные эффекты. Нет. Метод `const`.

Вызывает. Ничего.

Вызывается из. `bookMatches`.

Пример. Диапазон, введённый как от 2000 до 2010, содержит 2010, но не содержит 2011.

### Range::limited

```cpp
bool limited() const
```

Сообщает, задана ли хотя бы одна граница, то есть подходит ли диапазон не для всего подряд.

Параметры. Нет.

Результат. true, если `from` не равен `INT32_MIN` или `to` не равен `INT32_MAX`.

Ошибки. Нет.

Побочные эффекты. Нет. Метод `const`.

Вызывает. Ничего.

Вызывается из. `bookCriterionOk`.

### DateRange::DateRange

```cpp
DateRange() : from{}, to{} {}
DateRange(Date fromValue, Date toValue) : from(fromValue), to(toValue) {}
```

Два конструктора `DateRange`, замкнутого диапазона дат для даты выдачи. Первый создаёт неиспользуемый диапазон с двумя пустыми датами. Второй задаёт обе границы. Пустая граница означает, что с этой стороны ограничения нет.

Параметры.

- `fromValue`: первая дата, включительно. Пустая дата означает отсутствие нижней границы.
- `toValue`: последняя дата, включительно. Пустая дата означает отсутствие верхней границы. Порядок дат здесь не проверяется, это делает `parseDates`.

Результат. Ничего (конструкторы).

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Ничего.

Вызывается из. `parseDates` и `deleteBounds` создают `DateRange` первым конструктором, так же как и каждый `ReaderFilter`. Второй конструктор не вызывает ни одна функция.

### DateRange::contains

```cpp
bool contains(Date value) const
```

Проверяет одну дату по диапазону через `compareDate`. Пустая `from` или `to` пропускается, то есть эта сторона открыта.

Параметры.

- `value`: дата выдачи читателя, по значению.

Результат. true, если дата не раньше `from` и не позже `to`. Пустая дата 0.0.0 стоит раньше любой настоящей, поэтому она проходит диапазон с одной верхней границей.

Ошибки. Нет.

Побочные эффекты. Нет. Метод `const`.

Вызывается из. `readerMatches`. Она сама отсекает читателя без выдачи, когда диапазон ограничен, так что случай выше до результата фильтра не доходит.

Вызывает. `compareDate` и `isEmptyDate`.

### DateRange::limited

```cpp
bool limited() const
```

Сообщает, задана ли хотя бы одна граница по дате.

Параметры. Нет.

Результат. true, если `from` или `to` не пуста.

Ошибки. Нет.

Побочные эффекты. Нет. Метод `const`.

Вызывает. Ничего.

Вызывается из. `readerMatches` и `readerCriterionOk`.

## src/core/library.h

Объявляет структуру `Library`, два представления, критерии удаления и открытые функции ядра. Функции
ядра возвращают true при успехе или false с сообщением в `error`. Они проверяют весь запрос до любых
изменений, поэтому отклонённый вызов оставляет библиотеку без изменений.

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

`GENRE_NAMES[20]` содержит отображаемые названия жанров в порядке значений `Genre`.

Функции хранения не относятся к этому заголовку: они объявлены в `fileStorage.h`.

Критерии удаления в меню это `BookDeleteKey` и `ReaderDeleteKey`, в порядке массивов подписей
`BOOK_DELETE_KEYS` и `READER_DELETE_KEYS` в `guiApp.h`. Удаление по критерию не использует фильтр
представления.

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

`libraryCountBooksBy` и `libraryCountReadersBy` отвечают, сколько записей выбирает критерий, поэтому
диалог может показать число до удаления. Четыре реализации находятся в `library.cpp`.

### BookView::BookView

```cpp
BookView() : indexes{}, count(0), filter{}, sortKey(SortByTitle), descending(false) {}
```

Создаёт пустое представление книг: `count` равен 0, фильтр пуст, ключ сортировки `SortByTitle`, порядок по возрастанию. Такое представление корректно и ничего не показывает, пока его не заполнит `libraryRefreshView`.

Параметры. Нет.

Результат. Ничего (конструктор).

Ошибки. Нет.

Побочные эффекты. Обнуляет все 1000 элементов `indexes`. Представление занимает около 8 КБ. Управлять памятью не нужно.

Вызывает. Ничего.

Вызывается из. Неявно при создании `AppState` в `guiMain.cpp` (`AppState g_app = {}`).

### ReaderView::ReaderView

```cpp
ReaderView() : indexes{}, count(0), filter{}, sortKey(ReaderSortBySurname), descending(false) {}
```

Создаёт пустое представление читателей: `count` равен 0, фильтр пуст, ключ сортировки `ReaderSortBySurname`, порядок по возрастанию.

Параметры. Нет.

Результат. Ничего (конструктор).

Ошибки. Нет.

Побочные эффекты. Обнуляет все 1000 элементов `indexes`. Представление занимает около 8 КБ.

Вызывает. Ничего.

Вызывается из. Неявно при создании `AppState` в `guiMain.cpp`.

## src/core/library.cpp

Правила работы с записями, поиск, сортировка, удаление и статистика. Каждый поиск и каждая выборка
представляет собой написанный вручную цикл по обычным массивам. `GENRE_NAMES` определено здесь.

### isValidIsbn13

```cpp
static bool isValidIsbn13(const char *isbn)
```

Проверяет вид ISBN: ровно 13 цифр ASCII и затем NUL. Префикс и контрольная цифра не проверяются, поэтому подходят любые 13 цифр.

Параметры.

- `isbn`: текст с NUL в буфере не короче 14 байт (`BOOK_ISBN_CAPACITY`), например `Book::isbn` или `Loan::bookIsbn`. Берётся взаймы, не null. Функция читает не больше 14 байт, так что за границу полного поля не выходит.

Результат. true для 13 цифр и NUL, иначе false.

Ошибки. Нет. Сообщение составляет вызывающий код.

Побочные эффекты. Нет.

Вызывает. `isDigit`.

Вызывается из. `libraryCheckIsbn` и `validateReaderFields`.

Пример. "9780132350884" проходит. "978-0132350884" и "978013235088" не проходят.

### isValidTextField

```cpp
static bool isValidTextField(const char *field, size_t capacity, const char *fieldName, char *error)
```

Проверяет, что фиксированное текстовое поле не пусто и что его NUL лежит внутри поля. Длина считается вручную и никогда не читает за `capacity`, поэтому поле, заполненное целиком без NUL, не приведёт к выходу за границу.

Параметры.

- `field`: поле, массив char в записи или в копии из формы. Берётся взаймы, не null.
- `capacity`: размер массива в байтах вместе с местом под NUL. Допустимая длина текста от 1 до `capacity - 1`.
- `fieldName`: название, которое попадает в сообщение, например `book title` или `reader surname`. Постоянный текст, не сохраняется.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null. Пишется только при false.

Результат. true, если в тексте от 1 до `capacity - 1` байт. false, если NUL не найден или если первый байт равен NUL.

Ошибки. "The `fieldName` is too long.", когда заняты все `capacity` байт. "The `fieldName` must not be empty.", когда первый байт равен NUL. Пример: "The book title is too long."

Побочные эффекты. Только сообщение.

Вызывает. `failf`.

Вызывается из. `libraryCheckBookTitle` и `validateReaderFields`.

### libraryCheckIsbn

```cpp
bool libraryCheckIsbn(const char *isbn, char *error)
```

Проверяет вид ISBN через `isValidIsbn13` и даёт сообщение ядра. Функция открыта наружу, чтобы форма книги могла сообщить об ISBN до чтения года и цены и пользователь видел первое неверное поле формы.

Параметры.

- `isbn`: текст с NUL в буфере не короче 14 байт. Берётся взаймы, не null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true для 13 цифр и NUL.

Ошибки. false с сообщением "The ISBN must be 13 digits."

Побочные эффекты. Только сообщение.

Вызывает. `isValidIsbn13` и `failf`.

Вызывается из. `validateBookFields` и `submitBook`.

### libraryCheckBookTitle

```cpp
bool libraryCheckBookTitle(const char *title, char *error)
```

Проверяет поле названия книги через `isValidTextField` с ёмкостью `BOOK_TITLE_CAPACITY` (120). Открыта по той же причине, что и `libraryCheckIsbn`.

Параметры.

- `title`: текст названия в буфере на 120 байт. Берётся взаймы, не null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true для названия длиной от 1 до 119 байт.

Ошибки. false с сообщением "The book title is too long." или "The book title must not be empty."

Побочные эффекты. Только сообщение.

Вызывает. `isValidTextField`.

Вызывается из. `validateBookFields` и `submitBook`.

### validateBookFields

```cpp
static bool validateBookFields(const Book *book, char *error)
```

Проверяет все поля одной книги в фиксированном порядке и останавливается на первой проблеме: вид ISBN (`libraryCheckIsbn`), название (`libraryCheckBookTitle`), год, цена и жанр. Смотрит только на саму книгу, а не на другие книги.

Параметры.

- `book`: проверяемая книга. Берётся взаймы, не null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если все поля верны.

Ошибки. В порядке проверок: "The ISBN must be 13 digits." Сообщения о названии из `libraryCheckBookTitle`. "The publication year must be from 1900 to 2027." (от `YEAR_MIN` до `CURRENT_YEAR + YEAR_AHEAD_MAX`). "The price must be from 0.00 to 9999.99." (от 0 до `PRICE_CENTS_MAX` центов). "The book genre is invalid." (не от 0 до 19).

Побочные эффекты. Только сообщение.

Вызывает. `libraryCheckIsbn`, `libraryCheckBookTitle`, `formatPrice` и `failf`.

Вызывается из. `libraryAddBook` и `libraryEditBook`.

### bookMatches

```cpp
static bool bookMatches(const Book *book, const BookFilter *filter)
```

Проверяет одну книгу по фильтру. Название должно содержать `filter->title` (любой фрагмент, регистр английских букв не учитывается), год должен входить в `filter->years`, цена в `filter->prices`. Эта единственная проверка лежит в основе представления, команды "удалить показанные" и удаления по критерию.

Параметры.

- `book`: проверяемая книга. Берётся взаймы, не null.
- `filter`: применённый или запрошенный фильтр. Берётся взаймы, не null. Только читается, не меняется.

Результат. true, если выполнены все три условия. Пустое название и неиспользуемые диапазоны выполняются всегда, поэтому пустой фильтр подходит любой книге.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `containsFolded` и `Range::contains`.

Вызывается из. `libraryShownBookDeleteRefusal`, `deleteBooksMatching`, `libraryCountBooksBy` и `filterBooks`.

### compareBookIndexes

```cpp
static int32_t compareBookIndexes(const Library *library, size_t left, size_t right,
								  BookSortKey key)
```

Сравнивает две книги, заданные индексами в `library->books`, по ключу сортировки. Год и цена сравниваются как числа, название как текст без учёта регистра английских букв.

Параметры.

- `library`: содержит книги. Берётся взаймы, не null.
- `left`: индекс первой книги, от 0 до `bookCount - 1`.
- `right`: индекс второй книги, в том же диапазоне. Индексы не проверяются. Вызывающий код передаёт индексы показанных строк.
- `key`: `SortByTitle`, `SortByYear` или `SortByPrice`. Любое другое значение даёт сортировку по названию.

Результат. Отрицательное число, 0 или положительное число, если левая книга стоит раньше, на равных или позже правой. Результат равен -1, 0 или 1.

Ошибки. Нет.

Побочные эффекты. Нет. Направление (по возрастанию или убыванию) применяет `libraryRefreshView`, а не эта функция.

Вызывает. `compareInt32` и `compareFolded`.

Вызывается из. `libraryRefreshView` (книги).

### libraryBookByIsbn

```cpp
const Book *libraryBookByIsbn(const Library *library, const char *isbn)
```

Находит книгу по ISBN линейным поиском от первой книги к последней.

Параметры.

- `library`: содержит книги. Берётся взаймы, не null.
- `isbn`: точный текст ISBN, сравнивается побайтно через `strcmp`. Берётся взаймы, не null. Пустой текст ничего не находит, потому что у сохранённой книги не бывает пустого ISBN.

Результат. Указатель на книгу внутри `library->books` или NULL, если книги с таким ISBN нет. Указатель вызывающему коду не принадлежит, освобождать его нельзя. Он действителен до следующего добавления или удаления, потому что удаление сдвигает следующие книги на одно место влево.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `libraryBookDeleteRefusal`, `libraryAddBook`, `libraryEditBook`, `libraryDeleteBook`, `libraryCountBooksBy`, `libraryStatistics`, `validateReaderLoan`, `checkLoaded`, `beginForm` и `drawRow`.

Пример. `libraryEditBook` находит ею сохранённую книгу и заменяет её. `beginForm` заполняет форму правки найденной книгой.

### bookHolder

```cpp
static const Reader *bookHolder(const Library *library, const char *isbn)
```

Находит читателя, у которого книга на руках, линейным поиском по читателям.

Параметры.

- `library`: содержит читателей. Берётся взаймы, не null.
- `isbn`: ISBN книги. Берётся взаймы, не null. Пустой текст всегда даёт NULL, иначе подошли бы все читатели без выдачи с пустым `loan.bookIsbn`.

Результат. Указатель на читателя, у которого `loan.bookIsbn` равен `isbn`, или NULL, если книга ни у кого не на руках. Указатель вызывающему коду не принадлежит и указывает в `library->readers`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `libraryBookDeleteRefusal`, `libraryShownBookDeleteRefusal` и `validateReaderLoan`.

### libraryBookDeleteRefusal

```cpp
const char *libraryBookDeleteRefusal(const Library *library, const char *isbn)
```

Сообщает, можно ли удалить одну книгу. Книгу, которая существует и находится у читателя, удалять нельзя. GUI спрашивает об этом до открытия вопроса об удалении, и `libraryDeleteBook` спрашивает ещё раз, так что правило живёт в одном месте.

Параметры.

- `library`: содержит книги и читателей. Берётся взаймы, не null.
- `isbn`: ISBN книги. Берётся взаймы, не null.

Результат. NULL, если удалять можно. Сюда входит и несуществующий ISBN, потому что этот случай сообщает сама `libraryDeleteBook`. Иначе фиксированный текст "Cannot delete a book that is currently borrowed." Текст является константой программы, менять и освобождать его нельзя.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `libraryBookByIsbn` и `bookHolder`.

Вызывается из. `libraryDeleteBook` и `beginDelete`.

### libraryShownBookDeleteRefusal

```cpp
const char *libraryShownBookDeleteRefusal(const Library *library, const BookFilter *filter)
```

Сообщает, можно ли удалить целый набор книг, подходящих под фильтр. Один линейный проход по книгам ищет книгу, которая подходит под фильтр и находится у читателя. Первая же такая книга отказывает всей команде, поэтому массовое удаление никогда не убирает только часть набора.

Параметры.

- `library`: содержит книги и читателей. Берётся взаймы, не null.
- `filter`: фильтр книг. Для команды Shown это применённый фильтр представления, для удаления по критерию фильтр, который строит `bookCriterion`. Берётся взаймы, не null.

Результат. NULL, если ни одна подходящая книга не выдана. Иначе фиксированный текст "Cannot delete the shown books because at least one is borrowed." Это константа, менять и освобождать её нельзя.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `bookMatches` и `bookHolder`.

Вызывается из. `libraryDeleteShown` (книги), `libraryDeleteBooksBy` и `beginDelete`.

Замечание. `libraryDeleteBooksBy` использует эту функцию для проверки, но возвращённый текст не берёт и сообщает свой: "Cannot delete the matching books because at least one is borrowed."

### libraryAddBook

```cpp
bool libraryAddBook(Library *library, const Book *book, char *error)
```

Добавляет новую книгу в конец массива после проверки её полей, того, что ISBN не занят и что массив не полон. Все проверки идут до первого изменения, поэтому отказ оставляет библиотеку как была.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `book`: новая книга. Берётся взаймы, не null. Она копируется в массив, так что у вызывающего кода остаётся его объект. ISBN должен содержать 13 цифр, название 1 до 119 байт, год от 1900 до 2027, цена от 0 до 999999 центов, жанр от 0 до 19.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если книга добавлена под индексом `bookCount` и `bookCount` вырос на 1.

Ошибки. false с сообщением `validateBookFields`, "That ISBN already exists." или "The book list is full (1000 books)." При false ничего не меняется.

Побочные эффекты. Меняет `library->books` и `bookCount`. Представления и флаг несохранённых изменений не трогает. Их обновляет вызывающий код (`guiComplete` делает и то и другое). В файл ничего не пишется.

Вызывает. `validateBookFields`, `libraryBookByIsbn` и `failf`.

Вызывается из. `submitBook`.

Пример. Диалог Add book вызывает её через `submitBook`. После успеха новая книга лежит в памяти, а строка состояния говорит "Change applied. Press Save to write the files."

### libraryEditBook

```cpp
bool libraryEditBook(Library *library, const Book *book, char *error)
```

Заменяет сохранённую книгу с тем же ISBN новыми значениями. ISBN является ключом и не меняется, поэтому выдача, ссылающаяся на эту книгу, остаётся верной.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `book`: содержит ISBN сохранённой книги и новые название, год, цену и жанр. Берётся взаймы, не null. Копируется в массив.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если запись заменена. Место в массиве не меняется.

Ошибки. false с сообщением `validateBookFields` или "The book was not found." При false ничего не меняется.

Побочные эффекты. Перезаписывает один элемент `library->books`. Представления и флаг несохранённых изменений здесь не трогаются.

Вызывает. `validateBookFields`, `libraryBookByIsbn` и `failf`.

Вызывается из. `submitBook`.

### libraryDeleteBook

```cpp
bool libraryDeleteBook(Library *library, const char *isbn, char *error)
```

Удаляет одну книгу. Книга ищется через `libraryBookByIsbn` и получает отказ, если `libraryBookDeleteRefusal` сообщает, что она у читателя. Затем ручной цикл сдвигает каждую следующую книгу на одно место влево, поэтому в массиве нет пропусков и порядок сохраняется.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `isbn`: ISBN книги. Берётся взаймы, не null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если книга удалена и `bookCount` стал на 1 меньше.

Ошибки. false с сообщением "The book was not found." или "Cannot delete a book that is currently borrowed." При false ничего не меняется.

Побочные эффекты. Сдвигает элементы `library->books` и уменьшает `bookCount`. Указатели на книги, ранее полученные из `libraryBookByIsbn`, перестают быть верными. Представления нужно обновить.

Вызывает. `libraryBookByIsbn`, `libraryBookDeleteRefusal` и `failf`.

Вызывается из. `libraryDeleteBooksBy` и `deleteRecords`.

### deleteBooksMatching

```cpp
static size_t deleteBooksMatching(Library *library, const BookFilter *filter)
```

Единственное уплотнение массива книг. Один проход копирует каждую книгу, не подходящую под `filter`, на следующее свободное место (`write`), а затем задаёт `bookCount` равным числу оставшихся. Оставшиеся книги сохраняют порядок, пропусков в массиве нет. Оба массовых удаления используют её, поэтому ведут себя одинаково.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `filter`: фильтр, книги которого уходят. Берётся взаймы, не null. Пустой фильтр подходит и удаляет все книги.

Результат. Число удалённых книг, 0 если ничего не подошло.

Ошибки. Нет. Функция не ищет выданную книгу и не отказывает фильтру, выбирающему всё. И то и другое делают вызывающие функции.

Побочные эффекты. Переписывает `library->books` и `bookCount`. После неё представления устарели.

Вызывает. `bookMatches`.

Вызывается из. `libraryDeleteShown` (книги) и `libraryDeleteBooksBy`.

### libraryDeleteShown (books)

```cpp
bool libraryDeleteShown(Library *library, const BookFilter *filter, char *error)
```

Удаляет книги, подходящие под фильтр показанных строк (команда Shown). Сначала вся команда отклоняется, если хоть одна подходящая книга выдана.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `filter`: фильтр представления, `g_app.books.filter`. Берётся взаймы, не null. Это должен быть фильтр, который показывает таблица, потому что команда удаляет то, что видит пользователь.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если подходящие книги удалены. Сюда входит и случай без подходящих книг, когда ничего не удаляется.

Ошибки. false с сообщением "Cannot delete the shown books because at least one is borrowed." При false ничего не меняется.

Побочные эффекты. Те же, что у `deleteBooksMatching`. Число удалённых не возвращается, поэтому GUI берёт число показанных строк, прочитанное до вызова.

Вызывает. `libraryShownBookDeleteRefusal`, `deleteBooksMatching` и `failf`.

Вызывается из. `deleteRecords`.

### bookCriterion

```cpp
static BookFilter bookCriterion(BookDeleteKey key, const char *text, Range range)
```

Строит фильтр, в котором задано только поле выбранного критерия, поэтому остальные поля поиска в удалении по критерию не участвуют.

Параметры.

- `key`: `BookDeleteByTitle`, `BookDeleteByYear` или `BookDeleteByPrice`. Для `BookDeleteByIsbn` и любых других значений фильтр остаётся пустым.
- `text`: текст названия для `BookDeleteByTitle`. Берётся взаймы, не null. Для других ключей не используется.
- `range`: диапазон лет или цен в центах, по значению. Используется только для `BookDeleteByYear` и `BookDeleteByPrice`.

Результат. `BookFilter` по значению.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `libraryCountBooksBy` и `libraryDeleteBooksBy`.

### bookCriterionOk

```cpp
static bool bookCriterionOk(BookDeleteKey key, const char *text, Range range, char *error)
```

Проверяет, что критерий удаления что-то говорит, чтобы удаление никогда не выбрало всю таблицу по ошибке.

Параметры.

- `key`: критерий.
- `text`: введённый текст для текстового критерия (ISBN или название). Берётся взаймы, не null.
- `range`: введённый диапазон для критерия по году или цене, по значению.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если у диапазонного критерия есть хотя бы одна граница или текстовый критерий не пуст.

Ошибки. false с сообщением "Enter at least one bound of the range." для неиспользуемого диапазона года или цены или "Enter the value that selects the records." для пустого ISBN или названия.

Побочные эффекты. Только сообщение.

Вызывает. `failf` и `Range::limited`.

Вызывается из. `libraryDeleteBooksBy`.

### libraryCountBooksBy

```cpp
size_t libraryCountBooksBy(const Library *library, BookDeleteKey key, const char *text, Range range)
```

Считает, сколько книг критерий выбирает из всей библиотеки, чтобы диалог показывал число во время ввода и до того, как что-то удалено. Критерий ISBN означает точное совпадение и даёт 0 или 1. Остальные критерии используют ту же проверку, что и поиск, поэтому название подходит по любому фрагменту.

Параметры.

- `library`: читаемая библиотека. Берётся взаймы, не null.
- `key`: критерий (`BookDeleteByIsbn`, `BookDeleteByTitle`, `BookDeleteByYear` или `BookDeleteByPrice`).
- `text`: ISBN или часть названия. Берётся взаймы, не null.
- `range`: диапазон лет или цен в центах, по значению. Неиспользуемый диапазон выбирает каждую книгу, поэтому диалог не вызывает эту функцию для пустого критерия.

Результат. Число выбранных книг, от 0 до `bookCount`.

Ошибки. Нет. Функция не проверяет критерий (это делает `bookCriterionOk`).

Побочные эффекты. Нет. Библиотека только читается.

Вызывает. `bookMatches`, `libraryBookByIsbn` и `bookCriterion`.

Вызывается из. `updateDeleteMatches`.

Пример. Для названия "ring" в библиотеке с книгами "The Ring" и "Spring" она вернёт 2.

### libraryDeleteBooksBy

```cpp
bool libraryDeleteBooksBy(Library *library, BookDeleteKey key, const char *text, Range range,
						  size_t *deleted, char *error)
```

Удаляет книги по одному названному критерию, показаны они на экране или нет. Критерий ISBN идёт через `libraryDeleteBook`. Остальные критерии строят фильтр через `bookCriterion`, отклоняют всё удаление, если хоть одна выбранная книга выдана, а иначе убирают книги через `deleteBooksMatching`.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `key`: критерий.
- `text`: ISBN или часть названия. Берётся взаймы, не null.
- `range`: диапазон лет или цен в центах, по значению.
- `deleted`: получает число удалённых книг. Не должен быть null. В начале обнуляется, поэтому после отказа равен 0.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если критерий был допустим и книги удалены. Если ни одна книга не выбрана, это не ошибка и `*deleted` равно 0.

Ошибки. false с сообщением "Enter at least one bound of the range." или "Enter the value that selects the records." (из `bookCriterionOk`), с сообщениями `libraryDeleteBook` для критерия ISBN ("The book was not found." и "Cannot delete a book that is currently borrowed.") либо с "Cannot delete the matching books because at least one is borrowed." для критерия по названию, году или цене. При false ничего не меняется.

Побочные эффекты. Те же, что у `deleteBooksMatching` или `libraryDeleteBook`. Представления и флаг несохранённых изменений не трогаются.

Вызывает. `libraryShownBookDeleteRefusal`, `libraryDeleteBook`, `deleteBooksMatching`, `bookCriterion`, `bookCriterionOk` и `failf`.

Вызывается из. `deleteByCriterion`.

Пример. Критерий названия "ring" с одним выданным совпадением даёт отказ с сообщением выше. GUI показывает его красным в строке состояния, книги остаются.

### filterBooks

```cpp
static void filterBooks(const Library *library, BookView *view)
```

Заполняет представление индексами книг, подходящих под `view->filter`, в порядке хранения.

Параметры.

- `library`: фильтруемые книги. Берётся взаймы, не null.
- `view`: заполняемое представление. Берётся взаймы, не null. Его `filter` читается, `indexes` и `count` переписываются. Поля сортировки здесь не используются.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Задаёт `view->count` и первые `count` элементов `view->indexes`. Переполнения быть не может, потому что в `indexes` есть место на `MAX_BOOKS` записей.

Вызывает. `bookMatches`.

Вызывается из. `libraryRefreshView` (книги).

### mergeRuns

```cpp
template <typename Compare> static void mergeRuns(size_t *indexes, size_t *scratch, size_t count, size_t mid, Compare compare)
```

Соединяет две отсортированные половины `indexes[0 .. mid)` и `indexes[mid .. count)` в одну отсортированную половину. Блок сначала копируется в `scratch`, затем обе половины читаются из этой копии и пишутся обратно в `indexes`, поэтому запись не может перекрыть элемент, который ещё не прочитан. При равенстве первым берётся левая половина, и именно это делает сортировку устойчивой.

Параметры.

- `indexes`: перезаписываемый блок. Берётся взаймы, не null.
- `scratch`: буфер не меньше `count` элементов, читаемая сторона слияния. Берётся взаймы, не null.
- `count`: длина блока, от 0 до 1000.
- `mid`: первый индекс правой половины, от 0 до `count`.
- `compare`: вызываемый объект, принимающий два индекса и возвращающий отрицательное число, 0 или положительное число. Передаётся по значению.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Записывает `count` элементов в `scratch` и переставляет `indexes[0 .. count)`. Стоимость это один проход на копирование и один на запись, то есть `count` чтений и `count` записей.

Вызывает. Других функций программы не вызывает.

Вызывается из. `sortIndexes`.

### sortIndexes

```cpp
template <typename Compare> static void sortIndexes(size_t *indexes, size_t count, size_t *scratch, Compare compare)
```

Устойчивая сортировка слиянием сверху вниз. Блок из одного индекса уже отсортирован, поэтому функция делит блок пополам, сортирует каждую половину тем же способом и соединяет половины через `mergeRuns`. Один и тот же шаблон сортирует индексы книг и индексы читателей. Сортировка написана вручную, стандартная сортировка библиотеки не используется.

Параметры.

- `indexes`: массив индексов записей. Берётся взаймы, не null. Элементы это индексы в библиотеке, а не записи.
- `count`: число элементов, от 0 до 1000. При 0 или 1 ничего не происходит.
- `scratch`: буфер не меньше `count` элементов, через который работает слияние. Берётся взаймы, не null. `libraryRefreshView` объявляет буфер на всё представление, и все уровни рекурсии пользуются им.
- `compare`: вызываемый объект, принимающий два индекса и возвращающий отрицательное число, 0 или положительное число. Передаётся по значению. `libraryRefreshView` передаёт лямбду, которая применяет ключ и направление сортировки.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Переставляет `indexes` и записывает `count` элементов в `scratch`. Стоимость это порядка `count` на логарифм `count` сравнений и столько же перестановок индексов при любом порядке входа; рекурсия идёт примерно на логарифм `count` уровней, то есть 10 уровней для 1000 строк. Сами записи не двигаются.

Вызывает. `sortIndexes` и `mergeRuns`.

Вызывается из. `libraryRefreshView` (книги), `libraryRefreshView` (читатели) и `sortIndexes` (рекурсия).

### libraryRefreshView (books)

```cpp
void libraryRefreshView(const Library *library, BookView *view)
```

Перестраивает то, что показывает таблица книг: `filterBooks` выбирает подходящие книги, затем `sortIndexes` упорядочивает их по `view->sortKey` и `view->descending` через локальный буфер `size_t scratch[MAX_BOOKS]`. Порядок по убыванию меняет знак сравнения, поэтому равные ключи всё равно остаются в порядке хранения.

Параметры.

- `library`: книги. Берётся взаймы, не null.
- `view`: представление книг. Берётся взаймы, не null. Его `filter`, `sortKey` и `descending` читаются, `indexes` и `count` переписываются.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Переписывает `view->indexes` и `view->count`. Библиотеку не меняет. GUI вызывает её после каждого изменения, поиска и сортировки, а также один раз после загрузки.

Вызывает. `compareBookIndexes`, `filterBooks` и `sortIndexes`.

Вызывается из. `guiComplete`, `prepareLibrary`, `runSearch` и `sortBooks`.

Пример. После `sortBooks(SortByPrice, true)` первая показанная строка это самая дорогая книга.

### libraryStatistics

```cpp
void libraryStatistics(const Library *library, LibraryStatistics *out)
```

Считает числа двух строк статистики за один проход по читателям и один проход по книгам: сколько книг выдано, их общая цена, цена всей библиотеки и средняя цена.

Параметры.

- `library`: читаемая библиотека. Берётся взаймы, не null.
- `out`: получает результат. Не должен быть null. Сначала обнуляется, поэтому от старого содержимого ничего не остаётся.

Результат. Ничего. Поля `out`: `borrowedCount` (читатели с выдачей), `borrowedCents` (сумма цен выданных книг), `totalCents` (сумма цен всех книг) и `averageCents` (`totalCents / bookCount` с округлением вниз, 0 для пустой библиотеки).

Ошибки. Нет. Выдача, чья книга отсутствует, учитывается в `borrowedCount` и ничего не добавляет к `borrowedCents`. `libraryLoad` такое состояние не допускает, поэтому оно не встречается.

Побочные эффекты. Пишет только в `*out`. Все суммы в целых центах и помещаются в `int32_t`, потому что 1000 книг по самой высокой цене дают 999 999 000.

Вызывает. `libraryBookByIsbn`.

Вызывается из. `drawStats`.

Пример. Две книги по 10.00 и 15.01 и одна выдача первой дают `borrowedCount` 1, `borrowedCents` 1000, `totalCents` 2501 и `averageCents` 1250.

### validateReaderFields

```cpp
static bool validateReaderFields(const Reader *reader, char *error)
```

Проверяет все поля одного читателя в фиксированном порядке и останавливается на первой проблеме: сначала три текста, потом выдача. У читателя без книги не должно быть дат выдачи. У читателя с книгой нужны правильный ISBN, две настоящие даты и дата возврата не раньше даты выдачи. Функция смотрит только на самого читателя. Книгу и других читателей она не ищет.

Параметры.

- `reader`: проверяемый читатель. Берётся взаймы, не null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если все поля верны.

Ошибки. В порядке проверок: "The reader code is too long." или "The reader code must not be empty." и те же два сообщения для "reader surname" и "reader name". Затем "A reader without a borrowed book must not have loan dates." "The ISBN must be 13 digits." "The date borrowed is not a valid date." "The return date is not a valid date." "The return date must not be before the date borrowed."

Побочные эффекты. Только сообщение.

Вызывает. `isEmptyDate`, `compareDate`, `isValidIsbn13`, `isValidTextField`, `failf` и `isValidDate`.

Вызывается из. `libraryAddReader` и `libraryEditReader`.

Пример. Читатель с пустым ISBN книги и датой 01.02.2026 получает отказ, потому что даты должны оставаться пустыми.

### libraryReaderByCode

```cpp
const Reader *libraryReaderByCode(const Library *library, const char *code)
```

Находит читателя по коду линейным поиском от первого читателя к последнему.

Параметры.

- `library`: содержит читателей. Берётся взаймы, не null.
- `code`: точный текст кода, сравнивается побайтно через `strcmp`. Берётся взаймы, не null.

Результат. Указатель на читателя внутри `library->readers` или NULL, если такого нет. Указатель вызывающему коду не принадлежит. Он действителен до следующего добавления или удаления читателя.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `libraryAddReader`, `libraryEditReader`, `libraryDeleteReader`, `libraryCountReadersBy`, `beginForm` и `deleteQuestion`.

### validateReaderLoan

```cpp
static bool validateReaderLoan(const Library *library, const Reader *reader, const Reader *self,
							   char *error)
```

Проверяет ту часть выдачи, которая зависит от библиотеки: книга должна существовать, и никакой другой читатель не должен её держать. Читатель может оставить книгу, которая у него уже есть, и это важно при правке.

Параметры.

- `library`: библиотека. Берётся взаймы, не null.
- `reader`: читатель, чья выдача проверяется. Берётся взаймы, не null. Пустой `loan.bookIsbn` означает отсутствие выдачи и всегда проходит.
- `self`: сохранённая запись этого же читателя при правке или NULL при добавлении. Найденный держатель книги принимается, если это эта запись (сравнение указателей).
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если выдача допустима.

Ошибки. false с сообщением "The borrowed book does not exist." или "That book is already borrowed by another reader."

Побочные эффекты. Только сообщение.

Вызывает. `libraryBookByIsbn`, `bookHolder` и `failf`.

Вызывается из. `libraryAddReader` и `libraryEditReader`.

### libraryAddReader

```cpp
bool libraryAddReader(Library *library, const Reader *reader, char *error)
```

Добавляет нового читателя в конец массива после проверки полей, того, что код не занят, выдачи и того, что массив не полон. Все проверки идут до первого изменения.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `reader`: новый читатель. Берётся взаймы, не null. Копируется в массив. Код содержит от 1 до 7 байт, фамилия и имя от 1 до 39 байт каждое, выдача пуста или допустима.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если читатель добавлен под индексом `readerCount` и `readerCount` вырос на 1.

Ошибки. false с сообщением `validateReaderFields`, "That reader code already exists.", сообщениями `validateReaderLoan` или "The reader list is full (1000 readers)." При false ничего не меняется.

Побочные эффекты. Меняет `library->readers` и `readerCount`. Представления и флаг несохранённых изменений здесь не трогаются. В файл ничего не пишется.

Вызывает. `validateReaderFields`, `libraryReaderByCode`, `validateReaderLoan` и `failf`.

Вызывается из. `submitReader`.

### libraryEditReader

```cpp
bool libraryEditReader(Library *library, const Reader *reader, char *error)
```

Заменяет сохранённого читателя с тем же кодом новыми значениями. Код является ключом и не меняется. Выдача может меняться, так книгу выдают и принимают обратно.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `reader`: содержит код сохранённого читателя и новые фамилию, имя и выдачу. Берётся взаймы, не null. Копируется в массив.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если запись заменена. Место в массиве не меняется.

Ошибки. false с сообщением `validateReaderFields`, "The reader was not found." или сообщениями `validateReaderLoan`. При false ничего не меняется.

Побочные эффекты. Перезаписывает один элемент `library->readers`. Представления и флаг несохранённых изменений здесь не трогаются.

Вызывает. `validateReaderFields`, `libraryReaderByCode`, `validateReaderLoan` и `failf`.

Вызывается из. `submitReader`.

Пример. Правка читателя с очисткой ISBN книги и обеих дат принимает книгу обратно. Статистика после этого показывает на одну выдачу меньше.

### libraryDeleteReader

```cpp
bool libraryDeleteReader(Library *library, const char *code, char *error)
```

Удаляет одного читателя. Ручной цикл сдвигает каждого следующего читателя на одно место влево, поэтому в массиве нет пропусков и порядок сохраняется. Читателя с выдачей удалять можно. Книга после этого свободна, потому что выдача хранится только в записи читателя.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `code`: код читателя. Берётся взаймы, не null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если читатель удалён и `readerCount` стал на 1 меньше.

Ошибки. false с сообщением "The reader was not found." При false ничего не меняется.

Побочные эффекты. Сдвигает элементы `library->readers` и уменьшает `readerCount`. Указатели на читателей, полученные ранее, перестают быть верными. Представления нужно обновить.

Вызывает. `libraryReaderByCode` и `failf`.

Вызывается из. `libraryDeleteReadersBy` и `deleteRecords`.

### readerMatches

```cpp
static bool readerMatches(const Reader *reader, const ReaderFilter *filter)
```

Проверяет одного читателя по фильтру. Фамилия и имя должны содержать тексты фильтра (любой фрагмент, регистр английских букв не учитывается), а дата выдачи должна входить в диапазон дат. Когда диапазон дат ограничен, читатель без выдачи не подходит, иначе пустая дата прошла бы диапазон с одной верхней границей.

Параметры.

- `reader`: проверяемый читатель. Берётся взаймы, не null.
- `filter`: применённый или запрошенный фильтр. Берётся взаймы, не null. Только читается, не меняется.

Результат. true, если выполнены все условия. Пустой фильтр подходит любому читателю.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isEmptyDate`, `containsFolded`, `DateRange::limited` и `DateRange::contains`.

Вызывается из. `deleteReadersMatching`, `libraryCountReadersBy` и `filterReaders`.

### deleteReadersMatching

```cpp
static size_t deleteReadersMatching(Library *library, const ReaderFilter *filter)
```

Единственное уплотнение массива читателей. Работает как `deleteBooksMatching`: один проход оставляет читателей, не подходящих под фильтр, и задаёт `readerCount` равным числу оставшихся.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `filter`: фильтр, читатели которого уходят. Берётся взаймы, не null. Пустой фильтр удаляет всех читателей.

Результат. Число удалённых читателей, 0 если ничего не подошло.

Ошибки. Нет.

Побочные эффекты. Переписывает `library->readers` и `readerCount`. После неё представления устарели. Выдачи удалённых читателей исчезают вместе с ними.

Вызывает. `readerMatches`.

Вызывается из. `libraryDeleteShown` (читатели) и `libraryDeleteReadersBy`.

### libraryDeleteShown (readers)

```cpp
bool libraryDeleteShown(Library *library, const ReaderFilter *filter, char *)
```

Удаляет читателей, подходящих под фильтр показанных строк (команда Shown). Читателям отказа не бывает. Удаление освобождает их книги.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `filter`: фильтр представления, `g_app.readers.filter`. Берётся взаймы, не null.
- `error`: не используется. В определении у параметра нет имени, потому что вызов не может завершиться ошибкой. Он нужен, чтобы обе перегрузки имели одинаковый вид.

Результат. Всегда true.

Ошибки. Нет.

Побочные эффекты. Те же, что у `deleteReadersMatching`. Число удалённых не возвращается.

Вызывает. `deleteReadersMatching`.

Вызывается из. `deleteRecords`.

### readerCriterion

```cpp
static ReaderFilter readerCriterion(ReaderDeleteKey key, const char *text, DateRange range)
```

Строит фильтр, в котором задано только поле выбранного критерия, поэтому остальные поля поиска в удалении по критерию не участвуют.

Параметры.

- `key`: `ReaderDeleteBySurname`, `ReaderDeleteByName` или `ReaderDeleteByBorrowed`. Для `ReaderDeleteByCode` и любых других значений фильтр остаётся пустым.
- `text`: фамилия или часть имени. Берётся взаймы, не null. Для других ключей не используется.
- `range`: диапазон даты выдачи, по значению. Используется только для `ReaderDeleteByBorrowed`.

Результат. `ReaderFilter` по значению.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `libraryCountReadersBy` и `libraryDeleteReadersBy`.

### readerCriterionOk

```cpp
static bool readerCriterionOk(ReaderDeleteKey key, const char *text, DateRange range, char *error)
```

Проверяет, что критерий удаления что-то говорит, чтобы удаление никогда не выбрало всю таблицу по ошибке.

Параметры.

- `key`: критерий.
- `text`: введённый текст для текстового критерия (код, фамилия или имя). Берётся взаймы, не null.
- `range`: введённый диапазон для критерия по дате выдачи, по значению.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если у диапазона даты выдачи есть хотя бы одна граница или текстовый критерий не пуст.

Ошибки. false с сообщением "Enter at least one bound of the range." для неиспользуемого диапазона дат или "Enter the value that selects the records." для пустого кода, фамилии или имени.

Побочные эффекты. Только сообщение.

Вызывает. `failf` и `DateRange::limited`.

Вызывается из. `libraryDeleteReadersBy`.

### libraryCountReadersBy

```cpp
size_t libraryCountReadersBy(const Library *library, ReaderDeleteKey key, const char *text,
							 DateRange range)
```

Считает, сколько читателей критерий выбирает из всей библиотеки, чтобы диалог показывал число во время ввода. Критерий кода означает точное совпадение и даёт 0 или 1. Остальные критерии используют ту же проверку, что и поиск.

Параметры.

- `library`: читаемая библиотека. Берётся взаймы, не null.
- `key`: критерий (`ReaderDeleteByCode`, `ReaderDeleteBySurname`, `ReaderDeleteByName` или `ReaderDeleteByBorrowed`).
- `text`: код, часть фамилии или часть имени. Берётся взаймы, не null.
- `range`: диапазон даты выдачи, по значению. Ограниченный диапазон не выбирает читателей без выдачи.

Результат. Число выбранных читателей, от 0 до `readerCount`.

Ошибки. Нет. Критерий здесь не проверяется (это делает `readerCriterionOk`).

Побочные эффекты. Нет.

Вызывает. `libraryReaderByCode`, `readerMatches` и `readerCriterion`.

Вызывается из. `updateDeleteMatches`.

### libraryDeleteReadersBy

```cpp
bool libraryDeleteReadersBy(Library *library, ReaderDeleteKey key, const char *text,
							DateRange range, size_t *deleted, char *error)
```

Удаляет читателей по одному названному критерию, показаны они на экране или нет. Критерий кода идёт через `libraryDeleteReader`. Остальные критерии строят фильтр через `readerCriterion` и убирают подходящих читателей через `deleteReadersMatching`. Читателям отказа не бывает.

Параметры.

- `library`: изменяемая библиотека. Берётся взаймы, не null.
- `key`: критерий.
- `text`: код, часть фамилии или часть имени. Берётся взаймы, не null.
- `range`: диапазон даты выдачи, по значению.
- `deleted`: получает число удалённых читателей. Не должен быть null. В начале обнуляется.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если критерий был допустим и читатели удалены. Если никто не выбран, это не ошибка и `*deleted` равно 0.

Ошибки. false с сообщением "Enter at least one bound of the range." или "Enter the value that selects the records." (из `readerCriterionOk`) либо с "The reader was not found." для критерия кода. При false ничего не меняется.

Побочные эффекты. Те же, что у `deleteReadersMatching` или `libraryDeleteReader`. Представления и флаг несохранённых изменений не трогаются.

Вызывает. `libraryDeleteReader`, `deleteReadersMatching`, `readerCriterion` и `readerCriterionOk`.

Вызывается из. `deleteByCriterion`.

### filterReaders

```cpp
static void filterReaders(const Library *library, ReaderView *view)
```

Заполняет представление индексами читателей, подходящих под `view->filter`, в порядке хранения.

Параметры.

- `library`: фильтруемые читатели. Берётся взаймы, не null.
- `view`: заполняемое представление. Берётся взаймы, не null. Его `filter` читается, `indexes` и `count` переписываются.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Задаёт `view->count` и первые `count` элементов `view->indexes`.

Вызывает. `readerMatches`.

Вызывается из. `libraryRefreshView` (читатели).

### compareReaderIndexes

```cpp
static int32_t compareReaderIndexes(const Library *library, size_t left, size_t right,
									ReaderSortKey key)
```

Сравнивает двух читателей, заданных индексами в `library->readers`, по ключу сортировки. Фамилия и имя сравниваются как текст без учёта регистра английских букв, дата выдачи через `compareDate`.

Параметры.

- `library`: содержит читателей. Берётся взаймы, не null.
- `left`: индекс первого читателя, от 0 до `readerCount - 1`.
- `right`: индекс второго читателя, в том же диапазоне. Индексы не проверяются.
- `key`: `ReaderSortBySurname`, `ReaderSortByName` или `ReaderSortByDateBorrowed`. Любое другое значение даёт сортировку по фамилии.

Результат. Отрицательное число, 0 или положительное число, если левый читатель стоит раньше, на равных или позже правого. У читателей без выдачи пустая дата, которая стоит раньше любой настоящей.

Ошибки. Нет.

Побочные эффекты. Нет. Направление применяет `libraryRefreshView`.

Вызывает. `compareDate` и `compareFolded`.

Вызывается из. `libraryRefreshView` (читатели).

### libraryRefreshView (readers)

```cpp
void libraryRefreshView(const Library *library, ReaderView *view)
```

Перестраивает то, что показывает таблица читателей: `filterReaders` выбирает подходящих читателей, затем `sortIndexes` упорядочивает их по `view->sortKey` и `view->descending` через локальный буфер `size_t scratch[MAX_READERS]`.

Параметры.

- `library`: читатели. Берётся взаймы, не null.
- `view`: представление читателей. Берётся взаймы, не null. Его `filter`, `sortKey` и `descending` читаются, `indexes` и `count` переписываются.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Переписывает `view->indexes` и `view->count`. Библиотеку не меняет.

Вызывает. `sortIndexes`, `filterReaders` и `compareReaderIndexes`.

Вызывается из. `guiComplete`, `prepareLibrary`, `runSearch` и `sortReaders`.

## src/core/textUtils.h

Объявляет вспомогательные функции для текста, чисел, цен, дат и сообщений. Их тела находятся в `textUtils.cpp`.
Парсеры оставляют свой результат без изменений, когда возвращают false.

## src/core/textUtils.cpp

Написанные вручную вспомогательные функции для текста, чисел, цен и дат, используемые ядром и графическим интерфейсом. Парсеры
принимают только точные формы ввода программы. Регистр букв преобразуется только для английских букв.
Константы календаря (`MONTH_DAYS` и периоды високосных лет) определены локально в этом файле.

### format

```cpp
std::string format(const char *fmt, ...)
```

Форматирует текст как `printf` и возвращает его в виде `std::string`. Нужна для сообщений состояния, заголовков окон и текстов вопросов GUI.

Параметры.

- `fmt`: формат в стиле `printf`. Берётся взаймы, не null. Он должен соответствовать следующим аргументам, компилятор здесь этого не проверяет.
- `...`: значения для формата.

Результат. Отформатированный текст в новой строке, которой владеет вызывающий код. Текст обрезается на 511 байтах, потому что используется локальный буфер на 512 байт.

Ошибки. Нет. Слишком длинный результат обрезается без сообщения. Все тексты программы намного короче.

Побочные эффекты. Нет. Используется только локальный буфер.

Вызывает. Других функций программы не вызывает.

Вызывается из. `formatPrice`, `formatDate`, `setCountStatus`, `saveFiles`, `drawPaneMenu`, `runSearch`, `deleteQuestion`, `drawToolbar` и `guiRecordsDrawDialogs`.

Пример. `format("Showing %zu of %zu %s.", 3, 10, "books")` даёт "Showing 3 of 10 books."

### isDigit

```cpp
bool isDigit(char c)
```

Сообщает, является ли символ цифрой ASCII от 0 до 9. Сначала символ приводится к `unsigned char`, поэтому отрицательное значение `char` безопасно.

Параметры.

- `c`: проверяемый символ.

Результат. true для '0' до '9', иначе false.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `isValidIsbn13` и `parseDigits`.

### foldAscii

```cpp
static int foldAscii(char c)
```

Приводит один символ к нижнему регистру для сравнения. Меняются только английские буквы, потому что `tolower` работает с одним байтом, а программа сама не задаёт локаль. Остальные байты, например байты буквы с диакритикой в UTF-8, остаются как есть.

Параметры.

- `c`: приводимый символ.

Результат. Строчная буква или то же значение для любого другого символа, в виде `int`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `compareFolded` и `containsFolded`.

### parseDigits

```cpp
static const char *parseDigits(const char *text, int32_t *value)
```

Читает беззнаковую последовательность цифр в начале текста через `std::from_chars`. Это общий первый шаг `parseIntText` и `parsePrice`.

Параметры.

- `text`: текст с NUL. Берётся взаймы, не null. Первый символ должен быть цифрой, поэтому знак, пробел и пустой текст отклоняются.
- `value`: получает число. Не должен быть null. Функция может записать его даже при неудаче (например для "-5"), поэтому вызывающие функции берут локальную переменную.

Результат. Указатель на первый символ после цифр внутри `text` или NULL, если цифр нет или число не помещается в `int32_t`. Ведущие нули допустимы, "007" даёт 7.

Ошибки. Нет. Единственный сигнал это NULL.

Побочные эффекты. Может записать `*value`.

Вызывает. `isDigit`.

Вызывается из. `parseIntText` и `parsePrice`.

### parseIntText

```cpp
bool parseIntText(const char *text, int32_t *value)
```

Читает целое число из введённого пользователем текста, например год. Принимаются только цифры, поэтому нет знака, пробела и дробной части. Весь текст должен быть использован.

Параметры.

- `text`: введённый текст. Берётся взаймы, не null.
- `value`: получает число только при успехе. Не должен быть null.

Результат. true, если текст это одна или несколько цифр, помещающихся в `int32_t`. false для пустого текста, текста с любым другим символом и слишком большого числа. При false `*value` не меняется.

Ошибки. Нет. Вызывающие функции (`bookFilter`, `deleteBounds` и `submitBook`) составляют свои сообщения.

Побочные эффекты. Пишет `*value` только при успехе.

Вызывает. `parseDigits`.

Вызывается из. `submitBook` и `parseBounds` (через аргумент `parse`, который передают `bookFilter` и `deleteBounds`).

Пример. "2020" даёт 2020. "20x", "-1", " 5" и "" отклоняются.

### formatPrice

```cpp
std::string formatPrice(int32_t cents)
```

Записывает цену в центах как евро с двумя знаками после точки, без знака валюты. Цена 1234 становится "12.34". Надпись " EUR" добавляет сам GUI.

Параметры.

- `cents`: цена в целых центах. Допустимый диапазон 0 до 999999, но функция форматирует и большие суммы, например общую стоимость библиотеки, до `INT32_MAX`. Отрицательные значения для неё не предназначены.

Результат. Новая строка, которой владеет вызывающий код, например "0.05" или "9999.99".

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `format`.

Вызывается из. `validateBookFields`, `checkLoaded`, `drawStats`, `beginForm` и `drawRow`.

Пример. `formatPrice(5)` даёт "0.05". `formatPrice(999999000)` даёт "9999990.00".

### parsePrice

```cpp
bool parsePrice(const char *text, int32_t *cents)
```

Читает цену, введённую в евро, и даёт целые центы. Допустимые формы: `12`, `12.5` и `12.50`. Один знак после точки означает десятые, поэтому "12.5" это 1250 центов. Ни знака, ни запятой, ни пробела, не больше двух знаков после точки. Верхний предел 9999.99 здесь не проверяется, его проверяет проверка книги.

Параметры.

- `text`: введённый текст. Берётся взаймы, не null.
- `cents`: получает цену в центах только при успехе. Не должен быть null.

Результат. true, если текст имеет допустимую форму и результат помещается в `int32_t`. false для пустого текста, "12." (точка без знаков), ".5", "12.345", "1,5" и слишком большого числа. При false `*cents` не меняется.

Ошибки. Нет. Вызывающие функции составляют свои сообщения.

Побочные эффекты. Пишет `*cents` только при успехе.

Вызывает. `parseDigits`.

Вызывается из. `submitBook` и `parseBounds` (через аргумент `parse`, который передают `bookFilter` и `deleteBounds`).

Пример. "0.05" даёт 5. "12.5" даёт 1250. "12" даёт 1200.

### compareInt32

```cpp
int32_t compareInt32(int32_t left, int32_t right)
```

Сравнивает два целых числа и возвращает -1, 0 или 1. Вычитание не используется, поэтому переполнения нет ни для какой пары значений.

Параметры.

- `left`: первое число.
- `right`: второе число.

Результат. -1, если `left` меньше, 0 при равенстве и 1, если `left` больше.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `compareBookIndexes` и `compareFolded`.

### compareFolded

```cpp
int32_t compareFolded(const char *left, const char *right)
```

Сравнивает два текста побайтно после приведения английских букв к нижнему регистру. Одинаковые буквы разного регистра равны, поэтому "apple" и "Apple" сравниваются как 0. Остальные байты сравниваются по значению.

Параметры.

- `left`: первый текст. Берётся взаймы, не null. Должен оканчиваться NUL.
- `right`: второй текст. Берётся взаймы, не null. Должен оканчиваться NUL. Цикл останавливается на NUL у `left`, поэтому сохранённые записи проверяются при загрузке на наличие NUL.

Результат. Отрицательное число, 0 или положительное число (-1, 0 или 1), если `left` стоит раньше, на равных или позже `right`. Более короткий текст, являющийся началом длинного, идёт первым.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `foldAscii` и `compareInt32`.

Вызывается из. `compareBookIndexes` и `compareReaderIndexes`.

### containsFolded

```cpp
bool containsFolded(const char *text, const char *pattern)
```

Сообщает, содержит ли текст образец как подстроку, без учёта регистра английских букв. Это проверка каждого текстового поиска и критериев по названию, фамилии и имени. Поиск это обычный цикл без библиотечных функций.

Параметры.

- `text`: текст, в котором ищут. Берётся взаймы, не null. Должен оканчиваться NUL.
- `pattern`: искомая часть. Берётся взаймы, не null. Должна оканчиваться NUL. Пустой образец подходит любому тексту.

Результат. true, если образец встречается в тексте в любом месте.

Ошибки. Нет.

Побочные эффекты. Нет. Цикл никогда не читает за NUL у `text`.

Вызывает. `foldAscii`.

Вызывается из. `bookMatches` и `readerMatches`.

Пример. `containsFolded("The Ring", "ring")` даёт true. `containsFolded("The Ring", "rings")` даёт false.

### pluralWord

```cpp
const char *pluralWord(size_t count, const char *singular, const char *plural)
```

Выбирает слово в единственном или множественном числе для счётчика в сообщениях вроде "1 book" и "2 books".

Параметры.

- `count`: число предметов.
- `singular`: слово для ровно 1. Берётся взаймы, не null.
- `plural`: слово для любого другого числа, включая 0. Берётся взаймы, не null.

Результат. `singular`, если `count` равен 1, иначе `plural`. Указатель это один из двух аргументов. Вызывающему коду он не принадлежит.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `setCountStatus`, `runSearch`, `deleteQuestion`, `drawDeleteByForm` и `guiRecordsDrawDialogs`.

### failf

```cpp
bool failf(char *error, const char *format, ...)
```

Записывает отформатированное сообщение в буфер ошибки и возвращает false. Проверка может закончиться строкой `return failf(error, ...)`, которая задаёт сообщение и даёт результат false в одной строке.

Параметры.

- `error`: буфер вызывающего кода на `ERROR_CAPACITY` (256) байт или null. При null ничего не пишется.
- `format`: формат в стиле `printf`. Берётся взаймы, не null.
- `...`: значения для формата.

Результат. Всегда false.

Ошибки. Нет. Сообщение длиннее 255 байт обрезается и всё равно оканчивается NUL.

Побочные эффекты. Перезаписывает буфер. Каждое сообщение об ошибке ядра пишется здесь.

Вызывает. Других функций программы не вызывает.

Вызывается из. `isValidTextField`, `libraryCheckIsbn`, `validateBookFields`, `libraryAddBook`, `libraryEditBook`, `libraryDeleteBook`, `libraryDeleteShown` (книги), `bookCriterionOk`, `libraryDeleteBooksBy`, `validateReaderFields`, `validateReaderLoan`, `libraryAddReader`, `libraryEditReader`, `libraryDeleteReader`, `readerCriterionOk`, `readRecords`, `readTable`, `writeTable`, `writeJournal`, `recoverJournal`, `checkLoaded`, `libraryLoad`, `librarySave`, `parseBounds`, `parseDates`, `copyFormText`, `submitBook`, `submitReader` и `deleteByCriterion`.

Пример. `failf(error, "The %s is too long.", "book title")` оставляет в `error` текст "The book title is too long."

### isLeapYear

```cpp
static bool isLeapYear(int32_t year)
```

Сообщает, високосный ли год в григорианском календаре: делится на 4 и не делится на 100 или делится на 400.

Параметры.

- `year`: год, любое `int32_t`.

Результат. true для високосного года. 2000 и 2024 високосные, 1900 и 2026 нет.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `monthDays`.

### monthDays

```cpp
static int32_t monthDays(int32_t year, int32_t month)
```

Даёт число дней месяца по таблице `MONTH_DAYS` и один лишний день для февраля високосного года.

Параметры.

- `year`: год, нужен только для февраля.
- `month`: месяц, от 1 до 12. Значение здесь не проверяется, потому что это индекс таблицы. `isValidDate` проверяет диапазон до вызова этой функции.

Результат. От 28 до 31 дня.

Ошибки. Нет. Месяц вне диапазона от 1 до 12 дал бы чтение за пределами таблицы, поэтому единственный вызывающий код проверяет его заранее.

Побочные эффекты. Нет.

Вызывает. `isLeapYear`.

Вызывается из. `isValidDate`.

### isValidDate

```cpp
bool isValidDate(Date date)
```

Сообщает, является ли дата настоящей календарной датой между `YEAR_MIN` (1900) и `YEAR_MAX` (9999). Пустая дата некорректна, вызывающий код обрабатывает её отдельно.

Параметры.

- `date`: проверяемая дата, по значению.

Результат. true, если год от 1900 до 9999, месяц от 1 до 12, а день от 1 до числа дней этого месяца.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `monthDays`.

Вызывается из. `validateReaderFields`, `parseDate` и `checkLoaded`.

Пример. 29.02.2024 корректна. 29.02.2026 и 31.04.2026 нет.

### parseDate

```cpp
bool parseDate(const char *text, Date *date)
```

Читает дату, введённую как `DD.MM.YYYY`. Формат точный: 10 символов, две цифры, точка, две цифры, точка и четыре цифры, с ведущими нулями. Результат должен быть настоящей датой от 1900 до 9999.

Параметры.

- `text`: введённый текст. Берётся взаймы, не null.
- `date`: получает дату только при успехе. Не должен быть null.

Результат. true, если текст имеет точную форму и `isValidDate` принимает дату. false для другой длины, других разделителей, нецифры, несуществующего дня и года вне диапазона. При false `*date` не меняется.

Ошибки. Нет. Вызывающие функции составляют своё сообщение ("Enter a valid date as DD.MM.YYYY." или "The date borrowed is not a valid date.").

Побочные эффекты. Пишет `*date` только при успехе.

Вызывает. `isValidDate`.

Вызывается из. `parseDates` и `submitReader`.

Пример. "05.03.2026" принимается. "5.3.2026", "2026-03-05" и "31.02.2026" отклоняются.

### formatDate

```cpp
std::string formatDate(Date date)
```

Записывает дату как `DD.MM.YYYY` с ведущими нулями или словом "none" для пустой даты.

Параметры.

- `date`: записываемая дата, по значению. Не проверяется.

Результат. Новая строка, которой владеет вызывающий код: "05.03.2026" или "none".

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isEmptyDate` и `format`.

Вызывается из. `formDate` и `drawRow`.

## src/core/fileStorage.h

Объявляет чтение и запись файлов данных, отдельно от правил записей из `library.h`. Файл содержит 17
строк, включает `library.h` и защищён `FILE_STORAGE_H`. Реализации находятся в `fileStorage.cpp`,
который сначала включает этот заголовок, и
описаны там.

```cpp
enum RecoveryNote { RecoveryNone = 0, RecoveryFinished = 1, RecoveryDiscarded = 2 };
bool libraryLoad(Library *library, const char *directory, RecoveryNote *note, char *error);
bool librarySave(const Library *library, const char *directory, int *replaced, char *error);
void libraryDropSave(const char *directory);
```

`RecoveryNote` сообщает, что сделал `libraryLoad` с найденным журналом. Поля `note` и `replaced`
могут быть null. Только эти три функции открывают файл данных, поэтому `library.cpp` никогда не
обращается к диску.

## src/core/fileStorage.cpp

Тело модуля хранения, объявленного в `fileStorage.h`, который этот файл включает первым.
Читает и записывает `books.bin` и `readers.bin` через журнал повтора `library.journal`.
Формат файла описан выше в разделе "Формат двоичного файла". Здесь определены `FileHeader`
и `JournalHeader`. Одинаковые шаблонные функции обрабатывают оба типа записей.

### crc32Update

```cpp
static uint32_t crc32Update(uint32_t crc, const void *data, size_t size)
```

Считает или продолжает CRC-32 (обычную контрольную сумму с отражённым полиномом 0xEDB88320) по блоку байт, по одному биту. Журнал использует её, чтобы заметить обрезанный или повреждённый файл. Результат можно передать обратно как `crc` для следующего блока, так что одна сумма может покрывать несколько отдельных блоков.

Параметры.

- `crc`: текущее значение. Для первого блока 0, далее результат предыдущего вызова.
- `data`: байты. Берутся взаймы. При `size` равном 0 может быть любым указателем.
- `size`: число байт, 0 или больше. При 0 результат равен `crc` без изменений.

Результат. Новое текущее значение CRC-32 типа `uint32_t`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `journalCrc32`.

Пример. `crc32Update(0, "123456789", 9)` даёт 0xCBF43926. То же значение даёт `crc32Update(crc32Update(0, "1234", 4), "56789", 5)`.

### journalCrc32

```cpp
static uint32_t journalCrc32(const JournalHeader &header, const Book *books, const Reader *readers)
```

Считает контрольную сумму, которая хранится в журнале: первые 24 байта заголовка (всё до поля `crc32`), затем все книги, затем всех читателей. Её вызывают и запись, и чтение журнала, поэтому две стороны не могут разойтись.

Параметры.

- `header`: заголовок журнала, по ссылке. Учитываются `magic`, размеры и счётчики. Собственное поле `crc32` пропускается. Счётчики говорят, сколько записей следует дальше.
- `books`: первая книга, за ней не меньше `header.bookCount` книг. Берётся взаймы. При нулевом счётчике может быть любым указателем.
- `readers`: первый читатель, за ним не меньше `header.readerCount` читателей. Берётся взаймы.

Результат. CRC-32 типа `uint32_t`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `crc32Update`.

Вызывается из. `writeJournal` и `readValidJournal`.

### openBinaryWrite

```cpp
static FILE *openBinaryWrite(const fs::path &path)
```

Открывает файл для двоичной записи и очищает его, если он есть. В Windows вызывает `_wfopen` с широким текстом пути, поэтому имя папки с нелатинскими буквами работает. В остальных системах вызывает `fopen` с режимом "wb".

Параметры.

- `path`: создаваемый или перезаписываемый файл. Берётся взаймы.

Результат. Открытый `FILE *`, который вызывающий код обязан закрыть через `fclose`, либо NULL, если файл открыть нельзя. Причина не сообщается. Вызывающие функции пишут "Cannot open ..."

Ошибки. Нет.

Побочные эффекты. Создаёт файл или обнуляет его.

Вызывает. Других функций программы не вызывает.

Вызывается из. `writeTable` и `writeJournal`.

### writeAll

```cpp
static bool writeAll(FILE *file, const void *data, size_t size)
```

Записывает блок байт в открытый файл одним вызовом `fwrite`.

Параметры.

- `file`: открытый файл. Берётся взаймы, не null.
- `data`: байты. Берутся взаймы. При `size` равном 0 может быть любым указателем.
- `size`: число байт. При 0 ничего не пишется, так сохраняется пустая таблица.

Результат. true, если все байты записаны или `size` равен 0, false, если `fwrite` не записал блок целиком.

Ошибки. Нет.

Побочные эффекты. Добавляет данные в буферизованный файл. На диске они оказываются только после `syncFile`.

Вызывает. Других функций программы не вызывает.

Вызывается из. `writeTable` и `writeJournal`.

### syncFile

```cpp
static bool syncFile(FILE *file)
```

Принудительно переносит данные открытого файла на диск. Сначала сбрасывает буфер потока через `fflush`, затем просит систему зафиксировать файл: `_commit` в Windows и `fsync` в остальных системах. Без этого отключение питания могло бы оставить файл, который выглядит целым, но пуст.

Параметры.

- `file`: открытый файл. Берётся взаймы, не null.

Результат. true, если оба шага удались.

Ошибки. Нет. Вызывающие функции сообщают "Cannot write ..."

Побочные эффекты. Ввод и вывод на диск. Файл остаётся открытым.

Вызывает. Других функций программы не вызывает.

Вызывается из. `writeTable` и `writeJournal`.

### tempPathFor

```cpp
static fs::path tempPathFor(const fs::path &path)
```

Строит имя временного файла рядом с файлом данных, добавляя ".tmp", например `data/books.bin` превращается в `data/books.bin.tmp`. Таблица сначала пишется туда, а потом переименовывается поверх настоящего файла.

Параметры.

- `path`: путь итогового файла. Берётся взаймы.

Результат. Временный путь в новом `fs::path`.

Ошибки. Нет.

Побочные эффекты. Нет. Ни один файл не затрагивается.

Вызывает. Других функций программы не вызывает.

Вызывается из. `writeTable`, `recoverJournal`, `librarySave` и `libraryDropSave`.

### removeQuietly

```cpp
static void removeQuietly(const fs::path &path)
```

Удаляет файл и игнорирует любые проблемы, в том числе отсутствие файла. Нужна для очистки, где сбой не должен скрыть настоящую ошибку.

Параметры.

- `path`: удаляемый файл. Берётся взаймы.

Результат. Ничего.

Ошибки. Нет. Код ошибки `fs::remove` отбрасывается намеренно.

Побочные эффекты. Удаляет файл, если он существует.

Вызывает. Других функций программы не вызывает.

Вызывается из. `writeTable`, `writeJournal`, `recoverJournal`, `librarySave` и `libraryDropSave`.

### syncDirectory

```cpp
static void syncDirectory(const fs::path &folder)
```

Делает изменения папки (новые имена, переименования и удаления) долговечными в Linux и похожих системах: открывает папку и вызывает для неё `fsync`. В Windows ничего не делает.

Параметры.

- `folder`: папка данных. Берётся взаймы. Пустой путь означает текущую папку ".".

Результат. Ничего.

Ошибки. Нет. Если папку открыть нельзя, функция молча возвращается, а результат `fsync` игнорируется.

Побочные эффекты. Ввод и вывод на диск в Linux. В Windows нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `writeTable`, `recoverJournal`, `librarySave` и `libraryDropSave`.

### readRecords

```cpp
template <typename Rec>
static bool readRecords(std::istream &file, const char *name, Rec *records, int32_t count,
						char *error)
```

Читает `count` записей фиксированного размера из открытого файла в массив, по одному вызову `read` на запись. Это шаблон, он обслуживает и `Book`, и `Reader`.

Параметры.

- `file`: открытый поток, стоящий сразу после заголовка. Берётся взаймы.
- `name`: имя файла для сообщения. Берётся взаймы.
- `records`: заполняемый массив. В нём должно быть место для `count` записей. Берётся взаймы.
- `count`: сколько записей читать, от 0 до ёмкости таблицы. Вызывающий код уже проверил его по заголовку и длине файла.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если все записи прочитаны.

Ошибки. false с сообщением "Cannot read <name> record <n>.", где n считается с 1. Записи, прочитанные до сбоя, остаются в массиве.

Побочные эффекты. Сдвигает позицию потока и перезаписывает `records`.

Вызывает. `failf`.

Вызывается из. `readTable`.

### readTable

```cpp
template <typename Rec>
static bool readTable(const fs::path &path, Rec *records, size_t *count, size_t capacity,
					  char *error)
```

Читает один файл данных (`books.bin` или `readers.bin`) в массив после проверки заголовка и точной длины файла. Восемь байт `reserved` в заголовке не проверяются. Шаблон для обоих типов записей.

Параметры.

- `path`: файл данных. Берётся взаймы.
- `records`: заполняемый массив с местом на `capacity` записей. Берётся взаймы.
- `count`: получает число записей только при успехе. Не должен быть null.
- `capacity`: наибольшее допустимое число записей, `MAX_BOOKS` или `MAX_READERS` (1000).
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если файл прочитан полностью.

Ошибки. В порядке проверок, где `<file>` означает текст пути: "Cannot open <file>." (не удалось узнать размер или открыть), "The file is too short: <file>." (меньше 16 байт), "The file header is invalid: <file>." (размер записи не 148 и не 128 либо счётчик меньше 0 или больше ёмкости), "The file length does not match the header: <file>." (длина не равна 16 + число записей x размер записи) и "Cannot read <file> record <n>." При false `*count` не меняется, а `records` может быть заполнен частично.

Побочные эффекты. Читает файл. Ничего не пишется.

Вызывает. `failf` и `readRecords`.

Вызывается из. `libraryLoad`.

### writeTable

```cpp
template <typename Rec>
static bool writeTable(const fs::path &path, const Rec *records, size_t count, const char *prefix,
					   char *error)
```

Безопасно записывает один файл данных. Таблица попадает в `<path>.tmp` (заголовок 16 байт, затем записи), сбрасывается на диск, после чего временный файл переименовывается поверх настоящего. Поскольку переименование заменяет старый файл за один шаг, в папке видна либо старая таблица, либо новая. Шаблон для обоих типов записей.

Параметры.

- `path`: итоговый файл данных, `books.bin` или `readers.bin` вместе с папкой. Берётся взаймы.
- `records`: записываемый массив. Берётся взаймы. При `count` равном 0 может быть любым указателем.
- `count`: число записей, от 0 до 1000. Попадает в заголовок как `int32_t`.
- `prefix`: текст, с которого начинается каждое сообщение об ошибке, `SAVE_FAILED` ("Save failed. ") при обычном сохранении или `FINISH_FAILED` ("Cannot finish the interrupted save. ") при восстановлении. Берётся взаймы.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если файл заменён.

Ошибки. false с сообщением `<prefix>Cannot open <path>.` (временный файл не создан), `<prefix>Cannot write <path>.` (сбой записи, сброса или закрытия, временный файл удаляется) или `<prefix>Cannot replace <path>: <reason>.` (сбой переименования, временный файл удаляется). Причина это текст системы. Во всех трёх случаях старый файл данных остаётся прежним.

Побочные эффекты. Создаёт и удаляет `<path>.tmp`, заменяет `path` и вызывает `syncDirectory` для папки.

Вызывает. `failf`, `openBinaryWrite`, `writeAll`, `syncFile`, `tempPathFor`, `removeQuietly` и `syncDirectory`.

Вызывается из. `recoverJournal` и `librarySave`.

### writeJournal

```cpp
static bool writeJournal(const fs::path &journalPath, const Library *library, char *error)
```

Записывает журнал повтора, который предшествует сохранению: заголовок 28 байт (символы `LIBJRNL1`, два размера записей, два счётчика и CRC-32), затем все книги, затем всех читателей. В журнале лежит полная копия того, что сохранение собирается записать, поэтому запуск после прерванного сохранения может довести дело до конца.

Параметры.

- `journalPath`: файл журнала, `library.journal` в папке данных. Берётся взаймы.
- `library`: записываемые данные. Берётся взаймы, не null. Только читается.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если журнал записан и сброшен на диск.

Ошибки. false с сообщением "Save failed. Cannot open <journalPath>." или "Save failed. Cannot write <journalPath>." Во втором случае недописанный журнал удаляется.

Побочные эффекты. Создаёт файл журнала сразу под итоговым именем, потому что журнал с неверным CRC при следующем запуске считается отсутствующим.

Вызывает. `failf`, `journalCrc32`, `openBinaryWrite`, `writeAll`, `syncFile` и `removeQuietly`.

Вызывается из. `librarySave`.

### readValidJournal

```cpp
static bool readValidJournal(const fs::path &journalPath, Library *scratch)
```

Читает журнал и сообщает, цел ли он и не повреждён ли. Проверяются: сигнатура, оба размера записей, оба счётчика в пределах от 0 до 1000, точная длина файла, успешное чтение всех записей и совпадение CRC-32. Доверие получает только журнал, прошедший все проверки.

Параметры.

- `journalPath`: файл журнала. Берётся взаймы.
- `scratch`: объект библиотеки, который получает книги и читателей из журнала. Берётся взаймы, не null. Это не живая библиотека.

Результат. true для корректного журнала, тогда `scratch` содержит его книги и читателей с заданными счётчиками. false при любой проблеме, без сообщения, потому что вызывающий код считает плохой журнал обычным случаем и отбрасывает его.

Ошибки. Нет. После false в `scratch` могут лежать частично прочитанные записи, но счётчики не заданы.

Побочные эффекты. Читает файл и пишет в `scratch`.

Вызывает. `journalCrc32`.

Вызывается из. `recoverJournal`.

### recoverJournal

```cpp
static bool recoverJournal(const fs::path &folder, const fs::path &bookPath,
						   const fs::path &readerPath, Library *scratch, RecoveryNote *note,
						   char *error)
```

Разбирается с журналом предыдущего сохранения до чтения файлов данных. Возможны три случая. Если журнала нет, она лишь удаляет устаревшие `.tmp` файлы. Если журнал корректен, она пишет по нему оба файла данных (накат вперёд) и затем удаляет журнал. Если журнал повреждён или неполон, она удаляет журнал и оставляет файлы данных как были (отбрасывание).

Параметры.

- `folder`: папка данных. Берётся взаймы.
- `bookPath`: путь к `books.bin`. Берётся взаймы.
- `readerPath`: путь к `readers.bin`. Берётся взаймы.
- `scratch`: объект библиотеки, который можно перезаписывать. Берётся взаймы, не null. После обработки журнала он снова очищается.
- `note`: получает `RecoveryFinished` или `RecoveryDiscarded` только если журнал существовал. Не должен быть null. Если журнала не было, не задаётся.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если папка готова к загрузке.

Ошибки. false с сообщением "Cannot inspect <journal>: <reason>." (не удалось проверить наличие журнала), с "Cannot finish the interrupted save. Cannot open|write|replace ..." (накат не удался, журнал остаётся, чтобы следующий запуск мог повторить) или с "Cannot remove <journal>: <reason>."

Побочные эффекты. Может переписать `books.bin` и `readers.bin`, удаляет `.tmp` файлы и журнал и вызывает `syncDirectory`.

Вызывает. `failf`, `tempPathFor`, `removeQuietly`, `syncDirectory`, `writeTable` и `readValidJournal`.

Вызывается из. `libraryLoad`.

Пример. Питание отключилось после замены `books.bin`, но до замены `readers.bin`. Журнал корректен, поэтому следующий запуск переписывает оба файла по нему, а строка состояния начинается с "Finished an interrupted save."

### fieldTerminated

```cpp
static bool fieldTerminated(const char *field, size_t capacity)
```

Сообщает, есть ли в фиксированном текстовом поле байт NUL в пределах его размера. Поле, заполненное до конца без NUL, позволило бы позднему поиску выйти за его границу.

Параметры.

- `field`: поле. Берётся взаймы, не null.
- `capacity`: размер поля в байтах.

Результат. true, если один из первых `capacity` байт равен NUL.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `checkLoaded`.

### checkLoaded

```cpp
static bool checkLoaded(const Library *library, const char *booksPath, const char *readersPath,
						char *error)
```

Дешёвые проверки, которые выполняются над данными после чтения. Они делают безопасным последующий код, потому что каждый поиск и сравнение рассчитывают на тексты с NUL и верный жанр, а каждая выдача рассчитывает на существующую книгу. Сначала проверяются книги, затем читатели. Каждое сообщение начинается с "The stored data failed validation. <file> record <n>: ", номер записи считается с 1.

Параметры.

- `library`: только что прочитанные данные. Берётся взаймы, не null. Только читается.
- `booksPath`: путь к `books.bin` для сообщений. Берётся взаймы.
- `readersPath`: путь к `readers.bin` для сообщений. Берётся взаймы.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если все проверки пройдены.

Ошибки. Для книги: "A text field is not terminated." (ISBN или название), "The book genre is invalid." (не от 0 до 19) и "The price must be from 0.00 to 9999.99." Для читателя: "A text field is not terminated." (код, фамилия, имя или ISBN выдачи), "The date borrowed is not a valid date." и "The return date is not a valid date." (дата не пуста и не настоящая), "The borrowed book does not exist." и "That book is already borrowed by another reader." (ISBN уже держит предыдущий читатель).

Побочные эффекты. Нет. Функция не проверяет вид ISBN, пустые тексты, годы, дубликаты ключей и порядок дат выдачи в файле, сделанном вручную. Это проверяют Add и Edit.

Вызывает. `isEmptyDate`, `libraryBookByIsbn`, `formatPrice`, `failf`, `isValidDate` и `fieldTerminated`.

Вызывается из. `libraryLoad`.

### libraryLoad

```cpp
bool libraryLoad(Library *library, const char *directory, RecoveryNote *note, char *error)
```

Загружает библиотеку из папки данных. Шаги: `recoverJournal` накатывает журнал или отбрасывает его, проверяется существование двух файлов данных, `readTable` читает каждый из них, а `checkLoaded` проверяет результат. Папка без обоих файлов даёт пустую библиотеку. Данные читаются в локальную `Library` (около 276 КБ на стеке), и живая библиотека заменяется только после полного успеха.

Параметры.

- `library`: получает загруженные данные. Не должен быть null. Меняется только когда функция возвращает true.
- `directory`: папка данных, путь с NUL. Берётся взаймы, не null. Папка должна существовать (GUI создаёт её заранее, если папка не названа).
- `note`: может быть null. В начале получает `RecoveryNone`. При успехе сообщает, что случилось с журналом: `RecoveryFinished` или `RecoveryDiscarded`.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если библиотека загружена или в папке нет файлов данных.

Ошибки. false с сообщениями `recoverJournal`, "Cannot inspect <file>: <reason>.", "The data set is incomplete. Missing books.bin." (или `readers.bin`), если есть только один файл данных, сообщениями `readTable` или сообщениями `checkLoaded`. При false `*library` не меняется. Журнал при этом на диске уже мог быть накатан или удалён, а `*note` остаётся `RecoveryNone`.

Побочные эффекты. Может менять файлы папки через `recoverJournal`. В остальном только читает.

Вызывает. `failf`, `readTable`, `recoverJournal` и `checkLoaded`.

Вызывается из. `prepareLibrary`.

Пример. `prepareLibrary` вызывает её для папки данных при запуске. Затем `RECOVERY_TEXT[note]` даёт "Finished an interrupted save. " или "Deleted a damaged save journal. " для первой строки состояния.

### librarySave

```cpp
bool librarySave(const Library *library, const char *directory, int *replaced, char *error)
```

Сохраняет библиотеку через журнал повтора в таком порядке: `writeJournal` пишет полную копию, `writeTable` заменяет `books.bin`, `writeTable` заменяет `readers.bin`, затем журнал удаляется. Если программа остановится в любой точке между этими шагами, следующий `libraryLoad` доведёт работу до конца или отбросит её, поэтому два файла никогда не расходятся.

Параметры.

- `library`: сохраняемые данные. Берётся взаймы, не null. Только читается.
- `directory`: папка данных, путь с NUL. Берётся взаймы, не null. Она должна существовать.
- `replaced`: может быть null. В начале получает 0, после замены `books.bin` 1, после замены обоих файлов 2. После сбоя сообщает GUI, целы ли ещё старые данные (0) или нужен журнал (1 или 2).
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null. Сначала в него пишется пустой текст.

Результат. true, если оба файла заменены и журнал удалён.

Ошибки. false с сообщением "Save failed. Cannot open <path>." "Save failed. Cannot write <path>." "Save failed. Cannot replace <path>: <reason>." или "Save failed. Cannot remove <journal>: <reason>." Если журнал нельзя создать или записать, журнала не остаётся (недописанный удаляется), а старые файлы остаются без изменений (`*replaced` равно 0). Если файл данных заменить нельзя, `.tmp` файлы удаляются, а журнал остаётся, чтобы следующий запуск мог закончить сохранение. Если не удалось только последнее удаление журнала, `*replaced` равно 2 и новые файлы уже на месте.

Побочные эффекты. Пишет журнал, заменяет файлы данных и удаляет журнал. Данные остаются в памяти, поэтому пользователь может сохранить ещё раз.

Вызывает. `failf`, `tempPathFor`, `removeQuietly`, `syncDirectory`, `writeTable` и `writeJournal`.

Вызывается из. `saveFiles`.

### libraryDropSave

```cpp
void libraryDropSave(const char *directory)
```

Удаляет журнал и `.tmp` файлы неудачного сохранения, в котором ни одна таблица не была заменена, чтобы следующий запуск оставил старые данные и не накатывал сохранение, от которого пользователь отказался.

Параметры.

- `directory`: папка данных, путь с NUL. Берётся взаймы, не null.

Результат. Ничего.

Ошибки. Нет. Ошибки удаления игнорируются. Затем папка сбрасывается на диск в Linux.

Побочные эффекты. Удаляет `library.journal`, `books.bin.tmp` и `readers.bin.tmp`, если они есть. Файлы данных не затрагиваются.

Вызывает. `tempPathFor`, `removeQuietly` и `syncDirectory`.

Вызывается из. `drawUnsaved`.

Пример. Сохранение не удалось, `*replaced` равно 0. Пользователь выбрал Discard в вопросе при закрытии, поэтому `drawUnsaved` вызывает эту функцию до завершения программы.

## src/gui/guiApp.h

Общий заголовок GUI, защищённый `GUI_APP_H`. В нём константы окна и компоновки
(`GUI_WINDOW_WIDTH` 1280, `GUI_WINDOW_HEIGHT` 800, минимальный размер 960 на 600, размер
шрифта 16, отступ, размер кнопки и красный цвет для ошибок), структуру `AppState`,
перечисление `PaneId` (`Books`, `Readers`), подписи критериев удаления и функции,
которые `guiMain.cpp` и `guiRecords.cpp` вызывают друг у друга. Он включает
`imgui.h` и `library.h`.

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

`g_app` это единственное состояние приложения, определённое в `guiMain.cpp` как
`AppState g_app = {}`, поэтому каждое поле пустое, ещё до чтения папки с данными.

Команды записей позволяют строке меню добраться до всего, что предлагают панели.
`DELETE_KINDS` это число критериев удаления панели, а два массива хранят одну подпись
на значение `BookDeleteKey` и `ReaderDeleteKey`, в этом порядке.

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

Подписи в нижнем регистре, потому что меню пишет "By title", а заголовок диалога "Delete books by
title". `drawDeleteByForm` ставит заглавную перед подписью поля.

## src/gui/guiMain.cpp

Начало программы, окно, цикл кадра, строка меню с меню File, Books и Readers,
строки статистики, вопрос о несохранённых изменениях и Save. Этот файл определяет
`g_app` и статические переменные кадра: текст состояния, флаги закрытия и выхода,
окно, ошибка запуска и два флага сохранения.

### guiSetStatus

```cpp
bool guiSetStatus(bool ok, const char *message)
```

Задаёт сообщение состояния в правой части строки меню: обычным цветом для хорошего результата или красным для ошибки. Возвращает `ok`, поэтому проверка, которая не прошла, может закончиться строкой `return guiSetStatus(false, message)`.

Параметры.

- `ok`: true для обычного сообщения, false для ошибки (красный цвет).
- `message`: текст. Он копируется в строку состояния, поэтому текст вызывающего кода можно сразу освобождать. NULL даёт пустое сообщение.

Результат. Значение `ok`.

Ошибки. Нет.

Побочные эффекты. Меняет две глобальные переменные состояния, `g_statusOk` и `g_statusText`. Текст остаётся на экране до следующего вызова.

Вызывает. Других функций программы не вызывает.

Вызывается из. `setCountStatus`, `saveFiles`, `guiComplete`, `runSearch`, `beginDelete` и `guiRecordsDrawDialogs`.

### setCountStatus

```cpp
static void setCountStatus(const char *note, const char *verb)
```

Пишет строку состояния с числами библиотеки, например "Loaded 5 books and 3 readers." Формы слов следуют за числами (1 book, 2 books).

Параметры.

- `note`: текст перед предложением. Это пустой текст либо замечание о восстановлении, которое уже оканчивается пробелом, например "Finished an interrupted save. ". Берётся взаймы, не null.
- `verb`: "Loaded" или "Saved". Берётся взаймы, не null.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Задаёт состояние (обычный цвет) через `guiSetStatus`.

Вызывает. `format`, `pluralWord` и `guiSetStatus`.

Вызывается из. `saveFiles` и `prepareLibrary`.

Пример. После сохранения одной книги без читателей строка такая: "Saved 1 book and 0 readers."

### saveFiles

```cpp
static bool saveFiles(void)
```

Выполняет File, Save: вызывает `librarySave` для текущей папки данных. При успехе сбрасывает флаг несохранённых изменений и показывает числа. После сбоя запоминает, что сохранение не удалось и была ли уже заменена таблица данных. В этом случае добавляет к сообщению "The save will be finished at the next start." и оставляет флаг несохранённых изменений.

Параметры. Нет. Работает с глобальным `g_app` (библиотека и папка).

Результат. true, если оба файла записаны и журнал удалён.

Ошибки. Сообщение `librarySave` попадает в строку состояния красным цветом, а когда `g_savePartial` установлен, за ним идёт " The save will be finished at the next start." Флаг липкий: раз сохранение заменило таблицу, он остаётся, пока позднее сохранение не удастся.

Побочные эффекты. Пишет журнал и файлы данных через `librarySave`. Устанавливает `g_saveFailed` и `g_savePartial`, при успехе сбрасывает их, при успехе сбрасывает `g_app.unsaved` и меняет состояние.

Вызывает. `format`, `librarySave`, `guiSetStatus` и `setCountStatus`.

Вызывается из. `drawMenuBar` и `drawUnsaved`.

Пример. Ошибка заполненного диска после замены `books.bin` даёт `replaced` равное 1. Состояние красное, а вопрос при закрытии показывает две красные строки.

### guiComplete

```cpp
void guiComplete(const char *message)
```

Завершает удавшееся изменение. Помечает данные как несохранённые, обновляет оба представления, потому что изменение может затронуть обе таблицы (изменённое название книги видно в строках читателей), показывает сообщение и исправляет выделение.

Параметры.

- `message`: текст состояния, например "Deleted 4 books." NULL даёт "Change applied. Press Save to write the files." Текст копируется.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Ставит `g_app.unsaved` в true, переписывает `g_app.books` и `g_app.readers` через `libraryRefreshView`, задаёт состояние (обычный цвет) и вызывает `guiRecordsSync`. В файл ничего не пишется.

Вызывает. `libraryRefreshView` (books), `libraryRefreshView` (readers), `guiSetStatus` и `guiRecordsSync`.

Вызывается из. `submitRecord` и `guiRecordsDrawDialogs`.

### askClose

```cpp
static void askClose(void)
```

Начинает запрос на закрытие из File, Exit или кнопкой закрытия окна. Открытые диалоги записей сначала закрываются, чтобы они не закрывали вопрос. При несохранённых изменениях запрашивается вопрос "Save changes before closing?" Без них программе велят выйти.

Параметры. Нет.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Вызывает `guiRecordsCloseDialogs`, которая сбрасывает неоконченную форму. Устанавливает `g_askClose` или `g_quit`.

Вызывает. `guiRecordsCloseDialogs`.

Вызывается из. `drawMenuBar` и `onClose`.

### drawSortMenu

```cpp
static void drawSortMenu(PaneId id)
```

Рисует подменю Sort одной панели с тремя столбцами сортировки (Title, Year, Price для книг и Surname, Name, Borrowed для читателей). Используемый столбец отмечен галочкой. Повторный выбор меняет порядок на обратный, а выбор другого столбца начинает с порядка от A к Z или от меньшего к большему.

Параметры.

- `id`: панель, `PaneId::Books` или `PaneId::Readers`.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Щелчок вызывает `guiRecordsSortBooks` или `guiRecordsSortReaders`, которые меняют настройки сортировки представления и перестраивают его. Пока подменю закрыто, ничего не рисуется.

Вызывает. `guiRecordsSortBooks` и `guiRecordsSortReaders`.

Вызывается из. `drawPaneMenu`.

### drawPaneMenu

```cpp
static void drawPaneMenu(PaneId id, const char *title, const char *const *keys)
```

Рисует меню Books или Readers со всеми командами панели: Show all, Add, Edit selected, Delete selected, Delete shown (N), Delete by (по одному пункту на критерий) и Sort. Каждый пункт делает то же, что соответствующая кнопка или элемент в панели.

Параметры.

- `id`: панель.
- `title`: название меню, "Books" или "Readers". Берётся взаймы.
- `keys`: подписи критериев удаления, `BOOK_DELETE_KEYS` или `READER_DELETE_KEYS`, массив из `DELETE_KINDS` (4) текстов. Меню пишет их как "By title" и так далее. Берётся взаймы.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Щелчок вызывает `guiRecordsShowAll`, `guiRecordsOpenForm`, `guiRecordsOpenDelete` или `guiRecordsOpenDeleteBy`. Edit selected и Delete selected недоступны без выделения, а Delete shown недоступен, когда не показана ни одна строка.

Вызывает. `format`, `drawSortMenu`, `guiRecordsShowAll`, `guiRecordsOpenForm`, `guiRecordsOpenDelete`, `guiRecordsOpenDeleteBy` и `guiRecordsHasSelection`.

Вызывается из. `drawMenuBar`.

### drawMenuBar

```cpp
static void drawMenuBar(void)
```

Рисует главную строку меню: меню File (Save и Exit), меню Books, меню Readers, флаг "Unsaved changes" (красный) или "Saved" и сообщение состояния (красное при ошибке).

Параметры. Нет.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. File, Save вызывает `saveFiles` и доступен только пока есть несохранённые изменения. File, Exit вызывает `askClose`.

Вызывает. `saveFiles`, `askClose` и `drawPaneMenu`.

Вызывается из. `drawFrame`.

### drawUnsaved

```cpp
static void drawUnsaved(void)
```

Рисует модальный вопрос "Save changes before closing?" с кнопками Save, Discard и Cancel посередине окна. После частично записанного сохранения добавляет две красные строки: "The last save was only partly written." и "The next start will finish it, even after Discard."

Параметры. Нет.

Результат. Ничего.

Ошибки. Неудавшийся Save не закрывает программу. Окно закрывается, красная строка состояния показывает причину, и пользователь может попробовать снова.

Побочные эффекты. Discard завершает программу. Если последнее сохранение не удалось до замены какой-либо таблицы, сначала вызывается `libraryDropSave`, чтобы следующий запуск получил старые данные. Если таблица была заменена (`g_savePartial`), журнал остаётся намеренно. Save вызывает `saveFiles` и завершает программу только при результате true. Cancel лишь закрывает вопрос. Все три кнопки сбрасывают `g_askClose`.

Вызывает. `libraryDropSave` и `saveFiles`.

Вызывается из. `drawFrame`.

### drawStats

```cpp
static void drawStats(void)
```

Рисует две строки статистики под панелями. В первой число книг, их общая стоимость и средняя цена или "Avg price: none (empty library)". Во второй число выдач и их стоимость или "Loan value: none (no loans)". Цены в EUR с двумя знаками после точки.

Параметры. Нет.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Вызывает `libraryStatistics` для живой библиотеки в каждом кадре, поэтому числа всегда актуальны. Ничего не меняет.

Вызывает. `libraryStatistics` и `formatPrice`.

Вызывается из. `drawFrame`.

Пример. Для `data_demo` первая строка начинается с "Books: 5".

### drawFrame

```cpp
static void drawFrame(void)
```

Рисует один кадр всего окна. После неудачного запуска показывает только "Could not open the library.", папку, причину красным и кнопку Exit. Иначе рисует строку меню, панели Books и Readers рядом, статистику, диалоги записей и вопрос о несохранённых изменениях. У окна нет заголовка, оно занимает экран под строкой меню.

Параметры. Нет.

Результат. Ничего.

Ошибки. Нет. Кнопка Exit экрана ошибки просит GLFW закрыть окно.

Побочные эффекты. Вызывает функции рисования в таком порядке: `drawMenuBar`, `guiRecordsDrawPane` для Books и для Readers, `drawStats`, `guiRecordsDrawDialogs`, `drawUnsaved`. Высота панели равна свободной высоте минус две строки статистики и отступ, но не меньше 1 пикселя. Панель Books получает половину ширины, Readers остальное.

Вызывает. `drawMenuBar`, `drawUnsaved`, `drawStats`, `guiRecordsDrawPane` и `guiRecordsDrawDialogs`.

Вызывается из. `renderFrame`.

### onClose

```cpp
static void onClose(GLFWwindow *window)
```

Обратный вызов GLFW для кнопки закрытия окна. После успешного запуска он отменяет закрытие и вызывает `askClose`, поэтому несохранённые изменения никогда не пропадают без вопроса. После неудачного запуска ничего не делает, и окно закрывается сразу.

Параметры.

- `window`: окно, которое просили закрыть. Принадлежит GLFW. Используется только для отмены запроса.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Сбрасывает признак "должно закрыться" у окна и через `askClose` задаёт `g_askClose` или `g_quit`.

Вызывает. `askClose`.

Вызывается из. GLFW при нажатии кнопки закрытия окна (регистрирует `openWindow`).

### onError

```cpp
static void onError(int code, const char *text)
```

Обратный вызов GLFW для ошибок. Печатает ошибку в стандартный поток ошибок в виде "GLFW error <code>: <text>".

Параметры.

- `code`: код ошибки GLFW.
- `text`: описание от GLFW, принадлежит GLFW и действительно только во время вызова.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Пишет одну строку в `stderr`.

Вызывает. Других функций программы не вызывает.

Вызывается из. GLFW, когда он сообщает об ошибке (регистрирует `main`).

### renderFrame

```cpp
static void renderFrame(void)
```

Выполняет один полный кадр: запускает backend'ы OpenGL и GLFW для ImGui, вызывает `drawFrame`, рендерит, задаёт область вывода по размеру кадрового буфера, очищает его тёмным фоном, рисует данные ImGui и меняет буферы.

Параметры. Нет.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Рисует в окно. Частота кадров ограничена интервалом обмена 1, который задал `openWindow`.

Вызывает. `drawFrame`.

Вызывается из. `runLoop`.

### openWindow

```cpp
static bool openWindow(void)
```

Создаёт окно и его контекст OpenGL 3.0. Окно запрашивается размером 1280 на 800, разворачивается на весь экран и масштабируется по монитору. Заголовок "Library". Вертикальная синхронизация включена, а `onClose` зарегистрирована как обработчик закрытия.

Параметры. Нет.

Результат. true, если окно создано. false, если GLFW не смог его создать (например нет OpenGL 3.0).

Ошибки. При false `main` печатает "Failed to start the user interface." в `stderr`, и программа возвращает 1. GLFW сообщает также через `onError`.

Побочные эффекты. Задаёт глобальную `g_window`, делает её контекст текущим и задаёт интервал обмена.

Вызывает. Других функций программы не вызывает. Кроме того, регистрирует `onClose` в GLFW.

Вызывается из. `main`.

### initImGui

```cpp
static bool initImGui(void)
```

Настраивает Dear ImGui для окна: создаёт контекст, отключает файл `imgui.ini`, включает навигацию с клавиатуры, загружает первый существующий шрифт из `FONT_FILES` размером 16 пикселей (Segoe UI в Windows или DejaVu Sans в Linux, иначе остаётся встроенный шрифт), применяет тёмные цвета и масштабирует размеры по масштабу монитора. Также задаёт наименьший размер окна, 960 на 600 умножить на масштаб, и запускает backend'ы GLFW и OpenGL 3 с версией GLSL "#version 130".

Параметры. Нет.

Результат. true, если оба backend'а запущены.

Ошибки. При false `main` печатает "Failed to start the user interface." и возвращает 1.

Побочные эффекты. Создаёт контекст ImGui (его уничтожает `main`), читает файл шрифта и меняет ограничения размера окна.

Вызывает. Других функций программы не вызывает.

Вызывается из. `main`.

### prepareLibrary

```cpp
static int prepareLibrary(const char *directory, bool requireExisting)
```

Готовит данные при запуске. Без аргумента папка создаётся, если её нет. С аргументом она должна уже существовать. Затем `libraryLoad` загружает её, строятся два представления, задаётся состояние "Loaded N books and M readers." (с замечанием о восстановлении впереди) и выделение. Сбой устанавливает флаг, по которому `drawFrame` показывает экран ошибки.

Параметры.

- `directory`: папка данных. Берётся взаймы, не null. Сохраняется в `g_app.directory`.
- `requireExisting`: true, когда папка пришла из командной строки и должна существовать, false для папки `data` по умолчанию, которая создаётся.

Результат. 0, если библиотека загружена. 1 после сбоя, это код выхода программы.

Ошибки. Стартовый экран показывает одно из: "The data folder was not found." (названная папка отсутствует), "The data folder cannot be created." или сообщение `libraryLoad` (например "The data set is incomplete. Missing books.bin.").

Побочные эффекты. Может создать папку. Задаёт `g_app.library`, `g_app.books`, `g_app.readers`, `g_app.directory`, состояние, а также `g_failedStartup` и `g_failError`.

Вызывает. `libraryRefreshView` (books), `libraryRefreshView` (readers), `libraryLoad`, `setCountStatus` и `guiRecordsSync`.

Вызывается из. `main`.

Пример. `individualProjectGui data_demo` вызывает её с `requireExisting` равным true и даёт "Loaded 5 books and 3 readers."

### runLoop

```cpp
static void runLoop(void)
```

Главный цикл. Каждый оборот ждёт события не дольше 0,016 секунды, поэтому простаивающая программа почти не занимает процессор, выходит, когда после успешного запуска установлен флаг выхода, и рисует один кадр через `renderFrame`. Свёрнутое окно ничего не рисует.

Параметры. Нет.

Результат. Ничего. Возвращает управление, когда окно должно закрыться или установлен `g_quit`.

Ошибки. Нет.

Побочные эффекты. Обрабатывает события окна (они могут вызвать `onClose`) и рисует кадры.

Вызывает. `renderFrame`.

Вызывается из. `main`.

### main

```cpp
int main(int argc, char *argv[])
```

Точка входа. Задаёт обработчик ошибок GLFW, запускает GLFW, открывает окно, запускает ImGui, готовит библиотеку и выполняет цикл. В конце останавливает backend'ы, уничтожает контекст ImGui и завершает GLFW.

Параметры.

- `argc`: число аргументов. При 2 и больше папкой данных служит `argv[1]`.
- `argv`: аргументы. Используется только первый после имени программы, и папка должна существовать. Без аргументов берётся папка `data`, которая создаётся, если её нет.

Результат. 0 после обычного закрытия. 1, если GLFW не запустился, не удалось настроить окно или ImGui либо не удалось загрузить данные.

Ошибки. "Failed to start the user interface." уходит в `stderr`, когда не удалось окно или ImGui. Сбой данных показывается в окне и всё равно даёт 1 после того, как пользователь закрыл его.

Побочные эффекты. Открывает окно, может создать папку, читает и пишет файлы данных и завершает процесс.

Вызывает. `openWindow`, `initImGui`, `prepareLibrary` и `runLoop`. Кроме того, регистрирует `onError` в GLFW.

Вызывается из. Среда выполнения C при запуске программы.

Пример. `individualProjectGui data_demo` открывает демонстрационную библиотеку. Запуск без аргумента открывает папку `data` в рабочем каталоге.

## src/gui/guiRecords.cpp

Панели Books и Readers: панель инструментов, строка фильтра, таблицы с сортировкой и
выбором, формы добавления и редактирования, вопросы удаления и диалог удаления
по критерию. Там же команды, которые вызывают меню Books и Readers из `guiMain.cpp`.
`RecordPage` хранит введённые значения фильтра и выбранный ключ каждой панели, а
`syncSort` отмечает, что стрелка сортировки таблицы должна следовать сортировке,
выбранной в меню. `RecordDialog` хранит единственный открытый диалог с его ключом,
черновиками формы (`BookForm`, `ReaderForm`), последней ошибкой формы и, для удаления
по критерию, выбранным критерием (`deleteKey`, диалог `Modal::By`), введённым текстом
(`value`), обеими границами (`boundA`, `boundB`) и числом записей, которые критерий
сейчас выбирает (`matched`). `PANES`, `BOOK_COLUMNS` и `READER_COLUMNS` описывают
обе панели и их столбцы.

### page

```cpp
static RecordPage &page(PaneId id)
```

Даёт состояние одной панели: выбранный ключ, введённый текст фильтра и флаг стрелки сортировки. Два состояния лежат в массиве `g_pages`, индекс это панель.

Параметры.

- `id`: панель, `PaneId::Books` (0) или `PaneId::Readers` (1).

Результат. Ссылка на `RecordPage` панели. Она действительна всё время работы, потому что `g_pages` это статический массив.

Ошибки. Нет.

Побочные эффекты. Нет. Вызывающий код может менять поля через ссылку.

Вызывает. Других функций программы не вызывает.

Вызывается из. `guiRecordsSync`, `runSearch`, `beginForm`, `submitRecord`, `beginDelete`, `beginDeleteBy`, `drawCells`, `syncSortColumn`, `drawTable`, `drawSearchRow`, `drawToolbar`, `guiRecordsShowAll`, `guiRecordsSortBooks`, `guiRecordsSortReaders` и `guiRecordsHasSelection`.

### pane

```cpp
static const PaneInfo &pane(PaneId id)
```

Даёт постоянное описание одной панели: заголовок, слово в единственном и множественном числе ("book", "books"), три названия критериев поиска и столбцы таблицы. Данные лежат в постоянном массиве `PANES`.

Параметры.

- `id`: панель.

Результат. Ссылка на `PaneInfo`. Она постоянна и действительна всё время работы.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `runSearch`, `deleteQuestion`, `syncSortColumn`, `drawTable`, `drawSearchRow`, `guiRecordsDrawPane`, `drawDeleteByForm` и `guiRecordsDrawDialogs`.

### isBooks

```cpp
static bool isBooks(PaneId id)
```

Сообщает, является ли панель панелью Books. Функции этого файла используют её, чтобы выбрать ветку для книг или для читателей.

Параметры.

- `id`: панель.

Результат. true для `PaneId::Books`, false для `PaneId::Readers`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `shownCount`, `totalCount`, `rowKey`, `runSearch`, `beginForm`, `submitRecord`, `beginDelete`, `deleteKeys`, `criterionIsKey`, `criterionIsRange`, `deleteBounds`, `updateDeleteMatches`, `deleteByCriterion`, `deleteRecords`, `deleteQuestion`, `applySort`, `drawRow`, `syncSortColumn`, `drawSearchRow` и `guiRecordsDrawDialogs`.

### shownCount

```cpp
static size_t shownCount(PaneId id)
```

Даёт число строк, которые панель показывает сейчас, то есть счётчик её представления после фильтра.

Параметры.

- `id`: панель.

Результат. `g_app.books.count` или `g_app.readers.count`, от 0 до 1000.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isBooks`.

Вызывается из. `rowKey`, `shownHasKey`, `runSearch`, `deleteQuestion`, `drawTable`, `drawToolbar` и `guiRecordsDrawDialogs`.

### totalCount

```cpp
static size_t totalCount(PaneId id)
```

Даёт число записей панели во всей библиотеке, показанных или нет.

Параметры.

- `id`: панель.

Результат. `g_app.library.bookCount` или `g_app.library.readerCount`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isBooks`.

Вызывается из. `runSearch` и `drawTable`.

### rowKey

```cpp
static const char *rowKey(PaneId id, size_t i)
```

Даёт ключ показанной строки: ISBN книги или код читателя. Ключом программа запоминает выделение, потому что номер строки меняется с каждым фильтром и сортировкой.

Параметры.

- `id`: панель.
- `i`: номер строки среди показанных, с 0.

Результат. Указатель на текст ключа внутри записи библиотеки или NULL, если `i` не меньше `shownCount(id)`. Указатель вызывающему коду не принадлежит и действителен только до изменения библиотеки.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isBooks` и `shownCount`.

Вызывается из. `shownHasKey`, `guiRecordsSync` и `drawTable`.

### shownHasKey

```cpp
static bool shownHasKey(PaneId id, const std::string &key)
```

Сообщает, принадлежит ли ключ одной из показанных строк, линейным поиском по строкам.

Параметры.

- `id`: панель.
- `key`: искомый ISBN или код. Берётся взаймы. Пустой ключ никогда не находится.

Результат. true, если у показанной строки есть этот ключ.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `shownCount` и `rowKey`.

Вызывается из. `guiRecordsSync`.

### guiRecordsSync

```cpp
void guiRecordsSync(void)
```

Поддерживает верное выделение в обеих панелях. Если выбранная запись больше не показана (её удалили или фильтр её скрыл), выделяется первая показанная строка или ничего, если панель пуста. Выделение, которое всё ещё показано, сохраняется.

Параметры. Нет.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Меняет `selected` в двух состояниях `RecordPage`. Вызывается после загрузки, после каждого поиска и после каждого изменения (`guiComplete`).

Вызывает. `page`, `rowKey` и `shownHasKey`.

Вызывается из. `guiComplete`, `prepareLibrary` и `runSearch`.

### guiRecordsCloseDialogs

```cpp
void guiRecordsCloseDialogs(void)
```

Закрывает открытый диалог записи и выбрасывает его черновик. Сброс действует в следующем кадре, когда `guiRecordsDrawDialogs` видит отсутствие диалога и закрывает окно. Используется кнопкой Cancel, после удачной отправки и в `askClose`.

Параметры. Нет.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Сбрасывает `g_dialog` в пустое состояние: диалога нет, тексты формы пусты, ошибки нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `askClose`, `submitRecord` и `guiRecordsDrawDialogs`.

### parseBounds

```cpp
static bool parseBounds(const char *fromText, const char *toText, Range *range, ParseValue parse,
						const char *badFrom, const char *badTo, char *error)
```

Читает две введённые границы числового диапазона разбором, который называет вызывающий код. Пустая граница не используется, поэтому диапазон может быть открыт с любого конца. Результат сохраняется, только когда обе границы верны.

Параметры.

- `fromText`: введённая нижняя граница. Берётся взаймы. Пустая означает отсутствие нижнего предела.
- `toText`: введённая верхняя граница. Берётся взаймы. Пустая означает отсутствие верхнего предела.
- `range`: получает диапазон только при успехе. Не должен быть null.
- `parse`: функция, читающая одну границу, `parseIntText` для лет или `parsePrice` для цен (`bool (*)(const char *, int32_t *)`).
- `badFrom`: сообщение для нижней границы, которую `parse` отклонил. Берётся взаймы.
- `badTo`: сообщение для неверной верхней границы. Берётся взаймы.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если границы верны, в том числе когда обе пусты.

Ошибки. false с сообщением `badFrom`, `badTo` или "The from value must not be after the to value." (заданы обе границы и `from` больше `to`). Используются сообщения "Year from is not a whole number.", "Year to is not a whole number.", "Price from is not a valid price." и "Price to is not a valid price." При false `*range` не меняется.

Побочные эффекты. Пишет `*range` только при успехе.

Вызывает. `failf`. Кроме того, вызывает функцию, пришедшую в аргументе `parse`.

Вызывается из. `bookFilter` и `deleteBounds`.

Пример. "2000" и "2010" дают годы с 2000 по 2010. "2010" и "2000" дают сообщение о порядке. "" и "1999" дают все годы до 1999.

### bookFilter

```cpp
static bool bookFilter(const RecordPage &p, BookFilter *filter, char *error)
```

Строит фильтр книг, которому соответствует введённый поиск. Какое поле задаётся, определяет критерий панели: Title копирует текст, Year и Price читают две границы через `parseBounds`. Остальные поля в `*filter` остаются как были.

Параметры.

- `p`: состояние панели Books. Только чтение. Его `kind` равен `FindText` (0, название), `FindRangeA` (1, год) или `FindRangeB` (2, цена). В `query`, `boundA` и `boundB` лежит введённый текст.
- `filter`: заполняемый фильтр. Не должен быть null. Вызывающий код передаёт пустой фильтр.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если текст удалось превратить в фильтр. Название всегда подходит.

Ошибки. false с сообщениями `parseBounds` для лет или цен.

Побочные эффекты. Пишет то одно поле `*filter`, которое называет критерий. Для лет и цен передаёт `parseIntText` или `parsePrice` в `parseBounds` как разбор.

Вызывает. `parseBounds`. Кроме того, передаёт `parseIntText` и `parsePrice` в `parseBounds` как обратный вызов.

Вызывается из. `runSearch`.

### parseDates

```cpp
static bool parseDates(const char *fromText, const char *toText, DateRange *range, char *error)
```

Читает две введённые границы диапазона дат. Пустая граница не используется. Результат сохраняется, только когда обе границы верны.

Параметры.

- `fromText`: первая дата в виде `DD.MM.YYYY`. Берётся взаймы. Пустая означает отсутствие нижнего предела.
- `toText`: последняя дата в виде `DD.MM.YYYY`. Берётся взаймы. Пустая означает отсутствие верхнего предела.
- `range`: получает диапазон только при успехе. Не должен быть null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если границы верны, в том числе когда обе пусты.

Ошибки. false с сообщением "Enter a valid date as DD.MM.YYYY." для любой границы, которую `parseDate` отклонил, или "The from value must not be after the to value.", когда первая дата позже второй. При false `*range` не меняется.

Побочные эффекты. Пишет `*range` только при успехе.

Вызывает. `compareDate`, `failf` и `parseDate`.

Вызывается из. `readerFilter` и `deleteBounds`.

### readerFilter

```cpp
static bool readerFilter(const RecordPage &p, ReaderFilter *filter, char *error)
```

Строит фильтр читателей, которому соответствует введённый поиск. Поле определяет критерий: Surname (`FindText`, 0) и Name (`FindRangeA`, 1) копируют текст, Borrowed (`FindRangeB`, 2) читает две даты через `parseDates`.

Параметры.

- `p`: состояние панели Readers. Только чтение.
- `filter`: заполняемый фильтр. Не должен быть null. Вызывающий код передаёт пустой фильтр.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если текст удалось превратить в фильтр. Фамилия или имя всегда подходят.

Ошибки. false с сообщениями `parseDates` для диапазона даты выдачи.

Побочные эффекты. Пишет то одно поле `*filter`, которое называет критерий.

Вызывает. `parseDates`.

Вызывается из. `runSearch`.

### runSearch

```cpp
static void runSearch(PaneId id)
```

Применяет введённый фильтр панели. Строит фильтр и только если текст верен, заменяет фильтр представления, обновляет представление, исправляет выделение и пишет "Showing N of M books." (или readers). Неверный текст даёт красное сообщение и оставляет прежний фильтр и таблицу как были. Выполняется при каждом изменении полей поиска, поэтому таблица следует за набором текста.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Красное состояние показывает сообщение `bookFilter` или `readerFilter` (например "Year from is not a whole number."). Слово "book" или "books" зависит от общего числа записей панели.

Побочные эффекты. Меняет `g_app.books.filter` или `g_app.readers.filter`, обновляет представление и задаёт состояние. Библиотеку и флаг несохранённых изменений не трогает.

Вызывает. `libraryRefreshView` (books), `libraryRefreshView` (readers), `format`, `pluralWord`, `guiSetStatus`, `page`, `pane`, `isBooks`, `shownCount`, `totalCount`, `guiRecordsSync`, `bookFilter` и `readerFilter`.

Вызывается из. `drawSearchRow` и `guiRecordsShowAll`.

Пример. Ввод "ring" в поле названия Books показывает "Showing 2 of 5 books." в библиотеке из 5 книг, где это слово есть в двух названиях.

### formDate

```cpp
static std::string formDate(Date date)
```

Превращает хранимую дату в текст поля формы. Пустая дата становится пустым полем, поэтому пользователь может сразу набирать дату. Настоящая дата становится `DD.MM.YYYY`.

Параметры.

- `date`: хранимая дата, по значению.

Результат. Новая строка: пустая для пустой даты, иначе результат `formatDate`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isEmptyDate` и `formatDate`.

Вызывается из. `beginForm`.

### beginForm

```cpp
static void beginForm(PaneId id, Modal modal)
```

Открывает диалог Add или Edit панели. Add начинается с пустых полей, жанр не выбран. Edit копирует выбранную запись в поля: книгу как текст (год и цену вида "12.34") или читателя с датами выдачи через `formDate`. Ключ остаётся в `dialog.key`, а его поле только для чтения.

Параметры.

- `id`: панель.
- `modal`: `Modal::Add` или `Modal::Edit`.

Результат. Ничего.

Ошибки. Нет. Если для Edit нет выбранной записи (ничего не выделено или ключ не найден), функция возвращается, не открывая диалог.

Побочные эффекты. Заменяет `g_dialog`, поэтому любой другой открытый диалог сбрасывается. Библиотеку не меняет.

Вызывает. `libraryBookByIsbn`, `libraryReaderByCode`, `formatPrice`, `page`, `isBooks` и `formDate`.

Вызывается из. `drawToolbar` и `guiRecordsOpenForm`.

### copyText

```cpp
template <size_t N> static void copyText(char (&target)[N], const std::string &text)
```

Копирует текст формы в фиксированный массив char и заполняет остаток массива нулевыми байтами, чтобы новая запись не содержала случайных байт. Это шаблон, размер массива `N` берётся из аргумента.

Параметры.

- `target`: массив char из `N` байт, по ссылке. Принадлежит вызывающему коду, это поле создаваемой записи.
- `text`: текст формы. Берётся взаймы. Копирование останавливается на первом NUL текста. Текст должен быть короче `N`, чтобы осталось место под NUL, это сначала проверяет `copyFormText`.

Результат. Ничего.

Ошибки. Нет. Текст из `N` байт или длиннее обрезается до `N` и тогда не имеет NUL, поэтому вызывающие функции идут через `copyFormText`.

Побочные эффекты. Перезаписывает все `N` байт `target`.

Вызывает. Других функций программы не вызывает.

Вызывается из. `copyFormText`.

### copyFormText

```cpp
template <size_t N>
static bool copyFormText(char (&target)[N], const std::string &text, const char *fieldName,
						 char *error)
```

Копирует текст формы в поле записи после проверки, что он помещается вместе с NUL. Шаблон по размеру массива `N`.

Параметры.

- `target`: массив char из `N` байт, по ссылке. Принадлежит вызывающему коду.
- `text`: текст формы. Берётся взаймы.
- `fieldName`: название для сообщения, например "ISBN", "book title", "reader code", "reader surname" или "reader name". Берётся взаймы.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если текст скопирован.

Ошибки. false с сообщением "The <fieldName> is too long.", когда в тексте `N` байт или больше. При false `target` не меняется. Пример: "The reader code is too long."

Побочные эффекты. Пишет `target` только при успехе, через `copyText`.

Вызывает. `failf` и `copyText`.

Вызывается из. `submitBook` и `submitReader`.

### submitBook

```cpp
static bool submitBook(const RecordDialog &dialog, char *error)
```

Превращает форму книги в `Book` и отправляет её в ядро. Поля проверяются в порядке формы, сообщается о первой проблеме: ISBN, название, год, цена, жанр. Add вызывает `libraryAddBook`, а Edit вызывает `libraryEditBook`.

Параметры.

- `dialog`: открытый диалог. Только чтение. `dialog.book` содержит тексты формы. В режиме Edit ISBN берётся из `dialog.key`, так что заблокированное поле его изменить не может.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если ядро приняло книгу.

Ошибки. false с сообщением "The ISBN is too long." или "The ISBN must be 13 digits.", затем "The book title is too long." или "The book title must not be empty.", затем "Year is not a whole number.", затем "Price is not a valid price.", затем "Choose a genre." и далее любое сообщение `libraryAddBook` или `libraryEditBook` (например диапазон года, "That ISBN already exists." или "The book was not found.").

Побочные эффекты. При успехе меняется библиотека. Представления, выделение и флаг несохранённых изменений обрабатывает `submitRecord`.

Вызывает. `libraryCheckIsbn`, `libraryCheckBookTitle`, `libraryAddBook`, `libraryEditBook`, `parseIntText`, `parsePrice`, `failf` и `copyFormText`.

Вызывается из. `submitRecord`.

### submitReader

```cpp
static bool submitReader(const RecordDialog &dialog, char *error)
```

Превращает форму читателя в `Reader` и отправляет его в ядро. Сначала копируются тексты, затем читаются даты выдачи, и только если введён ISBN книги. Без ISBN книги введённые даты игнорируются, а выдача остаётся пустой. Add вызывает `libraryAddReader`, а Edit вызывает `libraryEditReader`.

Параметры.

- `dialog`: открытый диалог. Только чтение. `dialog.reader` содержит тексты формы. В режиме Edit код берётся из `dialog.key`.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если ядро приняло читателя.

Ошибки. false с сообщением "The reader code is too long.", "The reader surname is too long.", "The reader name is too long." или "The ISBN is too long.", затем "The date borrowed is not a valid date." или "The return date is not a valid date." (дата вводится как `DD.MM.YYYY`) и далее любое сообщение `libraryAddReader` или `libraryEditReader` (например "That reader code already exists." или "The borrowed book does not exist.").

Побочные эффекты. При успехе меняется библиотека. Представления, выделение и флаг несохранённых изменений обрабатывает `submitRecord`.

Вызывает. `libraryAddReader`, `libraryEditReader`, `failf`, `parseDate` и `copyFormText`.

Вызывается из. `submitRecord`.

### submitRecord

```cpp
static bool submitRecord(char *error)
```

Применяет открытый диалог Add или Edit. Вызывает `submitBook` или `submitReader` для панели диалога. При успехе новая или изменённая запись становится выделенной, диалог закрывается, а `guiComplete` помечает данные как несохранённые и обновляет представления.

Параметры.

- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт. `guiRecordsDrawDialogs` передаёт его и показывает текст красным в диалоге.

Результат. true, если запись добавлена или заменена.

Ошибки. false с сообщением `submitBook` или `submitReader`. Диалог остаётся открытым с введённым текстом, так что пользователь может исправить поле.

Побочные эффекты. При успехе меняет библиотеку, `page(id).selected`, `g_dialog` (закрыт), представления, состояние ("Change applied. Press Save to write the files.") и `g_app.unsaved`.

Вызывает. `guiComplete`, `page`, `isBooks`, `guiRecordsCloseDialogs`, `submitBook` и `submitReader`.

Вызывается из. `guiRecordsDrawDialogs`.

### fieldLabel

```cpp
static void fieldLabel(const char *label)
```

Рисует подпись поля формы и ставит следующий элемент в фиксированный столбец. Подпись выравнивается по отступу рамки, элемент начинается в 160 пикселях слева и получает ширину 300 пикселей.

Параметры.

- `label`: текст подписи. Берётся взаймы.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Рисует строку текста и задаёт положение и ширину следующего элемента ImGui.

Вызывает. Других функций программы не вызывает.

Вызывается из. `textField` и `drawBookForm`.

### textField

```cpp
static bool textField(const char *label, std::string &value, bool locked = false)
```

Рисует текстовое поле с подписью. Подпись служит также подсказкой и идентификатором элемента, поэтому у двух полей одного диалога подписи должны различаться. Заблокированное поле доступно только для чтения. Оно показывает значение и не может его менять, так в Edit показан ключ (ISBN или код).

Параметры.

- `label`: название поля, например "Title" или "Surname". Берётся взаймы.
- `value`: текст, который правится на месте. Ссылка на поле черновика формы. Принадлежит `g_dialog`.
- `locked`: true для поля только для чтения. По умолчанию false.

Результат. true, если пользователь изменил текст в этом кадре.

Ошибки. Нет.

Побочные эффекты. Рисует поле и может изменить `value`.

Вызывает. `fieldLabel`.

Вызывается из. `drawBookForm`, `drawReaderForm` и `drawDeleteByForm`.

### drawBookForm

```cpp
static void drawBookForm(BookForm &form, bool editing)
```

Рисует поля формы книги: ISBN (заблокирован в Edit), Title, Year, Price и список Genre с 20 названиями из `GENRE_NAMES`. Когда пользователь меняет любое поле, прежняя ошибка диалога стирается, потому что она описывала уже исчезнувший текст.

Параметры.

- `form`: черновик книги внутри `g_dialog`. Правится на месте. `form.genre` равно -1, пока жанр не выбран.
- `editing`: true в режиме Edit. Блокирует поле ISBN.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Меняет черновик и стирает `g_dialog.error` после правки.

Вызывает. `fieldLabel` и `textField`.

Вызывается из. `guiRecordsDrawDialogs`.

### drawReaderForm

```cpp
static void drawReaderForm(ReaderForm &form, bool editing)
```

Рисует поля формы читателя: Code (заблокирован в Edit), Surname, Name, Book ISBN, Date borrowed и Return date. Две даты вводятся как `DD.MM.YYYY` и игнорируются, когда Book ISBN пуст. Правка стирает прежнюю ошибку диалога.

Параметры.

- `form`: черновик читателя внутри `g_dialog`. Правится на месте.
- `editing`: true в режиме Edit. Блокирует поле Code.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Меняет черновик и стирает `g_dialog.error` после правки.

Вызывает. `textField`.

Вызывается из. `guiRecordsDrawDialogs`.

### beginDelete

```cpp
static void beginDelete(PaneId id, bool shown)
```

Начинает удаление выбранной записи (`shown` равно false) или всех показанных записей (`shown` равно true). Для книг сначала спрашивается ядро: выданная книга или выданная книга среди показанных даёт отказ. Отказ сразу попадает в красную строку состояния, и вопрос не открывается. Иначе открывается диалог подтверждения. Читателям отказа не бывает.

Параметры.

- `id`: панель.
- `shown`: false для выбранной записи (Delete), true для всех показанных записей (Shown).

Результат. Ничего.

Ошибки. Красное состояние показывает "Cannot delete a book that is currently borrowed." для одной книги или "Cannot delete the shown books because at least one is borrowed." для показанных книг.

Побочные эффекты. При отказе задаёт только состояние. Иначе заменяет `g_dialog` диалогом `Modal::Delete` или `Modal::Shown` с выбранным ключом. Ничего ещё не удалено.

Вызывает. `libraryBookDeleteRefusal`, `libraryShownBookDeleteRefusal`, `guiSetStatus`, `page` и `isBooks`.

Вызывается из. `drawToolbar` и `guiRecordsOpenDelete`.

### deleteKeys

```cpp
static const char *const *deleteKeys(PaneId id)
```

Даёт подписи критериев удаления панели в порядке `BookDeleteKey` или `ReaderDeleteKey`.

Параметры.

- `id`: панель.

Результат. `BOOK_DELETE_KEYS` ("ISBN", "title", "year range", "price range") или `READER_DELETE_KEYS` ("code", "surname", "name", "borrowed range"). Постоянные массивы из 4 текстов.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isBooks`.

Вызывается из. `drawDeleteByForm` и `guiRecordsDrawDialogs`.

### criterionIsKey

```cpp
static bool criterionIsKey(PaneId id, int key)
```

Сообщает, является ли критерий удаления ключом записи: ISBN для книг или код для читателей. Критерий-ключ требует точного значения, а не части текста.

Параметры.

- `id`: панель.
- `key`: номер критерия, значение `BookDeleteKey` или `ReaderDeleteKey`.

Результат. true для `BookDeleteByIsbn` (книги) или `ReaderDeleteByCode` (читатели).

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isBooks`.

Вызывается из. `beginDeleteBy`.

### criterionIsRange

```cpp
static bool criterionIsRange(PaneId id, int key)
```

Сообщает, вводится ли критерий удаления как диапазон с полями From и To: год и цена для книг, дата выдачи для читателей.

Параметры.

- `id`: панель.
- `key`: номер критерия.

Результат. true для `BookDeleteByYear`, `BookDeleteByPrice` или `ReaderDeleteByBorrowed`.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `isBooks`.

Вызывается из. `criterionEmpty` и `drawDeleteByForm`.

### capital

```cpp
static std::string capital(const char *text)
```

Делает копию текста с первой буквой в верхнем регистре. Меню пишет подписи критериев строчными, а подписи полей диалога нужна заглавная: "year range" превращается в "Year range".

Параметры.

- `text`: подпись. Берётся взаймы. Может быть пустой.

Результат. Новая строка. Пустой текст даёт пустую строку.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. Других функций программы не вызывает.

Вызывается из. `drawDeleteByForm`.

### deleteBounds

```cpp
static bool deleteBounds(const RecordDialog &dialog, Range *range, DateRange *dates, char *error)
```

Читает диапазон, которому соответствует введённый диапазонный критерий диалога удаления. Оба выхода начинаются как неиспользуемые диапазоны. Читается только диапазон выбранного критерия, а для любого другого критерия функция успешна и оставляет оба неиспользуемыми.

Параметры.

- `dialog`: диалог удаления. Только чтение. Даёт панель, `deleteKey`, `boundA` и `boundB`.
- `range`: получает диапазон лет или цен для книг. Не должен быть null.
- `dates`: получает диапазон даты выдачи для читателей. Не должен быть null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если введённые границы верны.

Ошибки. false с сообщениями `parseBounds` ("Year from is not a whole number." и подобными) или `parseDates` ("Enter a valid date as DD.MM.YYYY.").

Побочные эффекты. Пишет оба выхода, даже при неудаче (тогда это неиспользуемые диапазоны).

Вызывает. `isBooks`, `parseBounds` и `parseDates`. Кроме того, передаёт `parseIntText` и `parsePrice` в `parseBounds` как обратный вызов.

Вызывается из. `updateDeleteMatches` и `deleteByCriterion`.

### criterionEmpty

```cpp
static bool criterionEmpty(const RecordDialog &dialog)
```

Сообщает, что в диалоге удаления пока ничего не введено. Диапазонный критерий пуст, когда обе границы пусты, любой другой критерий пуст, когда пусто текстовое поле. Пустой критерий выбрал бы всю таблицу, поэтому диалог показывает, что он не выбирает ничего.

Параметры.

- `dialog`: диалог удаления. Только чтение.

Результат. true, если ничего не введено.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `criterionIsRange`.

Вызывается из. `updateDeleteMatches` и `drawDeleteByForm`.

### updateDeleteMatches

```cpp
static void updateDeleteMatches(RecordDialog &dialog)
```

Пересчитывает, сколько записей выбирает введённый критерий, для строки под полями диалога удаления. Пустой критерий даёт 0 и стирает ошибку. Диапазон, который нельзя прочитать, даёт 0 и кладёт своё сообщение в `dialog.error`. Иначе ядро считает через `libraryCountBooksBy` или `libraryCountReadersBy`, а ошибка стирается.

Параметры.

- `dialog`: диалог удаления. Меняются `matched` и `error`. Это должен быть открытый диалог.

Результат. Ничего.

Ошибки. Не возникают. Неверная граница становится `dialog.error` и показывается красным под полями.

Побочные эффекты. Задаёт `dialog.matched` и `dialog.error`. Библиотеку только читает. Выполняется при каждом изменении поля и один раз при открытии диалога.

Вызывает. `libraryCountBooksBy`, `libraryCountReadersBy`, `isBooks`, `deleteBounds` и `criterionEmpty`.

Вызывается из. `beginDeleteBy` и `drawDeleteByForm`.

### deleteByCriterion

```cpp
static bool deleteByCriterion(const RecordDialog &dialog, size_t *deleted, char *error)
```

Выполняет удаление по критерию. Читает введённые границы через `deleteBounds`, затем вызывает `libraryDeleteBooksBy` или `libraryDeleteReadersBy`, которые проверяют критерий и отклоняют выданную книгу.

Параметры.

- `dialog`: диалог удаления. Только чтение.
- `deleted`: получает число удалённых записей. Не должен быть null.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если записи удалены (в том числе когда ничего не подошло).

Ошибки. false с сообщением `deleteBounds` или ядра: "Cannot delete the matching books because at least one is borrowed." (название, год или цена), "Cannot delete a book that is currently borrowed." (ISBN), "The book was not found." и "The reader was not found." (несуществующий ключ), "Enter at least one bound of the range." и "Enter the value that selects the records."

Побочные эффекты. При успехе меняет библиотеку. Представления и флаг несохранённых изменений обрабатывает вызывающий код через `guiComplete`.

Вызывает. `libraryDeleteBooksBy`, `libraryDeleteReadersBy`, `failf`, `isBooks` и `deleteBounds`.

Вызывается из. `guiRecordsDrawDialogs`.

### beginDeleteBy

```cpp
static void beginDeleteBy(PaneId id, int key)
```

Открывает диалог "Delete by" для одного критерия. Для критерия-ключа (ISBN или код) поле начинается с выбранной записи, чего такое удаление обычно и хочет. Число совпадений считается сразу, поэтому диалог уже говорит "1 book matches." или просит ввести значение.

Параметры.

- `id`: панель.
- `key`: критерий, значение `BookDeleteKey` или `ReaderDeleteKey` от 0 до 3.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Заменяет `g_dialog` диалогом `Modal::By`. Ничего не удаляется.

Вызывает. `page`, `criterionIsKey` и `updateDeleteMatches`.

Вызывается из. `guiRecordsOpenDeleteBy`.

### deleteRecords

```cpp
static bool deleteRecords(const RecordDialog &dialog, char *error)
```

Выполняет подтверждённое удаление диалогов Delete и Shown. Shown удаляет строки применённого фильтра, а Delete удаляет запись с ключом диалога.

Параметры.

- `dialog`: диалог удаления. Только чтение.
- `error`: буфер вызывающего кода на `ERROR_CAPACITY` байт или null.

Результат. true, если записи удалены.

Ошибки. false с сообщением `libraryDeleteShown`, `libraryDeleteBook` или `libraryDeleteReader`, например "Cannot delete a book that is currently borrowed." Отказ обычно приходит раньше, в `beginDelete`, так что это вторая линия защиты.

Побочные эффекты. При успехе меняет библиотеку. Представления и флаг несохранённых изменений обрабатывает вызывающий код.

Вызывает. `libraryDeleteBook`, `libraryDeleteShown` (books), `libraryDeleteShown` (readers), `libraryDeleteReader` и `isBooks`.

Вызывается из. `guiRecordsDrawDialogs`.

### deleteQuestion

```cpp
static std::string deleteQuestion(const RecordDialog &dialog)
```

Строит текст вопроса диалога Delete или Shown. Формы слов следуют за числом.

Параметры.

- `dialog`: диалог удаления. Только чтение.

Результат. Новая строка: "Delete 3 shown books?" или "Delete 1 shown book?" для Shown, "Delete ISBN <isbn>?" для книги, "Delete reader <code>?" для читателя и "Delete reader <code> and release their book?" для читателя, у которого есть книга.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `libraryReaderByCode`, `format`, `pluralWord`, `pane`, `isBooks` и `shownCount`.

Вызывается из. `guiRecordsDrawDialogs`.

### sortBooks

```cpp
static void sortBooks(ImGuiID key, bool descending)
```

Задаёт ключ и направление сортировки представления книг и перестраивает его через `libraryRefreshView`. Представление сначала фильтрует, а затем сортирует, поэтому фильтр сохраняется.

Параметры.

- `key`: ключ сортировки как идентификатор столбца таблицы: 1 название, 2 год, 3 цена (`BookSortKey`). Это `ImGuiID`, выданный столбцу.
- `descending`: true для порядка от большего к меньшему или от Z к A.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Задаёт `g_app.books.sortKey` и `descending` и переписывает представление. Библиотека и флаг несохранённых изменений не меняются.

Вызывает. `libraryRefreshView` (books).

Вызывается из. `applySort` и `guiRecordsSortBooks`.

### sortReaders

```cpp
static void sortReaders(ImGuiID key, bool descending)
```

Задаёт ключ и направление сортировки представления читателей и перестраивает его через `libraryRefreshView`.

Параметры.

- `key`: ключ сортировки как идентификатор столбца: 1 фамилия, 2 имя, 3 дата выдачи (`ReaderSortKey`).
- `descending`: true для порядка от большего к меньшему или от Z к A.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Задаёт `g_app.readers.sortKey` и `descending` и переписывает представление. Библиотека и флаг несохранённых изменений не меняются.

Вызывает. `libraryRefreshView` (readers).

Вызывается из. `applySort` и `guiRecordsSortReaders`.

### applySort

```cpp
static void applySort(PaneId id)
```

Читает щелчок по заголовку столбца таблицы и сортирует. После щелчка ImGui помечает параметры сортировки как изменённые. Первый параметр называет столбец и направление, и функция вызывает `sortBooks` или `sortReaders`. Столбец без ключа сортировки (идентификатор 0, например ISBN или Genre) ничего не меняет. В конце пометка сбрасывается.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Может изменить настройки сортировки и перестроить представление. Должна вызываться, пока таблица открыта, после `TableHeadersRow`.

Вызывает. `isBooks`, `sortBooks` и `sortReaders`.

Вызывается из. `drawTable`.

### drawCells

```cpp
static void drawCells(PaneId id, const char *const *cells, int count, bool selected)
```

Рисует ячейки одной строки таблицы. Первая ячейка, ключ, это выбираемый элемент на всю строку, и щелчок выделяет запись, сохраняя её ключ в состоянии страницы. Остальные ячейки это обычный текст в следующих столбцах.

Параметры.

- `id`: панель.
- `cells`: тексты ячеек, `count` штук. Первый это ключ (ISBN или код). Берётся взаймы, не null.
- `count`: число столбцов, 5 для книг и 6 для читателей.
- `selected`: true, чтобы нарисовать строку выделенной.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Щелчок задаёт `page(id).selected` равным ключу.

Вызывает. `page`.

Вызывается из. `drawRow`.

### drawRow

```cpp
static void drawRow(PaneId id, size_t row, bool selected)
```

Собирает и рисует одну показанную строку. Строка книги содержит ISBN, название, год, цену вида "12.34 EUR" и название жанра. Строка читателя содержит код, фамилию, имя, название взятой книги (ISBN, если книга не найдена, и "none", если выдачи нет), дату выдачи и дату возврата ("none", если пусто).

Параметры.

- `id`: панель.
- `row`: позиция среди показанных строк, от 0 до `shownCount(id) - 1`. Это индекс в представлении, которое даёт запись.
- `selected`: true, чтобы нарисовать строку выделенной.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Только рисование и щелчок, обрабатываемый в `drawCells`.

Вызывает. `libraryBookByIsbn`, `formatPrice`, `formatDate`, `isBooks` и `drawCells`.

Вызывается из. `drawTable`.

### syncSortColumn

```cpp
static void syncSortColumn(PaneId id)
```

Переносит стрелку сортировки в заголовке таблицы на столбец, который выбрала сортировка из меню. Сортировка из меню Sort меняет представление напрямую, поэтому заголовку нужно сообщить. Об этом просит флаг `syncSort` страницы, а функция сбрасывает флаг и задаёт направление столбца, у которого ключ сортировки как у представления.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Сбрасывает `page(id).syncSort` и задаёт направление сортировки одного столбца таблицы. Без флага ничего не делает. Должна вызываться после настройки столбцов.

Вызывает. `page`, `pane` и `isBooks`.

Вызывается из. `drawTable`.

### drawTable

```cpp
static void drawTable(PaneId id)
```

Рисует таблицу панели. Если нет показанных строк, пишет "No books yet." (пустая библиотека) или "No books match the filter." и останавливается. Иначе рисует сортируемую прокручиваемую таблицу с закреплённым заголовком, обрабатывает сортировку через `applySort` и рисует только видимые строки через clipper списка, поэтому даже 1000 строк работают быстро. Таблица сохраняет внутреннюю ширину не меньше 560 пикселей и ниже неё прокручивается вбок.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Вызывает `syncSortColumn`, `applySort` и `drawRow`, поэтому может изменить сортировку и выделение.

Вызывает. `page`, `pane`, `shownCount`, `totalCount`, `rowKey`, `applySort`, `drawRow` и `syncSortColumn`.

Вызывается из. `guiRecordsDrawPane`.

### drawSearchRow

```cpp
static void drawSearchRow(PaneId id)
```

Рисует строку фильтра: список из трёх критериев и поля ввода. У текстового критерия (Title, Surname, Name) одно поле с подсказкой "type to filter". У диапазонного критерия (Year и Price для книг, Borrowed для читателей) два поля "from" и "to". Каждое изменение вызывает `runSearch`, поэтому таблица следует за набором.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Здесь нет. Неверное значение сообщает `runSearch` в строке состояния.

Побочные эффекты. Меняет введённые тексты и критерий страницы и после изменения вызывает `runSearch`.

Вызывает. `page`, `pane`, `isBooks` и `runSearch`.

Вызывается из. `guiRecordsDrawPane`.

### drawToolbar

```cpp
static void drawToolbar(PaneId id)
```

Рисует кнопки панели: Add, Edit, Delete и "Shown (N)", где N это число показанных строк. Edit и Delete недоступны без выделения. Shown недоступна, когда не показана ни одна строка.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Щелчок вызывает `beginForm` (Add и Edit) или `beginDelete` (Delete и Shown), которые открывают диалог или задают отказ.

Вызывает. `format`, `page`, `shownCount`, `beginForm` и `beginDelete`.

Вызывается из. `guiRecordsDrawPane`.

### guiRecordsDrawPane

```cpp
void guiRecordsDrawPane(PaneId id)
```

Рисует одну панель целиком в таком порядке: заголовок, кнопки, строка фильтра и таблица. `drawFrame` вызывает её один раз для Books и один раз для Readers внутри их дочерних окон.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. То, что делают нарисованные элементы: выделение, фильтр, сортировка и открытие диалогов.

Вызывает. `pane`, `drawTable`, `drawSearchRow` и `drawToolbar`.

Вызывается из. `drawFrame`.

### guiRecordsShowAll

```cpp
void guiRecordsShowAll(PaneId id)
```

Эта функция и следующие шесть это команды меню Books и Readers. Каждая делает то же, что соответствующая кнопка в панели, и ничего своего не добавляет.

Show all стирает введённые поля поиска панели и применяет пустой фильтр, так что снова показаны все записи. Выбранный в списке критерий сохраняется.

Параметры.

- `id`: панель.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Стирает `query`, `boundA` и `boundB` страницы и запускает `runSearch`, который задаёт "Showing N of N books."

Вызывает. `page` и `runSearch`.

Вызывается из. `drawPaneMenu`.

### guiRecordsOpenForm

```cpp
void guiRecordsOpenForm(PaneId id, bool editing)
```

Открывает форму Add (`editing` равно false) или форму Edit выбранной записи (`editing` равно true). Это вариант кнопок Add и Edit в меню.

Параметры.

- `id`: панель.
- `editing`: true для Edit, false для Add.

Результат. Ничего.

Ошибки. Нет. Edit без выделения ничего не открывает (см. `beginForm`).

Побочные эффекты. Открывает диалог через `beginForm`.

Вызывает. `beginForm`.

Вызывается из. `drawPaneMenu`.

### guiRecordsOpenDelete

```cpp
void guiRecordsOpenDelete(PaneId id, bool shown)
```

Начинает удаление выбранной записи (`shown` равно false) или всех показанных записей (`shown` равно true). Это вариант кнопок Delete и Shown в меню.

Параметры.

- `id`: панель.
- `shown`: true для всех показанных записей.

Результат. Ничего.

Ошибки. Здесь нет. Отказ для выданной книги попадает в строку состояния (см. `beginDelete`).

Побочные эффекты. Открывает диалог или задаёт отказ через `beginDelete`.

Вызывает. `beginDelete`.

Вызывается из. `drawPaneMenu`.

### guiRecordsOpenDeleteBy

```cpp
void guiRecordsOpenDeleteBy(PaneId id, int key)
```

Открывает диалог "Delete by" для одного критерия. Это единственный путь к этому диалогу, через подменю Delete by.

Параметры.

- `id`: панель.
- `key`: критерий от 0 до 3, в порядке подписей в `deleteKeys`.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Открывает диалог через `beginDeleteBy`.

Вызывает. `beginDeleteBy`.

Вызывается из. `drawPaneMenu`.

### guiRecordsSortBooks

```cpp
void guiRecordsSortBooks(BookSortKey key, bool descending)
```

Сортирует книги из меню Sort. После сортировки устанавливает флаг, по которому следующий `drawTable` переносит стрелку заголовка таблицы на новый столбец.

Параметры.

- `key`: `SortByTitle`, `SortByYear` или `SortByPrice`.
- `descending`: true для порядка от большего к меньшему или от Z к A.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Вызывает `sortBooks` и устанавливает `page(PaneId::Books).syncSort`.

Вызывает. `page` и `sortBooks`.

Вызывается из. `drawSortMenu`.

### guiRecordsSortReaders

```cpp
void guiRecordsSortReaders(ReaderSortKey key, bool descending)
```

Сортирует читателей из меню Sort и устанавливает флаг для стрелки таблицы, как `guiRecordsSortBooks`.

Параметры.

- `key`: `ReaderSortBySurname`, `ReaderSortByName` или `ReaderSortByDateBorrowed`.
- `descending`: true для порядка от большего к меньшему или от Z к A.

Результат. Ничего.

Ошибки. Нет.

Побочные эффекты. Вызывает `sortReaders` и устанавливает `page(PaneId::Readers).syncSort`.

Вызывает. `page` и `sortReaders`.

Вызывается из. `drawSortMenu`.

### guiRecordsHasSelection

```cpp
bool guiRecordsHasSelection(PaneId id)
```

Сообщает, есть ли в панели выбранная запись. Меню использует это, чтобы отключать Edit selected и Delete selected.

Параметры.

- `id`: панель.

Результат. true, если выбранный ключ не пуст.

Ошибки. Нет.

Побочные эффекты. Нет.

Вызывает. `page`.

Вызывается из. `drawPaneMenu`.

### drawDeleteByForm

```cpp
static void drawDeleteByForm(RecordDialog &dialog)
```

Рисует содержимое диалога "Delete by": поля ввода и живую строку под ними. У диапазонного критерия поля From и To. У любого другого критерия одно поле, подписанное названием критерия с заглавной буквы, например "Title" или "Surname". Когда поле меняется, `updateDeleteMatches` пересчитывает. Строка говорит "Enter the <caption> to delete by.", пока ничего не введено, "1 book matches." для одной записи и "N books match." для любого другого числа, включая 0.

Параметры.

- `dialog`: открытый диалог удаления. Используются его поля и `matched`, а введённые поля меняются на месте.

Результат. Ничего.

Ошибки. Здесь нет. Неверная граница сохраняется в `dialog.error`, который диалог показывает красным.

Побочные эффекты. Меняет введённый текст диалога и после изменения вызывает `updateDeleteMatches`.

Вызывает. `pluralWord`, `pane`, `textField`, `deleteKeys`, `criterionIsRange`, `capital`, `criterionEmpty` и `updateDeleteMatches`.

Вызывается из. `guiRecordsDrawDialogs`.

### guiRecordsDrawDialogs

```cpp
void guiRecordsDrawDialogs(void)
```

Рисует единственный открытый диалог записи посередине окна и обрабатывает его кнопки. Заголовок это "Add book", "Edit reader", "Delete books by title", "Delete shown", "Delete book" и так далее, за которым идёт фиксированный идентификатор `###RecordDialog`, так что окно сохраняет свою личность при смене заголовка. Тело это форма, форма удаления по критерию или вопрос. Ошибка диалога показывается красным. Кнопки это Cancel и затем Add (названа как заголовок), Apply или Delete. Для удаления по критерию вторая кнопка недоступна, пока ничего не совпадает.

Параметры. Нет. Работает с `g_dialog`.

Результат. Ничего.

Ошибки. Add или Edit, которые отклонило ядро, оставляют диалог открытым и показывают сообщение красным. Удаление, которое не удалось, закрывает диалог и показывает сообщение в красной строке состояния.

Побочные эффекты. Cancel вызывает `guiRecordsCloseDialogs`. Кнопка формы вызывает `submitRecord`. Кнопка удаления вызывает `deleteByCriterion` (Delete by) или `deleteRecords`, закрывает диалог и вызывает `guiComplete`. Сообщение это "Deleted N books." для Delete by, "Deleted N shown books." для Shown (N это число показанных строк, прочитанное до удаления) и "Change applied. Press Save to write the files." для одиночного Delete.

Вызывает. `format`, `pluralWord`, `guiSetStatus`, `guiComplete`, `pane`, `isBooks`, `shownCount`, `guiRecordsCloseDialogs`, `submitRecord`, `drawBookForm`, `drawReaderForm`, `deleteKeys`, `deleteByCriterion`, `deleteRecords`, `deleteQuestion` и `drawDeleteByForm`.

Вызывается из. `drawFrame`.

Пример. Delete by с названием "ring" и 2 совпадениями без выдачи: кнопка Delete удаляет обе книги, диалог закрывается, а строка состояния говорит "Deleted 2 books."

## Существующие библиотечные функции

Программа вызывает указанные ниже функции из стандартных библиотек C и C++, Dear ImGui, GLFW и
OpenGL. Они не являются функциями проекта. Ни одна из них не ищет, не сортирует и не удаляет записи:
эти алгоритмы реализованы в написанных вручную функциях выше. В каждой строке указаны функция, её назначение и функции проекта, которые её вызывают.

### Стандартная библиотека C и C++

| Заголовок | Функция | Назначение | Где используется |
| --- | --- | --- | --- |
| `<cstring>` | `size_t strlen(const char *text)` | Длина текста | `textUtils.cpp`: `parseDigits`, `parseDate`. `guiRecords.cpp`: `copyText`, `copyFormText` |
| `<cstring>` | `int strcmp(const char *a, const char *b)` | Точное сравнение ISBN или кода читателя | `library.cpp`: `libraryBookByIsbn`, `bookHolder`, `libraryReaderByCode`. `fileStorage.cpp`: `checkLoaded` |
| `<cstring>` | `int memcmp(const void *a, const void *b, size_t n)` | Сравнивает магическую строку журнала | `fileStorage.cpp`: `readValidJournal` |
| `<cstring>` | `void *memcpy(void *dest, const void *src, size_t n)` | Копирует проверенный текст формы в поле записи или магическую строку в заголовок журнала | `guiRecords.cpp`: `copyText`. `fileStorage.cpp`: `writeJournal` |
| `<cstring>` | `void *memset(void *dest, int value, size_t n)` | Заполняет статистику, остаток текстового поля или временную библиотеку журнала нулями | `library.cpp`: `libraryStatistics`. `guiRecords.cpp`: `copyText`. `fileStorage.cpp`: `recoverJournal` |
| `<cctype>` | `int isdigit(int c)` | Определяет, является ли символ цифрой | `textUtils.cpp`: `isDigit` |
| `<cctype>` | `int tolower(int c)` | Преобразует заглавную букву в строчную | `textUtils.cpp`: `foldAscii` |
| `<cctype>` | `int toupper(int c)` | Делает первую букву подписи поля заглавной | `guiRecords.cpp`: `capital` |
| `<cstdio>` | `int vsnprintf(char *buf, size_t n, const char *fmt, va_list args)` | Формирует форматированные тексты и сообщения | `textUtils.cpp`: `format`, `failf` |
| `<cstdio>` | `int fprintf(FILE *stream, const char *fmt, ...)` | Выводит ошибку GLFW | `guiMain.cpp`: `onError` |
| `<cstdio>` | `int fputs(const char *text, FILE *stream)` | Выводит ошибку запуска | `guiMain.cpp`: `main` |
| `<cstdio>` | `FILE *fopen(const char *name, const char *mode)`, `FILE *_wfopen(...)` | Открывает файл `.tmp` или журнал для двоичной записи | `fileStorage.cpp`: `openBinaryWrite` |
| `<cstdio>` | `size_t fwrite(const void *ptr, size_t size, size_t n, FILE *stream)` | Записывает заголовок или блок записей | `fileStorage.cpp`: `writeAll` |
| `<cstdio>` | `int fflush(FILE *stream)`, `int fclose(FILE *stream)` | Сбрасывает и закрывает записанный файл | `fileStorage.cpp`: `syncFile`, `writeTable`, `writeJournal` |
| `<cstdio>` | `int fileno(FILE *)`, `int _fileno(FILE *)` | Дескриптор потока для `_commit` или `fsync` | `fileStorage.cpp`: `syncFile` |
| `<cstdarg>` | `va_start`, `va_end` | Читают дополнительные аргументы форматированного текста | `textUtils.cpp`: `format`, `failf` |
| `<charconv>` | `std::from_chars(const char *first, const char *last, int32_t &value)` | Считывает цифры в число с проверкой на переполнение | `textUtils.cpp`: `parseDigits` |
| `<string>` | `std::string`, `std::to_string(int)` | Черновики форм, тексты фильтров и сообщения. Текст года в форме Edit и таблице | `textUtils.cpp`, `guiMain.cpp`, `guiRecords.cpp` |
| `<algorithm>` | `std::max(a, b)` | Наименьшая внутренняя ширина таблицы | `guiRecords.cpp`: `drawTable` |
| `<filesystem>` | `std::filesystem::path`, `operator/` | Формирует пути к файлам в папке данных | `fileStorage.cpp`: `libraryLoad`, `librarySave`, `libraryDropSave` |
| `<filesystem>` | `bool exists(const path &p, std::error_code &ec)` | Проверяет, какие файлы данных есть и есть ли журнал | `fileStorage.cpp`: `libraryLoad`, `recoverJournal` |
| `<filesystem>` | `uintmax_t file_size(const path &p, std::error_code &ec)` | Длина файла данных или журнала | `fileStorage.cpp`: `readTable`, `readValidJournal` |
| `<filesystem>` | `void rename(const path &from, const path &to, std::error_code &ec)` | Заменяет файл данных готовым файлом `.tmp` | `fileStorage.cpp`: `writeTable` |
| `<filesystem>` | `bool remove(const path &p, std::error_code &ec)` | Удаляет журнал и оставшиеся файлы `.tmp` | `fileStorage.cpp`: `removeQuietly`, `recoverJournal`, `librarySave` |
| `<filesystem>` | `bool create_directory(const path &p, std::error_code &ec)` | Создаёт папку по умолчанию `data` | `guiMain.cpp`: `prepareLibrary` |
| `<filesystem>` | `bool is_directory(const path &p, std::error_code &ec)` | Проверяет папку данных | `guiMain.cpp`: `prepareLibrary` |
| `<filesystem>` | `bool is_regular_file(const path &p, std::error_code &ec)` | Проверяет наличие файла шрифта | `guiMain.cpp`: `initImGui` |
| `<fstream>` | `std::ifstream`, `read` | Считывает файл данных или журнал | `fileStorage.cpp`: `readTable`, `readRecords`, `readValidJournal` |
| `<io.h>` (Windows), `<unistd.h>` (Linux) | `int _commit(int fd)`, `int fsync(int fd)` | Принудительно записывает данные, а в Linux также папку данных, на диск | `fileStorage.cpp`: `syncFile`, `syncDirectory` |
| `<fcntl.h>`, `<unistd.h>` (Linux) | `int open(const char *path, int flags)`, `int close(int fd)` | Открывает и закрывает папку данных, чтобы её можно было сбросить | `fileStorage.cpp`: `syncDirectory` |

### Dear ImGui 1.93 (third_party/imgui)

| Функция | Назначение | Где используется |
| --- | --- | --- |
| `IMGUI_CHECKVERSION`, `CreateContext`, `DestroyContext`, `GetCurrentContext`, `GetIO`, `StyleColorsDark`, `GetStyle`, `ImFontAtlas::AddFontFromFileTTF`, `ImGuiStyle::ScaleAllSizes` | Запуск, настройка стиля и завершение ImGui, загрузка шрифта | `guiMain.cpp`: `initImGui`, `main` |
| `NewFrame`, `Render`, `GetDrawData` | Начало и завершение кадра | `guiMain.cpp`: `renderFrame` |
| `ImGui_ImplGlfw_InitForOpenGL`, `ImGui_ImplGlfw_NewFrame`, `ImGui_ImplGlfw_Shutdown`, `ImGui_ImplOpenGL3_Init`, `ImGui_ImplOpenGL3_NewFrame`, `ImGui_ImplOpenGL3_RenderDrawData`, `ImGui_ImplOpenGL3_Shutdown` | Подключение ImGui к вводу GLFW и отрисовке OpenGL | `guiMain.cpp`: `initImGui`, `renderFrame`, `main` |
| `BeginMainMenuBar`, `EndMainMenuBar`, `BeginMenu`, `EndMenu`, `MenuItem`, `Separator` | Строка меню, меню File и два меню таблиц | `guiMain.cpp`: `drawMenuBar`, `drawPaneMenu`, `drawSortMenu` |
| `Begin`, `End`, `SetNextWindowPos`, `SetNextWindowSize`, `BeginChild`, `EndChild`, `GetContentRegionAvail`, `GetFrameHeight`, `GetTextLineHeightWithSpacing` | Главное окно и две панели | `guiMain.cpp`: `drawFrame`. `guiRecords.cpp`: `drawSearchRow`, `drawTable` |
| `OpenPopup`, `IsPopupOpen`, `BeginPopupModal`, `CloseCurrentPopup`, `EndPopup`, `GetMainViewport` | Модальные диалоги в центре окна | `guiMain.cpp`: `drawUnsaved`. `guiRecords.cpp`: `guiRecordsDrawDialogs` |
| `Text`, `TextUnformatted`, `TextColored`, `TextWrapped`, `PushStyleColor`, `PopStyleColor`, `GetStyleColorVec4` | Строки текста, состояния и ошибок | `guiMain.cpp`, `guiRecords.cpp` |
| `Button`, `SameLine`, `BeginDisabled`, `EndDisabled`, `AlignTextToFramePadding`, `SetNextItemWidth`, `PushID`, `PopID` | Кнопки и компоновка | `guiMain.cpp`, `guiRecords.cpp` |
| `InputTextWithHint` (с `std::string`, из `imgui_stdlib`), `Combo` | Текстовые поля и списки | `guiRecords.cpp`: `textField`, `drawSearchRow`, `drawBookForm` |
| `BeginTable`, `EndTable`, `TableSetupColumn`, `TableSetupScrollFreeze`, `TableHeadersRow`, `TableNextRow`, `TableNextColumn`, `TableGetSortSpecs`, `TableSetColumnSortDirection` (из `imgui_internal.h`), `Selectable`, `ImGuiListClipper` | Таблицы, сортировка по заголовкам, стрелка после сортировки в меню, выбор строк и отрисовка только видимых строк | `guiRecords.cpp`: `drawTable`, `applySort`, `drawCells`, `syncSortColumn` |

### GLFW 3.4 (third_party/glfw) и OpenGL

| Функция | Назначение | Где используется |
| --- | --- | --- |
| `glfwSetErrorCallback`, `glfwInit`, `glfwTerminate` | Запуск и завершение GLFW | `guiMain.cpp`: `main` |
| `glfwWindowHint`, `glfwCreateWindow`, `glfwMakeContextCurrent`, `glfwSwapInterval`, `glfwSetWindowCloseCallback` | Создание окна и его контекста OpenGL | `guiMain.cpp`: `openWindow` |
| `glfwGetWindowContentScale`, `glfwSetWindowSizeLimits` | Масштаб монитора и минимальный размер окна | `guiMain.cpp`: `initImGui` |
| `glfwWindowShouldClose`, `glfwSetWindowShouldClose`, `glfwWaitEventsTimeout`, `glfwGetWindowAttrib` | Главный цикл и закрытие | `guiMain.cpp`: `runLoop`, `onClose`, `drawFrame` |
| `glfwGetFramebufferSize`, `glfwSwapBuffers`, `glViewport`, `glClearColor`, `glClear` | Область отрисовки, очистка и отображение кадра | `guiMain.cpp`: `renderFrame` |
