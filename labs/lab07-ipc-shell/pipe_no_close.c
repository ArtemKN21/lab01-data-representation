
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    int pipefd[2];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        close(pipefd[1]);

        char buffer[128];
        ssize_t n;

        while ((n = read(pipefd[0], buffer, sizeof(buffer))) > 0) {
            printf("Child received: %.*s", (int)n, buffer);
        }

        if (n == -1) {
            perror("read");
        } else {
            printf("Child received EOF\n");
        }

        close(pipefd[0]);

        return n == -1 ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    /* Parent writes and closes unused descriptors. */
    close(pipefd[0]);

    const char message[] = "Message from parent\n";

    if (write(pipefd[1], message, strlen(message)) == -1) {
        perror("write");
    }

    close(pipefd[1]);

    if (waitpid(pid, NULL, 0) == -1) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

