# Command Shell

A small command shell written in C. You point it at a folder of programs, and it lists them, runs them, and can feed them input from a file. It was built to launch command-line games, so it's named `gsh`, short for "game shell."

This was a project for Operating Systems (COP 4600) at the University of South Florida, Fall 2026.

## Build

```sh
cd src
make
```

Requires `gcc` and `make`. Run `make clean` to remove the binary.

## Usage

```sh
./gsh <folder>
```

| Command | Description |
| --- | --- |
| `ls` | List the files in the folder in sorted order, each with the description it prints for `--help` |
| `path <folder>` | Switch to a different folder |
| `exit` | Quit the shell |
| `<program> [args]` | Run a program from the folder |
| `<program> [args] < <file>` | Run a program with its input read from a file |

`ls` runs every file in the folder with `--help`, so only use folders you trust.

## Example

With a folder holding two scripts, `greet` and `quiet`, and a `name.txt` containing `Ada`:

```
$ ./gsh programs/
gsh> ls
greet: Says hello to the name it reads.
quiet: (empty)
gsh> greet < name.txt
Hello, Ada!
gsh> exit
```

## How it works

- Each program runs in a child process made with `fork` and `execvp`, and the shell waits for it to finish.
- For `<`, the child replaces its standard input with the file using `dup2` before the program starts.
- `ls` sends each program's `--help` output to a temporary file, then reads it back as the description.
- Every error prints the same message to standard error, as the assignment required.

## Limits

- Only input redirection is supported, with spaces around `<`. There are no pipes, output redirection, quoting, or background jobs.
- Programs run only from the chosen folder, not from the system `PATH`.
