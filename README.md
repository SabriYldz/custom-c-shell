# Custom C Shell

A lightweight, fully functional Linux terminal emulator written from scratch in C. This project demonstrates core concepts of Systems Programming, low-level system architecture, and concurrency.

## 🚀 Features

*   **Process Management:** Executes standard Linux commands using core system calls (`fork`, `execvp`, `wait`).
*   **I/O Redirection:** Handles input, output, append, and error redirection (`<`, `>`, `>>`, `2>`).
*   **Background Processing:** Supports running processes in the background using `&`.
*   **Signal Handling:** Manages system signals gracefully without crashing the shell.

*   ## 💻 Usage

To compile and run the shell, use the following commands in your terminal:

```bash
# Compile the code
gcc -o myshell main.c

# Run the shell
./myshell
