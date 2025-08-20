#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <err.h>
#include <fcntl.h>

const char *WISH_PROMPT = "wish> ";
const char *ERR_MSG = "An error has occured\n";

char**
str_arr_realloc(char** curr_arr, uint8_t* curr_size) {
    uint8_t new_size = *curr_size * 2;
    (*curr_size) = new_size;
    return (char**) realloc(curr_arr, sizeof(char*) * new_size);
}

void
err_msg() {
    write(STDERR_FILENO, ERR_MSG, strlen(ERR_MSG));
}

char*
get_basename(char* path) {
    char *dup_path = strdup(path);
    char *delim = "/";
    char *prev_tok = NULL;
    char *tok = NULL;
    do  {
        prev_tok = tok;
    } while((tok = strsep(&dup_path, delim)));
    return prev_tok;
}

void
strip_newlines(char *str) {
    unsigned long str_len = strlen(str);

    for (int i = 0; i < str_len ; i++) {
        if (str[i] == '\n') {
            str[i] = '\0';
        }
    }
}

int
is_whitespace(char c) {
    return c == '\n' || c == '\t' || c == '\r';
}

void
trim_whitespace(char *str) {
    unsigned long str_len = strlen(str);
    int i = 0;
    int j = str_len - 1;
    while (is_whitespace(str[j])) {
        str[j--] = '\0';
    }
    while (is_whitespace(str[i])) {
        str[i++] = '\0';
    }
    return;
}

int
is_executable(char *path) {
    return access(path, X_OK);
}

int
find_executable_path(char** buf, char* command, char** path, uint8_t path_index) {
    for(uint8_t i = 0; i < path_index; i++) {
        char *exe_path = (char*) malloc(sizeof(char) * (strlen(command) + strlen(path[i]) + 1));
        sprintf(exe_path, "%s/%s", path[i], command);
        if (is_executable(exe_path) == 0) {
            *buf = (char*) malloc(sizeof(char) * strlen(exe_path));
            memcpy(*buf, exe_path, strlen(exe_path));
            return 0;
        }
    }
    return -1;
}


void
run_command(char*** path, uint8_t* path_index, uint8_t* path_size, char* command, char** args, u_int8_t arg_len) {
    //Check for built in
    if (strcmp(command, "exit") == 0) {
        if (arg_len != 0) {
            err_msg();
            return;
        }
        exit(0);
    } else if (strcmp(command, "pwd") == 0) {
        char *cwd = getcwd(NULL, 0);
        if (cwd == NULL) {
            err_msg();
            return;
        }
        write(STDOUT_FILENO, cwd, strlen(cwd));
        write(STDOUT_FILENO, "\n", strlen("\n"));
        free(cwd);
        return;
    } else if (strcmp(command, "cd") == 0) {
        if (arg_len != 1) {
            err_msg();
            return;
        }
        if (chdir(args[0]) == -1) {
            err_msg();
        }
        return;
    } else if (strcmp(command, "path") == 0) {
        if (arg_len != 1 || strlen(args[0]) <= 0 || args[0][0] != '/') {
            err_msg();
            return;
        }
        if (*path_index + 1 < *path_size) {
            (*path)[*path_index] = strdup(args[0]);
            (*path_index)++;
        } else {
            *path = str_arr_realloc(*path, path_size);
            (*path)[*path_index] = strdup(args[0]);
            (*path_index)++;
            (*path)[*path_size - 1] = NULL;
        }
        return;
    }

    int stdout_pipe[2];
    if (pipe(stdout_pipe) == -1) {
        //Pipe creation failed
        //TODO: Handle this
    }
    int stderr_pipe[2];
    if (pipe(stderr_pipe) == -1) {
        //Pipe creation failed
        //TODO: Handle this
    }

    int rc = fork();
    if (rc < 0) {
        //Child process failed to be created
        //TODO: Handle this
    } else if (rc == 0) {
        close(stdout_pipe[0]);
        close(stderr_pipe[0]);
        dup2(stdout_pipe[1], STDOUT_FILENO);
        dup2(stderr_pipe[1], STDERR_FILENO);
        close(stdout_pipe[1]);
        close(stderr_pipe[1]);
        //Execute command using execv to take over the child process
        char **full_arg_list = (char**) malloc(sizeof(char*) * (arg_len + 2));
        char *exec_name = get_basename(command);
        full_arg_list[0] = exec_name;
        for(uint8_t i = 0; i < arg_len; i++) {
            full_arg_list[i + 1] = args[i];
        }
        full_arg_list[arg_len + 1] = NULL;
        for (int i = 0; full_arg_list[i] != NULL; i++) {
            strip_newlines(full_arg_list[i]);
        }
        char *exe_path;
        //Make sure command is executable
        if (find_executable_path(&exe_path, command, *path, *path_index) == -1) {
            err_msg();
            exit(1);
        }
        execv(exe_path, full_arg_list);
    } else {
        close(stdout_pipe[1]);
        close(stderr_pipe[1]);
        char buffer[1024];
        ssize_t cnt;

        while((cnt = read(stdout_pipe[0], buffer, sizeof(buffer))) > 0) {
            write(STDOUT_FILENO, buffer, cnt);
        }
        while((cnt = read(stderr_pipe[0], buffer, sizeof(buffer))) > 0) {
            write(STDERR_FILENO, buffer, cnt);
        }
        close(stdout_pipe[0]);
        close(stderr_pipe[0]);
        wait(NULL);
    }
}

void
free_arr(void **arr, uint16_t len) {
    for(uint16_t i = 0; i < len; i++) {
        free(arr[i]);
    }
}

char**
load_wish_path() {
    char **path = (char**) malloc(sizeof(char*) * 2);
    path[0] = "/bin";
    path[1] = NULL;
    return path;
}

int main(int argc, char **argv) {

    char **path = load_wish_path();
    uint8_t path_index = 1;
    uint8_t path_size = 2;
    
    //Shell loop
    while (1) {
        //write print to stdout
        write(STDOUT_FILENO, WISH_PROMPT, strlen(WISH_PROMPT));

        //read in stdin
        char *line = NULL;
        size_t size = 0;
        ssize_t nread;
        nread=getline(&line, &size, stdin);
        
        // parse command passed in
        char *command = NULL;
        char **c_args = (char**)malloc(1 * sizeof(char*));
        int c_args_index = 0;
        uint8_t c_args_size = 1;

        char *delim = " ";
        char *token;
        for (unsigned int j = 0; (token = strsep(&line, delim)); j++) {
            //command, built-in, executable
            if (j == 0) {
                command = (char*)malloc(sizeof(char) * (strlen(token) + 1));
                memcpy(command, token, strlen(token) + 1);
                trim_whitespace(command);
            } else {
                //arguments
                char *arg = (char*)malloc(sizeof(char) * (strlen(token) + 1));
                memcpy(arg, token, strlen(token) + 1);
                trim_whitespace(arg);
                if (c_args_index < c_args_size) {
                    c_args[c_args_index++] = arg;
                } else {
                    c_args = str_arr_realloc(c_args, &c_args_size);
                    c_args[c_args_index++] = arg;
                }
            }
        }

        run_command(&path, &path_index, &path_size, command, c_args, c_args_index);

        //Free memory for command and arguments
        free(command);
        free_arr((void**) c_args, c_args_index);
        free(token);
        free(line);
    }
}
