#ifndef FILE_OPS_H
#define FILE_OPS_H

#include <stddef.h>

// Dosya ve link işlemleri
int mylink(const char *source, const char *target);
int mysymlink(const char *target, const char *link_name);
int myreadlink(const char *link_name);
int mychmod(const char *mode_str, const char *file);
int myumask(const char *mask_str);
int myunlink(const char *file);

// I/O kopyalama ve içerik doğrulama 
int copy_syscall_byte(const char *source, const char *target);
int copy_syscall_buffered(const char *source, const char *target, size_t buf_size);
int copy_stdio_char(const char *source, const char *target);
int copy_stdio_buffered(const char *source, const char *target, size_t buf_size);
int verify_files_identical(const char *source, const char *target);

// I/O benchmark komutu
int mycat_bench(const char *source, const char *target_prefix);

// Mini-shell (shell.c) entegrasyonu için yardımcı fonksiyonlar
int is_file_ops_command(const char *cmd);
int run_file_ops_command(int argc, char *argv[]);

#endif