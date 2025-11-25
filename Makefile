CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra `fltk-config --cxxflags` -I./src
LDFLAGS = `fltk-config --ldflags`

SRC_DIR = src
OBJ_DIR = obj

TARGET = myterm

SOURCES = $(SRC_DIR)/main.cpp \
          $(SRC_DIR)/gui.cpp \
          $(SRC_DIR)/commands.cpp \
          $(SRC_DIR)/history.cpp \
          $(SRC_DIR)/autocomplete.cpp \
          $(SRC_DIR)/multiwatch.cpp \
          $(SRC_DIR)/utils.cpp

OBJECTS = $(OBJ_DIR)/main.o \
          $(OBJ_DIR)/gui.o \
          $(OBJ_DIR)/commands.o \
          $(OBJ_DIR)/history.o \
          $(OBJ_DIR)/autocomplete.o \
          $(OBJ_DIR)/multiwatch.o \
          $(OBJ_DIR)/utils.o

.PHONY: all clean run install-deps help

all: $(TARGET)

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(TARGET) $(LDFLAGS)
	@echo ""
	@echo "Build complete: $(TARGET)"
	@echo "Run with: ./$(TARGET)"
	@echo ""

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp | $(OBJ_DIR)
	@echo "Compiling $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR) $(TARGET)
	rm -f .temp.*.txt
	@echo "Clean complete"

install-deps:
	@echo "Installing FLTK dependencies..."
	@echo "Ubuntu/Debian: sudo apt-get install libfltk1.3-dev g++ make"
	@echo "Fedora/RHEL: sudo dnf install fltk-devel gcc-c++ make"
	@echo "Arch Linux: sudo pacman -S fltk gcc make"

run: $(TARGET)
	./$(TARGET)

help:
	@echo "MyTerm Makefile Commands:"
	@echo "  make              - Build the project"
	@echo "  make clean        - Remove build files"
	@echo "  make run          - Build and run the program"
	@echo "  make install-deps - Show dependency installation commands"
	@echo "  make help
