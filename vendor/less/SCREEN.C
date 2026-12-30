/* PC-88VA MS-DOS 4.0 80x24 console. Control sequences share less's
 * output buffer so cursor motion stays ordered with Shift-JIS text. */
#include "less.h"

int auto_wrap = 1, ignaw = 1;
int erase_char = 8, kill_char = 21, werase_char = 23;
int sc_width = 80, sc_height = 24;
int bo_s_width, bo_e_width, ul_s_width, ul_e_width;
int so_s_width, so_e_width, bl_s_width, bl_e_width;
int above_mem, below_mem, can_goto_line = 1, clear_bg, missing_cap;
extern int is_tty;
static int active;

void get_term(void) { pos_init(); }
void raw_mode(int on) {}
void scrsize(void) {}
char *special_key_str(int key) { return NULL; }
void home(void) { putstr_raw("\033[H"); }
void lower_left(void) { putstr_raw("\033[24;1H"); }
void goto_line(int row)
{
	char seq[16];
	sprintf(seq, "\033[%d;1H", row+1);
	putstr_raw(seq);
}
void clear(void) { putstr_raw("\033[2J\033[H"); }
void clear_eol(void) { putstr_raw("\033[K"); }
void clear_bot(void) { lower_left(); clear_eol(); }
void add_line(void) { home(); putstr_raw("\033[L"); }
void init(void)
{
	if (is_tty) {
		SET_BINARY(1);
		active = 1;
		clear();
	}
}
void deinit(void)
{
	if (active) {
		putstr_raw("\033[0m");
		clear_bot();
		flush();
		active = 0;
	}
}
void bell(void) { putchr_raw(7); }
void vbell(void) { bell(); }
void so_enter(void) { putstr_raw("\033[7m"); }
void so_exit(void) { putstr_raw("\033[0m"); }
void ul_enter(void) { putstr_raw("\033[4m"); }
void ul_exit(void) { so_exit(); }
void bo_enter(void) { so_enter(); }
void bo_exit(void) { so_exit(); }
void bl_enter(void) { so_enter(); }
void bl_exit(void) { so_exit(); }
void backspace(void) { putstr_raw("\b \b"); }
void putbs(void) { putchr_raw(8); }
void check_winch(void) {}
int nm_fg_color, nm_bg_color, so_fg_color, so_bg_color;
int ul_fg_color, ul_bg_color, bo_fg_color, bo_bg_color;
int bl_fg_color, bl_bg_color;
