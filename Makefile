CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pthread

demo: demo.cpp safe_stack.h
	$(CXX) $(CXXFLAGS) demo.cpp -o demo

stress: stress.cpp safe_stack.h
	$(CXX) $(CXXFLAGS) -g -fsanitize=thread stress.cpp -o stress

test: stress
	./stress

clean:
	rm -rf demo stress *.dSYM

.PHONY: test clean
