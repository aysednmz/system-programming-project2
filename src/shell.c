#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include "shell.h"

#define MAX_INPUT 1024
#define MAX_ARGS 128

// Kullanicidan aldigim komutu ve argumanlarini birbirinden ayiriyorum.
static int parse_arguments(char *line, char *argv[])
{
    char *read_pos = line;
    char *write_pos = line;
    int argc = 0;

    while (*read_pos != '\0')
    {
        // Argumanlarin basindaki bosluklari atliyorum.
        while (isspace((unsigned char)*read_pos))
            read_pos++;

        if (*read_pos == '\0')
            break;

        // Arguman sayisinin belirledigim siniri asmasini engelliyorum.
        if (argc == MAX_ARGS)
        {
            fprintf(stderr, "Error: too many arguments\n");
            return -1;
        }

        argv[argc++] = write_pos;
        char quote = '\0';

        while (*read_pos != '\0')
        {
            char c = *read_pos++;

            // Tirnak icerisindeki ifadeleri tek bir arguman olarak aliyorum.
            if (quote != '\0')
            {
                if (c == quote)
                    quote = '\0';
                else
                    *write_pos++ = c;
            }
            else if (c == '\'' || c == '"')
            {
                quote = c;
            }
            else if (isspace((unsigned char)c))
            {
                break;
            }
            // Yonlendirme islemlerini sonraki asamada ele alacagim.
            else if (c == '>' || c == '<')
            {
                fprintf(stderr, "Redirection is not supported yet\n");
                return -1;
            }
            else
            {
                *write_pos++ = c;
            }
        }

        // Kapatilmis tirnak olup olmadigini kontrol ediyorum.
        if (quote != '\0')
        {
            fprintf(stderr, "Error: unclosed quote\n");
            return -1;
        }

        *write_pos++ = '\0';
    }

    // execvp kullanimi icin arguman dizisini NULL ile sonlandiriyorum.
    argv[argc] = NULL;
    return argc;
}
static void execute_command(char *argv[])
{
    // Komutu calistirmak icin yeni bir child process olusturuyorum.
    pid_t pid = fork();

    if (pid < 0)
    {
        perror("fork");
        return;
    }

    if (pid == 0)
    {
        // Child process icerisinde kullanicinin girdigi komutu calistiriyorum.
        execvp(argv[0], argv);

        // execvp basarisiz olursa hata mesajini gosterip cikiyorum.
        int exec_error = errno;
        perror(argv[0]);
        _exit(exec_error == ENOENT ? 127 : 126);
    }

    // Parent process icerisinde child process'in bitmesini bekliyorum.
    int status;
    pid_t result;

    do
    {
        result = waitpid(pid, &status, 0);
    }
    while (result == -1 && errno == EINTR);

    if (result == -1)
    {
        perror("waitpid");
    }
}

int run_shell(void)
{
    char line[MAX_INPUT];
    char *argv[MAX_ARGS + 1];

    // Kullanicidan surekli komut almak icin bir dongu olusturuyorum.
    while (1)
    {
        printf("minishell> ");
        fflush(stdout);

        // Komutu okuyup olasi okuma hatalarini kontrol ediyorum.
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

        // Satir sonu karakterini kaldirip komutu ayrisitiyorum.
        line[strcspn(line, "\n")] = '\0';

        int argc = parse_arguments(line, argv);

        // Bos veya hatali komutlarda yeniden giris bekliyorum.
        if (argc <= 0)
            continue;

            // Ayristirdigim komutu child process uzerinden calistiriyorum.
        execute_command(argv);
    }

    return 0;
}
