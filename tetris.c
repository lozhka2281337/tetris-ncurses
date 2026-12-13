#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <curses.h>
#include <time.h>

#define SCR_ADD_TEXT(x, y, color, ...) do { \
	attron(COLOR_PAIR(color));		   		\
	move((y), (x)); 				   		\
	printw(__VA_ARGS__); 			   		\
	attroff(COLOR_PAIR(color));				\
}	while (0)

/* data (best player score) */
#define DATA_FILENAME "tetris.bin"

/* fps */
enum { delay_frame = 1000000 / 8 };

/* keys */
enum { esc = 27 };
enum { left_move_key = 'a' };
enum { right_move_key = 'd' };
enum { left_rotate_key = 'q' };
enum { right_rotate_key = 'e' };

/* screen settings */
enum { cup_height = 20 };
enum { cup_width = 10 };
enum { pixel_width = 3 };
enum { pixel_height = 2 };

/* symbols */
enum { wall_sym = '|' };
enum { fig_sym = ' ' };
enum { space = ' ' };

/* sizes */
enum { fig_mat_size = 4 };
enum { count_figs = 6 };
enum { count_colors = 3 };

/* colors */
enum { bg_pair = 1 };
enum { wall_pair = 5 };
enum { score_pair = 6 };

/* interface offsets */
enum { next_fig_pixel_offset_y = 4 };
enum { next_fig_pixel_offset_x = 6 };
enum { best_score_offset_y = (next_fig_pixel_offset_y + 1) * pixel_height };
enum { best_score_offset_x = (next_fig_pixel_offset_x + 2) * pixel_width };
enum { cur_score_offset_y = best_score_offset_y + 1 };
enum { cur_score_offset_x = best_score_offset_x };

typedef int fig_mat[fig_mat_size][fig_mat_size];

fig_mat mat_i = {
	{0, 0, 0, 0},
	{0, 0, 0, 0},
	{1, 1, 1, 1},
	{0, 0, 0, 0}
};

fig_mat mat_j = {
	{0, 0, 0, 0},
	{0, 0, 1, 0},
	{1, 1, 1, 0},
	{0, 0, 0, 0}
};

fig_mat mat_o = {
	{0, 0, 0, 0},
	{0, 1, 1, 0},
	{0, 1, 1, 0},
	{0, 0, 0, 0}
};

fig_mat mat_s = {
	{0, 0, 0, 0},
	{0, 1, 1, 0},
	{1, 1, 0, 0},
	{0, 0, 0, 0}
};

fig_mat mat_t = {
	{0, 0, 0, 0},
	{0, 1, 0, 0},
	{1, 1, 1, 0},
	{0, 0, 0, 0}
};

fig_mat mat_z = {
	{0, 0, 0, 0},
	{1, 1, 0, 0},
	{0, 1, 1, 0},
	{0, 0, 0, 0}
};

fig_mat *fig_mats[] = {
	&mat_i, &mat_j, &mat_o, &mat_s, &mat_t, &mat_z
};

int get_random_fig_ind() {
	return (int)((float)count_figs * rand() / (RAND_MAX + 1.0));
}

int get_random_color_num() {
	return (int)((float)count_colors * rand() / (RAND_MAX + 1.0)) + 2;
}

int get_start_fig_x() {
	return cup_width / 2 - fig_mat_size / 2;
}

int get_cup_up_y(int row) {
	return row / 2 - pixel_height * (cup_height / 2);
}

int get_cup_left_x(int col) {
	return col / 2 - pixel_width * (cup_width / 2);
}

int get_cup_right_x(int col) {
	return col / 2 + pixel_width * (cup_width / 2);
}

void scr_add_pixel_in_cup(int row, int col, int x, int y, char sym) {
	int offset_x = get_cup_left_x(col);
	int offset_y = get_cup_up_y(row);
	
	for (int i = 0; i < pixel_height; i++) {
		for (int j = 0; j < pixel_width; j++) {
			move(y + offset_y + i, x + offset_x + j);
			addch(sym);
		}
	}
}

