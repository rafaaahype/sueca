CXX ?= c++
CXXFLAGS ?= -O2
FLAGS := -std=c++17 -Wall -Wextra -Wpedantic
CORE := src/core/Game.cpp src/ai/Bot.cpp src/net/Tcp.cpp src/net/Session.cpp src/core/Quinto.cpp src/ai/QuintoBot.cpp src/net/QuintoSession.cpp
UI := src/ui/App.cpp src/ui/QuintoScreen.cpp src/main.cpp
HEADERS := $(wildcard src/*/*.h)
ASSETS := $(wildcard assets/cards/* assets/fonts/*)
ifeq ($(OS),Windows_NT)
EXE := .exe
NETLIB := -lws2_32 -liphlpapi
endif

.PHONY: all test
all: build/sueca$(EXE)

build/sueca$(EXE): $(CORE) $(UI) $(HEADERS) $(ASSETS)
	mkdir -p build
	cp -R assets build/
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(FLAGS) $(CORE) $(UI) $(LDFLAGS) $$(pkg-config --cflags --libs raylib) $(NETLIB) -o $@

build/sueca_tests$(EXE): $(CORE) tests/SuecaTests.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(FLAGS) $(CORE) tests/SuecaTests.cpp $(LDFLAGS) $(NETLIB) -o $@

test: build/sueca_tests$(EXE)
	./build/sueca_tests$(EXE)
