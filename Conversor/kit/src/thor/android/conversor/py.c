/* O Python, como programa: o app o chama com o conversor. (Py_BytesMain: da API estavel do CPython.)
   A entrada do programa esta aqui mesmo (o crtbegin_dynamic.o do NDK faz isto), para montar sem o NDK. */
int Py_BytesMain(int argc, char **argv);
__attribute__((noreturn)) void __libc_init(void *args, void (*onexit)(void), int (*run)(int, char **, char **), void *const *arrays);

static int run(int argc, char **argv, char **env) { (void)env; return Py_BytesMain(argc, argv); }
__attribute__((used, noreturn)) static void begin(void *args) {
    static void *const none[4];     /* (os construtores: nenhum) */
    __libc_init(args, 0, run, none);
}
__asm__(".text\n.globl _start\n.type _start, %function\n_start:\n  mov x29, #0\n  mov x30, #0\n  mov x0, sp\n  b begin\n");
