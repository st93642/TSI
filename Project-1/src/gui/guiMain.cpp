#include "guiApp.h"
#include "fileStorage.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "textUtils.h"

#include <GLFW/glfw3.h>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>

constexpr int GL_MAJOR = 3;
constexpr int GL_MINOR = 0;
constexpr const char *GLSL_VERSION = "#version 130";
constexpr double FRAME_WAIT_SECONDS = 0.016;
const ImVec4 CLEAR_COLOR(0.12f, 0.12f, 0.13f, 1.0f);
constexpr float MENU_STATUS_GAP = 4.0f;
constexpr float STATS_LINES = 2.0f;
constexpr float MIN_PANE_H = 1.0f;
constexpr int SORT_KINDS = 3;
const BookSortKey BOOK_SORT_KEYS[SORT_KINDS] = {SortByTitle, SortByYear, SortByPrice};
const char *const BOOK_SORT_NAMES[SORT_KINDS] = {"Title", "Year", "Price"};
const ReaderSortKey READER_SORT_KEYS[SORT_KINDS] = {ReaderSortBySurname, ReaderSortByName,
													ReaderSortByDateBorrowed};
const char *const READER_SORT_NAMES[SORT_KINDS] = {"Surname", "Name", "Borrowed"};

AppState g_app = {};
static std::string g_statusText;
static bool g_statusOk = true;
static bool g_askClose = false;
static bool g_quit = false;
static GLFWwindow *g_window = NULL;
static bool g_failedStartup = false;
static std::string g_failError;
static bool g_saveFailed = false;
static bool g_savePartial = false;
const char *const RECOVERY_TEXT[] = {"", "Finished an interrupted save. ",
									 "Deleted a damaged save journal. "};

bool guiSetStatus(bool ok, const char *message)
{
	g_statusOk = ok;
	g_statusText = message != NULL ? message : "";
	return ok;
}

static void setCountStatus(const char *note, const char *verb)
{
	const size_t books = g_app.library.bookCount;
	const size_t readers = g_app.library.readerCount;
	guiSetStatus(true, format("%s%s %zu %s and %zu %s.", note, verb, books,
							  pluralWord(books, "book", "books"), readers,
							  pluralWord(readers, "reader", "readers"))
						   .c_str());
}

static bool saveFiles(void)
{
	char error[ERROR_CAPACITY];
	int replaced = 0;
	if (!librarySave(&g_app.library, g_app.directory.c_str(), &replaced, error))
	{
		g_saveFailed = true;
		g_savePartial = g_savePartial || replaced > 0;
		if (g_savePartial)
			return guiSetStatus(
				false, format("%s The save will be finished at the next start.", error).c_str());
		return guiSetStatus(false, error);
	}
	g_saveFailed = false;
	g_savePartial = false;
	g_app.unsaved = false;
	setCountStatus("", "Saved");
	return true;
}

void guiComplete(const char *message)
{
	g_app.unsaved = true;
	libraryRefreshView(&g_app.library, &g_app.books);
	libraryRefreshView(&g_app.library, &g_app.readers);
	guiSetStatus(true,
				 message != NULL ? message : "Change applied. Press Save to write the files.");
	guiRecordsSync();
}

static void askClose(void)
{
	guiRecordsCloseDialogs();
	if (g_app.unsaved)
		g_askClose = true;
	else
		g_quit = true;
}

static void drawSortMenu(PaneId id)
{
	if (!ImGui::BeginMenu("Sort"))
		return;
	for (int i = 0; i < SORT_KINDS; ++i)
	{
		if (id == PaneId::Books)
		{
			const bool current = g_app.books.sortKey == BOOK_SORT_KEYS[i];
			if (ImGui::MenuItem(BOOK_SORT_NAMES[i], NULL, current))
				guiRecordsSortBooks(BOOK_SORT_KEYS[i], current ? !g_app.books.descending : false);
		}
		else
		{
			const bool current = g_app.readers.sortKey == READER_SORT_KEYS[i];
			if (ImGui::MenuItem(READER_SORT_NAMES[i], NULL, current))
				guiRecordsSortReaders(READER_SORT_KEYS[i],
									  current ? !g_app.readers.descending : false);
		}
	}
	ImGui::EndMenu();
}

static void drawPaneMenu(PaneId id, const char *title, const char *const *keys)
{
	const size_t shown = id == PaneId::Books ? g_app.books.count : g_app.readers.count;
	if (!ImGui::BeginMenu(title))
		return;
	if (ImGui::MenuItem("Show all"))
		guiRecordsShowAll(id);
	ImGui::Separator();
	if (ImGui::MenuItem("Add"))
		guiRecordsOpenForm(id, false);
	ImGui::BeginDisabled(!guiRecordsHasSelection(id));
	if (ImGui::MenuItem("Edit selected"))
		guiRecordsOpenForm(id, true);
	if (ImGui::MenuItem("Delete selected"))
		guiRecordsOpenDelete(id, false);
	ImGui::EndDisabled();
	ImGui::BeginDisabled(shown == 0);
	const std::string deleteShown = format("Delete shown (%zu)", shown);
	if (ImGui::MenuItem(deleteShown.c_str()))
		guiRecordsOpenDelete(id, true);
	ImGui::EndDisabled();
	if (ImGui::BeginMenu("Delete by"))
	{
		for (int i = 0; i < DELETE_KINDS; ++i)
		{
			const std::string item = format("By %s", keys[i]);
			if (ImGui::MenuItem(item.c_str()))
				guiRecordsOpenDeleteBy(id, i);
		}
		ImGui::EndMenu();
	}
	ImGui::Separator();
	drawSortMenu(id);
	ImGui::EndMenu();
}

