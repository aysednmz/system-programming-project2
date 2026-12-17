#ifndef REDIRECTION_H
#define REDIRECTION_H

// Destekledigim yonlendirme turlerini tanimliyorum.
typedef enum
{
    REDIRECT_INPUT,
    REDIRECT_OUTPUT,
    REDIRECT_APPEND,
    REDIRECT_DUP
} RedirectionType;

// Yonlendirme icin gerekli bilgileri bir yapi icerisinde tutuyorum.
typedef struct
{
    RedirectionType type;
    int target_fd;
    int source_fd;
    const char *path;
} Redirection;

int apply_redirections(const Redirection redirections[], int count);

#endif