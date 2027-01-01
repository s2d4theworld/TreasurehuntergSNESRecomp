/* Declaration needed by host_main.c when this title enables
 * SNESRECOMP_HOST_HAS_CODEGEN without the GUI launcher (RECOMP_LAUNCHER).
 * The framework's own header pulls recomp-ui's full C ABI and its macros;
 * this title only needs the headless entry point. */
#ifndef CODEGEN_HOST_LINK_SHIM_H
#define CODEGEN_HOST_LINK_SHIM_H

int snesrecomp_codegen_host_companion_build(const char *display_name,
                                            const char *rom);

#endif
