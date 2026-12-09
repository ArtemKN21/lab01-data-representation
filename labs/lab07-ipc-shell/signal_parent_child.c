#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

void handle_sigterm(int sig)
{
    (void)sig;
    const char message[] = "Child: received SIGTERM!\n";
    write(STDOUT_FILENO, message, sizeof(message) - 1);
    _exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[])
{
(void)argv;
    int use_handler = (argc == 1);

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        if (use_handler) {
            struct sigaction sa;
            sa.sa_handler = handle_sigterm;
            sigemptyset(&sa.sa_mask);
            sa.sa_flags = 0;

            if (sigaction(SIGTERM, &sa, NULL) == -1) {
                perror("sigaction");
                _exit(EXIT_FAILURE);
            }
        }

        printf("Child: PID = %ld, waiting...\n", (long)getpid());
        fflush(stdout);

        while (1) {
            pause();
        }
    }

    printf("Parent: child PID = %ld\n", (long)pid);
    printf("Parent: handler %s\n",
           use_handler ? "enabled" : "disabled");
    fflush(stdout);

    sleep(2);

    printf("Parent: sending SIGTERM\n");
    fflush(stdout);

    if (kill(pid, SIGTERM) == -1) {
        perror("kill");
        return EXIT_FAILURE;
    }

    int status;

    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {
        printf("Parent: child exited with status %d\n",
               WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("Parent: child terminated by signal %d\n",
               WTERMSIG(status));
    }

    return EXIT_SUCCESS;
}
