CXXFLAGS = -std=c++20 -O3 -Wall -Wextra -fvisibility=hidden
LIBS = -l:libcairo.so.2 -l:libX11.so.6
BUNDLE = Dynamic AQ.vst3
TARGET = Dynamic\ AQ.vst3/Contents/x86_64-linux/Dynamic\ AQ.so
all: $(TARGET)
$(TARGET): legacy/plugin.cpp engine.hpp legacy/editor.hpp panel.hpp Makefile
	mkdir -p "$(BUNDLE)/Contents/x86_64-linux"
	$(CXX) $(CXXFLAGS) -fPIC -shared -Wl,-z,defs legacy/plugin.cpp $(LIBS) -o "$@"
check: all
	mkdir -p build
	$(CXX) $(CXXFLAGS) legacy/tests.cpp $(LIBS) -o build/tests
	./build/tests
install: all
	mkdir -p "$(HOME)/.vst3"
	cp -R "$(BUNDLE)" "$(HOME)/.vst3/"
.PHONY: all check install
