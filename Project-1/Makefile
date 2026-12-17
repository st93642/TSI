NAME		= individualProjectGui
CXX			= g++
CC			= gcc
IMGUI_DIR	= third_party/imgui
GLFW_DIR	= third_party/glfw
INCLUDES	= -Isrc/core -Isrc/gui -isystem $(IMGUI_DIR) -isystem $(IMGUI_DIR)/backends \
			-isystem $(IMGUI_DIR)/misc/cpp
FLAGS		= $(INCLUDES) $(GLFW_INCLUDE) -MMD -MP
CXXFLAGS	= -std=c++17 -Wall -Wextra -Wpedantic -Werror $(FLAGS)
VENDOR_FLAGS	= -std=c++17 -w $(FLAGS)
GLFW_CFLAGS	= -w -MMD -MP -I$(GLFW_DIR)/include $(GLFW_DEFINES)
GLFW_COMMON	= context init input monitor platform vulkan window egl_context osmesa_context \
			null_init null_monitor null_window null_joystick

ifeq ($(OS),Windows_NT)
SHELL		= cmd.exe
EXE			= .exe
RUN			= $(NAME).exe
GLFW_INCLUDE	= -isystem $(GLFW_DIR)/include
GLFW_DEFINES	= -D_GLFW_WIN32
GLFW_SOURCES	= $(GLFW_COMMON) win32_init win32_joystick win32_monitor win32_module \
			win32_thread win32_time win32_window wgl_context
LDLIBS		= -static -lopengl32 -lgdi32 -luser32 -lshell32
RMDIR		= cmd /c if exist obj rmdir /s /q obj
RM			= cmd /c if exist $(1) del /f /q $(1) >nul 2>&1 & exit /b 0
MKDIR		= cmd /c mkdir "$(1)" 2>nul & exit /b 0
else
EXE			=
RUN			= ./$(NAME)
RMDIR		= rm -rf obj
RM			= rm -f $(1)
MKDIR		= mkdir -p "$(1)"
# GLFW=vendor builds the bundled GLFW 3.4 (X11); otherwise a system glfw3 is used when found.
ifneq ($(GLFW),vendor)
SYSTEM_GLFW	:= $(shell pkg-config --exists glfw3 2>/dev/null && echo yes)
endif
ifeq ($(SYSTEM_GLFW),yes)
GLFW_INCLUDE	= $(shell pkg-config --cflags glfw3)
GLFW_SOURCES	=
LDLIBS		= $(shell pkg-config --libs glfw3) -lGL
else
GLFW_INCLUDE	= -isystem $(GLFW_DIR)/include
GLFW_DEFINES	= -D_GLFW_X11 -D_DEFAULT_SOURCE
GLFW_SOURCES	= $(GLFW_COMMON) x11_init x11_monitor x11_window xkb_unicode posix_module \
			posix_time posix_thread posix_poll glx_context linux_joystick
LDLIBS		= -lGL -lX11 -lpthread -ldl -lm
endif
endif

CORE_OBJS	= $(patsubst %.cpp,obj/%.o,$(wildcard src/core/*.cpp))
GUI_OBJS	= $(patsubst %.cpp,obj/%.o,$(wildcard src/gui/*.cpp))
IMGUI_OBJS	= $(addprefix obj/$(IMGUI_DIR)/,imgui.o imgui_draw.o imgui_tables.o imgui_widgets.o \
			backends/imgui_impl_glfw.o backends/imgui_impl_opengl3.o misc/cpp/imgui_stdlib.o)
GLFW_OBJS	= $(patsubst %,obj/$(GLFW_DIR)/src/%.o,$(GLFW_SOURCES))
OBJS		= $(CORE_OBJS) $(GUI_OBJS) $(IMGUI_OBJS) $(GLFW_OBJS)

all:		$(NAME)$(EXE)

$(NAME)$(EXE):	$(OBJS)
	$(CXX) $^ -o $@ $(LDLIBS)

obj/src/%.o:	src/%.cpp
	@$(call MKDIR,$(@D))
	$(CXX) $(CXXFLAGS) -c $< -o $@

obj/$(IMGUI_DIR)/%.o:	$(IMGUI_DIR)/%.cpp
	@$(call MKDIR,$(@D))
	$(CXX) $(VENDOR_FLAGS) -c $< -o $@

obj/$(GLFW_DIR)/src/%.o:	$(GLFW_DIR)/src/%.c
	@$(call MKDIR,$(@D))
	$(CC) $(GLFW_CFLAGS) -c $< -o $@

run:		$(NAME)$(EXE)
	$(RUN) data

clean:
	$(RMDIR)

fclean:		clean
	$(call RM,$(NAME)$(EXE))

re:
	$(MAKE) fclean
	$(MAKE) all

format-check:
	clang-format --dry-run -Werror --style=file $(wildcard src/*/*.cpp src/*/*.h)

-include $(OBJS:.o=.d)

.PHONY:		all run clean fclean re format-check
