CXX = g++
CXXFLAGS = -std=c++17 `fltk-config --cxxflags` -I./src
LDFLAGS = `fltk-config --ldflags`

TARGET = main
SOURCES = main.cpp
OBJECTS = $(SOURCES:.cpp=.o)

.PHONY: all clean run install-deps

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(TARGET) $(LDFLAGS) -lfontconfig

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET)

run: $(TARGET)
	./$(TARGET)

install-deps:
	@echo "Installing FLTK..."
	@echo "Ubuntu/Debian: sudo apt-get install libfltk1.3-dev"
	@echo "Fedora/RHEL: sudo yum install fltk-devel"
	@echo "macOS: brew install fltk"
