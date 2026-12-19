#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include "redirection.h"

int apply_redirections(const Redirection redirections[], int count)
{
    // Yonlendirmeleri komutta belirtilen siraya gore uyguluyorum.
    for (int i = 0; i < count; i++)
    {
        // 2>&1 icin yeni dosya acmadan mevcut file descriptor'i kopyaliyorum.
        if (redirections[i].type == REDIRECT_DUP)
        {
            if (dup2(redirections[i].source_fd,
                     redirections[i].target_fd) == -1)
            {
                perror("dup2");
                return -1;
            }

            continue;
        }

        int flags;

        switch (redirections[i].type)
        {
            case REDIRECT_INPUT:
                flags = O_RDONLY;
                break;

            case REDIRECT_OUTPUT:
                flags = O_WRONLY | O_CREAT | O_TRUNC;
                break;

            case REDIRECT_APPEND:
                flags = O_WRONLY | O_CREAT | O_APPEND;
                break;

            default:
                fprintf(stderr, "Error: invalid redirection type\n");
                return -1;
        }

        // Ilgili dosyayi belirledigim bayraklarla aciyorum.
        int fd = open(redirections[i].path, flags, 0666);

        if (fd == -1)
        {
            perror(redirections[i].path);
            return -1;
        }

        // Dosya tanimlayicisini hedef file descriptor ile eslestiriyorum.
        if (fd != redirections[i].target_fd)
        {
            if (dup2(fd, redirections[i].target_fd) == -1)
            {
                perror("dup2");
                close(fd);
                return -1;
            }

            // Hedef descriptor zaten fd ise onu kapatmamam gerekiyor.
            if (close(fd) == -1)
            {
                perror("close");
                return -1;
            }
        }
    }

    return 0;
}