void scr_add_pixel_out_cup(int x, int y, char sym) {
	for (int i = 0; i < pixel_height; i++) {
		for (int j = 0; j < pixel_width; j++) {
			move(y + i, x + j);
			addch(sym);
		}
	}
}

void scr_move_pixel(int row, int col, int old_x, int old_y, int new_x, int new_y) {
	chtype cell, bg_cell;
	int offset_x = get_cup_left_x(col);
	int offset_y = get_cup_up_y(row);

	bg_cell = space | COLOR_PAIR(bg_pair);
	for (int i = 0; i < pixel_height; i++) {
		for (int j = 0; j < pixel_width; j++) {
			cell = mvinch(old_y + offset_y + i, old_x + offset_x + j);
			mvaddch(new_y + offset_y + i, new_x + offset_x + j, cell);
			mvaddch(old_y + offset_y + i, old_x + offset_x + j, bg_cell);
		}
	}
}

// we are loocking for a shape that overlaps another shape
int fig_touch_other(int **cup_mat, fig_mat cur_fig, int cur_x, int cur_y) {
	int x, y;

	for (int dy = 0; dy < fig_mat_size; dy++) {
		for (int dx = 0; dx < fig_mat_size; dx++) {
			if (cur_fig[fig_mat_size - dy - 1][dx] == 0) {
				continue;
			}

			x = cur_x + dx;
			y = cur_y - dy;

			if (x >= 0 && x < cup_width && y >= 0 && y < cup_height) {
				if (cup_mat[y][x] == 1) {
					return 1;
				}
			}
		}
	}

	return 0;
}

int fig_did_fit_in_cup(fig_mat fig, int cur_x, int cur_y) {
	// right side
	if (cur_x + fig_mat_size >= cup_width) {
		for (int y = 0; y < fig_mat_size; y++) {
			for (int x = cup_width - cur_x; x < fig_mat_size; x++) {
				if (fig[y][x] == 1) {
					return 0;
				}
			}
		}
	}

	// left side
	if (cur_x < 0) {
		for (int y = 0; y < fig_mat_size; y++) {
			for (int x = 0; x < - cur_x; x++) {
				if (fig[y][x] == 1) {
					return 0;
				}
			}
		}
	}

	// botom
	if (cur_y >= cup_height) {
		for (int x = 0; x < fig_mat_size; x++) {
			for (int y = fig_mat_size - 1; y >= cur_y - cup_height; y--) {
				if (fig[y][x] == 1) {
					return 0;
				}
			}
		}
	}

	return 1;
}

void copy_fig_mat(fig_mat src_mat, fig_mat dist_mat) {
	for (int i = 0; i < fig_mat_size; i++) {
		for (int j = 0; j < fig_mat_size; j++) {
			dist_mat[i][j] = src_mat[i][j];
		}
	}
}

void right_rotate(fig_mat mat) {
	fig_mat copy_mat;
	copy_fig_mat(mat, copy_mat);

	for (int i = 0; i < fig_mat_size; i++) {
		for (int j = 0; j < fig_mat_size; j++) {
			mat[i][j] = copy_mat[fig_mat_size - 1 - j][i];
		}
	}
}

void left_rotate(fig_mat mat) {
	fig_mat copy_mat;
	copy_fig_mat(mat, copy_mat);

	for (int i = 0; i < fig_mat_size; i++) {
		for (int j = 0; j < fig_mat_size; j++) {
			mat[fig_mat_size - 1 - j][i] = copy_mat[i][j];
		}
	}
}

int line_is_full(int **cup_mat, int level) {
	for (int i = 0; i < cup_width; i++) {
		if (cup_mat[level][i] == 0) {
			return 0;
		}
	}

	return 1;
}

void mat_lower_line(int **cup_mat, int old_level, int step) {
	int new_level;

	if (old_level + step >= cup_height || step <= 0) {
		return;
	}

	new_level = old_level + step;
	for (int i = 0; i < cup_width; i++) {
		cup_mat[new_level][i] = cup_mat[old_level][i];
		cup_mat[old_level][i] = 0;
	}
}

