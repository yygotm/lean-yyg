CXXFLAGS ?= -O3 -DNDEBUG
CXXFLAGS += -std=c++20 -Wall -Wextra -Wpedantic

.PHONY: all clean
all: scopecheck

scopecheck: main.cpp app_fields.hpp kernel.hpp inductive.hpp quotient.hpp naturals.hpp literals.hpp json.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) main.cpp $(LDLIBS) -o $@

clean:
	rm -f scopecheck
