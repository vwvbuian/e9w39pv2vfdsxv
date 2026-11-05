CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Iinclude
CORE_SRC := src/model.cpp src/pli.cpp src/sample.cpp src/strategy.cpp src/profiling_context.cpp src/search_space.cpp
CORE_OBJ := $(CORE_SRC:.cpp=.o)
OBJ := $(CORE_OBJ) src/main.o src/tane.o
DEP := $(OBJ:.o=.d)

.PHONY: all clean test

all: pyro tane

pyro: $(CORE_OBJ) src/main.o
	$(CXX) $(CXXFLAGS) -o $@ $^

tane: $(CORE_OBJ) src/tane.o
	$(CXX) $(CXXFLAGS) -o $@ $^

# -MMD -MP: emit header dependencies into .d files, included below so that
# editing any header triggers a rebuild of all objects that include it.
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

-include $(DEP)

test: pyro tane
	./pyro --input testdata/person.csv --max-fd-error 0.2 --max-ucc-error 0.1
	./tane --input testdata/person.csv --max-fd-error 0.2 --max-ucc-error 0.1

clean:
	rm -f $(OBJ) $(DEP) pyro tane
