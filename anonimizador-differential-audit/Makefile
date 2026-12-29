CXX = clang++
CXXFLAGS = -O2 -std=c++23 -Wall -Wextra -Wpedantic
LDFLAGS =
.PHONY: all clean
all: audit
audit: audit.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $<
clean:
	rm -f audit
