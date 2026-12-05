CXX := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -O2
PKGCONFIG := pkg-config

GTKMM_CFLAGS := $(shell $(PKGCONFIG) --cflags gtkmm-4.0)
GTKMM_LIBS := $(shell $(PKGCONFIG) --libs gtkmm-4.0)

SQLITE_CFLAGS := $(shell $(PKGCONFIG) --cflags sqlite3)
SQLITE_LIBS := $(shell $(PKGCONFIG) --libs sqlite3)


SRCS := src/main.cpp \
        src/calendar.cpp \
        src/monthgrid.cpp \
        src/sql_event_repository.cpp \
        src/new_event_dialog.cpp \
        src/edit_event_dialog.cpp \
        src/sql_event_repository.cpp  \
	src/sql_settings_repository.cpp \
	src/preferences_dialog.cpp \
	src/information_dialog.cpp \
	src/diphone.cpp \
	src/dictionary.cpp \
	src/synthesizer.cpp \
        src/calendar_window.cpp

OBJS := $(SRCS:.cpp=.o)
DEPS := $(OBJS:.o=.d)
TARGET := speakencal

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) -o $@ $^ $(GTKMM_LIBS) $(SQLITE_LIBS) -lm

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) $(GTKMM_CFLAGS) $(SQLITE_CFLAGS) -c $< -o $@

-include $(DEPS)

clean:
	rm -f $(OBJS) $(DEPS) $(TARGET)
