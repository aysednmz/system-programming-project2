#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include "shell.h"
#include "redirection.h"

#define MAX_INPUT 1024
#define MAX_ARGS 128
#define MAX_REDIRECTIONS 64

// Tirnaklari dikkate alarak tek bir arguman veya dosya adi okuyorum.
static int parse_word(const char **read_pos, char **write_pos, char **word)
{
    char quote = '\0';
    *word = *write_pos;

    while (**read_pos != '\0')
    {
        char c = **read_pos;

        if (quote != '\0')
        {
            if (c == quote)
                quote = '\0';
            else
            {
                **write_pos = c;
                (*write_pos)++;
            }
        }
        else if (c == '\'' || c == '"')
        {
            quote = c;
        }
        else if (isspace((unsigned char)c) || c == '>' || c == '<')
        {
            break;
        }
        else
        {
            **write_pos = c;
            (*write_pos)++;
        }

        (*read_pos)++;
    }

    if (quote != '\0')
    {
        fprintf(stderr, "Error: unclosed quote\n");
        return -1;
    }

    **write_pos = '\0';
    (*write_pos)++;
    return 0;
}

// Komut argumanlarini ve yonlendirmeleri ayri dizilerde topluyorum.
static int parse_command(const char *line, char *storage, char *argv[],
                         Redirection redirections[], int *count)
{
    const char *read_pos = line;
    char *write_pos = storage;
    int argc = 0;
    *count = 0;

    while (*read_pos != '\0')
    {
        while (isspace((unsigned char)*read_pos))
            read_pos++;

        if (*read_pos == '\0')
            break;

        // N> gibi yonlendirmeleri sonraki asamada ele alacagim.
        const char *digits = read_pos;

        while (isdigit((unsigned char)*digits))
            digits++;

        if (digits != read_pos && *digits == '>')
        {
            fprintf(stderr, "Error: descriptor redirection is not supported yet\n");
            return -1;
        }

        if (*read_pos == '>' || *read_pos == '<')
        {
            if (*count == MAX_REDIRECTIONS)
            {
                fprintf(stderr, "Error: too many redirections\n");
                return -1;
            }

            Redirection *r = &redirections[*count];
            char op = *read_pos++;

            if (op == '<')
            {
                r->type = REDIRECT_INPUT;
                r->target_fd = STDIN_FILENO;
            }
            else
            {
                r->type = REDIRECT_OUTPUT;
                r->target_fd = STDOUT_FILENO;

                if (*read_pos == '>')
                {
                    r->type = REDIRECT_APPEND;
                    read_pos++;
                }
            }

            if (*read_pos == '&')
            {
                fprintf(stderr, "Error: descriptor duplication is not supported yet\n");
                return -1;
            }

            while (isspace((unsigned char)*read_pos))
                read_pos++;

            // Yonlendirme operatorunden sonra dosya adi bekliyorum.
            if (*read_pos == '\0' || *read_pos == '>' || *read_pos == '<')
            {
                fprintf(stderr, "Error: missing redirection filename\n");
                return -1;
            }

            char *path;

            if (parse_word(&read_pos, &write_pos, &path) == -1)
                return -1;

            r->path = path;
            (*count)++;
        }
        else
        {
            if (argc == MAX_ARGS)
            {
                fprintf(stderr, "Error: too many arguments\n");
                return -1;
            }

            if (parse_word(&read_pos, &write_pos, &argv[argc]) == -1)
                return -1;

            argc++;
        }
    }

    if (argc == 0 && *count > 0)
    {
        fprintf(stderr, "Error: missing command\n");
        return -1;
    }

    argv[argc] = NULL;
    return argc;
}

static void execute_command(char *argv[],
                            const Redirection redirections[], int count)
{
    // Harici komutu calistirmak icin child process olusturuyorum.
    pid_t pid = fork();

    if (pid < 0)
    {
        perror("fork");
        return;
    }

    if (pid == 0)
    {
        // Parent process etkilenmesin diye yonlendirmeleri child icinde uyguluyorum.
        if (apply_redirections(redirections, count) == -1)
            _exit(1);

        execvp(argv[0], argv);

        int exec_error = errno;
        perror(argv[0]);
        _exit(exec_error == ENOENT ? 127 : 126);
    }

    // Child process tamamlanana kadar bekliyorum.
    int status;
    pid_t result;

    do
    {
        result = waitpid(pid, &status, 0);
    }
    while (result == -1 && errno == EINTR);

    if (result == -1)
        perror("waitpid");
}

int run_shell(void)
{
    char line[MAX_INPUT];
    char storage[MAX_INPUT];
    char *argv[MAX_ARGS + 1];
    Redirection redirections[MAX_REDIRECTIONS];

    while (1)
    {
        printf("minishell> ");
        fflush(stdout);

        // Kullanicidan komut aliyorum ve okuma hatalarini kontrol ediyorum.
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

        // Giris uzunlugu siniri asilirsa kalan karakterleri temizliyorum.
        if (strchr(line, '\n') == NULL)
        {
            int c = getchar();

            if (c != '\n' && c != EOF)
            {
                while ((c = getchar()) != '\n' && c != EOF)
                    ;

                fprintf(stderr, "Error: command line too long\n");

                if (ferror(stdin))
                {
                    perror("Input error");
                    return 1;
                }

                continue;
            }

            if (ferror(stdin))
            {
                perror("Input error");
                return 1;
            }
        }

        line[strcspn(line, "\n")] = '\0';

        int count;
        int argc = parse_command(line, storage, argv,
                                 redirections, &count);

        if (argc <= 0)
            continue;

        execute_command(argv, redirections, count);
    }

    return 0;
}