void mat_clear_line(int **cup_mat, int level) {
	for (int i = 0; i < cup_width; i++) {
		cup_mat[level][i] = 0;
	}
}

void scr_clear_line(int row, int col, int level) {
	for (int dx = 0; dx < cup_width; dx++) {
		scr_add_pixel_in_cup(row, col, dx * pixel_width, level * pixel_height, space);
	}
}

void scr_lower_line(int **cup_mat, int row, int col, int old_level, int step) {
	int x, old_y, new_y;

	if (old_level + step >= cup_height || step <= 0) {
		return;
	}

	old_y = old_level * pixel_height;
	for (int dx = 0; dx < cup_width; dx++) {
		x = dx * pixel_width;

		if (cup_mat[old_level][dx] == 1) {
			new_y = (old_level + step) * pixel_height;
			scr_move_pixel(row, col, x, old_y, x, new_y);
		} else {
			scr_add_pixel_in_cup(row, col, x, old_y, space);
		}
	}
}

int clear_full_lines(int **cup_mat, int row, int col) {
	int step = 0;

	for (int level = cup_height - 1; level >= 0; level--) {
		if (line_is_full(cup_mat, level)) {
			mat_clear_line(cup_mat, level);
			scr_clear_line(row, col, level);
			step++;
		} else if (step > 0) {
			scr_lower_line(cup_mat, row, col, level, step);
			mat_lower_line(cup_mat, level, step);
		}
	}

	return step;
}

int fig_can_move_to_right(fig_mat mat, int **cup_mat, int cur_x, int cur_y) {
	int fig_mat_y, fig_mat_x, check_y, check_x;

	for (int dy = fig_mat_size - 1; dy >= 0; dy--) {
		fig_mat_y = fig_mat_size - dy - 1, fig_mat_x = fig_mat_size - 1;
		check_y = cur_y - dy;

		if (check_y < 0) {
			break;
		}

		check_x = cur_x + fig_mat_size;
		while (fig_mat_x >= 0 && mat[fig_mat_y][fig_mat_x] != 1) {
			fig_mat_x--;
			check_x--;
		}

		if (fig_mat_x < 0) {
			continue;
		}

		if (check_x >= 0) {
			if (check_x >= cup_width || cup_mat[check_y][check_x] == 1) {
				return 0;
			}
		}
	}

	return 1;
}

int fig_can_move_to_left(fig_mat mat, int **cup_mat, int cur_x, int cur_y) {
	int fig_mat_y, fig_mat_x, check_y, check_x;

	for (int dy = fig_mat_size - 1; dy >= 0; dy--) {
		fig_mat_y = fig_mat_size - dy - 1, fig_mat_x = 0;
		check_y = cur_y - dy;

		if (check_y < 0) {
			break;
		}

		check_x = cur_x - 1;
		while (fig_mat_x < fig_mat_size && mat[fig_mat_y][fig_mat_x] != 1) {
			fig_mat_x++;
			check_x++;
		}

		if (fig_mat_x >= fig_mat_size) {
			continue;
		}

		if (check_x < 0 || cup_mat[check_y][check_x] == 1) {
			return 0;
		}
	}

	return 1;
}

int fig_can_move_to_down(fig_mat mat, int **cup_mat, int cur_x, int cur_y) {
	int fig_mat_x, fig_mat_y, check_y, check_x;

	for (int dx = 0; dx < fig_mat_size; dx++) {
		fig_mat_y = fig_mat_size - 1, fig_mat_x = dx;
		check_x = cur_x + dx;

		if (check_x >= cup_width) {
			break;
		}

		check_y = cur_y + 1;
		while (fig_mat_y >= 0 && mat[fig_mat_y][fig_mat_x] != 1) {
			fig_mat_y--;
			check_y--;
		}

		if (fig_mat_y < 0) {
			continue;
		}

		if (check_y >= 0) {
			if (check_y >= cup_height || cup_mat[check_y][check_x] == 1) {
				return 0;
			}
		}
	}

	return 1;
}

