#include <stdio.h>
#include <string.h>
#include "shell.h"

#define MAX_INPUT 1024

int run_shell(void)
{
    char line[MAX_INPUT];

    while (1)
    {
        printf("minishell> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL)
        {
            if (ferror(stdin))
            {
                perror("Input error");
                return 1;
            }

            printf("\n");
            break;
        }

        line[strcspn(line, "\n")] = '\0';

        if (line[strspn(line, " \t\r")] == '\0')
        {
            continue;
        }

        printf("Command received: %s\n", line);
    }

    return 0;
}