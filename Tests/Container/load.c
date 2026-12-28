#include <dlfcn.h>
#include <stdio.h>

/* Prints what answer() in the given shared library returns. */
int main(int argc, char** argv)
{
    void* library = argc == 2 ? dlopen(argv[1], RTLD_NOW | RTLD_LOCAL) : 0;
    int (*answer)(void) = library ? (int (*)(void)) dlsym(library, "answer") : 0;

    if (!answer)
    {
        const char* error = argc == 2 ? dlerror() : "usage: load <library>";
        fprintf(stderr, "%s\n", error ? error : "answer() is null");
        return 1;
    }

    printf("%d\n", answer());
    return dlclose(library);
}
