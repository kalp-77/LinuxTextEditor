# Text Editor for Ubuntu

A minimal, terminal-based text editor written in C using POSIX APIs and raw terminal control with `termios`.

This editor supports advance text editing, file saving, syntax highlighting for C/C++ files, and works directly in the terminal — no external libraries required.

---

## Features

- Open and edit text files from the terminal
- Real-time editing with raw input mode
- Supports basic keybindings (arrow keys, backspace, etc.)
- Save and load files using system calls
- Syntax highlighting for `.c`, `.cpp`, `.h` files
- Clean status bar and help messages
- Built using low-level system APIs (`read`, `write`, `open`, `termios`)
- Can build, compile and test c/c++ code using this text editor.

---

## Compilation

```bash
make filename.c
```

## Screenshots

### Editor on startup
![Startup Screenshot](img1.png)

### Editing a C file with syntax highlighting
![Syntax Highlighting](img2.png)

