/*
 Date:        10/02/2026
 Name:        James Ma
 Description: gsh is a simple shell for games. It keeps asking for a command
              and either runs a built-in (exit, path, ls) or runs a game
              from the game folder. Input for a game can be read from a
              file using <.
 */

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_ARGS 128
#define MAX_FILES 256
#define TEMP_FILE "/tmp/gsh_help.txt"

// path to the game folder, can be changed with the path command
char repo[1024];


// prints the one error message to stderr (used for every error)
void print_error()
{
    char error_message[30] = "An error has occurred\n";
    fflush(stdout);
    if (write(STDERR_FILENO, error_message, strlen(error_message)) < 0)
        return;
    fflush(stderr);
}

// returns 1 if the path exists and is a directory, 0 if not
int is_directory(char *path)
{
    struct stat st;
    if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
        return 1;
    return 0;
}

// prints one line of ls output in the form "name: description"
// the description comes from running the game with --help
void print_description(char *name)
{
    char full_path[2048];
    sprintf(full_path, "%s/%s", repo, name);

    fflush(stdout);
    int pid = fork();
    if (pid == 0) {
        // child: point stdout at the temp file so the --help text gets
        // saved there, then run the game
        int fd = open(TEMP_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        dup2(fd, STDOUT_FILENO);
        close(fd);

        char *args[] = {name, "--help", NULL};
        execvp(full_path, args);
        exit(1);    // exec failed, file just stays empty
    }

    // parent waits for the game to finish printing
    wait(NULL);

    // read the description back in and delete the temp file
    char desc[4096] = "";
    FILE *fp = fopen(TEMP_FILE, "r");
    if (fp != NULL) {
        int n = fread(desc, 1, sizeof(desc) - 1, fp);
        desc[n] = '\0';
        fclose(fp);
    }
    remove(TEMP_FILE);

    // take off the newline at the end so each game fits on one line
    int len = strlen(desc);
    while (len > 0 && desc[len - 1] == '\n') {
        desc[len - 1] = '\0';
        len--;
    }

    // nothing printed (or the game couldn't run) means (empty)
    if (len == 0)
        printf("%s: (empty)\n", name);
    else
        printf("%s: %s\n", name, desc);
}

// ls command: lists every file in the game folder in sorted order
// along with its description
void do_ls()
{
    DIR *dir = opendir(repo);
    if (dir == NULL) {
        print_error();
        return;
    }

    // save the file names, skipping hidden files and . and ..
    char names[MAX_FILES][256];
    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && count < MAX_FILES) {
        if (entry->d_name[0] == '.')
            continue;
        strcpy(names[count], entry->d_name);
        count++;
    }
    closedir(dir);

    // bubble sort the names so they're in alphabetical order
    char temp[256];
    for (int i = 0; i < count - 1; i++) {
        for (int j = 0; j < count - 1 - i; j++) {
            if (strcmp(names[j], names[j + 1]) > 0) {
                strcpy(temp, names[j]);
                strcpy(names[j], names[j + 1]);
                strcpy(names[j + 1], temp);
            }
        }
    }

    // print each game with its description
    for (int i = 0; i < count; i++)
        print_description(names[i]);
    fflush(stdout);
}

// runs a game from the game folder using fork and execvp
// input_file is the file after < or NULL if there's no redirection
void run_game(char **args, char *input_file)
{
    int fd = -1;

    // open the input file first so the game never runs if the file is bad
    if (input_file != NULL) {
        fd = open(input_file, O_RDONLY);
        if (fd < 0) {
            print_error();
            return;
        }
    }

    // build the full path to the game
    char full_path[2048];
    sprintf(full_path, "%s/%s", repo, args[0]);

    fflush(stdout);
    int pid = fork();
    if (pid < 0) {
        print_error();
    }
    else if (pid == 0) {
        // child: read stdin from the file if there was a <
        if (fd >= 0) {
            dup2(fd, STDIN_FILENO);
            close(fd);
        }
        execvp(full_path, args);

        // only get here if exec failed (game missing or not executable)
        print_error();
        exit(1);
    }
    else {
        // parent waits for the game to finish before the next prompt
        wait(NULL);
    }

    if (fd >= 0)
        close(fd);
}

int main(int argc, char *argv[])
{
    // gsh needs exactly one argument and it has to be a directory
    if (argc != 2 || !is_directory(argv[1])) {
        print_error();
        exit(1);
    }
    snprintf(repo, sizeof(repo), "%s", argv[1]);

    // turn off buffering on stdin so gsh only reads one line at a time
    // and the game gets the rest of the input
    setvbuf(stdin, NULL, _IONBF, 0);

    char *line = NULL;
    size_t size = 0;

    // main loop: print the prompt, read a line, run it
    while (1) {
        printf("gsh> ");
        fflush(stdout);
        if (getline(&line, &size, stdin) == -1)
            break;    // end of input

        // split the line into words, skipping extra spaces and tabs
        char *args[MAX_ARGS];
        int count = 0;
        char *rest = line;
        char *word;
        while ((word = strsep(&rest, " \t\n")) != NULL) {
            if (strlen(word) > 0 && count < MAX_ARGS - 1) {
                args[count] = word;
                count++;
            }
        }
        args[count] = NULL;

        // empty line isn't an error, just prompt again
        if (count == 0)
            continue;

        // check for redirection: only one < is allowed, it needs a command
        // before it, and exactly one file name after it
        char *input_file = NULL;
        int num_redirects = 0;
        int pos = -1;
        for (int i = 0; i < count; i++) {
            if (strcmp(args[i], "<") == 0) {
                num_redirects++;
                pos = i;
            }
        }
        if (num_redirects > 1) {
            print_error();
            continue;
        }
        if (num_redirects == 1) {
            if (pos == 0 || pos != count - 2) {
                print_error();
                continue;
            }
            // cut the < and file name off so they aren't passed to the game
            input_file = args[pos + 1];
            args[pos] = NULL;
            count = pos;
        }

        // exit takes no arguments
        if (strcmp(args[0], "exit") == 0) {
            if (count != 1)
                print_error();
            else
                exit(0);
        }
        // path takes exactly one argument, which must be a directory
        else if (strcmp(args[0], "path") == 0) {
            if (count != 2 || !is_directory(args[1]))
                print_error();
            else
                strcpy(repo, args[1]);
        }
        else if (strcmp(args[0], "ls") == 0) {
            do_ls();
        }
        // anything else is treated as a game
        else {
            run_game(args, input_file);
        }
    }

    free(line);
    return 0;
}
