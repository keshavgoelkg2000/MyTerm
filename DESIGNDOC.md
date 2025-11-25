# Design Document  
**Project:** MyTerm
**Course:** CS69201 – Computing Lab Project
**Author:** Keshav Goel 
**Roll Number:** 25CS60R26 

---

## 1. Graphical User Interface

### Goal
Design and implement a terminal-like graphical interface using the **FLTK (Fast Light Toolkit)** library to simulate an interactive shell window with multiple tabs.

### Design Idea
The interface uses a **main window** (`Fl_Window`) containing an **FL_Tabs** widget that hosts multiple terminal sessions. Each tab holds an **output region** and an **input box**. 
- `Fl_Multiline_Output`: Displays the command output, simulating the shell’s standard output. 
- `MyInput`: A subclass of `Fl_Input` that customizes user input behavior, intercepting keystrokes for shortcuts and command submission. 

Each session is represented by a `TabState` structure that stores its process data, child PIDs, I/O pipe descriptors, and command history context.

### Core Concept
A GUI layer (event-driven FLTK callbacks) manages terminal state. Input and output are bound through user-defined event handlers—particularly `handleEnter()` for Enter key events and `handleAutocomplete()` for tab completion.

---

## 2. Run an External Command

### Goal
Execute commands entered in the input box using Linux system calls and display their output in the GUI.

### Design Idea
FLTK’s event callback spawns a UNIX process pipeline when a command is entered. The implementation uses:
- `fork()`: To spawn a child process.
- `pipe()`: To capture output.
- `execvp()`: To replace the child’s image with the command binary. 

The parent process monitors the output file descriptor non-blockingly, updating the GUI via the `checkCommandOutput()` timer callback.

### Core Concept
The architecture decouples **process execution** from **GUI rendering** using asynchronous file descriptors, ensuring seamless, non-blocking operation.

---

## 3. Multiline Unicode Input

### Goal
Allow multi-line command input using a backslash continuation (`\`) while supporting wide Unicode text input.

### Design Idea
The input box detects a trailing backslash, prompting continuation through the `continueML` flag in `TabState`. Unicode input is handled via FLTK’s internal UTF-8 widget rendering and UTF-safe fonts (`setlocale`, Noto font).

### Core Concept
The terminal maintains continuity across multi-line commands, assembling input buffer fragments until execution triggers.

---

## 4. Input Redirection

### Goal
Redirect standard input from a file using `< filename`.

### Design Idea
The parser inspects the command for `<` and extracts the filename token. The new file descriptor replaces standard input via `dup2(fd, STDIN_FILENO)`. 

### Core Concept
A minimal parser in `redirect()` modifies file descriptors before executing the binary, thereby integrating POSIX redirection semantics seamlessly.

---

## 5. Output Redirection

### Goal
Support redirection using `> filename` to send output into a file.

### Design Idea
The same `redirect()` function handles output redirection by replacing `STDOUT_FILENO` with an open file descriptor created using `O_WRONLY | O_CREAT | O_TRUNC`.

### Core Concept
This modular logic allows combined redirection (`cmd < in.txt > out.txt`) by applying file manipulations before `execvp`.

---

## 6. Pipe Implementation

### Goal
Enable pipeline command execution (`cmd1 | cmd2 | cmd3`).

### Design Idea
A custom `pipes()` function creates N−1 pipes for N commands. Each child process connects to appropriate pipe ends using `dup2()`. After forking, `execvp()` runs each stage, chaining commands together like Bash’s pipe operator.

### Core Concept
Standard UNIX inter-process communication is reconstructed using low-level syscalls, showing how separate processes can form continuous data streams.

---

## 7. multiWatch Command

### Goal
Provide a custom multi-process watch utility to monitor multiple commands in parallel at fixed intervals.

### Design Idea
The function `executeMultiWatch()` starts each command in an infinite loop via `fork()` children that append command output to unique temporary files. 
An active `MultiWatchData` structure maintains state and timer-based polling (`multiWatchMonitor()` reads appended frames). 

### Core Concept
Implements concurrent command monitoring using **periodic polling + child process management**, leveraging `Fl::add_timeout()` for scheduled checks.

---

## 8. Line Navigation with Ctrl+A and Ctrl+E

### Goal
Allow cursor movement to the beginning or end of the current line using `Ctrl+A` and `Ctrl+E`.

### Design Idea
Handled in `MyInput::handle()` which overrides FLTK’s keyboard event. `Ctrl+A` moves the cursor after the prompt (`>` marker), while `Ctrl+E` moves it to the end.

### Core Concept
Keyboard event interception gives intuitive terminal navigation similar to readline behavior.

---

## 9. Interrupting Commands (Ctrl+C, Ctrl+Z)

### Goal
Send OS-level signals to running processes for termination or suspension.

### Design Idea
Implemented in the global `shortcuts()` function. Detects key combinations using `Fl::event_key()` and dispatches:
- `SIGINT` (Ctrl+C) to kill foreground child.
- `SIGTSTP` (Ctrl+Z) to suspend running child. 
It gracefully cleans up pipes and reactivates input.

### Core Concept
Bridges GUI input with process control using POSIX signal mechanisms integrated via FLTK event handlers.

---

## 10. Searchable Shell History

### Goal
Implement a persistent, reverse-searchable command history (`Ctrl+R`).

### Design Idea
History stored in `~/.myterm_history` file using `loadHistory()` and `saveToHistory()`. 
`searchHistory()` applies substring and longest-common-substring search logic to find nearest matches.

### Core Concept
Implements lightweight persistent shell-like history using string comparison; includes fuzzy match fallback when no exact result is found.

---

## 11. Autocomplete Feature

### Goal
Provide filename-based tab completion using the `Tab` key.

### Design Idea
The input widget intercepts Tab presses, extracts the last token, and scans the current directory using `opendir()` and `readdir()`. 
If:
- **One match:** Auto-fills directly. 
- **Multiple matches:** Displays numbered suggestion list in output and activates autocomplete selection mode.

### Core Concept
Implements command-line autocompletion logic linked with filesystem directory iteration, making user experience interactive and dynamic.

---

## Conclusion

The **MyTerm** project demonstrates a full-fledged shell emulator that integrates:
- FLTK GUI 
- UNIX process and signal handling 
- Asynchronous I/O and pipes 
- Advanced usability features (autocomplete, history, multitasking) 

The design successfully bridges GUI event-based loops with low-level POSIX system calls, giving a complete learning experience in operating system-level programming and event-driven design.


