#define _POSIX_C_SOURCE 200809L

#include "file_ops.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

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

// Kaynak ve hedefin aynı dosya olmaması için method
static int check_distinct_source_target(const char *source, const char *target)
{
    if (source == NULL || source[0] == '\0' ||
        target == NULL || target[0] == '\0')
    {
        fprintf(stderr, "Error: source and target paths must not be empty\n");
        return -1;
    }

    struct stat st_src;
    if (stat(source, &st_src) == -1)
    {
        fprintf(stderr, "Error: cannot stat source '%s': %s\n",
                source, strerror(errno));
        return -1;
    }

    if (!S_ISREG(st_src.st_mode))
    {
        fprintf(stderr, "Error: source '%s' is not a regular file\n", source);
        return -1;
    }

    struct stat st_dst;
    if (stat(target, &st_dst) == 0)
    {
        if (st_src.st_dev == st_dst.st_dev && st_src.st_ino == st_dst.st_ino)
        {
            fprintf(stderr,
                    "Error: source '%s' and target '%s' refer to the same file\n",
                    source, target);
            return -1;
        }
    }

    return 0;
}

// Önceki çalıştırmalardan kalan hedef dosyayı silip yeniden oluşturmak için method
static int prepare_target_path(const char *target)
{
    if (unlink(target) == -1 && errno != ENOENT)
    {
        fprintf(stderr, "Error: cannot remove existing target '%s': %s\n",
                target, strerror(errno));
        return -1;
    }

    return 0;
}

// Short write durumlarını ele alarak tüm tamponu hedefe yazma methodu
static int write_all(int fd, const unsigned char *buf, size_t count,
                     const char *target)
{
    size_t offset = 0;

    while (offset < count)
    {
        ssize_t nw = write(fd, buf + offset, count - offset);
        if (nw < 0)
        {
            fprintf(stderr, "Error: write failed for '%s': %s\n",
                    target, strerror(errno));
            return -1;
        }
        if (nw == 0)
        {
            fprintf(stderr, "Error: short write (0 bytes) for '%s'\n", target);
            return -1;
        }
        offset += (size_t)nw;
    }

    return 0;
}

