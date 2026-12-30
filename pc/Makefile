CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -MMD -MP $(shell pkg-config --cflags sdl2 cairo pangocairo vorbisfile)
LDFLAGS := $(shell pkg-config --libs sdl2 cairo pangocairo vorbisfile) -lm
ifeq ($(OS),Windows_NT)
LDFLAGS += -lws2_32 -mwindows
TARGET := tetriboy.exe
else
TARGET := tetriboy
endif

SRCS := src/main.cpp src/game.cpp src/renderer.cpp src/audio.cpp src/network.cpp src/cpu.cpp
OBJS := $(SRCS:.cpp=.o)
DEPS := $(OBJS:.o=.d)

.PHONY: all clean run appimage

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $(TARGET) $(LDFLAGS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

-include $(DEPS)

run: $(TARGET)
	./$(TARGET)

appimage: $(TARGET)
	bash build-appimage.sh

clean:
	rm -f $(OBJS) $(DEPS) $(TARGET)
