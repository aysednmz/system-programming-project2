#define _POSIX_C_SOURCE 200809L

#include "dir_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>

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
            free(names[i]);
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

struct path_node
{
    char *path;
    struct path_node *next;
};

static struct inode_info *visited_files = NULL;
static int visited_file_count = 0;

static struct inode_info *visited_dirs = NULL;
static int visited_dir_count = 0;

static int is_visited(struct inode_info *list, int count,
                      dev_t device, ino_t inode)
{
    for (int i = 0; i < count; i++)
    {
        if (list[i].device == device && list[i].inode == inode)
            return 1;
    }

    return 0;
}

static int add_inode(struct inode_info **list, int *count,
                     dev_t device, ino_t inode)
{
    struct inode_info *temp;

    temp = realloc(*list, (*count + 1) * sizeof(struct inode_info));

    if (temp == NULL)
    {
        perror("Memory allocation failed");
        return -1;
    }

    *list = temp;
    (*list)[*count].device = device;
    (*list)[*count].inode = inode;

    (*count)++;

    return 0;
}

static int push_path(struct path_node **stack, const char *path)
{
    struct path_node *node = malloc(sizeof(struct path_node));

    if (node == NULL)
        return -1;

    node->path = strdup(path);

    if (node->path == NULL)
    {
        free(node);
        return -1;
    }

    node->next = *stack;
    *stack = node;

    return 0;
}

static char *pop_path(struct path_node **stack)
{
    struct path_node *node;
    char *path;

    if (*stack == NULL)
        return NULL;

    node = *stack;
    path = node->path;
    *stack = node->next;

    free(node);

    return path;
}

static void free_stack(struct path_node **stack)
{
    char *path;

    while ((path = pop_path(stack)) != NULL)
        free(path);
}

static long long calculate_size(const char *directory,
                                int track_hardlinks,
                                int *errors)
{
    struct path_node *stack = NULL;
    char *path;
    long long total_size = 0;

    if (push_path(&stack, directory) == -1)
    {
        perror("Memory allocation failed");
        (*errors)++;
        return 0;
    }

    while ((path = pop_path(&stack)) != NULL)
    {
        struct stat file_stat;

        if (lstat(path, &file_stat) == -1)
        {
            perror(path);
            (*errors)++;
            free(path);
            continue;
        }

        if (S_ISLNK(file_stat.st_mode))
        {
            free(path);
            continue;
        }

        if (S_ISREG(file_stat.st_mode))
        {
            if (track_hardlinks)
            {
                if (is_visited(visited_files, visited_file_count,
                               file_stat.st_dev, file_stat.st_ino))
                {
                    free(path);
                    continue;
                }

                if (add_inode(&visited_files, &visited_file_count,
                              file_stat.st_dev, file_stat.st_ino) == -1)
                {
                    (*errors)++;
                    free(path);
                    continue;
                }
            }

            total_size += file_stat.st_size;
            free(path);
            continue;
        }

        if (!S_ISDIR(file_stat.st_mode))
        {
            free(path);
            continue;
        }

        if (is_visited(visited_dirs, visited_dir_count,
                       file_stat.st_dev, file_stat.st_ino))
        {
            free(path);
            continue;
        }

        if (add_inode(&visited_dirs, &visited_dir_count,
                      file_stat.st_dev, file_stat.st_ino) == -1)
        {
            (*errors)++;
            free(path);
            continue;
        }

        DIR *dir = opendir(path);

        if (dir == NULL)
        {
            perror(path);
            (*errors)++;
            free(path);
            continue;
        }

        struct dirent *entry;
        errno = 0;

        while ((entry = readdir(dir)) != NULL)
        {
            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0)
                continue;

            size_t length = strlen(path) +
                            strlen(entry->d_name) + 2;

            char *child_path = malloc(length);

            if (child_path == NULL)
            {
                perror("Memory allocation failed");
                (*errors)++;
                continue;
            }

            snprintf(child_path, length, "%s/%s",
                     path, entry->d_name);

            if (push_path(&stack, child_path) == -1)
            {
                perror("Memory allocation failed");
                (*errors)++;
            }

            free(child_path);
        }

        if (errno != 0)
        {
            perror("Directory read error");
            (*errors)++;
        }

        closedir(dir);
        free(path);
    }

    free_stack(&stack);

    return total_size;
}

int mydu(const char *directory, int track_hardlinks)
{
    int errors = 0;

    free(visited_files);
    visited_files = NULL;
    visited_file_count = 0;

    free(visited_dirs);
    visited_dirs = NULL;
    visited_dir_count = 0;

    long long total_size = calculate_size(directory,
                                          track_hardlinks,
                                          &errors);

    printf("Total size: %lld bytes\n", total_size);
    printf("Total size: %.2f KiB\n", total_size / 1024.0);
    printf("Total size: %.2f MiB\n", total_size / (1024.0 * 1024.0));
    printf("Errors: %d\n", errors);

    free(visited_files);
    visited_files = NULL;
    visited_file_count = 0;

    free(visited_dirs);
    visited_dirs = NULL;
    visited_dir_count = 0;

    return 0;
}
