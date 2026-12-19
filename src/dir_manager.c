
#include "dir_manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

int compare_names(const void *a, const void *b)
{
    const char *name1 = *(const char **)a;
    const char *name2 = *(const char **)b;

    return strcmp(name1, name2);
}

int myls(const char *directory)
{
    DIR *dir;
    struct dirent *entry;
    struct stat file_stat;

    char **names = NULL;
    int count = 0;

    dir = opendir(directory);

    if (dir == NULL)
    {
        perror("Cannot open directory");
        return -1;
    }

    while ((entry = readdir(dir)) != NULL)
    {
        char **temp = realloc(names, (count + 1) * sizeof(char *));

        if (temp == NULL)
        {
            perror("Memory allocation failed");
            closedir(dir);

            for (int i = 0; i < count; i++)
                free(names[i]);

            free(names);
            return -1;
        }

        names = temp;
        names[count] = strdup(entry->d_name);

        if (names[count] == NULL)
        {
            perror("Memory allocation failed");
            closedir(dir);

            for (int i = 0; i < count; i++)
                free(names[i]);

            free(names);
            return -1;
        }

        count++;
    }

    closedir(dir);

    qsort(names, count, sizeof(char *), compare_names);

    for (int i = 0; i < count; i++)
    {
        char path[4096];

        snprintf(path, sizeof(path), "%s/%s", directory, names[i]);

        if (lstat(path, &file_stat) == -1)
        {
            perror(names[i]);
            continue;
        }

        printf("%s", names[i]);

        if (S_ISDIR(file_stat.st_mode))
            printf("/");
        else if (S_ISLNK(file_stat.st_mode))
            printf("@");
        else if (S_ISREG(file_stat.st_mode) &&
                 (file_stat.st_mode & (S_IXUSR | S_IXGRP | S_IXOTH)))
            printf("*");

        printf("\n");

        free(names[i]);
    }

    free(names);

    return 0;
}
