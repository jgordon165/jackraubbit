/* The Xbox 360 underneath the port's SDL2 build (platform/xenon/sdl/*):
 * video, sound, controllers, time and the USB stick. Two implementations:
 * xenon_platform.c on the console (LibXenon) and xenon_platform_sim.c, which
 * stands in for it on a PC so the same SDL build can be tested there. */
#ifndef XENON_PLATFORM_H
#define XENON_PLATFORM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Brings up the TV output, USB and the FAT driver, and finds the folder the
 * port was copied to. Returns 0 on success. Safe to call more than once. */
int xp_init(void);

/* The port's folder on the USB stick, ending in '/' ("uda0:/jackraubbit/"). */
const char *xp_root(void);

/* The TV picture's size. */
void xp_display_size(int *w, int *h);

/* Shows a frame of 0xAARRGGBB pixels (alpha ignored), w x h with `pitch`
 * bytes per row, centred on the TV. */
void xp_present(const uint32_t *argb, int w, int h, int pitch);

/* One controller's state (port 0..3). */
typedef struct xp_pad {
    int connected;
    int up, down, left, right;           /* the D-pad */
    int a, b, x, y, lb, rb, start, back, logo, ls, rs;
    int lx, ly, rx, ry;                  /* sticks, -32768..32767 (up is +) */
    int lt, rt;                          /* triggers, 0..255 */
} xp_pad;

/* The buttons as bits (SDL_xenon_video.c's XENON_PadButtons), as in
 * Meguarace. UP, DOWN, LEFT and RIGHT are the D-pad or the left stick; LT and
 * RT are the triggers pulled past a quarter. */
enum {
    XP_BTN_A = 1u << 0, XP_BTN_B = 1u << 1, XP_BTN_X = 1u << 2, XP_BTN_Y = 1u << 3,
    XP_BTN_LB = 1u << 4, XP_BTN_RB = 1u << 5, XP_BTN_LT = 1u << 6, XP_BTN_RT = 1u << 7,
    XP_BTN_LS = 1u << 8, XP_BTN_RS = 1u << 9, XP_BTN_START = 1u << 10, XP_BTN_BACK = 1u << 11,
    XP_BTN_UP = 1u << 12, XP_BTN_DOWN = 1u << 13, XP_BTN_LEFT = 1u << 14, XP_BTN_RIGHT = 1u << 15
};

/* Polls USB; then xp_get_pad() returns the latest state. */
void xp_poll(void);
void xp_get_pad(int port, xp_pad *out);

uint64_t xp_counter(void);
uint64_t xp_frequency(void);
void xp_delay_ms(uint32_t ms);

/* Sound: 48 kHz, 16-bit signed little-endian stereo. */
#define XP_AUDIO_RATE 48000
void xp_audio_init(void);
int xp_audio_free(void);                  /* bytes that can be queued now */
void xp_audio_submit(const void *s16le, int bytes);
/* Where the platform has threads (xsdk): calls fill() every few
 * milliseconds on a thread of its own, so the sound keeps up however long a
 * frame takes; returns 1. Elsewhere returns 0 and the game's thread fills
 * the sound between frames. */
int xp_audio_start_feeder(void (*fill)(void));
void xp_audio_stop_feeder(void);

/* The mixer's lock, for when the feeder runs (recursive; does nothing where
 * there is no feeder). */
void xp_lock(void);
void xp_unlock(void);

/* xsdk only, for the GPU renderer (sdl/SDL_xenos_render.c): whether the GPU
 * and display started; the GPU address of a front buffer off screen to
 * resolve the next frame into (waiting for one; 0 if none came); and queuing
 * it to show at a vblank once the GPU has finished it. */
int xp_gpu_ready(void);
uint32_t xp_gpu_begin_frame(void);
void xp_gpu_end_frame(void);

/* A line for the log (the TV console before the game starts, the UART). */
void xp_log(const char *msg);

/* Leaving: xp_can_exit() is 1 where the title can end and hand the console
 * back to its dashboard (the xsdk .xex; not the XeLL build, which has no
 * dashboard to go back to). xp_exit_title() stops the sound feeder, gives
 * back the sound driver and ends the title; it doesn't return there. */
int xp_can_exit(void);
void xp_exit_title(int status);

/* xenon_dashboard.c: Quit's exit commands ("launch <path>", "dashboard"),
 * from the command line's --exit values or else dashboard.txt.
 * xp_exit_commands fills out with them, ";"-separated (0: none);
 * xp_exit_next walks them: XP_EXIT_LAUNCH with a kernel path in path_out,
 * XP_EXIT_DASHBOARD, or XP_EXIT_END when they run out. xp_dashboard_map
 * turns "Usb0:\Aurora\default.xex" and the like into a kernel path (0 if
 * the drive isn't known). xp_command_line() is how the title was started
 * (the platform's; "" if it can't tell). */
#include <stddef.h>
enum { XP_EXIT_END = 0, XP_EXIT_LAUNCH = 1, XP_EXIT_DASHBOARD = 2 };
const char *xp_command_line(void);
int xp_exit_commands(char *out, size_t out_bytes, int *from_args);
int xp_exit_next(const char **cursor, char *path_out, size_t out_bytes);
int xp_dashboard_map(const char *in, char *out, size_t out_bytes);
/* Going back to what started Jackraubbit (the "back" exit command):
 * xp_exit_prepare() at start-up logs the command line and Quit's commands,
 * and finds that title's .xex (xp_find_launcher: 1 and its kernel path):
 * xp_prior_title_id() is the title ID the console gives for it (0 if
 * none: from Aurora, which runs as 0, that's the answer), matched
 * against each .xex's header (xp_xex_info: 1 for a startable .xex, with
 * its title ID). The
 * platform lists a folder by kernel path, a drive's top included
 * (xp_list_dir: up to max names of 63 bytes, a folder's ending in "\\";
 * -1 if it can't be opened),
 * and says where the C library finds a kernel path's file (xp_host_path;
 * 0 if it can't); xenon_dashboard.c reads .xex headers (xex_header.h) and
 * checks files (xp_file_exists) through that. The stand-in keeps each
 * drive as a folder under XENON_SIM_ROOT ("Mass0", "Harddisk0") and takes
 * the prior title ID from XENON_SIM_PRIOR (hex). */
#include <stdint.h>
void xp_exit_prepare(void);
int xp_find_launcher(char *out, size_t out_bytes);
uint32_t xp_prior_title_id(void);
int xp_xex_info(const char *kernel_path, uint32_t *title_id);
int xp_host_path(const char *kernel_path, char *out, size_t out_bytes);
int xp_list_dir(const char *kernel_dir, char names[][64], int max);
int xp_file_exists(const char *kernel_path);

#ifdef __cplusplus
}
#endif

#endif
