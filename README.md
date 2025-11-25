# MyTerm

## Overview
MyTerm is a custom terminal emulator implemented using the **FLTK GUI library** in C++.  
It replicates several key features of a Unix shell while providing a graphical multi-tab interface.

---

## Requirements

### Dependencies
- **FLTK (Fast Light Toolkit)** – GUI library  
- **g++ compiler** (for C++17 or later)  
- **Linux/Unix system** (for fork, execvp, signals, etc.)

To install g++ (if not installed):
```bash
sudo apt install g++
```

To install make:
```bash
sudo apt install make
```

To install FLTK (if not installed):
```bash
sudo apt install libfltk1.3-dev
```

For font-related libraries, you may also need:
```bash
sudo apt install libfontconfig1-dev
```

---

## Compilation and Execution

To compile the terminal:
```bash
make clean
make run
```
---

## Running the Program

Run the compiled binary:
```bash
./myterm
```

---


## Features & Shortcuts

| Shortcut | Function |
|-----------|-----------|
| **Ctrl + T** | Open a new tab |
| **Ctrl + Q** | Close the current tab (cannot close the last one) |
| **Ctrl + C** | Send SIGINT to running process (interrupt command) |
| **Ctrl + Z** | Send SIGTSTP to suspend process |
| **Ctrl + Shift + C** | Copy text |
| **Ctrl + Shift + V** | Paste text |
| **Ctrl + A** | Jump to start of command |
| **Ctrl + E** | Jump to end of command |
| **Ctrl + R** | Reverse search command history |
| **Tab** | Autocomplete filenames in current directory |
| **Up Arrow** | Previous command in history |
| **Down Arrow** | Next command in history |


---

## Example Commands

```bash
ls -l
echo Hello World
cat file.txt | grep keyword
cd /home/user/Documents
multiWatch -n 5 ["ls -l", "date", "echo test"]
```

---

## Notes

- Each tab maintains its **own state**, including process, working directory, and history.
- The terminal supports **Unicode** and **Devanagari text rendering** via Noto fonts.
- The GUI design follows the **Ubuntu terminal theme** (purple background, white text).
- The terminal handles **multiline commands** (ending with `\`) correctly.
- All operations (including `ping`, `sleep`, etc.) are handled asynchronously.

---

