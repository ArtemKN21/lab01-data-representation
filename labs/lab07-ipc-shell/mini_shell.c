#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>

#define MAX_INPUT 1024
#define MAX_ARGS 64

void parse_command(char *input, char **args)
{
    int i = 0;
    char *token = strtok(input, " \t\n");

    while (token != NULL && i < MAX_ARGS - 1) {
        args[i++] = token;
        token = strtok(NULL, " \t\n");
    }

    args[i] = NULL;
}

void wait_for_child(pid_t pid)
{
    int status;

    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            break;
        }
    }
}

void execute_pipeline(char **args, int pipe_index)
{
    int pipefd[2];

    args[pipe_index] = NULL;
    char **right_args = &args[pipe_index + 1];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return;
    }

    pid_t pid1 = fork();

    if (pid1 == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return;
    }

    if (pid1 == 0) {
        signal(SIGINT, SIG_DFL);

        close(pipefd[0]);

        if (dup2(pipefd[1], STDOUT_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }

        close(pipefd[1]);

        execvp(args[0], args);
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    pid_t pid2 = fork();

    if (pid2 == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        wait_for_child(pid1);
        return;
    }

    if (pid2 == 0) {
        signal(SIGINT, SIG_DFL);

        close(pipefd[1]);

        if (dup2(pipefd[0], STDIN_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }

        close(pipefd[0]);

        execvp(right_args[0], right_args);
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    close(pipefd[0]);
    close(pipefd[1]);

    wait_for_child(pid1);
    wait_for_child(pid2);
}

void execute_command(char **args)
{
    int redirect_index = -1;
    int pipe_index = -1;

    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i], "|") == 0) {
            if (pipe_index != -1) {
                fprintf(stderr, "Only one pipe is supported\n");
                return;
            }
            pipe_index = i;
        }

        if (strcmp(args[i], ">") == 0) {
            if (redirect_index != -1) {
                fprintf(stderr, "Only one redirection is supported\n");
                return;
            }
            redirect_index = i;
        }
    }

    if (pipe_index != -1 && redirect_index != -1) {
        fprintf(stderr, "Combining pipe and redirection is not supported\n");
        return;
    }

    if (pipe_index != -1) {
        if (pipe_index == 0 || args[pipe_index + 1] == NULL) {
            fprintf(stderr, "Invalid pipeline\n");
            return;
        }

        execute_pipeline(args, pipe_index);
        return;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        signal(SIGINT, SIG_DFL);

        if (redirect_index != -1) {
            if (redirect_index == 0 ||
                args[redirect_index + 1] == NULL ||
                args[redirect_index + 2] != NULL) {
                fprintf(stderr, "Invalid redirection\n");
                _exit(EXIT_FAILURE);
            }

            int fd = open(args[redirect_index + 1],
                          O_WRONLY | O_CREAT | O_TRUNC,
                          0644);

            if (fd == -1) {
                perror("open");
                _exit(EXIT_FAILURE);
            }

            if (dup2(fd, STDOUT_FILENO) == -1) {
                perror("dup2");
                close(fd);
                _exit(EXIT_FAILURE);
            }

            close(fd);
            args[redirect_index] = NULL;
        }

        execvp(args[0], args);
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    wait_for_child(pid);
}

int main(void)
{
    signal(SIGINT, SIG_IGN);

    char input[MAX_INPUT];
    char *args[MAX_ARGS];

    while (1) {
        printf("mini-shell> ");
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\n");
            break;
        }

        parse_command(input, args);

        if (args[0] == NULL) {
            continue;
        }

        if (strcmp(args[0], "exit") == 0) {
            break;
        }

        if (strcmp(args[0], "cd") == 0) {
            const char *path = args[1] ? args[1] : getenv("HOME");

            if (path == NULL || chdir(path) == -1) {
                perror("cd");
            }

            continue;
        }

        execute_command(args);
    }

    return EXIT_SUCCESS;
}

