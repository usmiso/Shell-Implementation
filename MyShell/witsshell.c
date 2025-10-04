char errmsg[30] = "An error has occurred\n";
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>

int main(int argc, char *argv[]) {
    char *line = NULL;
    size_t len = 0;
    FILE *filepr = NULL;
    char path_list[100][1024];
    int path_count = 1;
    strcpy(path_list[0], "/bin/");

    if (argc > 2) {
        write(STDERR_FILENO, errmsg, strlen(errmsg));
        exit(1);
    }

    if (argc == 2) {
        filepr = fopen(argv[1], "r");
        if (!filepr) {
            write(STDERR_FILENO, errmsg, strlen(errmsg));
            exit(1);
        }
    }

    // The loop that goes on and on and on
    while (1) {
        if (argc == 2) {
            // Batch mode
            if (getline(&line, &len, filepr) == -1) {
                break;
            }
        } else {
            // Interactive mode
            printf("witsshell> ");
            fflush(stdout);
            if (getline(&line, &len, stdin) == -1) {
                break;
            }
        }

        // Trim newline
        line[strcspn(line, "\n")] = 0;

        // ignore empty lines
        if (strlen(line) == 0) {
            continue;
        }

        // Preprocess line
        char spacey[2048];
        int si = 0;
        for (int li = 0; line[li] != '\0' && si < (int)sizeof(spacey) - 2; li++) {
            char c = line[li];
            if (c == '&' || c == '>') {
                if (si > 0 && spacey[si - 1] != ' ') {
                    spacey[si++] = ' ';
                }
                spacey[si++] = c;
                if (line[li + 1] != ' ' && line[li + 1] != '\0') {
                    if (si < (int)sizeof(spacey) - 2) spacey[si++] = ' ';
                }
            } else {
                spacey[si++] = c;
            }
        }
        spacey[si] = '\0';

        // split by whitespace only
        char *args[100];
        int i = 0;
        char *token = strtok(spacey, " \t");
        while (token != NULL && i < 99) {
            args[i++] = token;
            token = strtok(NULL, " \t");
        }
        args[i] = NULL;

        // || commands atm
        pid_t pids[100];
        int pidc = 0;
        int commands = 0;

        while (1) {
            int commande = commands;
            while (args[commande] != NULL && strcmp(args[commande], "&") != 0) commande++;
            if (commande == commands) break;

            char *partarg[100];
            int sub_i = 0;
            for (int k = commands; k < commande; k++) partarg[sub_i++] = args[k];
            partarg[sub_i] = NULL;
            if (partarg[0] != NULL && strcmp(partarg[0], "path") == 0) {
                path_count = 0;
                for (int j = 1; partarg[j] != NULL; j++) {
                    size_t l = strlen(partarg[j]);
                    strncpy(path_list[path_count], partarg[j], sizeof(path_list[path_count]) - 2);
                    path_list[path_count][sizeof(path_list[path_count]) - 2] = '\0';
                    if (l == 0 || partarg[j][l - 1] != '/') {
                        strncat(path_list[path_count], "/", sizeof(path_list[path_count]) - strlen(path_list[path_count]) - 1);
                    }
                    path_count++;
                }
                commands = (args[commande] != NULL) ? commande + 1 : commande;
                if (args[commande] == NULL) break;
                else continue;
            }

            if (partarg[0] != NULL && strcmp(partarg[0], "exit") == 0) {
                if (partarg[1] != NULL) {
                    write(STDERR_FILENO, errmsg, strlen(errmsg));
                } else {
                    free(line);
                    if (filepr) fclose(filepr);
                    exit(0);
                }
                commands = (args[commande] != NULL) ? commande + 1 : commande;
                if (args[commande] == NULL) break;
                else continue;
            }

            if (partarg[0] != NULL && strcmp(partarg[0], "cd") == 0) {
                if (partarg[1] == NULL || partarg[2] != NULL) {
                    write(STDERR_FILENO, errmsg, strlen(errmsg));
                } else {
                    if (chdir(partarg[1]) != 0) {
                        write(STDERR_FILENO, errmsg, strlen(errmsg));
                    }
                }
                commands = (args[commande] != NULL) ? commande + 1 : commande;
                if (args[commande] == NULL) break;
                else continue;
            }

            char fixedp[1024] = {0};
            bool found = false;
            if (partarg[0] == NULL) {
                write(STDERR_FILENO, errmsg, strlen(errmsg));
                commands = (args[commande] != NULL) ? commande + 1 : commande;
                if (args[commande] == NULL) break;
                else continue;
            }

           
            char *redff = NULL;
            int redinx = -1;
            int redco = 0;
            for (int k = 0; partarg[k] != NULL; k++) {
                if (strcmp(partarg[k], ">") == 0) {
                    redinx = k;
                    redco++;
                }
            }
            if (redco > 1 || redinx == 0) {
                write(STDERR_FILENO, errmsg, strlen(errmsg));
                commands = (args[commande] != NULL) ? commande + 1 : commande;
                if (args[commande] == NULL) break;
                else continue;
            }
            if (redinx != -1) {
                if (partarg[redinx + 1] != NULL && partarg[redinx + 2] == NULL) {
                    redff = partarg[redinx + 1];
                } else {
                    write(STDERR_FILENO, errmsg, strlen(errmsg));
                    commands = (args[commande] != NULL) ? commande + 1 : commande;
                    if (args[commande] == NULL) break;
                    else continue;
                }
                partarg[redinx] = NULL; // terminate argv before '>'
            }

            for (int p = 0; p < path_count; p++) {
                snprintf(fixedp, sizeof(fixedp), "%s%s", path_list[p], partarg[0]);
                if (access(fixedp, X_OK) == 0) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                write(STDERR_FILENO, errmsg, strlen(errmsg));
                commands = (args[commande] != NULL) ? commande + 1 : commande;
                if (args[commande] == NULL) break;
                else continue;
            }
            pid_t pid = fork();
            if (pid == 0) {
                if (redff != NULL) {
                    int fd = open(redff, O_CREAT | O_TRUNC | O_WRONLY, 0644);
                    if (fd < 0) {
                        write(STDERR_FILENO, errmsg, strlen(errmsg));
                        _exit(1);
                    }
                    dup2(fd, STDOUT_FILENO);
                    dup2(fd, STDERR_FILENO);   // also redirect stderr
                    close(fd);
                }
                execv(fixedp, partarg);
                write(STDERR_FILENO, errmsg, strlen(errmsg));
                _exit(1);
            } else if (pid > 0) {
                pids[pidc++] = pid;
            } else {
                write(STDERR_FILENO, errmsg, strlen(errmsg));
            }

            commands = (args[commande] != NULL) ? commande + 1 : commande;
            if (args[commande] == NULL) break;
        }

        // Wait, dont want zombied
        for (int w = 0; w < pidc; w++) {
            waitpid(pids[w], NULL, 0);
        }
    }

    //free
    free(line);
    if (filepr) fclose(filepr);
    return 0;
}
