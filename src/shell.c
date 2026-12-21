#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <stdlib.h>
#include <limits.h>
#include "shell.h"
#include "redirection.h"
#include "dir_manager.h"
#include "file_ops.h"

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

        // Operatorun hemen onundeki sayiyi hedef file descriptor olarak aliyorum.
        int target_fd = -1;
        const char *digits = read_pos;

        while (isdigit((unsigned char)*digits))
            digits++;

        if (digits != read_pos && *digits == '>')
        {
            errno = 0;
            long value = strtol(read_pos, NULL, 10);

            if (errno == ERANGE || value > INT_MAX)
            {
                fprintf(stderr, "Error: invalid file descriptor\n");
                return -1;
            }

            target_fd = (int)value;
            read_pos = digits;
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

            r->source_fd = -1;
            r->path = NULL;

            if (op == '<')
            {
                r->type = REDIRECT_INPUT;
                r->target_fd = STDIN_FILENO;
            }
            else
            {
                r->type = REDIRECT_OUTPUT;
                r->target_fd = target_fd == -1 ? STDOUT_FILENO : target_fd;

                if (*read_pos == '>')
                {
                    if (target_fd != -1)
                    {
                        fprintf(stderr, "Error: unsupported redirection\n");
                        return -1;
                    }

                    r->type = REDIRECT_APPEND;
                    read_pos++;
                }
            }

            // 2>&1 icin stderr'i stdout'un mevcut hedefine yonlendiriyorum.
            if (*read_pos == '&')
            {
                if (r->type != REDIRECT_OUTPUT ||
                    target_fd != STDERR_FILENO ||
                    read_pos[1] != '1')
                {
                    fprintf(stderr, "Error: invalid descriptor duplication\n");
                    return -1;
                }

                read_pos += 2;

                if (*read_pos != '\0' &&
                    !isspace((unsigned char)*read_pos) &&
                    *read_pos != '>' && *read_pos != '<')
                {
                    fprintf(stderr, "Error: invalid descriptor duplication\n");
                    return -1;
                }

                r->type = REDIRECT_DUP;
                r->source_fd = STDOUT_FILENO;
                (*count)++;
                continue;
            }

            while (isspace((unsigned char)*read_pos))
                read_pos++;

            // Yonlendirme operatorunden sonra dosya adi bekliyorum.
            const char *next = read_pos;

            while (isdigit((unsigned char)*next))
                next++;

            if (*read_pos == '\0' ||
                *read_pos == '>' ||
                *read_pos == '<' ||
                (next != read_pos && *next == '>'))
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

// Student 2: Dizin listeleme ve disk boyutu komutlari.
static int execute_dir_command(int argc, char *argv[])
{
    if (strcmp(argv[0], "myls") == 0)
    {
        if (argc < 2 || argc > 3 || strcmp(argv[1], "-F") != 0)
        {
            fprintf(stderr, "Usage: myls -F [directory]\n");
            return -1;
        }

        return myls(argc == 3 ? argv[2] : ".");
    }

    if (strcmp(argv[0], "mydu") == 0)
    {
        if (argc == 1)
            return mydu(".", 1);

        if (strcmp(argv[1], "-n") == 0)
        {
            if (argc > 3)
            {
                fprintf(stderr, "Usage: mydu -n [directory]\n");
                return -1;
            }

            return mydu(argc == 3 ? argv[2] : ".", 0);
        }

        if (argc > 2)
        {
            fprintf(stderr, "Usage: mydu [directory]\n");
            return -1;
        }

        return mydu(argv[1], 1);
    }

    return -2;
}

// Dahili (built-in) komut kontrolu ve calistirma yardimcilari.
static int is_builtin_command(const char *cmd)
{
    if (cmd == NULL)
        return 0;

    return strcmp(cmd, "myls") == 0 ||
           strcmp(cmd, "mydu") == 0 ||
           is_file_ops_command(cmd);
}

static int execute_builtin(int argc, char *argv[])
{
    if (strcmp(argv[0], "myls") == 0 || strcmp(argv[0], "mydu") == 0)
        return execute_dir_command(argc, argv);

    if (is_file_ops_command(argv[0]))
        return run_file_ops_command(argc, argv);

    return -2;
}

static void execute_command(int argc, char *argv[],
                            const Redirection redirections[], int count)
{
    // Harici komutu veya yonlendirmeli built-in komutu child process icinde calistiriyorum.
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

        if (is_builtin_command(argv[0]))
        {
            int rc = execute_builtin(argc, argv);
            fflush(stdout);
            fflush(stderr);
            _exit(rc == 0 ? 0 : 1);
        }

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

        // Yönlendirme yoksa built-in komutları parent icçinde çalıştırıyorum (myumask kalıcı olur)
        if (count == 0 && is_builtin_command(argv[0]))
        {
            execute_builtin(argc, argv);
            continue;
        }

        execute_command(argc, argv, redirections, count);
    }

    return 0;
}