static void drawMenuBar(void)
{
	const char *flag = g_app.unsaved ? "Unsaved changes" : "Saved";
	const float spacing = ImGui::GetStyle().ItemSpacing.x;
	const ImVec4 flagColor =
		g_app.unsaved ? GUI_RED : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
	const ImVec4 statusColor = g_statusOk ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : GUI_RED;
	if (!ImGui::BeginMainMenuBar())
		return;
	if (ImGui::BeginMenu("File"))
	{
		if (ImGui::MenuItem("Save", NULL, false, g_app.unsaved))
			saveFiles();
		if (ImGui::MenuItem("Exit"))
			askClose();
		ImGui::EndMenu();
	}
	drawPaneMenu(PaneId::Books, "Books", BOOK_DELETE_KEYS);
	drawPaneMenu(PaneId::Readers, "Readers", READER_DELETE_KEYS);
	ImGui::SameLine(0.0f, spacing * MENU_STATUS_GAP);
	ImGui::TextColored(flagColor, "%s", flag);
	ImGui::SameLine(0.0f, spacing * MENU_STATUS_GAP);
	ImGui::TextColored(statusColor, "%s", g_statusText.c_str());
	ImGui::EndMainMenuBar();
}

static void drawUnsaved(void)
{
	if (g_askClose && !ImGui::IsPopupOpen("Unsaved changes"))
		ImGui::OpenPopup("Unsaved changes");
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
							ImVec2(0.5f, 0.5f));
	if (!ImGui::BeginPopupModal("Unsaved changes", NULL, ImGuiWindowFlags_AlwaysAutoResize))
		return;
	ImGui::TextUnformatted("Save changes before closing?");
	if (g_savePartial)
	{
		ImGui::TextColored(GUI_RED, "The last save was only partly written.");
		ImGui::TextColored(GUI_RED, "The next start will finish it, even after Discard.");
	}
	const bool save = ImGui::Button("Save", GUI_BUTTON);
	ImGui::SameLine();
	const bool discard = ImGui::Button("Discard", GUI_BUTTON);
	ImGui::SameLine();
	const bool cancel = ImGui::Button("Cancel", GUI_BUTTON);
	if (discard && g_saveFailed && !g_savePartial)
		libraryDropSave(g_app.directory.c_str());
	g_quit = discard || (save && saveFiles());
	if (save || discard || cancel)
	{
		g_askClose = false;
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}

static void drawStats(void)
{
	const Library *library = &g_app.library;
	LibraryStatistics stats;
	libraryStatistics(library, &stats);
	if (library->bookCount == 0)
		ImGui::TextUnformatted(
			"Books: 0    Total value: 0.00 EUR    Avg price: none (empty library)");
	else
		ImGui::Text("Books: %zu    Total value: %s EUR    Avg price: %s EUR", library->bookCount,
					formatPrice(stats.totalCents).c_str(), formatPrice(stats.averageCents).c_str());
	if (stats.borrowedCount == 0)
		ImGui::TextUnformatted("Loans: 0    Loan value: none (no loans)");
	else
		ImGui::Text("Loans: %zu    Loan value: %s EUR", stats.borrowedCount,
					formatPrice(stats.borrowedCents).c_str());
}

static void drawFrame(void)
{
	const ImGuiIO &io = ImGui::GetIO();
	const float top = g_failedStartup ? 0.0f : ImGui::GetFrameHeight();
	if (!g_failedStartup)
		drawMenuBar();
	ImGui::SetNextWindowPos(ImVec2(0.0f, top));
	ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, io.DisplaySize.y - top));
	ImGui::Begin("##library", NULL,
				 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
					 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus |
					 ImGuiWindowFlags_NoScrollbar);
	if (g_failedStartup)
	{
		ImGui::TextColored(GUI_RED, "Could not open the library.");
		ImGui::TextWrapped("Directory: %s", g_app.directory.c_str());
		ImGui::PushStyleColor(ImGuiCol_Text, GUI_RED);
		ImGui::TextWrapped("%s", g_failError.c_str());
		ImGui::PopStyleColor();
		if (ImGui::Button("Exit", GUI_BUTTON))
			glfwSetWindowShouldClose(g_window, GLFW_TRUE);
		ImGui::End();
		return;
	}
	const ImVec2 region = ImGui::GetContentRegionAvail();
	const float statsH = ImGui::GetTextLineHeightWithSpacing() * STATS_LINES + GUI_PAD * 2.0f;
	float paneH = region.y - statsH - GUI_PAD;
	if (paneH < MIN_PANE_H)
		paneH = MIN_PANE_H;
	ImGui::BeginChild("BooksPane", ImVec2((region.x - GUI_PAD) * 0.5f, paneH),
					  ImGuiChildFlags_Borders);
	guiRecordsDrawPane(PaneId::Books);
	ImGui::EndChild();
	ImGui::SameLine(0.0f, GUI_PAD);
	ImGui::BeginChild("ReadersPane", ImVec2(0.0f, paneH), ImGuiChildFlags_Borders);
	guiRecordsDrawPane(PaneId::Readers);
	ImGui::EndChild();
	drawStats();
	guiRecordsDrawDialogs();
	drawUnsaved();
	ImGui::End();
}