void scr_add_cup(int row, int col) {
	int left_x = get_cup_left_x(col) - 1;
	int right_x = get_cup_right_x(col);
	int offset_y = get_cup_up_y(row);

	attrset(COLOR_PAIR(wall_pair));

	for (int i = 0; i < cup_height * pixel_height; i++) {
		move(offset_y + i, left_x);
		addch(wall_sym);
		move(offset_y + i, right_x);
		addch(wall_sym);
	}

	attrset(COLOR_PAIR(bg_pair));
}

// instead of adding a figure we can clear it by setting sym = ' '
void scr_add_figure(fig_mat cur_fig, int row, int col, int cur_x, int cur_y, char sym) {
	// (cur_y, cur_x) - left down cell (cup)
	int x, y;

	for (int dy = 0; dy < fig_mat_size; dy++) {
		for (int dx = 0; dx < fig_mat_size; dx++) {
			if (cur_fig[dy][dx] == 1) {
				x = (cur_x + dx) * pixel_width;
				y = (cur_y + dy + 1 - fig_mat_size) * pixel_height;
				if (y >= 0) {
					scr_add_pixel_in_cup(row, col, x, y, sym);
				}
			}
		}
	}
}

void scr_add_next_fig(int row, int col, fig_mat cur_fig, char sym) {
	int x, y;
	int offset_x = get_cup_left_x(col) - next_fig_pixel_offset_x * pixel_width;
	int offset_y = get_cup_up_y(row) + next_fig_pixel_offset_y * pixel_height;

	for (int dy = 0; dy < fig_mat_size; dy++) {
		for (int dx = 0; dx < fig_mat_size; dx++) {
			if (cur_fig[dy][dx] == 1) {
				x = offset_x + dx * pixel_width;
				y = offset_y - (fig_mat_size - dy - 1) * pixel_height;
				scr_add_pixel_out_cup(x, y, sym);
			}
		}
	}
}

void scr_add_best_score(int row, int col) {
	int score, read_res;
	int x = get_cup_left_x(col) - best_score_offset_x;
	int y = get_cup_up_y(row) + best_score_offset_y;

	// try open file with record
	FILE *f = fopen(DATA_FILENAME, "rb");
	if (f != NULL) {
		read_res = fread(&score, sizeof(score), 1, f);
		fclose(f);
	}

	if (f == NULL || read_res != 1) {
		score = 0;
	}
	SCR_ADD_TEXT(x, y, score_pair, "best score: %d", score);
}

void scr_add_cur_score(int row, int col, int score) {
	int x = get_cup_left_x(col) - cur_score_offset_x;
	int y = get_cup_up_y(row) + cur_score_offset_y;

	SCR_ADD_TEXT(x, y, score_pair, "current score: %d", score);
}

int init_cup_mat(int ***cup_mat) {
	*cup_mat = (int **)malloc(sizeof(int *) * cup_height);
	if (*cup_mat == NULL) {
		perror("memory allocation");
		return 1;
	}

	for (int i = 0; i < cup_height; i++) {
		(*cup_mat)[i] = (int *)calloc(cup_width, sizeof(int));
		if ((*cup_mat)[i] == NULL) {
			perror("memory allocation");
			for (int j = 0; j < i; j++) {
				free((*cup_mat)[j]);
			}
			free(*cup_mat);

			return 2;
		}
	}

	return 0;
}

void free_cup_mat(int ***cup_mat) {
	for (int i = 0; i < cup_height; i++) {
		free((*cup_mat)[i]);
	}

	free(*cup_mat);

	*cup_mat = NULL;
}

