# DESIGNDOC - MyTerm Custom Terminal

## Overview
This document describes the internal design and implementation details of **MyTerm**, a GUI-based custom terminal emulator built using the **FLTK** library in C++.  
It covers each major feature, explaining its purpose, design, and implementation.

---

## 1. Multi-Tab Architecture

### Goal
Allow users to open, close, and switch between multiple independent terminal tabs.

### Design
- Each tab is represented by a `TabState` structure containing:
  - Pointers to FLTK widgets (`Fl_Group`, `Fl_Multiline_Output`, `Fl_Input`)
  - The current process PID, buffers, and input state
- Tabs are managed via a global `std::vector<TabState*> tabList`.
- New tabs are created with **Ctrl+T** or via the **"+"** button.
- Tabs can be closed with **Ctrl+Q** or the **"×"** button in the tab label.
- Each tab maintains its own:
  - Command history
  - Running process (PID)
  - Multiline input buffer
  - Working directory

---

## 2. Non-Blocking Command Execution

### Goal
Allow running external shell commands (like `ls`, `ping`, etc.) without freezing the GUI.

### Design
- Implemented in `startCommand()`.
- Uses `fork()` + `execvp()` to execute child processes.
- Output is captured through a non-blocking pipe (`fcntl(O_NONBLOCK)`).
- FLTK’s `Fl::add_timeout()` is used to periodically read output and update the GUI asynchronously.
- Prevents GUI blocking for long-running commands (e.g., `ping`, `sleep`).
- **Ctrl+C** sends SIGINT to terminate running process.
- **Ctrl+Z** sends SIGTSTP to suspend.

---

## 3. Multiline Input Handling

### Goal
Support multi-line commands (like in bash) where a line ending with `\` continues input.

### Design
- The flag `continueML` in `TabState` tracks if command continuation is active.
- Commands ending with `\` are stored temporarily in `mlBuf`.
- When the final line (not ending in `\`) is entered, the accumulated command is executed as one.

---

## 4. Pipes and Redirection

### Goal
Support shell-style command chaining with `|`, `>`, and `<`.

### Design
- Parsing handled by helper functions:
  - `splitPipe(string &cmd)`
  - `redirect(string &cmd)`
  - `pipes(string &cmd)`
- Each segment of the pipe chain is executed using multiple forks and inter-process pipes.
- `dup2()` is used for input/output redirection.

---

## 5. Built-in Commands (`cd`, `history`)

### Design
- `cd` implemented in-process using `chdir()` and updates the prompt dynamically (`user@host:cwd>`).
- `history` command loads and displays commands stored in `~/.myterm_history`.
- Commands are logged via `saveToHistory()` and loaded via `loadHistory()`.

---

## 6. Process Control (Ctrl+C / Ctrl+Z)

### Design
- **Ctrl+C (SIGINT)** terminates the active foreground process using `kill(pid, SIGINT)`.
- **Ctrl+Z (SIGTSTP)** suspends it (`kill(pid, SIGTSTP)`).
- Handled in `shortcuts()` via FLTK’s event system.

---

## 7. Command History and Reverse Search

### Design
- Command history persisted to a file (`~/.myterm_history`).
- **Ctrl+R** activates reverse-i-search mode.
- User enters a search term, and matches are found using:
  - `searchHistory()`
  - `longestCommonSubstring()` for partial matching.

---

## 8. Autocomplete (Tab Key)

### Design
- Triggered on `FL_Tab` key via subclassed input widget `MyInput`.
- Lists matching filenames from current directory using `opendir()` + `readdir()`.
- If only one match, auto-fills the filename.
- If multiple, prints list of options to output area and allows numeric selection.

---

## 9. MultiWatch Command

### Goal
Run and monitor multiple commands simultaneously with periodic refresh.

### Design
- Syntax:  
  ```bash
  multiWatch [-n seconds] ["cmd1", "cmd2", "cmd3"]
  ```
- Implemented via `parseMultiWatch()` and `executeMultiWatch()`.
- Uses background child processes writing to temporary files (`.temp.pid_index.txt`).
- A timer (`multiWatchMonitor()`) periodically reads output and displays updates with timestamps.
- **Ctrl+C** stops all running multiWatch processes.
- `-n` flag sets custom refresh interval (default = 3 seconds).

---

## 10. Unicode and Font Support

### Design
- Uses **Noto Devanagari** font for full Unicode rendering.
- Set globally via:
  ```cpp
  Fl::set_font(FL_FREE_FONT, "/usr/share/fonts/truetype/noto/NotoSerifDevanagari-ExtraCondensedBlack.ttf");
  ```
- Ensures Hindi/Unicode text displays correctly.

---

## 11. Ubuntu-Style GUI Theme

### Design
- Dark purple background (`#300A24`), white text, flat minimal design.
- Defined in constants:
  ```cpp
  #define UBUNTU_BG fl_rgb_color(48, 10, 36)
  #define UBUNTU_TEXT FL_WHITE
  ```
- Output and input widgets styled with `FL_FLAT_BOX`.
- Uses flat black border between tabs and content.
- Buttons (“+”, “×”) colored in purple with orange hover feedback.

---

## 12. Overall Flow

### Initialization
1. Program creates FLTK window, sets color theme.
2. Initializes tab system with one default tab.
3. Sets keyboard shortcut handler (`Fl::add_handler(shortcuts)`).
4. Displays GUI and runs event loop (`Fl::run()`).

### Runtime
- User types command → handled by `handleEnter()`.
- Built-in commands processed directly.
- Other commands executed via `startCommand()` asynchronously.
- Output displayed live in `Fl_Multiline_Output`.
- Tabs can be switched, closed, or opened dynamically.

---

## 13. Error Handling and Safety

- Each child process forked safely with pipe close checks.
- Prevents closing the last tab (`fl_alert()` message).
- Cleans up zombie processes via `waitpid(WNOHANG)`.
- Ensures proper memory and file descriptor cleanup.

---

## 14. Additional Features

- **Reverse search and substring match** in history.
- **Autocomplete selection mode** (choose by number).
- **Unicode prompt and path expansion** (`~` → `$HOME`).
- **Async process monitoring** via FLTK timers.
- **User-specific persistent history** file.

---

## Conclusion

MyTerm demonstrates a complete integration of **process control**, **GUI event handling**, and **terminal features** using **C++ and FLTK**.  
It merges Unix-like shell functionality with a responsive graphical interface.
