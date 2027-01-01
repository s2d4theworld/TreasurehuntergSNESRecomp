/* Link shim for the framework's headless codegen host.
 *
 * recomp-ui defines recomp_launcher_relaunch_exe() inside its GUI launcher
 * translation unit. This title builds without the GUI launcher, so
 * snesrecomp_codegen_host_relaunch_or_exit() never calls it; this shim only
 * satisfies the linker for --companion-build. */
#include <stddef.h>

int recomp_launcher_relaunch_exe(char *out, size_t out_cap) {
    (void)out;
    (void)out_cap;
    return 0;
}
