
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


struct inode_info
{
    dev_t device;
    ino_t inode;
};

static struct inode_info *visited = NULL;
static int visited_count = 0;

static int is_visited(dev_t device, ino_t inode)
{
    for (int i = 0; i < visited_count; i++)
    {
        if (visited[i].device == device &&
            visited[i].inode == inode)
            return 1;
    }

    return 0;
}

static int add_inode(dev_t device, ino_t inode)
{
    struct inode_info *temp;

    temp = realloc(visited,
                   (visited_count + 1) * sizeof(struct inode_info));

    if (temp == NULL)
    {
        perror("Memory allocation failed");
        return -1;
    }

    visited = temp;

    visited[visited_count].device = device;
    visited[visited_count].inode = inode;

    visited_count++;

    return 0;
}

static long long calculate_size(const char *path,
                                int track_hardlinks,
                                int *errors)
{
    DIR *dir;
    struct dirent *entry;
    struct stat file_stat;

    long long total_size = 0;

    if (lstat(path, &file_stat) == -1)
    {
        perror(path);
        (*errors)++;
        return 0;
    }

    if (S_ISLNK(file_stat.st_mode))
        return 0;

    if (S_ISREG(file_stat.st_mode))
    {
        if (track_hardlinks)
        {
            if (is_visited(file_stat.st_dev, file_stat.st_ino))
                return 0;

            if (add_inode(file_stat.st_dev, file_stat.st_ino) == -1)
            {
                (*errors)++;
                return 0;
            }
        }

        return file_stat.st_size;
    }

    if (!S_ISDIR(file_stat.st_mode))
        return 0;

    dir = opendir(path);

    if (dir == NULL)
    {
        perror(path);
        (*errors)++;
        return 0;
    }

    while ((entry = readdir(dir)) != NULL)
    {
        char *child_path;

        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0)
            continue;

        child_path = malloc(strlen(path) +
                            strlen(entry->d_name) + 2);

        if (child_path == NULL)
        {
            perror("Memory allocation failed");
            (*errors)++;
            continue;
        }

        sprintf(child_path, "%s/%s", path, entry->d_name);

        total_size += calculate_size(child_path,
                                     track_hardlinks,
                                     errors);

        free(child_path);
    }

    closedir(dir);

    return total_size;
}

int mydu(const char *directory, int track_hardlinks)
{
    int errors = 0;

    free(visited);
    visited = NULL;
    visited_count = 0;

    long long total_size = calculate_size(directory,
                                          track_hardlinks,
                                          &errors);

    printf("Total size: %lld bytes\n", total_size);
    printf("Total size: %.2f KiB\n", total_size / 1024.0);
    printf("Total size: %.2f MiB\n", total_size / (1024.0 * 1024.0));

    printf("Errors: %d\n", errors);

    free(visited);
    visited = NULL;
    visited_count = 0;

    return 0;
}