// update cup matrix
void mat_add_fig(fig_mat mat, int **cup_mat, int x, int y) {
	int fig_x, fig_y;

	for (int i = 0; i < fig_mat_size; i++) {
		for (int j = 0; j < fig_mat_size; j++) {
			fig_y = fig_mat_size - i - 1;
			fig_x = j;

			if (mat[fig_y][fig_x] == 0) {
				continue;
			}

			if (y - i >= 0 && y - i < cup_height && x + j >= 0 && x + j < cup_width)
				cup_mat[y - i][x + j] = mat[fig_y][fig_x];
		}
	}
}

void process_left_move_key(int **cup_mat, fig_mat *cur_fig, int *cur_x, int cur_y) {
	if (fig_can_move_to_left(*cur_fig, cup_mat, *cur_x, cur_y)) {
		(*cur_x)--;
	}
}

void process_right_move_key(int **cup_mat, fig_mat *cur_fig, int *cur_x, int cur_y) {
	if (fig_can_move_to_right(*cur_fig, cup_mat, *cur_x, cur_y)) {
		(*cur_x)++;
	}
}

// do rotate, check its admissibillity, if not -> do rotate in the opposite direction
void process_left_rotate_key(int **cup_mat, fig_mat cur_fig, int cur_x, int cur_y) {
	left_rotate(cur_fig);

	if (fig_did_fit_in_cup(cur_fig, cur_x, cur_y) == 0 ||
		fig_touch_other(cup_mat, cur_fig, cur_x, cur_y) == 1) {
		right_rotate(cur_fig);
	}
}

void process_right_rotate_key(int **cup_mat, fig_mat cur_fig, int cur_x, int cur_y) {
	right_rotate(cur_fig);

	if (fig_did_fit_in_cup(cur_fig, cur_x, cur_y) == 0 ||
		fig_touch_other(cup_mat, cur_fig, cur_x, cur_y) == 1) {
		left_rotate(cur_fig);
	}
}

void take_new_fig(fig_mat cur_fig) {
	int ind = get_random_fig_ind();
	copy_fig_mat(*fig_mats[ind], cur_fig);
}

void update_values_for_new_fig(int *cur_color, int *next_color,
		fig_mat cur_fig, fig_mat next_fig, int *cur_x, int *cur_y) {
	*cur_color = *next_color;
	*next_color = get_random_color_num();

	copy_fig_mat(next_fig, cur_fig);
	take_new_fig(next_fig);
	*cur_x = get_start_fig_x();
	*cur_y = 0;
}

void update_score(int *score, int cleared_lines) {
	int points = 0;

	if (cleared_lines == 1) {
		points = 1;
	} else if (cleared_lines == 2) {
		points = 3;
	} else if (cleared_lines == 3) {
		points = 5;
	} else if (cleared_lines >= 4) {
		points = 8;
	}

	*score += points * 100;
}

void update_best_score(int cur_score) {
	FILE *f;
	int best_score, read_res;

	if (access(DATA_FILENAME, F_OK) == 0) {
		f = fopen(DATA_FILENAME, "rb+");
		if (f == NULL) {
			fprintf(stderr, "open: %s\n", DATA_FILENAME);
			return;
		}

		read_res = fread(&best_score, sizeof(best_score), 1, f);
		if (read_res != 1) {
			best_score = 0;
		}

		if (cur_score > best_score) {
			rewind(f);
			fwrite(&cur_score, sizeof(cur_score), 1, f);
		}
	} else {
		f = fopen(DATA_FILENAME, "wb");
		if (f == NULL) {
			fprintf(stderr, "open: %s\n", DATA_FILENAME);
			return;
		}

		fwrite(&cur_score, sizeof(cur_score), 1, f);
	}

	fclose(f);
}