// Yontem A: Byte seviyesinde sistem cağrıları — read(fd, &c, 1) ve write(fd, &c, 1)
int copy_syscall_byte(const char *source, const char *target)
{
    if (check_distinct_source_target(source, target) == -1 ||
        prepare_target_path(target) == -1)
    {
        return -1;
    }

    int src_fd = open(source, O_RDONLY);
    if (src_fd == -1)
    {
        fprintf(stderr, "copy_syscall_byte: cannot open '%s': %s\n",
                source, strerror(errno));
        return -1;
    }

    int dst_fd = open(target, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (dst_fd == -1)
    {
        fprintf(stderr, "copy_syscall_byte: cannot create '%s': %s\n",
                target, strerror(errno));
        close(src_fd);
        return -1;
    }

    int status = 0;
    unsigned char c;

    for (;;)
    {
        ssize_t nr = read(src_fd, &c, 1);
        if (nr == 0)
            break;

        if (nr < 0)
        {
            fprintf(stderr, "copy_syscall_byte: read failed on '%s': %s\n",
                    source, strerror(errno));
            status = -1;
            break;
        }

        ssize_t nw = write(dst_fd, &c, 1);
        if (nw < 0)
        {
            fprintf(stderr, "copy_syscall_byte: write failed on '%s': %s\n",
                    target, strerror(errno));
            status = -1;
            break;
        }
        if (nw == 0)
        {
            fprintf(stderr, "copy_syscall_byte: short write (0 bytes) on '%s'\n",
                    target);
            status = -1;
            break;
        }
    }

    if (close(dst_fd) == -1)
    {
        fprintf(stderr, "copy_syscall_byte: close failed on '%s': %s\n",
                target, strerror(errno));
        status = -1;
    }

    if (close(src_fd) == -1)
    {
        fprintf(stderr, "copy_syscall_byte: close failed on '%s': %s\n",
                source, strerror(errno));
        status = -1;
    }

    return status;
}

// Yöntem B: Tamponlu sistem cağrıları — read()/write()
int copy_syscall_buffered(const char *source, const char *target, size_t buf_size)
{
    if (buf_size == 0)
    {
        fprintf(stderr, "copy_syscall_buffered: buffer size must be positive\n");
        return -1;
    }

    if (check_distinct_source_target(source, target) == -1 ||
        prepare_target_path(target) == -1)
    {
        return -1;
    }

    unsigned char *buf = malloc(buf_size);
    if (buf == NULL)
    {
        perror("copy_syscall_buffered: malloc");
        return -1;
    }

    int src_fd = open(source, O_RDONLY);
    if (src_fd == -1)
    {
        fprintf(stderr, "copy_syscall_buffered: cannot open '%s': %s\n",
                source, strerror(errno));
        free(buf);
        return -1;
    }

    int dst_fd = open(target, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (dst_fd == -1)
    {
        fprintf(stderr, "copy_syscall_buffered: cannot create '%s': %s\n",
                target, strerror(errno));
        close(src_fd);
        free(buf);
        return -1;
    }

    int status = 0;

    for (;;)
    {
        ssize_t nr = read(src_fd, buf, buf_size);
        if (nr == 0)
            break;

        if (nr < 0)
        {
            fprintf(stderr, "copy_syscall_buffered: read failed on '%s': %s\n",
                    source, strerror(errno));
            status = -1;
            break;
        }

        if (write_all(dst_fd, buf, (size_t)nr, target) == -1)
        {
            status = -1;
            break;
        }
    }

    if (close(dst_fd) == -1)
    {
        fprintf(stderr, "copy_syscall_buffered: close failed on '%s': %s\n",
                target, strerror(errno));
        status = -1;
    }

    if (close(src_fd) == -1)
    {
        fprintf(stderr, "copy_syscall_buffered: close failed on '%s': %s\n",
                source, strerror(errno));
        status = -1;
    }

    free(buf);
    return status;
}

// Kopyalanan dosyanın kaynakla aynı boyut ve byte içeriğine sahip olduğunu doğrulamak için method
int verify_files_identical(const char *source, const char *target)
{
    struct stat st_src;
    struct stat st_dst;

    if (stat(source, &st_src) == -1)
    {
        fprintf(stderr, "verify: cannot stat '%s': %s\n", source, strerror(errno));
        return -1;
    }

    if (stat(target, &st_dst) == -1)
    {
        fprintf(stderr, "verify: cannot stat '%s': %s\n", target, strerror(errno));
        return -1;
    }

    if (st_src.st_size != st_dst.st_size)
    {
        fprintf(stderr, "verify: size mismatch ('%s': %lld B, '%s': %lld B)\n",
                source, (long long)st_src.st_size,
                target, (long long)st_dst.st_size);
        return -1;
    }

    FILE *f_src = fopen(source, "rb");
    if (f_src == NULL)
    {
        fprintf(stderr, "verify: cannot open '%s': %s\n", source, strerror(errno));
        return -1;
    }

    FILE *f_dst = fopen(target, "rb");
    if (f_dst == NULL)
    {
        fprintf(stderr, "verify: cannot open '%s': %s\n", target, strerror(errno));
        fclose(f_src);
        return -1;
    }

    unsigned char buf_src[8192];
    unsigned char buf_dst[8192];
    int status = 0;

    for (;;)
    {
        size_t n_src = fread(buf_src, 1, sizeof(buf_src), f_src);
        size_t n_dst = fread(buf_dst, 1, sizeof(buf_dst), f_dst);

        if (n_src != n_dst || memcmp(buf_src, buf_dst, n_src) != 0)
        {
            fprintf(stderr, "verify: content mismatch between '%s' and '%s'\n",
                    source, target);
            status = -1;
            break;
        }

        if (n_src == 0)
        {
            if (ferror(f_src) || ferror(f_dst))
            {
                fprintf(stderr, "verify: read error while comparing '%s' and '%s'\n",
                        source, target);
                status = -1;
            }
            break;
        }
    }

    fclose(f_dst);
    fclose(f_src);
    return status;
}

// Yöntem C: Karakter seviyesinde stdio — fgetc()/fputc() (okunan değer int tipinde)
int copy_stdio_char(const char *source, const char *target)
{
    if (check_distinct_source_target(source, target) == -1 ||
        prepare_target_path(target) == -1)
    {
        return -1;
    }

    FILE *src = fopen(source, "rb");
    if (src == NULL)
    {
        fprintf(stderr, "copy_stdio_char: cannot open '%s': %s\n",
                source, strerror(errno));
        return -1;
    }

    FILE *dst = fopen(target, "wb");
    if (dst == NULL)
    {
        fprintf(stderr, "copy_stdio_char: cannot create '%s': %s\n",
                target, strerror(errno));
        fclose(src);
        return -1;
    }

    int status = 0;
    int ch;

    // EOF (-1) ile 0xFF byte'ini ayırt etmek için ch mutlaka int tipinde tutulur
    while ((ch = fgetc(src)) != EOF)
    {
        if (fputc(ch, dst) == EOF)
        {
            fprintf(stderr, "copy_stdio_char: write failed on '%s': %s\n",
                    target, strerror(errno));
            status = -1;
            break;
        }
    }

    if (status == 0 && ferror(src))
    {
        fprintf(stderr, "copy_stdio_char: read failed on '%s': %s\n",
                source, strerror(errno));
        status = -1;
    }

    // fclose() oncesi tamponu bosaltip yazma hatasi olup olmadigini kontrol ediyorum.
    if (fflush(dst) == EOF || ferror(dst))
    {
        fprintf(stderr, "copy_stdio_char: flush/write error on '%s': %s\n",
                target, strerror(errno));
        status = -1;
    }

    if (fclose(dst) == EOF)
    {
        fprintf(stderr, "copy_stdio_char: close failed on '%s': %s\n",
                target, strerror(errno));
        status = -1;
    }

    if (fclose(src) == EOF)
    {
        fprintf(stderr, "copy_stdio_char: close failed on '%s': %s\n",
                source, strerror(errno));
        status = -1;
    }

    return status;
}

// Yöntem D: Tamponlu stdio — fread()/fwrite()
int copy_stdio_buffered(const char *source, const char *target, size_t buf_size)
{
    if (buf_size == 0)
    {
        fprintf(stderr, "copy_stdio_buffered: buffer size must be positive\n");
        return -1;
    }

    if (check_distinct_source_target(source, target) == -1 ||
        prepare_target_path(target) == -1)
    {
        return -1;
    }

    unsigned char *buf = malloc(buf_size);
    if (buf == NULL)
    {
        perror("copy_stdio_buffered: malloc");
        return -1;
    }

    FILE *src = fopen(source, "rb");
    if (src == NULL)
    {
        fprintf(stderr, "copy_stdio_buffered: cannot open '%s': %s\n",
                source, strerror(errno));
        free(buf);
        return -1;
    }

    FILE *dst = fopen(target, "wb");
    if (dst == NULL)
    {
        fprintf(stderr, "copy_stdio_buffered: cannot create '%s': %s\n",
                target, strerror(errno));
        fclose(src);
        free(buf);
        return -1;
    }

    int status = 0;

    for (;;)
    {
        size_t nr = fread(buf, 1, buf_size, src);
        if (nr > 0)
        {
            size_t nw = fwrite(buf, 1, nr, dst);
            if (nw < nr)
            {
                fprintf(stderr, "copy_stdio_buffered: write failed on '%s': %s\n",
                        target, strerror(errno));
                status = -1;
                break;
            }
        }

        if (nr < buf_size)
        {
            if (ferror(src))
            {
                fprintf(stderr, "copy_stdio_buffered: read failed on '%s': %s\n",
                        source, strerror(errno));
                status = -1;
            }
            break;
        }
    }

    // fclose() öncesi tamponu boşaltıp yazma hatasını kontrol etmek için method
    if (fflush(dst) == EOF || ferror(dst))
    {
        fprintf(stderr, "copy_stdio_buffered: flush/write error on '%s': %s\n",
                target, strerror(errno));
        status = -1;
    }

    if (fclose(dst) == EOF)
    {
        fprintf(stderr, "copy_stdio_buffered: close failed on '%s': %s\n",
                target, strerror(errno));
        status = -1;
    }

    if (fclose(src) == EOF)
    {
        fprintf(stderr, "copy_stdio_buffered: close failed on '%s': %s\n",
                source, strerror(errno));
        status = -1;
    }

    free(buf);
    return status;
}

static char *build_target_path(const char *prefix, const char *suffix)
{
    size_t len = strlen(prefix) + strlen(suffix) + 1;
    char *path = malloc(len);
    if (path == NULL)
    {
        perror("mycat_bench: malloc");
        return NULL;
    }

    snprintf(path, len, "%s%s", prefix, suffix);
    return path;
}

static int parse_positive_size(const char *str, size_t *out)
{
    if (str == NULL || str[0] == '\0')
        return -1;

    for (const char *p = str; *p != '\0'; p++)
    {
        if (*p < '0' || *p > '9')
            return -1;
    }

    errno = 0;
    char *endptr = NULL;
    unsigned long val = strtoul(str, &endptr, 10);

    if (errno == ERANGE || *endptr != '\0' || val == 0)
        return -1;

    *out = (size_t)val;
    return 0;
}

int mycat_bench(const char *source, const char *target_prefix)
{
    if (source == NULL || source[0] == '\0' ||
        target_prefix == NULL || target_prefix[0] == '\0')
    {
        fprintf(stderr, "mycat_bench: usage: mycat_bench <source> <target_prefix>\n");
        return -1;
    }

    struct stat st;
    if (stat(source, &st) == -1)
    {
        fprintf(stderr, "mycat_bench: cannot stat '%s': %s\n",
                source, strerror(errno));
        return -1;
    }

    if (!S_ISREG(st.st_mode))
    {
        fprintf(stderr, "mycat_bench: '%s' is not a regular file\n", source);
        return -1;
    }

    const long long min_bench_bytes = 20LL * 1024LL * 1024LL;
    if ((long long)st.st_size < min_bench_bytes)
    {
        fprintf(stderr,
                "Note: source '%s' is %lld bytes (< 20 MiB); use >= 20 MiB for E4 timing.\n",
                source, (long long)st.st_size);
    }

    typedef struct
    {
        const char *label;
        const char *suffix;
        char method;
        size_t buf_size;
    } BenchSpec;

    static const BenchSpec specs[] = {
        { "A - read/write (1 B)",      "_A_1B",    'A', 1     },
        { "B - read/write (128 B)",    "_B_128B",  'B', 128   },
        { "B - read/write (1 KiB)",    "_B_1KiB",  'B', 1024  },
        { "B - read/write (8 KiB)",    "_B_8KiB",  'B', 8192  },
        { "B - read/write (64 KiB)",   "_B_64KiB", 'B', 65536 },
        { "C - fgetc/fputc (1 B)",     "_C_char",  'C', 1     },
        { "D - fread/fwrite (128 B)",  "_D_128B",  'D', 128   },
        { "D - fread/fwrite (1 KiB)",  "_D_1KiB",  'D', 1024  },
        { "D - fread/fwrite (8 KiB)",  "_D_8KiB",  'D', 8192  },
        { "D - fread/fwrite (64 KiB)", "_D_64KiB", 'D', 65536 }
    };

    int overall = 0;

    for (size_t i = 0; i < sizeof(specs) / sizeof(specs[0]); i++)
    {
        char *out_path = build_target_path(target_prefix, specs[i].suffix);
        if (out_path == NULL)
            return -1;

        int rc = -1;
        switch (specs[i].method)
        {
            case 'A':
                rc = copy_syscall_byte(source, out_path);
                break;
            case 'B':
                rc = copy_syscall_buffered(source, out_path, specs[i].buf_size);
                break;
            case 'C':
                rc = copy_stdio_char(source, out_path);
                break;
            case 'D':
                rc = copy_stdio_buffered(source, out_path, specs[i].buf_size);
                break;
            default:
                rc = -1;
                break;
        }

        if (rc == 0 && verify_files_identical(source, out_path) == 0)
        {
            printf("[OK]   %-26s -> %s (%lld bytes verified)\n",
                   specs[i].label, out_path, (long long)st.st_size);
        }
        else
        {
            printf("[FAIL] %-26s -> %s\n", specs[i].label, out_path);
            overall = -1;
        }

        free(out_path);
    }

    return overall;
}

int is_file_ops_command(const char *cmd)
{
    if (cmd == NULL)
        return 0;

    return strcmp(cmd, "mylink") == 0 ||
           strcmp(cmd, "mysymlink") == 0 ||
           strcmp(cmd, "myreadlink") == 0 ||
           strcmp(cmd, "mychmod") == 0 ||
           strcmp(cmd, "myumask") == 0 ||
           strcmp(cmd, "myunlink") == 0 ||
           strcmp(cmd, "mycat_bench") == 0;
}

int run_file_ops_command(int argc, char *argv[])
{
    if (argc <= 0 || argv == NULL || argv[0] == NULL)
        return -1;

    const char *cmd = argv[0];

    if (strcmp(cmd, "mylink") == 0)
    {
        if (argc != 3)
        {
            fprintf(stderr, "mylink: usage: mylink <source> <target>\n");
            return -1;
        }
        return mylink(argv[1], argv[2]);
    }

    if (strcmp(cmd, "mysymlink") == 0)
    {
        if (argc != 3)
        {
            fprintf(stderr, "mysymlink: usage: mysymlink <target> <link_name>\n");
            return -1;
        }
        return mysymlink(argv[1], argv[2]);
    }

    if (strcmp(cmd, "myreadlink") == 0)
    {
        if (argc != 2)
        {
            fprintf(stderr, "myreadlink: usage: myreadlink <link_name>\n");
            return -1;
        }
        return myreadlink(argv[1]);
    }

    if (strcmp(cmd, "mychmod") == 0)
    {
        if (argc != 3)
        {
            fprintf(stderr, "mychmod: usage: mychmod <octal_mode> <file>\n");
            return -1;
        }
        return mychmod(argv[1], argv[2]);
    }

    if (strcmp(cmd, "myumask") == 0)
    {
        if (argc == 1)
            return myumask(NULL);
        if (argc == 2)
            return myumask(argv[1]);

        fprintf(stderr, "myumask: usage: myumask [octal_mask]\n");
        return -1;
    }

    if (strcmp(cmd, "myunlink") == 0)
    {
        if (argc != 2)
        {
            fprintf(stderr, "myunlink: usage: myunlink <file>\n");
            return -1;
        }
        return myunlink(argv[1]);
    }

    if (strcmp(cmd, "mycat_bench") == 0)
    {
        if (argc == 3)
            return mycat_bench(argv[1], argv[2]);

        // Tek bir yöntemi /usr/bin/time ile izole ölçebilmek için -m modu
        if (argc == 5 && strcmp(argv[1], "-m") == 0)
        {
            if (strcmp(argv[2], "A") == 0)
                return copy_syscall_byte(argv[3], argv[4]);
            if (strcmp(argv[2], "C") == 0)
                return copy_stdio_char(argv[3], argv[4]);
        }

        if (argc == 7 && strcmp(argv[1], "-m") == 0 && strcmp(argv[3], "-b") == 0)
        {
            size_t buf_size = 0;
            if (parse_positive_size(argv[4], &buf_size) == -1)
            {
                fprintf(stderr, "mycat_bench: invalid buffer size '%s'\n", argv[4]);
                return -1;
            }

            if (strcmp(argv[2], "B") == 0)
                return copy_syscall_buffered(argv[5], argv[6], buf_size);
            if (strcmp(argv[2], "D") == 0)
                return copy_stdio_buffered(argv[5], argv[6], buf_size);
        }

        fprintf(stderr,
                "mycat_bench: usage: mycat_bench <source> <target_prefix>\n"
                "   or: mycat_bench -m <A|C> <source> <target>\n"
                "   or: mycat_bench -m <B|D> -b <bytes> <source> <target>\n");
        return -1;
    }

    fprintf(stderr, "Unknown file_ops command: %s\n", cmd);
    return -1;
}