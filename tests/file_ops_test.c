#define _POSIX_C_SOURCE 200809L

#include "file_ops.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// myumask() çağrısının aynı process içinde yeni oluşturulan dosyaya etkisini test eden method
static int run_umask_demo(const char *mask_str, const char *filepath)
{
    if (myumask(mask_str) == -1)
        return -1;

    if (unlink(filepath) == -1 && errno != ENOENT)
    {
        fprintf(stderr, "umask_demo: cannot remove '%s': %s\n",
                filepath, strerror(errno));
        return -1;
    }

    int fd = open(filepath, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd == -1)
    {
        fprintf(stderr, "umask_demo: cannot create '%s': %s\n",
                filepath, strerror(errno));
        return -1;
    }

    if (close(fd) == -1)
    {
        perror("umask_demo: close");
        return -1;
    }

    return 0;
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s <command> [args...]\n", argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "umask_demo") == 0)
    {
        if (argc != 4)
        {
            fprintf(stderr, "Usage: %s umask_demo <octal_mask> <file>\n", argv[0]);
            return 1;
        }
        return run_umask_demo(argv[2], argv[3]) == 0 ? 0 : 1;
    }

    if (strcmp(argv[1], "verify") == 0)
    {
        if (argc != 4)
        {
            fprintf(stderr, "Usage: %s verify <source> <target>\n", argv[0]);
            return 1;
        }
        return verify_files_identical(argv[2], argv[3]) == 0 ? 0 : 1;
    }

    if (is_file_ops_command(argv[1]))
    {
        return run_file_ops_command(argc - 1, argv + 1) == 0 ? 0 : 1;
    }

    fprintf(stderr, "Unknown command: %s\n", argv[1]);
    return 1;
}