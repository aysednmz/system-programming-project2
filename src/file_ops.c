#define _POSIX_C_SOURCE 200809L

#include "file_ops.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int mylink(const char *source, const char *target)
{
    if (source == NULL || source[0] == '\0' ||
        target == NULL || target[0] == '\0')
    {
        fprintf(stderr, "mylink: usage: mylink <source> <target>\n");
        return -1;
    }

    if (link(source, target) == -1)
    {
        fprintf(stderr, "mylink: cannot link '%s' to '%s': %s\n",
                source, target, strerror(errno));
        return -1;
    }

    return 0;
}

int mysymlink(const char *target, const char *link_name)
{
    if (target == NULL || target[0] == '\0' ||
        link_name == NULL || link_name[0] == '\0')
    {
        fprintf(stderr, "mysymlink: usage: mysymlink <target> <link_name>\n");
        return -1;
    }

    if (symlink(target, link_name) == -1)
    {
        fprintf(stderr, "mysymlink: cannot create symlink '%s' -> '%s': %s\n",
                link_name, target, strerror(errno));
        return -1;
    }

    return 0;
}

int myreadlink(const char *link_name)
{
    if (link_name == NULL || link_name[0] == '\0')
    {
        fprintf(stderr, "myreadlink: usage: myreadlink <link_name>\n");
        return -1;
    }

    size_t buf_size = 256;
    struct stat st;

    // lstat() ile sembolik linkin kendi boyutunu öğrenip başlangıçı ayarlıyorum
    if (lstat(link_name, &st) == 0 && st.st_size > 0 &&
        (size_t)st.st_size + 1 > buf_size)
    {
        buf_size = (size_t)st.st_size + 1;
    }

    char *buf = malloc(buf_size);
    if (buf == NULL)
    {
        perror("myreadlink: malloc");
        return -1;
    }

    for (;;)
    {
        ssize_t len = readlink(link_name, buf, buf_size);
        if (len == -1)
        {
            fprintf(stderr, "myreadlink: '%s': %s\n",
                    link_name, strerror(errno));
            free(buf);
            return -1;
        }

        // readlink() null karakter eklemediği için manuel olarak sonlandırıyorum
        if ((size_t)len < buf_size)
        {
            buf[len] = '\0';
            printf("%s\n", buf);
            free(buf);
            return 0;
        }

        if (buf_size > SIZE_MAX / 2)
        {
            fprintf(stderr, "myreadlink: '%s': target path too long\n",
                    link_name);
            free(buf);
            return -1;
        }

        buf_size *= 2;
        char *new_buf = realloc(buf, buf_size);
        if (new_buf == NULL)
        {
            perror("myreadlink: realloc");
            free(buf);
            return -1;
        }
        buf = new_buf;
    }
}

// Sekizlik (octal) izin veya maske değerini doğrulayarak ayrıştırıyorum
static int parse_octal_mode(const char *str, mode_t max_val, mode_t *out)
{
    if (str == NULL || str[0] == '\0')
        return -1;

    for (const char *p = str; *p != '\0'; p++)
    {
        if (*p < '0' || *p > '7')
            return -1;
    }

    errno = 0;
    char *endptr = NULL;
    unsigned long val = strtoul(str, &endptr, 8);

    if (errno == ERANGE || *endptr != '\0' || val > (unsigned long)max_val)
        return -1;

    *out = (mode_t)val;
    return 0;
}

int mychmod(const char *mode_str, const char *file)
{
    if (mode_str == NULL || file == NULL || file[0] == '\0')
    {
        fprintf(stderr, "mychmod: usage: mychmod <octal_mode> <file>\n");
        return -1;
    }

    mode_t mode;
    if (parse_octal_mode(mode_str, 07777, &mode) == -1)
    {
        fprintf(stderr, "mychmod: invalid octal mode '%s'\n", mode_str);
        return -1;
    }

    if (chmod(file, mode) == -1)
    {
        fprintf(stderr, "mychmod: cannot change mode of '%s': %s\n",
                file, strerror(errno));
        return -1;
    }

    return 0;
}

int myumask(const char *mask_str)
{
    if (mask_str == NULL)
    {
        mode_t current = umask(0);
        umask(current);

        printf("Current umask: %04o\n", (unsigned int)current);
        printf("Effective file mode (0666 & ~mask): %04o\n",
               0666U & ~(unsigned int)current);
        printf("Effective directory mode (0777 & ~mask): %04o\n",
               0777U & ~(unsigned int)current);
        return 0;
    }

    mode_t new_mask;
    if (parse_octal_mode(mask_str, 0777, &new_mask) == -1)
    {
        fprintf(stderr, "myumask: invalid octal mask '%s'\n", mask_str);
        return -1;
    }

    mode_t old_mask = umask(new_mask);

    printf("Previous umask: %04o\n", (unsigned int)old_mask);
    printf("New umask: %04o\n", (unsigned int)new_mask);
    printf("Effective file mode (0666 & ~mask): %04o\n",
           0666U & ~(unsigned int)new_mask);
    printf("Effective directory mode (0777 & ~mask): %04o\n",
           0777U & ~(unsigned int)new_mask);

    return 0;
}

int myunlink(const char *file)
{
    if (file == NULL || file[0] == '\0')
    {
        fprintf(stderr, "myunlink: usage: myunlink <file>\n");
        return -1;
    }

    if (unlink(file) == -1)
    {
        fprintf(stderr, "myunlink: cannot unlink '%s': %s\n",
                file, strerror(errno));
        return -1;
    }

    return 0;
}