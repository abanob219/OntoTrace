CXX ?= c++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wpedantic
.PHONY: all test evaluate clean
all: build/ontotrace
build:
	mkdir -p build
build/ontotrace: src/main.cpp src/ontotrace.cpp include/ontotrace.hpp | build
	$(CXX) $(CXXFLAGS) -Iinclude src/main.cpp src/ontotrace.cpp -o $@
build/ontotrace_tests: tests/test_graph.cpp src/ontotrace.cpp include/ontotrace.hpp | build
	$(CXX) $(CXXFLAGS) -Iinclude tests/test_graph.cpp src/ontotrace.cpp -o $@
test: build/ontotrace_tests
	./build/ontotrace_tests
evaluate: all test
	python3 tools/evaluate.py
clean:
	rm -rf build
