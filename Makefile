CXXFLAGS ?= -O3 -DNDEBUG
CXXFLAGS += -std=c++20 -Wall -Wextra -Wpedantic

.PHONY: all clean
all: ayu

SOURCES = main.cpp app_fields.hpp kernel.hpp inductive.hpp quotient.hpp naturals.hpp literals.hpp json.hpp

ayu scopecheck: $(SOURCES)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) main.cpp $(LDLIBS) -o $@

ayu-arena scopecheck-arena: $(SOURCES)
	$(CXX) $(CPPFLAGS) -DSCOPECHECK_ARENA -DSCOPECHECK_GMP $(CXXFLAGS) $(LDFLAGS) main.cpp $(LDLIBS) -lgmpxx -lgmp -o $@

clean:
	rm -f ayu ayu-arena scopecheck scopecheck-arena
