/* Minimal recomp_launcher.h for the framework's headless codegen host.
 *
 * snesrecomp/host/snesrecomp_codegen_host.c includes this header for
 * RecompLauncherCGameInfo. This title builds without the recomp-ui GUI
 * launcher, so it supplies the subset of that struct which the codegen host
 * writes. Field names and callback signatures match
 * recomp-ui/src/recomp_launcher.h. */
#ifndef RECOMP_LAUNCHER_H
#define RECOMP_LAUNCHER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*RecompLauncherCPrepareProgressFn)(void *ctx, float pct,
                                                 const char *message);

typedef struct RecompLauncherCGameInfo {
    int setup_wizard_supported;
    int setup_needs_toolchain;
    int (*toolchain_is_ready)(void);
    int (*ensure_toolchain_with_progress)(
        int download, const char *zip_path, char *err_msg, size_t err_cap,
        RecompLauncherCPrepareProgressFn on_progress, void *progress_ctx);
    int (*toolchain_update_available)(char *local_ver, size_t local_cap,
                                      char *remote_ver, size_t remote_cap);
    int prepare_use_selected_rom;
    const char *prepare_section_title;
    const char *prepare_busy_status;
    const char *prepare_success_status;
    int (*prepare_with_progress)(const char *source_path,
                                 char *out_path, size_t out_cap,
                                 char *err_msg, size_t err_cap,
                                 RecompLauncherCPrepareProgressFn on_progress,
                                 void *progress_ctx);
    const char *prepare_disc_label;
    const char *prepare_disc_note;
    int (*rebuild_with_progress)(const char *rom_path,
                                 char *out_exe_path, size_t out_cap,
                                 char *err_msg, size_t err_cap,
                                 RecompLauncherCPrepareProgressFn on_progress,
                                 void *progress_ctx);
    int rebuild_after_prepare;
    int relaunch_after_rebuild;
    const char *rebuild_busy_status;
    const char *rebuild_success_status;
    int needs_setup;
    int prepare_required_before_continue;
} RecompLauncherCGameInfo;

/* Called only by snesrecomp_codegen_host_relaunch_or_exit(); this title has no
 * GUI launcher, so src/codegen_host_link_shim.c provides a link-time stub. */
int recomp_launcher_relaunch_exe(char *out, size_t out_cap);

#ifdef __cplusplus
}
#endif

#endif
