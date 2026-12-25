CXX ?= g++
CXXFLAGS ?= -O2 -DNDEBUG
FLAGS := -std=c++20 -fvisibility=hidden -isystem externo
SRC := $(filter-out %_win.cpp,$(wildcard src/*.cpp))
OBJ := $(SRC:src/%.cpp=obj/Linux/%.o)

bin/Linux/Aurora: $(OBJ)
	@mkdir -p $(@D)
	$(CXX) $(LDFLAGS) $^ -o $@ -ldl -pthread

obj/Linux/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(FLAGS) -MMD -MP -pthread -c $< -o $@

.PHONY: jogar limpar
jogar: bin/Linux/Aurora
	./bin/Linux/Aurora

limpar:
	rm -rf obj/Linux bin/Linux

-include $(OBJ:.o=.d)