void game_cycle(int **cup_mat, int row, int col) {
	// coords relative to the cup matrix
	fig_mat cur_fig, next_fig;
	int cur_fig_color = get_random_color_num(), next_fig_color = get_random_color_num();
	int key, cleared_lines, cur_x = get_start_fig_x(), cur_y = 0, score = 0;

	take_new_fig(cur_fig);
	take_new_fig(next_fig);

	attrset(COLOR_PAIR(next_fig_color));
	scr_add_next_fig(row, col, next_fig, fig_sym);
	attrset(COLOR_PAIR(cur_fig_color));

	while (1) {
		key = getch();
		key = tolower(key);

		if (key == esc) {
			break;
		} else if (key == left_move_key) {
			process_left_move_key(cup_mat, &cur_fig, &cur_x, cur_y);
		} else if (key == right_move_key) {
			process_right_move_key(cup_mat, &cur_fig, &cur_x, cur_y);
		} else if (key == left_rotate_key) {
			process_left_rotate_key(cup_mat, cur_fig, cur_x, cur_y);
		} else if (key == right_rotate_key) {
			process_right_rotate_key(cup_mat, cur_fig, cur_x, cur_y);
		}

		scr_add_figure(cur_fig, row, col, cur_x, cur_y, fig_sym);
		refresh();
		usleep(delay_frame);

		if (fig_can_move_to_down(cur_fig, cup_mat, cur_x, cur_y) == 1) {
			attrset(COLOR_PAIR(bg_pair));
			scr_add_figure(cur_fig, row, col, cur_x, cur_y, space);
			attrset(COLOR_PAIR(cur_fig_color));

			cur_y++;
		} else {
			if (cur_y == 0) {
				break;
			}

			attrset(COLOR_PAIR(bg_pair));
			mat_add_fig(cur_fig, cup_mat, cur_x, cur_y);

			cleared_lines = clear_full_lines(cup_mat, row, col);
			if (cleared_lines > 0) {
				update_score(&score, cleared_lines);
				scr_add_cur_score(row, col, score);
			}

			scr_add_next_fig(row, col, next_fig, space);
			update_values_for_new_fig(&cur_fig_color, &next_fig_color,
									  cur_fig, next_fig, &cur_x, &cur_y);

			attrset(COLOR_PAIR(next_fig_color));
			scr_add_next_fig(row, col, next_fig, fig_sym);
			attrset(COLOR_PAIR(cur_fig_color));
		}
	}

	update_best_score(score);
}

void clear_cup_mat(int **cup_mat) {
	for (int i = 0; i < cup_height; i++) {
		for (int j = 0; j < cup_width; j++) {
			cup_mat[i][j] = 0;
		}
	}
}

void start_game(int **cup_mat, int row, int col) {
	clear_cup_mat(cup_mat);
	attrset(COLOR_PAIR(bg_pair));
	scr_add_cup(row, col);
	bkgd(COLOR_PAIR(bg_pair));

	scr_add_best_score(row, col);
	scr_add_cur_score(row, col, 0);


	game_cycle(cup_mat, row, col);
}

void init_color_pairs() {
	// background color
	init_pair(bg_pair, COLOR_WHITE, COLOR_BLACK);

	// figure colors
	init_pair(2, COLOR_BLUE, COLOR_MAGENTA);
	init_pair(3, COLOR_MAGENTA, COLOR_CYAN);
	init_pair(4, COLOR_CYAN, COLOR_BLUE);

	// wall color
	init_pair(wall_pair, COLOR_GREEN, COLOR_GREEN);

	// text color
	init_pair(score_pair, COLOR_YELLOW, COLOR_BLACK);
}

int main() {
	int **cup_mat;
	int row, col, need_row, need_col;

	// random
	srand(time(NULL));

	initscr();

	need_col = cup_width + 4 * next_fig_pixel_offset_x * pixel_width;
	need_row = cup_height;

	getmaxyx(stdscr, row, col);
	if (col < need_col || row < need_row) {
		printf("too small screen\n");
		printf("need: (%d, %d)\nyou have: (%d %d)", need_col, need_row, col, row);
		endwin();
		return 1;
	}

	noecho();
	curs_set(0);
	timeout(0);
	keypad(stdscr, 1);

	start_color();
	init_color_pairs();

	init_cup_mat(&cup_mat);
	
	start_game(cup_mat, row, col);

	free_cup_mat(&cup_mat);
	endwin();

	return 0;
}