const char *const FONT_FILES[] = {"C:/Windows/Fonts/segoeui.ttf",
								  "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
								  "/usr/share/fonts/TTF/DejaVuSans.ttf"};

static void onClose(GLFWwindow *window)
{
	if (g_failedStartup)
		return;
	glfwSetWindowShouldClose(window, GLFW_FALSE);
	askClose();
}

static void onError(int code, const char *text)
{
	fprintf(stderr, "GLFW error %d: %s\n", code, text);
}

static void renderFrame(void)
{
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();
	drawFrame();
	ImGui::Render();
	int width = 0;
	int height = 0;
	glfwGetFramebufferSize(g_window, &width, &height);
	glViewport(0, 0, width, height);
	glClearColor(CLEAR_COLOR.x, CLEAR_COLOR.y, CLEAR_COLOR.z, CLEAR_COLOR.w);
	glClear(GL_COLOR_BUFFER_BIT);
	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	glfwSwapBuffers(g_window);
}

static bool openWindow(void)
{
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, GL_MAJOR);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, GL_MINOR);
	glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
	glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
	g_window = glfwCreateWindow(GUI_WINDOW_WIDTH, GUI_WINDOW_HEIGHT, "Library", NULL, NULL);
	if (g_window == NULL)
		return false;
	glfwMakeContextCurrent(g_window);
	glfwSwapInterval(1);
	glfwSetWindowCloseCallback(g_window, onClose);
	return true;
}

static bool initImGui(void)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO &io = ImGui::GetIO();
	std::error_code code;
	io.IniFilename = NULL;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	for (const char *file : FONT_FILES)
	{
		if (std::filesystem::is_regular_file(file, code) &&
			io.Fonts->AddFontFromFileTTF(file, GUI_FONT) != NULL)
			break;
	}
	ImGui::StyleColorsDark();
	float scale = 1.0f;
	glfwGetWindowContentScale(g_window, &scale, NULL);
	if (scale <= 0.0f)
		scale = 1.0f;
	ImGuiStyle &style = ImGui::GetStyle();
	style.FontSizeBase = GUI_FONT;
	style.ScaleAllSizes(scale);
	style.FontScaleDpi = scale;
	glfwSetWindowSizeLimits(g_window, (int)((float)GUI_MIN_WINDOW_WIDTH * scale),
							(int)((float)GUI_MIN_WINDOW_HEIGHT * scale), GLFW_DONT_CARE,
							GLFW_DONT_CARE);
	return ImGui_ImplGlfw_InitForOpenGL(g_window, true) && ImGui_ImplOpenGL3_Init(GLSL_VERSION);
}

static int prepareLibrary(const char *directory, bool requireExisting)
{
	std::error_code code;
	char error[ERROR_CAPACITY];
	RecoveryNote note = RecoveryNone;
	g_app.directory = directory;
	if (!requireExisting)
		std::filesystem::create_directory(directory, code);
	if (!std::filesystem::is_directory(directory, code))
		g_failError = requireExisting ? "The data folder was not found."
									  : "The data folder cannot be created.";
	else if (libraryLoad(&g_app.library, directory, &note, error))
	{
		libraryRefreshView(&g_app.library, &g_app.books);
		libraryRefreshView(&g_app.library, &g_app.readers);
		setCountStatus(RECOVERY_TEXT[note], "Loaded");
		guiRecordsSync();
		return 0;
	}
	else
		g_failError = error;
	g_failedStartup = true;
	return 1;
}

static void runLoop(void)
{
	while (!glfwWindowShouldClose(g_window))
	{
		glfwWaitEventsTimeout(FRAME_WAIT_SECONDS);
		if (!g_failedStartup && g_quit)
			break;
		if (glfwGetWindowAttrib(g_window, GLFW_ICONIFIED) == 0)
			renderFrame();
	}
}

int main(int argc, char *argv[])
{
	const char *directory = argc >= 2 ? argv[1] : "data";
	int failCode = 1;
	glfwSetErrorCallback(onError);
	if (!glfwInit())
		return 1;
	if (openWindow() && initImGui())
	{
		failCode = prepareLibrary(directory, argc >= 2);
		runLoop();
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplGlfw_Shutdown();
	}
	else
		fputs("Failed to start the user interface.\n", stderr);
	if (ImGui::GetCurrentContext() != NULL)
		ImGui::DestroyContext();
	glfwTerminate();
	return failCode;
}
