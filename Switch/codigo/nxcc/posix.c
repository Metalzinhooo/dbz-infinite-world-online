/* Funcoes POSIX que o LLVM pede e o Switch nao tem. */
#include <errno.h>
#include <pwd.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#define FALTA() (errno = ENOSYS, -1)

unsigned alarm(unsigned s) { (void)s; return 0; }
int execv(const char *p, char *const a[]) { (void)p; (void)a; return FALTA(); }
int getpwnam_r(const char *n, struct passwd *p, char *b, size_t t, struct passwd **r) {
  (void)n; (void)p; (void)b; (void)t; *r = 0; return ENOENT;
}
int getpwuid_r(uid_t u, struct passwd *p, char *b, size_t t, struct passwd **r) {
  (void)u; (void)p; (void)b; (void)t; *r = 0; return ENOENT;
}
pid_t getsid(pid_t p) { (void)p; return FALTA(); }
uid_t getuid(void) { return 0; }
pid_t setsid(void) { return FALTA(); }
long sysconf(int n) { (void)n; return -1; }
int sigaction(int s, const struct sigaction *a, struct sigaction *o) { (void)s; (void)a; (void)o; return 0; }
int sigprocmask(int h, const sigset_t *s, sigset_t *o) { (void)h; (void)s; (void)o; return 0; }
int pthread_sigmask(int h, const sigset_t *s, sigset_t *o) { (void)h; (void)s; (void)o; return 0; }
// O Switch diz que o bloco de um arquivo tem 0 byte, e ai o LLVM grava o .o sem juntar: cada campo de 4 ou 8
// bytes vira uma ida ao cartao, o que era quase todo o tempo da compilacao.  (ligado com --wrap=fstat)
int __real_fstat(int f, struct stat *st);
int __wrap_fstat(int f, struct stat *st) {
  int r = __real_fstat(f, st);
  if (!r && S_ISREG(st->st_mode) && !st->st_blksize) st->st_blksize = 1 << 16;
  return r;
}
int chroot(const char *p) { (void)p; return FALTA(); }
int fchdir(int f) { (void)f; return FALTA(); }
int fdatasync(int f) { return fsync(f); }
int setgroups(int n, const gid_t *g) { (void)n; (void)g; return FALTA(); }
