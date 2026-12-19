CXX = g++
FLAGS = -Wall -Wextra -std=c++17 -fPIC -I. $(shell pkg-config --cflags Qt5Widgets Qt5Network)
LIBS = $(shell pkg-config --libs Qt5Widgets Qt5Network)
DATA = $(wildcard storage/*.cpp processing/*.cpp)
GUI = $(wildcard interface/*.cpp)
HEADERS = $(wildcard */*.h)
OBJECTS = $(patsubst %.cpp,build/%.o,$(DATA) $(GUI))
all: QuarantineDB

build/%.o: %.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(FLAGS) -c $< -o $@

QuarantineDB: build/main.o $(OBJECTS)
	$(CXX) $^ -o $@ $(LIBS)

test: build/tests/check.o $(OBJECTS)
	$(CXX) $^ -o build/check $(LIBS)
	QT_QPA_PLATFORM=offscreen ./build/check

clean:
	rm -rf build QuarantineDB
.PHONY: all clean test
