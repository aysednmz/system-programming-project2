#define _POSIX_C_SOURCE 200809L

#include "file_ops.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    const char *path = (argc >= 2) ? argv[1] : "open_unlink_demo.tmp";
    const char *payload =
        "Open-after-unlink test payload: data persists while FD stays open.\n";
    const size_t payload_len = strlen(payload);

    // 1. Dosyayı open() ile oluşturup açıyorum ve test verisi yazıyorum
    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd == -1)
    {
        perror("open");
        return 1;
    }

    size_t written = 0;
    while (written < payload_len)
    {
        ssize_t nw = write(fd, payload + written, payload_len - written);
        if (nw <= 0)
        {
            perror("write");
            close(fd);
            unlink(path);
            return 1;
        }
        written += (size_t)nw;
    }

    struct stat st_before;
    if (stat(path, &st_before) == -1)
    {
        perror("stat before unlink");
        close(fd);
        unlink(path);
        return 1;
    }

    printf("Step 1 [OPEN]:   path='%s', ino=%lu, nlink=%lu, size=%lld\n",
           path,
           (unsigned long)st_before.st_ino,
           (unsigned long)st_before.st_nlink,
           (long long)st_before.st_size);

    if (st_before.st_nlink != 1)
    {
        fprintf(stderr, "Expected nlink=1 before unlink, got %lu\n",
                (unsigned long)st_before.st_nlink);
        close(fd);
        unlink(path);
        return 1;
    }

    // 2. Dosya açıkken myunlink() ile dizin girişini siliyorum
    if (myunlink(path) == -1)
    {
        close(fd);
        return 1;
    }

    // 3. Dizin girişinin artık mevcut olmadığını lstat() ile doğrulayan method
    struct stat st_path;
    if (lstat(path, &st_path) != -1 || errno != ENOENT)
    {
        fprintf(stderr, "Expected ENOENT for unlinked directory entry '%s'\n", path);
        close(fd);
        return 1;
    }

    printf("Step 2 [UNLINK]: directory entry removed (lstat -> ENOENT)\n");

    // 4. Açık file descriptor üzerinden aynı inode'un hala erişilebilir olduğunu doğrulayan method
    struct stat st_fd;
    if (fstat(fd, &st_fd) == -1)
    {
        perror("fstat after unlink");
        close(fd);
        return 1;
    }

    printf("Step 3 [FSTAT]:  open fd=%d still valid, ino=%lu, nlink=%lu, size=%lld\n",
           fd,
           (unsigned long)st_fd.st_ino,
           (unsigned long)st_fd.st_nlink,
           (long long)st_fd.st_size);

    if (st_fd.st_ino != st_before.st_ino ||
        st_fd.st_nlink != 0 ||
        st_fd.st_size != st_before.st_size)
    {
        fprintf(stderr, "Unexpected inode metadata on open fd after unlink\n");
        close(fd);
        return 1;
    }

    // 5. Dosya başına dönüp açık FD üzerinden veriyi tekrar okuyan method
    if (lseek(fd, 0, SEEK_SET) == (off_t)-1)
    {
        perror("lseek");
        close(fd);
        return 1;
    }

    char read_buf[256];
    size_t total_read = 0;
    while (total_read < payload_len)
    {
        ssize_t nr = read(fd, read_buf + total_read, payload_len - total_read);
        if (nr <= 0)
        {
            perror("read after unlink");
            close(fd);
            return 1;
        }
        total_read += (size_t)nr;
    }
    read_buf[total_read] = '\0';

    if (memcmp(read_buf, payload, payload_len) != 0)
    {
        fprintf(stderr, "Content mismatch while reading through open fd\n");
        close(fd);
        return 1;
    }

    printf("Step 4 [READ]:   %zu bytes read intact via open fd after unlink\n",
           total_read);

    // 6. Son açık file descriptor'i kapatıp kaynağın serbest bırakılmasını sağlayan method
    if (close(fd) == -1)
    {
        perror("close");
        return 1;
    }

    // Kapanıştan sonra hem yolun (ENOENT) hem eski FD'nin (EBADF) geçersiz olduğunu doğrulayan method
    int reopened = open(path, O_RDONLY);
    if (reopened != -1 || errno != ENOENT)
    {
        if (reopened != -1)
            close(reopened);
        fprintf(stderr, "Expected ENOENT when reopening path after close\n");
        return 1;
    }

    char dummy;
    if (read(fd, &dummy, 1) != -1 || errno != EBADF)
    {
        fprintf(stderr, "Expected EBADF when reading closed fd\n");
        return 1;
    }

    printf("Step 5 [CLOSE]:  final fd closed (reopen -> ENOENT, read -> EBADF); resource released\n");
    return 0;
}